// Settings at the edge of their ranges and effects switched off and on again: nothing becomes
// unstable, nothing old comes back.
#include "DSP/Analysis/TailEstimate.h"
#include "DSP/Analysis/TailRecorder.h"
#include "DSP/Core/MathUtils.h"
#include "DSP/Core/Random.h"
#include "DSP/Delay/DelayEngine.h"
#include "DSP/Delay/FeedbackEq.h"
#include "DSP/Engine/ParameterMapping.h"
#include "DSP/Engine/ZusteEngine.h"
#include "DSP/Eq/GraphicEq.h"
#include "DSP/Eq/ParametricEq.h"
#include "DSP/Filters/FadingBiquad.h"
#include "DSP/Modulation/FlangerEngine.h"
#include "DSP/Reverb/ReverbSetup.h"
#include "Support/AllocationCounter.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <memory>
#include <vector>

using namespace zygote::reverb;

namespace
{
constexpr double kFs = 48000.0;

struct Stereo
{
    std::vector<float> l, r;
};

/** Runs the engine on silence (or an impulse at the start), `block` samples at a time. */
Stereo run (ZusteEngine& e, const EngineSettings& s, int samples, float impulse = 0.0f, int block = 256)
{
    Stereo y { std::vector<float> ((std::size_t) samples), std::vector<float> ((std::size_t) samples) };
    y.l[0] = y.r[0] = impulse;
    for (int i = 0; i < samples; i += block)
    {
        const int n = std::min (block, samples - i);
        e.setSettings (s);
        e.process (y.l.data() + i, y.r.data() + i, n);
    }
    return y;
}

void playNoise (ZusteEngine& e, const EngineSettings& s, int blocks)
{
    Random rng (31u);
    std::vector<float> l (256), r (256);
    for (int b = 0; b < blocks; ++b)
    {
        for (std::size_t i = 0; i < l.size(); ++i)
        {
            l[i] = (float) (0.3 * rng.nextBipolar());
            r[i] = (float) (0.3 * rng.nextBipolar());
        }
        e.setSettings (s);
        e.process (l.data(), r.data(), 256);
    }
}

float peakOf (const Stereo& y)
{
    float p = 0.0f;
    for (std::size_t i = 0; i < y.l.size(); ++i)
        p = std::max ({ p, std::abs (y.l[i]), std::abs (y.r[i]) });
    return p;
}

EngineSettings allNodes()
{
    EngineSettings s;
    s.routing = makeRoutingPreset (RoutingPreset::ParallelSpace);
    s.routing.enabled.fill (true);
    s.routing.enabled[(std::size_t) Node::Convolution] = false;
    s.dryDb = -120.0;
    s.wetDb = 0.0;
    s.late.modDepthMs = 0.0;
    s.late.decay.t60Low = s.late.decay.t60Mid = s.late.decay.t60High = 0.4;
    s.chorus.depthMs = 0.0;
    s.flanger.depth = 0.0;
    s.outputProtection = false;
    return s;
}
} // namespace

//==================================================================================================
TEST_CASE ("Every band design is stable, whatever the frequency, Q and gain", "[eq][stability]")
{
    Random rng (77u);
    const double rates[] = { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 };
    for (int i = 0; i < 60000; ++i)
    {
        const auto type = (EqBandType) rng.nextInt ((int) EqBandType::Count);
        const double fs = rates[rng.nextInt (5)], f = 10.0 * std::pow (2200.0, rng.nextUniform()), q = 0.1 * std::pow (400.0, rng.nextUniform());
        const double gain = 60.0 * (rng.nextUniform() - 0.5);
        const auto d = designEqBand (type, f, q, gain, fs, EqMatching::Matched);
        for (int s = 0; s < d.stages; ++s)
        {
            const auto& c = d.stage[(std::size_t) s];
            const bool transparent = c.a1 == 1.0 && c.a2 == 0.0;
            INFO ("type " << (int) type << ", " << f << " Hz, Q " << q << ", " << gain << " dB at " << fs);
            // A state-variable stage is stable exactly when g and k are positive.
            REQUIRE ((transparent || (std::isfinite (c.g) && c.g > 0.0 && std::isfinite (c.k) && c.k > 0.0)));
            REQUIRE ((std::isfinite (c.m0) && std::isfinite (c.m1) && std::isfinite (c.m2)));
        }
    }
}

