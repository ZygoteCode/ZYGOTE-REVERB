// Changes of controls while the engine sounds: no clicks, and the same end state as a fresh start.
#include "DSP/Convolution/ConvolutionNode.h"
#include "DSP/Core/MathUtils.h"
#include "DSP/Core/Random.h"
#include "DSP/Delay/PingPongEngine.h"
#include "DSP/Engine/ParameterMapping.h"
#include "DSP/Engine/ZusteEngine.h"
#include "DSP/Filters/FadingBiquad.h"
#include "DSP/Reverb/FDN/FeedbackDelayNetwork.h"
#include "DSP/Reverb/ReverbSetup.h"
#include "Support/AllocationCounter.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <memory>
#include <string>
#include <vector>

using namespace zygote::reverb;
using namespace zygote::reverb::params;

namespace
{
constexpr double kFs = 48000.0;

/** Eighth-order Butterworth high-pass: what a change adds far above the test tone is a click. */
class ClickDetector
{
public:
    explicit ClickDetector (double cutoffHz)
    {
        const double q[4] = { 0.5098, 0.6013, 0.9000, 2.5629 };
        for (int i = 0; i < 4; ++i)
            stage[i].setCoefficients (designBiquad (FilterType::HighPass, cutoffHz, q[i], 0.0, kFs));
    }
    double process (double x) noexcept
    {
        for (auto& s : stage)
            x = s.process (x);
        return std::abs (x);
    }

private:
    Biquad stage[4];
};

/** Every node of `nodes` alone between input and output, in parallel. */
void routeNodes (std::vector<float>& v, std::initializer_list<int> nodes)
{
    const int on[kNumNodes] = { onEarly, onLate, onDelay, onPingPong, onChorus, onFlanger, onDiffusion, onConv };
    for (int i : on)
        v[(std::size_t) i] = 0.0f;
    for (int s = 0; s < kNumSendSources; ++s)
        for (int d = 0; d < kNumSendDestinations; ++d)
            if (const int k = sendIndex (s, d); k >= 0)
                v[(std::size_t) k] = 0.0f;
    for (int n : nodes)
    {
        v[(std::size_t) on[n]] = 1.0f;
        v[(std::size_t) sendIndex (kInputSource, n)] = v[(std::size_t) sendIndex (n, kNumNodes)] = 100.0f;
    }
}
} // namespace

//==================================================================================================
TEST_CASE ("No control clicks when it is changed while the engine sounds", "[engine][smoothing]")
{
    // A 1 kHz tone runs through the node of each group; every control of the group jumps to the far
    // end of its range and back. A step anywhere in the signal shows above 6 kHz.
    // With a "+": the switches of the group are on, so that the controls behind them are heard.
    const std::string name = GENERATE (as<std::string> {}, "Output", "Reverb", "Shape", "DecayEq", "Early", "Delay", "PingPong", "Chorus",
                                       "Flanger", "Modulation", "Diffusion", "Convolution", "Smart", "Output+", "Reverb+", "Shape+", "DecayEq+",
                                       "Early+", "Smart+");
    const bool switched = name.back() == '+';
    const std::string group = switched ? name.substr (0, name.size() - 1) : name;
    IrData ir;
    ir.sampleRate = kFs;
    ir.channels.assign (2, std::vector<float> (12000));
    Random rng (91u);
    for (auto& c : ir.channels)
        for (std::size_t i = 0; i < c.size(); ++i)
            c[i] = (float) (0.3 * rng.nextBipolar() * std::exp (-6.0 * (double) i / (double) c.size()));
    ConvolutionBuildSpec spec;
    spec.mode = ConvolutionMode::Hybrid;
    const auto prepared = prepareConvolution (ir, spec, kFs);

    const auto defaults = defaultValues();
    std::vector<float> v (defaults.begin(), defaults.end());
    if (group == "Early")            routeNodes (v, { (int) Node::EarlyReflections });
    else if (group == "Delay")       routeNodes (v, { (int) Node::Delay });
    else if (group == "PingPong")    routeNodes (v, { (int) Node::PingPong });
    else if (group == "Chorus")      routeNodes (v, { (int) Node::Chorus });
    else if (group == "Flanger")     routeNodes (v, { (int) Node::Flanger });
    else if (group == "Modulation")  routeNodes (v, { (int) Node::Chorus, (int) Node::Flanger });
    else if (group == "Diffusion")   routeNodes (v, { (int) Node::Diffusion });
    else if (group == "Convolution") routeNodes (v, { (int) Node::Convolution });
    else                             routeNodes (v, { (int) Node::LateTail });
    v[dry] = -60.0f;
    v[dlySync] = v[ppSync] = 0.0f;
    v[dlyTimeL] = 40.0f;
    v[dlyTimeR] = 55.0f;
    v[ppTime] = 45.0f;
    v[dlyMode] = 2.0f; // multi-tap
    v[dlyTap2] = 50.0f;
    if (group == "Shape")
        v[slopes] = 2.0f;
    if (group == "DecayEq")
        v[decB1On] = v[decB2On] = 1.0f;
    if (group == "Smart")
        v[duckRange] = v[tgAmount] = v[clrDeEss] = v[clrMud] = v[adDepth] = 6.0f;
    if (switched)
    {
        v[bassMono] = v[vinOn] = v[gateOn] = v[toneCorrection] = v[decBandUnit] = v[adMode] = 1.0f;
        v[motion] = v[erScatter] = 50.0f;
        v[erMicPattern] = 2.0f;
        v[decB1Rate] = 30.0f;
    }

    auto eOwner = std::make_unique<ZusteEngine>(); // (large: on the heap)

    auto& e = *eOwner;
    e.setSettings (mapToEngine (v.data(), 120.0, kFs));
    e.prepare (kFs, 256);
    if (group == "Convolution")
        e.setConvolution (prepared.get());
    ClickDetector detector[2] { ClickDetector (6000.0), ClickDetector (6000.0) };
    std::vector<float> l (256), r (256);
    double phase = 0.0, gain = 0.0, signal = 0.0;
    auto run = [&] (int blocks) {
        double high = 0.0;
        const auto s = mapToEngine (v.data(), 120.0, kFs);
        signal *= 0.9;
        for (int b = 0; b < blocks; ++b)
        {
            for (std::size_t i = 0; i < l.size(); ++i)
            {
                gain = std::min (0.2, gain + 0.2 / 4800.0);
                l[i] = (float) (gain * std::sin (phase));
                r[i] = (float) (gain * std::sin (phase + 1.0));
                phase += kTwoPi * 1000.0 / kFs;
            }
            e.setSettings (s);
            e.process (l.data(), r.data(), (int) l.size());
            for (std::size_t i = 0; i < l.size(); ++i)
            {
                high = std::max ({ high, detector[0].process (l[i]), detector[1].process (r[i]) });
                signal = std::max ({ signal, (double) std::abs (l[i]), (double) std::abs (r[i]) });
            }
        }
        return high;
    };
    run (120);

    const auto& all = specs();
    int tested = 0;
    for (int id = 0; id < kNumFixed; ++id)
    {
        const auto& p = all[(std::size_t) id];
        // The two pre-delays glide on purpose (a pitch bend); shimmer and Repeat Pitch transpose the tone upwards; a
        // gate snaps open in 0.5 ms; converters of 6 bits have a grain of their own.
        if (p.group != group || id == preDelay || id == preDelaySync || id == convPreDelay || id == shimAmount || id == shimPitch
            || id == shimTone || id == dlyPitch || id == bypass || id == gateThreshold || id == vinBits)
            continue;
        const float home = v[(std::size_t) id], away = std::abs (p.max - home) >= std::abs (home - p.min) ? p.max : p.min;
        for (const float value : { away, home })
        {
            v[(std::size_t) id] = value;
            const double high = run (15); // 80 ms
            INFO (name << ": " << p.id << " -> " << value << ": " << amplitudeToDb (high) << " dB above 6 kHz, signal " << amplitudeToDb (signal) << " dB");
            CHECK (high < dbToAmplitude (-45.0) * std::max (signal, 0.05));
        }
        ++tested;
    }
    REQUIRE (tested > 1);
}