TEST_CASE ("No band resonates more than its analogue prototype", "[eq][stability]")
{
    // A pole close to the unit circle can hide between the frequencies a design is checked at.
    Random rng (GENERATE (21u, 22u));
    const double rates[] = { 44100.0, 48000.0, 96000.0 };
    for (int i = 0; i < 1500; ++i)
    {
        const EqBandType types[] = { EqBandType::Bell, EqBandType::LowShelf, EqBandType::HighShelf, EqBandType::Tilt };
        const auto type = types[rng.nextInt (4)];
        const double fs = rates[rng.nextInt (3)], f = 1000.0 * std::pow (20.0, rng.nextUniform()), q = 0.5 * std::pow (30.0, rng.nextUniform());
        const double gain = 40.0 * (rng.nextUniform() - 0.5);
        const auto matched = designEqBand (type, f, q, gain, fs, EqMatching::Matched).stage[0];
        const auto bilinear = designEqBand (type, f, q, gain, fs, EqMatching::Bilinear).stage[0]; // peaks exactly as high as the prototype
        double highest = 0.0, allowed = 0.0;
        for (double x = 200.0; x < 0.4999 * fs; x *= 1.0015)
        {
            const double t = std::tan (kPi * x / fs);
            highest = std::max (highest, matched.powerAtTan (t));
            allowed = std::max (allowed, bilinear.powerAtTan (t));
        }
        INFO ("type " << (int) type << ", " << f << " Hz, Q " << q << ", " << gain << " dB at " << fs);
        REQUIRE (10.0 * std::log10 (highest / allowed) < 7.0); // (up to 6 dB only for sharp shelves next to Nyquist)
    }
}

TEST_CASE ("The gain bound of an EQ: bands at 0 dB, stereo modes, fast and general path", "[eq][stability]")
{
    ParametricEqSettings s;
    s.on = true;
    s.matching = EqMatching::Matched;
    s.bands[0] = { true, EqBandType::LowShelf, 200.0, 0.0, 0.7, EqStereoMode::Stereo };
    s.bands[1] = { true, EqBandType::Bell, 1500.0, 12.0, 2.0, EqStereoMode::Stereo };
    auto alone = s;
    alone.bands[0].on = false;
    const double peak = feedbackLoopPeak (s, 20.0, 20000.0, kFs);
    REQUIRE (std::abs (peak - feedbackLoopPeak (alone, 20.0, 20000.0, kFs)) < 1.0e-9);
    REQUIRE (peak > 3.9); // +12 dB
    REQUIRE (std::isfinite (std::abs (ParametricEq::responseOf (s, 300.0, kFs)[0][0])));

    Random rng (4u);
    for (int i = 0; i < 300; ++i)
    {
        ParametricEqSettings r;
        r.on = true;
        r.matching = i % 2 == 0 ? EqMatching::Matched : EqMatching::Bilinear;
        for (auto& b : r.bands)
            b = { rng.nextUniform() < 0.6, (EqBandType) rng.nextInt ((int) EqBandType::Count), 50.0 * std::pow (300.0, rng.nextUniform()),
                  rng.nextUniform() < 0.2 ? 0.0 : 30.0 * (rng.nextUniform() - 0.5), 0.3 + 5.0 * rng.nextUniform(), (EqStereoMode) rng.nextInt (i % 3 == 0 ? 5 : 3) };
        const ParametricEqCurve curve (r, kFs);
        for (double f = 30.0; f < 23000.0; f *= 1.4)
        {
            const double t = std::tan (kPi * f / kFs), general = largestSingularValue (curve.at (t));
            REQUIRE (std::abs (curve.gainAt (t) - general) < 1.0e-6 * (1.0 + general));
        }
    }
}

TEST_CASE ("A narrow feedback EQ boost cannot make the delay run away", "[delay][feedbackeq][stability]")
{
    Random rng (GENERATE (5u, 6u));
    for (int trial = 0; trial < 150; ++trial)
    {
        ParametricEqSettings eq;
        eq.on = true;
        eq.matching = trial % 2 == 0 ? EqMatching::Matched : EqMatching::Bilinear;
        const double f = 100.0 * std::pow (100.0, rng.nextUniform());
        for (int b = 0; b < 3; ++b)
        {
            auto& band = eq.bands[(std::size_t) b];
            const EqBandType types[] = { EqBandType::Bell, EqBandType::Bell, EqBandType::LowShelf, EqBandType::HighShelf, EqBandType::LowCut12, EqBandType::HighCut12 };
            band.on = b == 0 || rng.nextUniform() < 0.6;
            band.type = types[rng.nextInt (6)];
            band.freqHz = f * (1.0 + 0.1 * (rng.nextUniform() - 0.5));
            band.q = 0.5 * std::pow (36.0, rng.nextUniform());
            band.gainDb = 24.0 * rng.nextUniform();
        }
        const double peak = feedbackLoopPeak (eq, 20.0, 20000.0, kFs);
        double real = 0.0;
        const ParametricEqCurve curve (eq, kFs);
        const double gHigh = std::tan (kPi * 20000.0 / kFs), gLow = std::tan (kPi * 20.0 / kFs);
        for (double x = 0.5 * f; x < 2.0 * f; x *= 1.0004)
        {
            const double t = std::tan (kPi * x / kFs), low = t / gLow;
            const double cuts = low / std::sqrt ((1.0 + low * low) * (1.0 + t * t / (gHigh * gHigh)));
            real = std::max (real, cuts * largestSingularValue (curve.at (t)));
        }
        INFO ("trial " << trial << " at " << f << " Hz: bound " << peak << ", dense search " << real);
        REQUIRE (peak > real);
    }

    // The case that grew by 10 dB per second: +24 dB, Q 18, full feedback.
    DelayEngine d;
    d.prepare (kFs);
    DelaySettings s;
    s.timeLeftS = s.timeRightS = 0.02;
    s.feedback = 0.98;
    s.lowCutHz = 20.0;
    s.highCutHz = 20000.0;
    s.feedbackEq.on = true;
    s.feedbackEq.bands[0] = { true, EqBandType::Bell, 1013.0, 24.0, 18.0, EqStereoMode::Stereo };
    d.setSettings (s);
    d.reset();
    double l = 0.0, r = 0.0, early = 0.0, late = 0.0;
    for (int i = 0; i < (int) (10.0 * kFs); ++i)
    {
        const double x = i < 4800 ? 0.3 * std::sin (kTwoPi * 1013.0 * i / kFs) : 0.0;
        d.process (x, x, l, r);
        (i < (int) kFs ? early : late) = std::max (i < (int) kFs ? early : late, std::abs (l));
    }
    REQUIRE (late < early);
    REQUIRE (std::abs (l) < early);
}