//==================================================================================================
TEST_CASE ("A network changed while running ends up identical to a new one", "[fdn][smoothing]")
{
    struct Setup
    {
        FdnStructure structure;
        int lines = 16;
        double shortest = 28.0, longest = 100.0;
        DecaySpec decay;
    };
    auto apply = [] (FeedbackDelayNetwork& f, const Setup& s) {
        f.setStructure (s.structure);
        setup::configureFdnLines (f, s.lines, s.shortest, s.longest, 0x48414Cu, kFs);
        f.setDecay (s.decay);
    };
    Random rng (GENERATE (1u, 2u, 3u, 4u));
    auto randomSetup = [&rng] {
        Setup s;
        const bool current = rng.nextUniform() < 0.7;
        s.structure.polyphase = s.structure.levelled = current;
        s.structure.scatterMs = current ? 1.0 + 3.0 * rng.nextUniform() : 0.0;
        s.structure.outputTaps = current ? 1 + rng.nextInt (4) : 1;
        s.structure.slopes = 1 + rng.nextInt (3);
        s.structure.slopeTime = { 1.0, 1.3, 0.6 };
        s.structure.slopeLevelDb = { 0.0, -6.0, -3.0 };
        s.lines = 8 << rng.nextInt (3);
        s.shortest = 12.0 + 15.0 * rng.nextUniform();
        s.longest = s.shortest + 20.0 + 40.0 * rng.nextUniform();
        s.decay.t60Low = 0.25;
        s.decay.t60Mid = 0.15 + 0.1 * rng.nextUniform();
        s.decay.t60High = 0.1;
        if (rng.nextUniform() < 0.5)
            for (double& g : s.decay.graphicScale)
                g = 0.7 + 0.5 * rng.nextUniform();
        return s;
    };

    auto changed = std::make_unique<FeedbackDelayNetwork>();
    changed->prepare (kFs, 0.35);
    Setup last = randomSetup();
    apply (*changed, last);
    changed->reset();
    double bound = 0.0, l = 0.0, r = 0.0;
    for (int change = 0; change < 40; ++change)
    {
        last = randomSetup();
        apply (*changed, last);
        for (int i = 16 * (1 + rng.nextInt (180)); i > 0; --i) // also changes within a running crossfade
        {
            changed->process (0.3 * rng.nextBipolar(), 0.3 * rng.nextBipolar(), l, r);
            bound = std::max ({ bound, std::abs (l), std::abs (r) });
        }
    }
    REQUIRE (std::isfinite (bound));
    REQUIRE (bound < 4.0);
    if (GENERATE (true, false))
    {
        for (int i = 0; i < (int) (6.0 * kFs); ++i) // everything decays far below double precision
            changed->process (0.0, 0.0, l, r);
        REQUIRE (std::abs (l) + std::abs (r) < 1.0e-30);
    }
    else // or a reset right after changes that still wait for a crossfade
    {
        apply (*changed, randomSetup());
        for (int i = 0; i < 16 * 20; ++i)
            changed->process (0.1, 0.1, l, r);
        last = randomSetup();
        apply (*changed, last);
        for (int i = 0; i < 16 * 3; ++i)
            changed->process (0.1, 0.1, l, r);
        changed->reset();
    }

    auto fresh = std::make_unique<FeedbackDelayNetwork>();
    fresh->prepare (kFs, 0.35);
    apply (*fresh, last);
    fresh->reset();
    double worst = 0.0, peak = 0.0;
    for (int i = 0; i < 24000; ++i)
    {
        double a = 0.0, b = 0.0;
        const double x = i == 0 ? 1.0 : 0.0;
        changed->process (x, 0.5 * x, l, r);
        fresh->process (x, 0.5 * x, a, b);
        worst = std::max ({ worst, std::abs (l - a), std::abs (r - b) });
        peak = std::max (peak, std::abs (a));
    }
    REQUIRE (peak > 1.0e-3);
    REQUIRE (worst < 1.0e-12);
}

//==================================================================================================
TEST_CASE ("Motion goes on while the network gets fewer lines", "[fdn][motion][smoothing]")
{
    // The lines that are still draining once stood still from one block to the next.
    std::vector<float> v = defaultValues();
    routeNodes (v, { (int) Node::LateTail });
    v[dry] = -60.0f;
    v[motion] = 100.0f;
    v[modRate] = 5.0f;
    v[quality] = 2.0f;
    v[modulation] = 0.0f;
    auto e = std::make_unique<ZusteEngine>();
    e->setSettings (mapToEngine (v.data(), 120.0, kFs));
    e->prepare (kFs, 256);
    ClickDetector detector (6000.0);
    std::vector<float> l (256), r (256);
    double phase = 0.0, high = 0.0, signal = 0.0;
    for (int b = 0; b < 1200; ++b)
    {
        if (b >= 400 && b % 100 == 0)
            v[quality] = (b / 100) % 2 == 0 ? 0.0f : 2.0f;
        for (std::size_t i = 0; i < l.size(); ++i, phase += kTwoPi * 1000.0 / kFs)
            l[i] = r[i] = (float) (0.2 * std::min (1.0, phase / 600.0) * std::sin (phase));
        e->setSettings (mapToEngine (v.data(), 120.0, kFs));
        e->process (l.data(), r.data(), 256);
        for (float x : l)
        {
            const double h = detector.process (x);
            high = std::max (high, b >= 300 ? h : 0.0);
            signal = std::max (signal, (double) std::abs (x));
        }
    }
    INFO (amplitudeToDb (high / signal) << " dB above 6 kHz");
    CHECK (high < dbToAmplitude (-60.0) * signal);
}