TEST_CASE ("Narrow decay bands on top of each other keep the network contractive", "[fdn][decayeq][stability]")
{
    Random rng (GENERATE (11u, 12u, 13u));
    for (int trial = 0; trial < 25; ++trial)
    {
        FeedbackDelayNetwork fdn;
        fdn.prepareForDesign (kFs, 0.35);
        FdnStructure structure;
        structure.polyphase = structure.levelled = true;
        structure.scatterMs = 5.0 * rng.nextUniform();
        fdn.setStructure (structure);
        setup::configureFdnLines (fdn, 16, 20.0, 60.0 + 120.0 * rng.nextUniform(), 1u, kFs);
        DecaySpec d;
        d.t60Mid = 0.1 * std::pow (100.0, rng.nextUniform());
        d.t60Low = d.t60Mid * 4.0 * rng.nextUniform() + 0.05;
        d.t60High = d.t60Mid * rng.nextUniform() + 0.02;
        const double f = 60.0 * std::pow (150.0, rng.nextUniform());
        d.bands[0] = { true, f, 1.0 + 11.0 * rng.nextUniform(), 4.0 };
        d.bands[1] = { true, f * (1.0 + 0.04 * (rng.nextUniform() - 0.5)), 1.0 + 11.0 * rng.nextUniform(), 4.0 };
        if (rng.nextUniform() < 0.5)
            for (double& g : d.graphicScale)
                g = 0.25 * std::pow (16.0, rng.nextUniform());
        fdn.setDecay (d);
        double worst = -200.0;
        for (int line = 0; line < 16; ++line)
        {
            for (double x = 0.7 * f; x < 1.4 * f; x *= 1.002)
                worst = std::max (worst, fdn.lineLoopGainDb (line, x));
            for (double x = 20.0; x < 23000.0; x *= 1.05)
                worst = std::max (worst, fdn.lineLoopGainDb (line, x));
        }
        INFO ("trial " << trial << " at " << f << " Hz: " << worst << " dB, reported " << amplitudeToDb (fdn.maxLoopGain()));
        REQUIRE (worst < 0.0);
        REQUIRE (worst <= amplitudeToDb (fdn.maxLoopGain()) + 0.002);
        REQUIRE (fdn.maxLoopGain() < 1.0);
    }
}

//==================================================================================================
TEST_CASE ("Freeze holds the tail also with shimmer, and shimmer brings no old sound", "[fdn][freeze][shimmer]")
{
    auto fdn = std::make_unique<FeedbackDelayNetwork>();
    fdn->prepare (kFs, 0.35);
    FdnStructure structure;
    structure.polyphase = structure.levelled = true;
    structure.scatterMs = 3.0;
    structure.outputTaps = 4;
    fdn->setStructure (structure);
    setup::configureFdnLines (*fdn, 16, 28.0, 90.0, 5u, kFs);
    DecaySpec d;
    d.t60Low = d.t60Mid = d.t60High = 0.5;
    fdn->setDecay (d);
    fdn->reset();
    Random rng (3u);
    double l = 0.0, r = 0.0;
    auto level = [&] (double seconds, double input) {
        double e = 0.0;
        const int n = (int) (seconds * kFs);
        for (int i = 0; i < n; ++i)
        {
            fdn->process (input * rng.nextBipolar(), input * rng.nextBipolar(), l, r);
            e += l * l + r * r;
        }
        return 10.0 * std::log10 (e / n + 1.0e-300);
    };

    // Loud, then silence until nothing is left; shimmer switched on now must stay silent.
    level (1.0, 0.5);
    level (6.0, 0.0);
    fdn->setShimmer ({ 1.0, 12.0, 8000.0 });
    REQUIRE (level (1.0, 0.0) < -200.0);

    // The same for voices whose lines were switched off meanwhile.
    fdn->setNumLines (32);
    fdn->setDecay (d);
    level (1.0, 0.5);
    fdn->setNumLines (16);
    fdn->setDecay (d);
    level (6.0, 0.0);
    fdn->setNumLines (32);
    fdn->setDecay (d);
    REQUIRE (level (1.0, 0.0) < -200.0);
    fdn->setNumLines (16);
    fdn->setDecay (d);

    level (1.0, 0.5);
    fdn->setFreeze (true);
    level (0.3, 0.0);
    const double before = level (0.5, 0.0);
    level (3.0, 0.0);
    REQUIRE (std::abs (level (0.5, 0.0) - before) < 0.5);
}

//==================================================================================================
TEST_CASE ("Nodes switched off are cleared in slices and come back empty", "[engine][realtime]")
{
    const auto on = allNodes();
    auto eOwner = std::make_unique<ZusteEngine>(); // (large: on the heap)
    auto& e = *eOwner;
    e.setSettings (on);
    e.prepare (kFs, 256);
    playNoise (e, on, 200);

    auto off = on;
    off.routing.enabled.fill (false);
    auto referenceOwner = std::make_unique<ZusteEngine>(); // (large: on the heap)
    auto& reference = *referenceOwner;
    reference.setSettings (on);
    reference.prepare (kFs, 256);
    const auto fresh = run (reference, on, 24000, 0.5f);

    SECTION ("switched off and on")
    {
        run (e, off, 256 * 5); // the 20 ms fade
        zygote::test::ScopedAllocationCounter counter;
        const auto y = run (e, on, 256 * 40); // back on while they are being cleared
        REQUIRE (counter.allocations() <= 2); // (the two buffers of the helper)
        REQUIRE (peakOf (y) == 0.0f);
    }
    SECTION ("reset for the audio thread")
    {
        e.beginReset();
        REQUIRE (peakOf (run (e, on, 256 * 200)) == 0.0f); // about a second
    }
    SECTION ("cleared while nothing is processed (bypass)")
    {
        e.beginReset();
        for (int b = 0; b < 100; ++b)
            e.continueReset (256);
        REQUIRE (peakOf (run (e, on, 256 * 6)) == 0.0f);
    }
    run (e, on, 256 * 150);
    const auto y = run (e, on, 24000, 0.5f);
    double worst = 0.0;
    for (std::size_t i = 0; i < y.l.size(); ++i)
        worst = std::max ({ worst, (double) std::abs (y.l[i] - fresh.l[i]), (double) std::abs (y.r[i] - fresh.r[i]) });
    REQUIRE (peakOf (fresh) > 0.01f);
    REQUIRE (worst < 1.0e-6);
}

TEST_CASE ("Coming back from bypass does not click at the first repeat", "[engine][smoothing]")
{
    auto s = allNodes();
    s.routing.enabled.fill (false);
    s.routing.enabled[(std::size_t) Node::Delay] = true;
    s.routing.enabled[(std::size_t) Node::PingPong] = true;
    s.delay.timeLeftS = s.delay.timeRightS = 0.12;
    s.pingPong.timeS = 0.17;
    auto eOwner = std::make_unique<ZusteEngine>(); // (large: on the heap)
    auto& e = *eOwner;
    e.setSettings (s);
    e.prepare (kFs, 256);
    const double q[4] = { 0.5098, 0.6013, 0.9000, 2.5629 };
    Biquad high[4];
    for (int i = 0; i < 4; ++i)
        high[i].setCoefficients (designBiquad (FilterType::HighPass, 6000.0, q[i], 0.0, kFs));
    double phase = 0.7, click = 0.0, signal = 0.0;
    std::vector<float> l (256), r (256);
    for (int b = 0; b < 500; ++b)
    {
        for (std::size_t i = 0; i < l.size(); ++i, phase += kTwoPi * 1000.0 / kFs)
            l[i] = r[i] = (float) (0.2 * std::min (1.0, (b * 256.0 + (double) i) / 9600.0) * std::sin (phase));
        if (b == 250) // bypassed for a moment while the tone goes on
        {
            e.beginReset();
            for (int k = 0; k < 40; ++k)
                e.continueReset (256);
        }
        auto off = s;
        off.routing.enabled[(std::size_t) Node::Delay] = false;
        e.setSettings (b >= 380 && b < 390 ? off : s); // switched off and on while it is being cleared
        e.process (l.data(), r.data(), 256);
        for (const float v : l)
        {
            double h = v;
            for (auto& f : high)
                h = f.process (h);
            if (b < 150 || (b >= 250 && b < 253)) // (the cut itself is behind the bypass)
                continue;
            click = std::max (click, std::abs (h));
            signal = std::max (signal, (double) std::abs (v));
        }
    }
    INFO ("above 6 kHz " << amplitudeToDb (click) << " dB, signal " << amplitudeToDb (signal) << " dB");
    REQUIRE (click < dbToAmplitude (-40.0) * signal);
}