//==================================================================================================
TEST_CASE ("A ping-pong stage that joins the ring brings no old sound", "[pingpong][smoothing]")
{
    PingPongEngine p;
    p.prepare (kFs);
    PingPongSettings s;
    s.stages = 4;
    s.timeS = 0.050;
    s.feedback = 0.3;
    p.setSettings (s);
    p.reset();
    Random rng (5u);
    double l = 0.0, r = 0.0;
    auto run = [&] (double seconds, double level) {
        double peak = 0.0;
        for (int i = 0; i < (int) (seconds * kFs); ++i)
        {
            if (i % 64 == 0)
                p.setSettings (s);
            p.process (level * rng.nextBipolar(), level * rng.nextBipolar(), l, r);
            peak = std::max ({ peak, std::abs (l), std::abs (r) });
        }
        return peak;
    };
    REQUIRE (run (0.5, 0.5) > 0.1);
    s.stages = 2;
    run (4.0, 0.0);
    REQUIRE (run (0.1, 0.0) < 1.0e-9);
    s.stages = 4;
    REQUIRE (run (0.5, 0.0) < 1.0e-9);
}

//==================================================================================================
TEST_CASE ("Fading biquad: exact at rest, a wire when off, independent of the block size", "[filters][smoothing]")
{
    const auto a = designBiquad (FilterType::HighPass, 80.0, 0.707, 0.0, kFs), b = designBiquad (FilterType::HighPass, 900.0, 0.707, 0.0, kFs);
    FadingBiquad samples, blocks;
    Biquad reference;
    reference.setCoefficients (b);
    Random rng (7u);
    std::vector<double> x (12000);
    for (double& v : x)
        v = rng.nextBipolar();
    auto y = x, z = x;
    for (auto* f : { &samples, &blocks })
    {
        f->prepare (kFs);
        f->set (a);
        f->reset();
    }
    struct Change { int at; BiquadCoefficients c; bool on; };
    const Change changes[] = { { 1000, b, true }, { 1300, a, true }, { 1310, b, true }, { 9000, b, false } };
    for (int i = 0; i < 12000;)
    {
        int next = 12000;
        for (const auto& c : changes)
        {
            if (c.at == i)
                for (auto* f : { &samples, &blocks })
                    f->set (c.c, c.on);
            if (c.at > i)
                next = std::min (next, c.at);
        }
        const int n = std::min (next - i, 1 + rng.nextInt (90));
        blocks.process (z.data() + i, n);
        for (int k = i; k < i + n; ++k)
            y[(std::size_t) k] = samples.process (y[(std::size_t) k]);
        i += n;
    }
    double settled = 0.0;
    for (int i = 0; i < 12000; ++i)
    {
        const auto k = (std::size_t) i;
        REQUIRE (y[k] == z[k]);
        const double ideal = reference.process (x[k]);
        if (i >= 7000 && i < 9000) // long after the second change: the old states have died out
            settled = std::max (settled, std::abs (y[k] - ideal));
        if (i >= 9000 + 961)
            REQUIRE (y[k] == x[k]);
    }
    REQUIRE (settled < 1.0e-9);
}

TEST_CASE ("A fade whose target keeps moving follows it closely", "[math][smoothing]")
{
    // The target moves at every step of a fade of 30 steps: the lag stays below one fade length.
    double x = 0.0, t = 1.0, worst = 0.0;
    for (int i = 1; i <= 600; ++i)
    {
        t = fadeRestart (t);
        const double after = std::min (1.0, t + 1.0 / 30.0);
        x += fadeShare (t, after) * (i - x);
        t = after;
        worst = std::max (worst, i - x);
    }
    REQUIRE (worst < 30.0);
    for (int i = 0; i < 30; ++i) // the target rests: exact arrival
    {
        const double after = std::min (1.0, t + 1.0 / 30.0);
        x += fadeShare (t, after) * (600.0 - x);
        t = after;
    }
    REQUIRE (x == 600.0);
}