TEST_CASE ("Retuning a cut leaves no thump behind", "[filters][smoothing]")
{
    struct Move { FilterType type; double from, to, tone; };
    for (const auto& m : { Move { FilterType::HighPass, 1000.0, 25.0, 90.0 }, Move { FilterType::HighPass, 500.0, 30.0, 90.0 }, Move { FilterType::HighPass, 300.0, 30.0, 200.0 },
                           Move { FilterType::HighPass, 25.0, 1000.0, 90.0 }, Move { FilterType::HighPass, 100.0, 104.0, 90.0 }, Move { FilterType::LowPass, 20000.0, 1000.0, 400.0 },
                           Move { FilterType::LowPass, 1000.0, 15000.0, 400.0 } })
    {
        double worst = 0.0;
        for (int start = 0; start < 8; ++start) // at eight phases of the tone
        {
            const auto a = designBiquad (m.type, m.from, 0.707, 0.0, kFs), b = designBiquad (m.type, m.to, 0.707, 0.0, kFs);
            FadingBiquad f;
            Biquad before, after; // both running all the time: what an ideal crossfade would mix
            before.setCoefficients (a);
            after.setCoefficients (b);
            f.prepare (kFs);
            f.set (a);
            f.reset();
            const int change = 48000 + start * 67;
            for (int i = 0; i < change + 9600; ++i)
            {
                if (i == change)
                    f.set (b);
                const double x = std::sin (kTwoPi * m.tone * i / kFs), ya = before.process (x), yb = after.process (x);
                const double w = i < change ? 0.0 : smoothStep (std::min (1.0, (i - change + 1) / 960.0));
                worst = std::max (worst, std::abs (f.process (x) - (ya + w * (yb - ya))));
            }
        }
        INFO (m.from << " -> " << m.to << " Hz: " << amplitudeToDb (worst) << " dB");
        CHECK (worst < dbToAmplitude (-20.0));
    }
}

TEST_CASE ("The flanger's modulation EQ starts without a click, also with long delays", "[flanger][smoothing]")
{
    FlangerEngine f;
    f.prepare (kFs);
    FlangerSettings s;
    s.manualMs = 10.0;
    s.depth = 0.8;
    f.setSettings (s);
    f.reset();
    const double q[4] = { 0.5098, 0.6013, 0.9000, 2.5629 };
    Biquad high[4];
    for (int i = 0; i < 4; ++i)
        high[i].setCoefficients (designBiquad (FilterType::HighPass, 6000.0, q[i], 0.0, kFs));
    double click = 0.0, l = 0.0, r = 0.0;
    for (int i = 0; i < 96000; ++i)
    {
        if (i == 48000)
        {
            s.lowDepth = 0.0;
            f.setSettings (s);
        }
        const double x = std::min (1.0, i / 9600.0) * std::sin (kTwoPi * 1000.0 * i / kFs + 0.6);
        f.process (x, x, l, r);
        double h = l;
        for (auto& b : high)
            h = b.process (h);
        if (i > 24000)
            click = std::max (click, std::abs (h));
    }
    INFO (amplitudeToDb (click) << " dB above 6 kHz");
    REQUIRE (click < dbToAmplitude (-45.0));

    // Restarting an LFO in every block must not make it run faster.
    ControlRateLfo lfo;
    lfo.prepare (kFs);
    lfo.setRate (1.0);
    lfo.reset();
    const double phase = lfo.getPhase();
    for (int i = 0; i < 1000; ++i)
        lfo.jump();
    REQUIRE (lfo.getPhase() == phase);
}

//==================================================================================================
TEST_CASE ("Changes a few milliseconds apart do not click, classic structure included", "[fdn][smoothing]")
{
    // Line count, structure and size change in quick succession while a 90 Hz tone sounds.
    const double q[4] = { 0.5098, 0.6013, 0.9000, 2.5629 };
    Biquad high[4];
    for (int i = 0; i < 4; ++i)
        high[i].setCoefficients (designBiquad (FilterType::HighPass, 2000.0, q[i], 0.0, kFs));
    auto fdn = std::make_unique<FeedbackDelayNetwork>();
    fdn->prepare (kFs, 0.35);
    DecaySpec d;
    auto apply = [&] (bool current, int lines, double longest) {
        FdnStructure s;
        s.polyphase = s.levelled = current;
        s.scatterMs = current ? 3.0 : 0.0;
        s.outputTaps = current ? 4 : 1;
        fdn->setStructure (s);
        setup::configureFdnLines (*fdn, lines, 25.0, longest, 9u, kFs);
        fdn->setDecay (d);
    };
    apply (false, 32, 80.0);
    fdn->reset();
    apply (false, 32, 110.0); // before the first sample: applies at once
    struct Change { int at; bool current; int lines; double longest; };
    const Change changes[] = { { 48000, false, 8, 110.0 }, { 48200, false, 32, 110.0 }, { 48400, true, 32, 90.0 }, { 60000, false, 16, 90.0 },
                               { 60150, true, 16, 120.0 }, { 72000, true, 8, 70.0 }, { 72010, false, 8, 70.0 } };
    double click = 0.0, signal = 0.0;
    for (int i = 0; i < 90000; ++i)
    {
        for (const auto& c : changes)
            if (c.at == i)
                apply (c.current, c.lines, c.longest);
        const double x = 0.3 * std::min (1.0, i / 24000.0) * std::sin (kTwoPi * 90.0 * i / kFs);
        double l = 0.0, r = 0.0;
        fdn->process (x, x, l, r);
        double h = l;
        for (auto& f : high)
            h = f.process (h);
        if (i > 40000)
        {
            click = std::max (click, std::abs (h));
            signal = std::max (signal, std::abs (l));
        }
    }
    INFO ("above 2 kHz " << amplitudeToDb (click) << " dB, signal " << amplitudeToDb (signal) << " dB");
    REQUIRE (click < dbToAmplitude (-45.0) * signal);
}

//==================================================================================================
TEST_CASE ("Equalisers: no old sound after a pause, same samples for every block size", "[eq]")
{
    Random rng (8u);
    ParametricEq p;
    p.prepare (kFs);
    ParametricEqSettings s;
    s.on = true;
    s.bands[2] = { true, EqBandType::Bell, 80.0, 18.0, 18.0, EqStereoMode::Stereo };
    p.setSettings (s);
    p.reset();
    std::vector<double> l (4096), r (4096);
    for (auto& v : l)
        v = rng.nextBipolar();
    r = l;
    p.process (l.data(), r.data(), 4096);
    s.on = false;
    p.setSettings (s);
    std::fill (l.begin(), l.end(), 0.0);
    r = l;
    p.process (l.data(), r.data(), 4096);
    s.on = true;
    p.setSettings (s);
    std::fill (l.begin(), l.end(), 0.0);
    r = l;
    p.process (l.data(), r.data(), 4096);
    for (double v : l)
        REQUIRE (v == 0.0);

    // Graphic EQ: the number of bands and the stereo mode change between two calls.
    std::vector<double> x (20000), first, y;
    for (auto& v : x)
        v = rng.nextBipolar();
    for (const int block : { 1, 64, 100, 441 })
    {
        GraphicEq g;
        g.prepare (44100.0);
        GraphicEqSettings gs;
        gs.bands = 10;
        gs.sliders[4] = 0.5;
        g.setSettings (gs);
        g.reset();
        y = x;
        auto right = x;
        auto play = [&] (int from, int to) {
            for (int i = from; i < to; i += block)
                g.process (y.data() + i, right.data() + i, std::min (block, to - i));
        };
        play (0, 5000);
        gs.bands = 31;
        gs.stereo = EqStereoMode::Mid;
        g.setSettings (gs);
        play (5000, 20000);
        if (first.empty())
            first = y;
        double worst = 0.0;
        for (std::size_t i = 0; i < y.size(); ++i)
            worst = std::max (worst, std::abs (y[i] - first[i]));
        INFO ("block " << block);
        REQUIRE (worst < 1.0e-12);
    }
}

//==================================================================================================
TEST_CASE ("The tail estimate counts resonant feedback and the last tap", "[engine][tail]")
{
    using namespace params;
    auto v = defaultValues();
    v[onEarly] = v[onLate] = 0.0f;
    v[onDelay] = 1.0f;
    v[(std::size_t) sendIndex (kInputSource, (int) Node::Delay)] = 100.0f;
    v[(std::size_t) sendIndex ((int) Node::Delay, kNumNodes)] = 100.0f;
    v[dlySync] = 0.0f;
    v[dlyTimeL] = v[dlyTimeR] = 400.0f;
    v[dlyFeedback] = 0.0f;
    const double plain = estimateTailSeconds (v.data(), 120.0, 0.0);
    v[dlyMode] = 2.0f;
    v[dlyTap4] = 100.0f;
    REQUIRE (estimateTailSeconds (v.data(), 120.0, 0.0) >= plain + 0.19);
    v[dlyMode] = 0.0f;
    v[dlyFeedback] = 35.0f;
    const double dull = estimateTailSeconds (v.data(), 120.0, 0.0);
    v[(std::size_t) eqOnIndex ((int) EqSlot::Feedback)] = 1.0f;
    v[(std::size_t) eqBandIndex ((int) EqSlot::Feedback, 0, EqField::On)] = 1.0f;
    v[(std::size_t) eqBandIndex ((int) EqSlot::Feedback, 0, EqField::Type)] = 0.0f; // bell
    v[(std::size_t) eqBandIndex ((int) EqSlot::Feedback, 0, EqField::Freq)] = 1000.0f;
    v[(std::size_t) eqBandIndex ((int) EqSlot::Feedback, 0, EqField::Gain)] = 8.0f;
    REQUIRE (estimateTailSeconds (v.data(), 120.0, 0.0) > 4.0 * dull); // 0.35 -> about 0.88 at 1 kHz

    // Hybrid tails carry their octave decays in the graphic factors.
    HybridTailMatch m;
    m.decay.t60Low = m.decay.t60Mid = m.decay.t60High = 1.5;
    m.decay.graphicScale[2] = 2.6;
    REQUIRE (m.longestDecay() > 3.89);
}

TEST_CASE ("The tail recorder forgets what it recorded before it was switched off", "[tail][recorder]")
{
    TailRecorder t;
    t.prepare (kFs);
    t.setEnabled (true);
    std::vector<float> tone (480, 0.1f), quiet (480, 0.0f);
    std::vector<std::vector<float>> take;
    double fs = 0.0;
    for (int b = 0; b < 100; ++b) // a second of tail, then the input returns: ready
        t.process (0.0f, tone.data(), tone.data(), 480);
    t.process (0.5f, tone.data(), tone.data(), 480);
    t.setEnabled (false);
    t.process (0.5f, tone.data(), tone.data(), 480);
    t.setEnabled (true);
    REQUIRE_FALSE (t.take (take, fs));
    for (int b = 0; b < 30; ++b) // recording when it is switched off: starts again
        t.process (0.0f, tone.data(), tone.data(), 480);
    t.setEnabled (false);
    t.process (0.0f, tone.data(), tone.data(), 480);
    t.setEnabled (true);
    for (int b = 0; b < 80; ++b)
        t.process (0.0f, tone.data(), tone.data(), 480);
    t.process (0.5f, tone.data(), tone.data(), 480);
    REQUIRE (t.take (take, fs));
    REQUIRE (take[0].size() <= 80 * 480);
}
