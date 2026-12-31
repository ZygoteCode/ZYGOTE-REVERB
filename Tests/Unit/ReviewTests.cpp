// Defects found by the reviews before v0.5, each with the check that would have caught it.
#include "DSP/Analysis/Assistant.h"
#include "DSP/Analysis/SpectrumTap.h"
#include "DSP/Character/VintageConverter.h"
#include "DSP/Convolution/ConvolutionNode.h"
#include "DSP/Convolution/IrRecipe.h"
#include "DSP/Convolution/IrTools.h"
#include "DSP/Core/MathUtils.h"
#include "DSP/Core/ParallelFor.h"
#include "DSP/Core/Random.h"
#include "DSP/Delay/DelayEngine.h"
#include "DSP/Engine/ParameterMapping.h"
#include "DSP/Engine/ZusteEngine.h"
#include "DSP/Filters/Biquad.h"
#include "Support/AllocationCounter.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <complex>
#include <memory>
#include <stdexcept>
#include <vector>

using namespace zygote::reverb;
using namespace zygote::reverb::params;

namespace
{
constexpr double kFs = 48000.0;
using Values = std::vector<float>;

void set (Values& v, int id, float x) { v[(std::size_t) id] = x; }

/** Default settings, wet only, with these nodes alone in parallel between input and output. */
Values onlyNodes (std::initializer_list<Node> nodes)
{
    auto v = defaultValues();
    const int on[kNumNodes] = { onEarly, onLate, onDelay, onPingPong, onChorus, onFlanger, onDiffusion, onConv };
    for (int i : on)
        set (v, i, 0.0f);
    for (int s = 0; s < kNumSendSources; ++s)
        for (int d = 0; d < kNumSendDestinations; ++d)
            if (const int k = sendIndex (s, d); k >= 0)
                set (v, k, 0.0f);
    for (Node n : nodes)
    {
        set (v, on[(int) n], 1.0f);
        set (v, sendIndex (kInputSource, (int) n), 100.0f);
        set (v, sendIndex ((int) n, kWetOutput), 100.0f);
    }
    set (v, dry, -60.0f);
    set (v, wet, 0.0f);
    set (v, protection, 0.0f);
    return v;
}

struct Stereo
{
    std::vector<float> l, r;

    [[nodiscard]] bool operator== (const Stereo&) const = default;
};

Stereo noise (int n, unsigned seed, double level = 0.2)
{
    Random rng (seed);
    Stereo s { std::vector<float> ((std::size_t) n), std::vector<float> ((std::size_t) n) };
    for (std::size_t i = 0; i < s.l.size(); ++i)
    {
        s.l[i] = (float) (level * rng.nextBipolar());
        s.r[i] = (float) (level * rng.nextBipolar());
    }
    return s;
}

void run (ZusteEngine& e, const EngineSettings& s, Stereo& io, int block)
{
    for (std::size_t offset = 0; offset < io.l.size(); offset += (std::size_t) block)
    {
        e.setSettings (s);
        e.process (io.l.data() + offset, io.r.data() + offset, (int) std::min<std::size_t> ((std::size_t) block, io.l.size() - offset));
    }
}

double energy (const std::vector<float>& x, std::size_t from = 0, std::size_t to = ~std::size_t {})
{
    double e = 0.0;
    for (std::size_t i = from; i < std::min (to, x.size()); ++i)
        e += (double) x[i] * x[i];
    return e;
}

/** A setting that uses the controls with a memory of their own. */
Values everything()
{
    auto v = onlyNodes ({ Node::EarlyReflections, Node::LateTail, Node::Delay, Node::PingPong, Node::Chorus });
    for (int id : { bassMono, vinOn, gateOn, toneCorrection, decB1On })
        set (v, id, 1.0f);
    set (v, duckRange, 6.0f);
    set (v, tgAmount, 6.0f);
    set (v, clrDeEss, 6.0f);
    set (v, clrMud, 6.0f);
    set (v, adDepth, 9.0f);
    set (v, adMode, 1.0f); // Adaptive Decay
    set (v, gateThreshold, -70.0f);
    set (v, decB1Scale, 0.5f);
    set (v, motion, 40.0f);
    set (v, dlyPitch, 5.0f);
    set (v, dlySync, 0.0f);
    set (v, dlyTimeL, 90.0f);
    set (v, dlyTimeR, 120.0f);
    return v;
}

/** Eighth-order Butterworth high-pass: what a change adds far above the test tone is a click. */
struct HighPass
{
    explicit HighPass (double cutoffHz)
    {
        const double q[4] = { 0.5098, 0.6013, 0.9000, 2.5629 };
        for (int i = 0; i < 4; ++i)
            stage[i].setCoefficients (designBiquad (FilterType::HighPass, cutoffHz, q[i], 0.0, kFs));
    }
    double process (double x) noexcept
    {
        for (auto& s : stage)
            x = s.process (x);
        return x;
    }
    Biquad stage[4];
};
} // namespace

//==================================================================================================
TEST_CASE ("A shorter decay never swells the tail on its way", "[review][fdn][decay]")
{
    // Between two distant designs the coefficients of the old and the new filter mixed to a loop gain of up to 9.9:
    // the bass of the tail rose by 6 to 13 dB before it died away.
    const float which = GENERATE (0.0f, 1.0f, 2.0f, 3.0f), from = GENERATE (2.5f, 10.0f, 30.0f);
    const float to = GENERATE (0.1f, 0.4f, 2.0f);
    auto v = onlyNodes ({ Node::LateTail });
    set (v, engine, which);
    set (v, decay, from);
    set (v, lowDecay, 4.0f);
    set (v, modulation, 0.0f);
    // The loudest 100 ms of the tail before the change and after it, and of a tail that is left alone.
    auto loudest = [] (const Stereo& x, std::size_t begin) {
        double most = 0.0;
        for (std::size_t i = begin; i + 4800 <= x.l.size(); i += 1200)
            most = std::max (most, energy (x.l, i, i + 4800) + energy (x.r, i, i + 4800));
        return most;
    };
    auto render = [&] (bool changed) {
        set (v, decay, from);
        auto e = std::make_unique<ZusteEngine>();
        e->setSettings (mapToEngine (v.data(), 120.0, kFs));
        e->prepare (kFs, 480);
        Stereo tone { std::vector<float> (72000), std::vector<float> (72000) };
        for (std::size_t i = 0; i < tone.l.size(); ++i)
            for (const double hz : { 59.0, 71.0, 80.0, 93.0, 107.0 }) // (the gain at a single one is a matter of luck)
                tone.l[i] = tone.r[i] += (float) (0.1 * std::sin (kTwoPi * hz * (double) i / kFs));
        run (*e, mapToEngine (v.data(), 120.0, kFs), tone, 480);
        Stereo tail { std::vector<float> (24000), std::vector<float> (24000) };
        run (*e, mapToEngine (v.data(), 120.0, kFs), tail, 480);
        if (changed)
            set (v, decay, to);
        Stereo after { std::vector<float> (48000), std::vector<float> (48000) };
        run (*e, mapToEngine (v.data(), 120.0, kFs), after, 480);
        return std::pair { loudest (tail, 7200), loudest (after, 0) };
    };
    // The tail of tones beats by itself: the modes around them drift apart.
    const auto [before, after] = render (true);
    const double alone = std::max (before, render (false).second), swell = 10.0 * std::log10 (after / alone);
    INFO ("engine " << which << ", " << from << " s -> " << to << " s: at most " << swell << " dB above the tail left alone");
    // In Classic 0.3 a network with fewer lines is louder, as it always was, and a decay of 30 s has more of them.
    CHECK (swell < (which == 1.0f && from == 30.0f && to > 0.1f ? 5.0 : 1.5));
}

TEST_CASE ("A long pre-delay moves the whole reverb, and only once", "[review][engine]")
{
    // The tail's share of the early reflections once got the pre-delay twice: the tail began a second time.
    auto render = [] (float milliseconds) {
        auto v = onlyNodes ({ Node::EarlyReflections, Node::LateTail });
        set (v, sendIndex ((int) Node::EarlyReflections, (int) Node::LateTail), 60.0f);
        set (v, preDelay, milliseconds);
        set (v, decay, 0.5f);
        set (v, modulation, 0.0f);
        const auto s = mapToEngine (v.data(), 120.0, kFs);
        auto e = std::make_unique<ZusteEngine>();
        e->setSettings (s);
        e->prepare (kFs, 480);
        Stereo io { std::vector<float> (72000), std::vector<float> (72000) };
        io.l[0] = io.r[0] = 1.0f;
        run (*e, s, io, 480);
        return io.l;
    };
    const auto now = render (0.0f), later = render (400.0f);
    double difference = 0.0;
    for (std::size_t i = 0; i + 19200 < now.size(); ++i)
        difference = std::max (difference, (double) std::abs (now[i] - later[i + 19200]));
    CHECK (energy (now) > 0.01);
    CHECK (difference < 1.0e-6);
}

TEST_CASE ("Scattered reflections count in full in the stability bound", "[review][routing][stability]")
{
    auto boundWith = [] (float scatter) {
        auto v = onlyNodes ({ Node::EarlyReflections, Node::Delay });
        set (v, sendIndex ((int) Node::EarlyReflections, (int) Node::Delay), 60.0f);
        set (v, sendIndex ((int) Node::Delay, (int) Node::EarlyReflections), 60.0f);
        set (v, erScatter, scatter);
        auto e = std::make_unique<ZusteEngine>();
        e->setSettings (mapToEngine (v.data(), 120.0, kFs));
        e->prepare (kFs, 480);
        return e->getTelemetry().stability.gainBound;
    };
    const double plain = boundWith (0.0f), scattered = boundWith (100.0f);
    INFO ("bound " << plain << ", with diffusing walls " << scattered);
    CHECK (plain > 0.0);
    CHECK (scattered >= plain); // the energy is split, the amplitudes add up to more
}

TEST_CASE ("Bass mono keeps a sound on its side", "[review][bassmono]")
{
    // A tone on the left through a delay. With an untouched mid, the high-passed side was out of phase around the
    // crossover and the tone came from the right.
    for (double hz : { 110.0, 150.0, 220.0 })
    {
        auto v = onlyNodes ({ Node::Delay });
        set (v, dlySync, 0.0f);
        set (v, dlyTimeL, 5.0f);
        set (v, dlyTimeR, 5.0f);
        set (v, dlyFeedback, 0.0f);
        set (v, bassMono, 1.0f);
        set (v, bassMonoFreq, 150.0f);
        auto e = std::make_unique<ZusteEngine>();
        e->setSettings (mapToEngine (v.data(), 120.0, kFs));
        e->prepare (kFs, 480);
        Stereo io { std::vector<float> (48000), std::vector<float> (48000) };
        for (std::size_t i = 0; i < io.l.size(); ++i)
            io.l[i] = (float) (0.3 * std::sin (kTwoPi * hz * (double) i / kFs));
        run (*e, mapToEngine (v.data(), 120.0, kFs), io, 480);
        const double left = energy (io.l, 24000), right = energy (io.r, 24000);
        INFO (hz << " Hz: left over right " << 10.0 * std::log10 (left / right) << " dB");
        CHECK (left > 2.0 * right);
    }
}

TEST_CASE ("After another sample rate the engine sounds like a new one", "[review][engine]")
{
    auto v = everything();
    set (v, decay, GENERATE (1.5f, 9.0f)); // (with and without the long scattering delays)
    const double other = 96000.0;
    auto used = std::make_unique<ZusteEngine>(), fresh = std::make_unique<ZusteEngine>();
    used->setSettings (mapToEngine (v.data(), 120.0, kFs));
    used->prepare (kFs, 480);
    auto in = noise (48000, 5u);
    run (*used, mapToEngine (v.data(), 120.0, kFs), in, 480);
    for (auto* e : { used.get(), fresh.get() })
    {
        e->setSettings (mapToEngine (v.data(), 120.0, other));
        e->prepare (other, 480);
    }
    auto a = noise (48000, 6u), b = a;
    run (*used, mapToEngine (v.data(), 120.0, other), a, 480);
    run (*fresh, mapToEngine (v.data(), 120.0, other), b, 480);
    CHECK (energy (b.l) > 0.1);
    CHECK (a == b);
}

TEST_CASE ("After a reset the engine is silent and repeats itself", "[review][engine]")
{
    auto v = everything();
    set (v, decay, GENERATE (1.5f, 9.0f));
    const auto s = mapToEngine (v.data(), 120.0, kFs);
    auto e = std::make_unique<ZusteEngine>();
    e->setSettings (s);
    e->prepare (kFs, 480);
    e->reset();
    auto first = noise (72000, 7u);
    const auto in = first;
    run (*e, s, first, 480);
    e->reset();
    auto second = in;
    run (*e, s, second, 480);
    CHECK (first == second);
    // The reset in steps (bypass): nothing of the old sound is left in any filter.
    e->beginReset();
    for (int i = 0; i < 400; ++i)
        e->continueReset (480);
    Stereo silence { std::vector<float> (24000), std::vector<float> (24000) };
    run (*e, s, silence, 480);
    CHECK (energy (silence.l) + energy (silence.r) == 0.0);
}

TEST_CASE ("After a reset the random movements begin again too", "[review][engine][chorus][flanger][delay]")
{
    // Every oscillator with a random shape has gone through several cycles before the reset.
    const float shape = GENERATE (3.0f, 4.0f), mode = GENERATE (0.0f, 1.0f);
    auto v = onlyNodes ({ Node::LateTail, Node::Delay, Node::PingPong, Node::Chorus, Node::Flanger });
    for (int id : { choRandom, dlyWow, dlyFlutter, ppMod })
        set (v, id, 100.0f);
    set (v, choMode, mode);
    set (v, choShape, shape);
    set (v, choRate, 5.0f);
    set (v, flaShape, shape);
    set (v, flaRate, 5.0f);
    set (v, motion, 40.0f);
    set (v, dlySync, 0.0f);
    set (v, dlyTimeL, 90.0f);
    set (v, dlyTimeR, 120.0f);
    const auto s = mapToEngine (v.data(), 120.0, kFs);
    auto e = std::make_unique<ZusteEngine>();
    e->setSettings (s);
    e->prepare (kFs, 480);
    auto first = noise (72000, 9u);
    const auto in = first;
    run (*e, s, first, 480);
    for (int again = 0; again < 2; ++again)
    {
        e->reset();
        auto second = in;
        run (*e, s, second, 480);
        double off = 0.0;
        for (std::size_t i = 0; i < first.l.size(); ++i)
            off = std::max ({ off, (double) std::abs (first.l[i] - second.l[i]), (double) std::abs (first.r[i] - second.r[i]) });
        INFO ("chorus mode " << mode << ", shape " << shape);
        CHECK (off == 0.0);
    }
}

TEST_CASE ("The sound does not depend on the block size, Adaptive Decay included", "[review][engine][realtime]")
{
    auto v = everything();
    set (v, adFreq, 2500.0f);
    set (v, adSensitivity, 100.0f);
    set (v, adDepth, 18.0f);
    const auto s = mapToEngine (v.data(), 120.0, kFs);
    Stereo reference;
    for (int block : { 480, 64, 37, 1000 })
    {
        auto e = std::make_unique<ZusteEngine>();
        e->setSettings (s);
        e->prepare (kFs, 1000);
        auto io = noise (96000, 8u, 0.05);
        for (std::size_t i = 0; i < 48000; ++i) // rings at the frequency the damping watches
        {
            const auto x = (float) (0.4 * std::sin (kTwoPi * 2500.0 * (double) i / kFs));
            io.l[i] += x;
            io.r[i] += x;
        }
        run (*e, s, io, block);
        if (reference.l.empty())
            reference = io;
        INFO ("block size " << block);
        CHECK (io == reference);
    }
}

TEST_CASE ("A slope starts at its level, also when it is short", "[review][fdn][slopes]")
{
    // Only one group of lines is heard at a time; power at the start = energy x 13.8 / T60.
    auto v = onlyNodes ({ Node::LateTail });
    set (v, slopes, 1.0f);
    set (v, slope2Time, GENERATE (0.05f, 0.1f, 0.4f, 3.0f)); // (the shortest was 16 dB too loud, the next 6 dB)
    set (v, decay, 1.0f);
    set (v, lowDecay, 1.0f);
    set (v, highDecay, 1.0f);
    const auto late = mapToEngine (v.data(), 120.0, kFs).late;
    auto energyOf = [&] (std::array<double, 3> levels) {
        auto e = std::make_unique<ZusteEngine>();
        auto s = mapToEngine (v.data(), 120.0, kFs);
        s.late.structure.slopeLevelDb = levels;
        s.late.modDepthMs = 0.0;
        e->setSettings (s);
        e->prepare (kFs, 480);
        Stereo io { std::vector<float> ((std::size_t) (7.0 * kFs)), std::vector<float> ((std::size_t) (7.0 * kFs)) };
        io.l[0] = io.r[0] = 1.0f;
        for (std::size_t offset = 0; offset < io.l.size(); offset += 480)
            e->process (io.l.data() + offset, io.r.data() + offset, 480);
        return energy (io.l) + energy (io.r);
    };
    const double first = energyOf ({ 0.0, -120.0, -120.0 }), second = energyOf ({ -120.0, 0.0, -120.0 });
    const double difference = 10.0 * std::log10 (second / (first * late.structure.slopeTime[1]));
    INFO ("second slope, x" << late.structure.slopeTime[1] << ": " << difference << " dB from the level asked for");
    CHECK (std::abs (difference) < 1.5);
}

//==================================================================================================
TEST_CASE ("Repeat Pitch follows a moving control without clicks", "[review][delay][pitch]")
{
    // Across unison the read heads change direction: a new interval waits for the end of the running crossfade.
    struct Move
    {
        double from, to, seconds;
        int steps;
    };
    const auto m = GENERATE (Move { 5, -5, 0.15, 10 }, Move { 1, -1, 0.02, 2 }, Move { 1, -1, 0.01, 2 }, Move { 12, -12, 0.4, 24 });
    DelayEngine d;
    d.prepare (kFs);
    DelaySettings s;
    s.timeLeftS = s.timeRightS = 0.120;
    s.feedback = m.from > 6.0 ? 0.0 : 0.5; // (octave upon octave the tone itself would get above 6 kHz)
    s.pitchSemitones = m.from;
    d.setSettings (s);
    d.reset();
    HighPass detector (6000.0);
    double high = 0.0, peak = 0.0;
    int n = 0;
    auto play = [&] (double seconds, bool measure) {
        for (int i = 0; i < (int) (seconds * kFs); ++i, ++n)
        {
            const double x = 0.25 * std::sin (kTwoPi * 200.0 * n / kFs);
            double l = 0.0, r = 0.0;
            d.process (x, x, l, r);
            const double h = std::abs (detector.process (l));
            if (measure)
                high = std::max (high, h);
            peak = std::max (peak, std::abs (l));
        }
    };
    play (1.0, false);
    for (int sweep = 0; sweep < 6; ++sweep)
        for (int k = 1; k <= m.steps; ++k)
        {
            const double t = (double) k / m.steps, a = sweep % 2 == 0 ? m.from : m.to, b = sweep % 2 == 0 ? m.to : m.from;
            s.pitchSemitones = std::round (a + t * (b - a));
            d.setSettings (s);
            play (m.seconds / m.steps, true);
        }
    play (0.2, true);
    INFO (m.from << " to " << m.to << " st in " << m.seconds << " s: " << amplitudeToDb (high / peak) << " dB above 6 kHz");
    CHECK (high < dbToAmplitude (-60.0) * peak);
}

TEST_CASE ("Repeat Pitch gives the same samples every time", "[review][delay][pitch]")
{
    DelayEngine d;
    DelaySettings s;
    s.timeLeftS = s.timeRightS = 0.100;
    s.feedback = 0.6;
    s.pitchSemitones = 7.0;
    auto render = [&] {
        Random rng (3u);
        std::vector<double> out;
        for (int i = 0; i < 30000; ++i)
        {
            double l = 0.0, r = 0.0;
            const double x = 0.3 * rng.nextBipolar();
            d.process (x, x, l, r);
            out.push_back (l);
        }
        return out;
    };
    d.setSettings (s);
    d.prepare (kFs);
    const auto first = render();
    d.prepare (kFs);
    CHECK (std::ranges::equal (render(), first));
    d.reset();
    CHECK (std::ranges::equal (render(), first));
    // Also when the reset comes while the interval is changing.
    s.pitchSemitones = -5.0;
    d.setSettings (s);
    (void) render();
    s.pitchSemitones = 7.0;
    d.setSettings (s);
    double l = 0.0, r = 0.0;
    for (int i = 0; i < 100; ++i)
        d.process (0.1, 0.1, l, r);
    d.reset();
    CHECK (std::ranges::equal (render(), first));
}

//==================================================================================================
TEST_CASE ("The assistant hears the same source at every sample rate", "[review][assistant]")
{
    // Pink noise (a sum of one-pole low-passes): no band stands out, so nothing is to be cut.
    for (double fs : { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 })
    {
        Random rng (15u);
        std::vector<float> x ((std::size_t) (6.0 * fs));
        double stage[7] {}, k[7] {};
        for (int s = 0; s < 7; ++s)
            k[s] = 1.0 - std::exp (-kTwoPi * 8.0 * std::pow (4.0, s) / fs);
        for (auto& v : x)
        {
            const double white = rng.nextGaussian() * std::sqrt (fs / 48000.0);
            double sum = 0.0;
            for (int s = 0; s < 7; ++s)
            {
                stage[s] += k[s] * (white - stage[s]);
                sum += stage[s] / std::pow (2.0, s);
            }
            v = (float) (0.1 * sum);
        }
        const auto p = analyseSource (x, fs);
        INFO (fs << " Hz: tilt " << p.tiltDbPerOctave << " dB per octave");
        REQUIRE (p.valid);
        CHECK (std::abs (p.tiltDbPerOctave) < 0.5);
        for (int band = 3; band <= 28; ++band) // (from 40 Hz; few independent values fall into the lowest bands)
            CHECK (std::abs (p.thirdOctaveDb[(std::size_t) band]) < (band < 10 ? 4.5 : 1.5));
        for (const auto& [id, value] : suggestSettings (p, 120.0).values)
            if (id == "eqOutB7On" || id == "eqOutB8On")
                CHECK (value == 0.0f);
    }
}

TEST_CASE ("The assistant counts onsets by the clock, not by the sound", "[review][assistant]")
{
    // Dry hits of 45 ms, four a second: 4 onsets/s (they were 19).
    Random rng (16u);
    std::vector<float> x ((std::size_t) (8.0 * kFs));
    for (std::size_t i = 0; i < x.size(); ++i)
        if (const double t = std::fmod ((double) i / kFs, 0.25); t < 0.045)
            x[i] = (float) (0.7 * std::exp (-t / 0.02) * rng.nextBipolar());
    const auto p = analyseSource (x, kFs);
    REQUIRE (p.valid);
    INFO (p.onsetsPerSecond << " onsets/s, " << p.kind);
    CHECK (p.onsetsPerSecond == Catch::Approx (4.0).epsilon (0.1));
    CHECK (p.kind == "drums");
}

TEST_CASE ("The analyser feed counts every sample; a slow reader loses the oldest", "[review][analysis]")
{
    auto tap = std::make_unique<SpectrumTap>();
    std::vector<float> block (777), got;
    std::int64_t position = -1;
    tap->appendSince (SpectrumTap::Input, position, got);
    REQUIRE (got.empty());
    int next = 0, total = 0;
    auto write = [&] (int blocks) {
        for (int b = 0; b < blocks; ++b)
        {
            for (auto& v : block)
                v = (float) next++;
            tap->push (SpectrumTap::Input, block.data(), block.data(), (int) block.size());
            total += (int) block.size();
        }
    };
    write (12); // more than the 8192 samples of the first version, which then handed over 1132
    tap->appendSince (SpectrumTap::Input, position, got);
    REQUIRE ((int) got.size() == total);
    CHECK (got.front() == 0.0f);
    CHECK (got.back() == (float) (next - 1));
    got.clear();
    write (100);
    tap->appendSince (SpectrumTap::Input, position, got);
    REQUIRE ((int) got.size() == SpectrumTap::kSize);
    CHECK (got.back() == (float) (next - 1));
    CHECK (got.front() == (float) (next - SpectrumTap::kSize));
    std::vector<float> newest (5);
    tap->latest (SpectrumTap::Input, newest.data(), 5);
    CHECK (newest.back() == (float) (next - 1));
}

//==================================================================================================
TEST_CASE ("Every room of the designer sounds", "[review][ir][physical]")
{
    // Long, narrow and soft: the mirror images once all fell outside the radius that is followed.
    for (const auto& r : { RoomDesign { 2.4, 80.0, 2.4, 6, 6, 6, 1.0 }, RoomDesign { 6.0, 80.0, 6.0, 8, 8, 8, 1.0 },
                           RoomDesign { 2.0, 80.0, 2.0, 8, 8, 8, 1.0 }, RoomDesign { 2.0, 2.0, 2.0, 8, 8, 8, 0.0 } })
    {
        const auto ir = generateDesignedRoomIr (r, kFs);
        INFO (r.width << " x " << r.length << " x " << r.height << " m");
        REQUIRE (ir.channels.size() == 2);
        CHECK (std::max (energy (ir.channels[0]), energy (ir.channels[1])) == Catch::Approx (1.0).epsilon (0.01));
        CHECK (std::min (energy (ir.channels[0]), energy (ir.channels[1])) > 0.25);
    }
}

TEST_CASE ("The room designer keeps the gap before its first reflection", "[review][ir][physical]")
{
    auto v = defaultValues();
    set (v, convSource, (float) roomSource());
    CHECK_FALSE (convolutionBuildSpec (v.data()).processing.trimOnset);
    set (v, convSourceB, 3.0f);
    CHECK_FALSE (convolutionBuildSpec (v.data()).processing.trimOnset); // (B is not heard)
    set (v, convMorph, 50.0f);
    CHECK (convolutionBuildSpec (v.data()).processing.trimOnset); // a morph aligns its two sources
    set (v, convMorph, 0.0f);
    set (v, convSource, (float) plateSource());
    CHECK (convolutionBuildSpec (v.data()).processing.trimOnset);

    RoomDesign far; // the listener close to the source in a large room: the first reflection comes late
    far.width = 24.0;
    far.length = 45.0;
    far.height = 17.0;
    far.distance = 0.0;
    const auto ir = generateDesignedRoomIr (far, kFs);
    IrProcessOptions options;
    options.targetRate = kFs;
    options.trimOnset = false;
    const auto kept = processImpulseResponse (ir, options);
    CHECK (energy (kept.channels[0], 0, (std::size_t) (0.004 * kFs)) < 1.0e-4 * energy (kept.channels[0]));
}

TEST_CASE ("The plate keeps its modes in mono", "[review][ir][physical]")
{
    // With pickups that mirror each other through the centre every mode was all mid or all side.
    PlateSettings plate;
    plate.size = 0.0; // 1 x 0.5 m: its lowest modes lie far enough apart to be told from each other
    plate.dampingHz = 12000.0;
    const auto ir = generatePlateIr (plate, kFs);
    int heard = 0, lost = 0;
    for (int m = 1; m <= 8; ++m)
        for (int q = 1; q <= 4; ++q)
        {
            const double k2 = std::pow (m * kPi / 1.0, 2.0) + std::pow (q * kPi / 0.5, 2.0);
            const double bend = 2.0e11 * 0.0005 * 0.0005 / (12.0 * (1.0 - 0.09) * 7850.0), hz = std::sqrt (bend * k2 * k2 + 625.0 * k2) / kTwoPi;
            std::complex<double> sum[2];
            for (std::size_t i = 0; i < (std::size_t) (3.0 * kFs); ++i)
            {
                const double w = 0.5 - 0.5 * std::cos (kTwoPi * (double) i / (3.0 * kFs));
                const auto phase = std::polar (w, -kTwoPi * hz * (double) i / kFs);
                for (int c = 0; c < 2; ++c)
                    sum[c] += phase * (double) ir.channels[(std::size_t) c][i];
            }
            const double both = std::norm (sum[0]) + std::norm (sum[1]), mono = 0.5 * std::norm (sum[0] + sum[1]);
            heard += 1;
            lost += mono < 0.03 * both ? 1 : 0;
        }
    INFO (lost << " of " << heard << " modes vanish in mono");
    CHECK (lost <= heard / 4); // (half of them did)
}

TEST_CASE ("A response shorter than the hand-over gets no tail", "[review][ir][hybrid]")
{
    IrData ir;
    ir.sampleRate = kFs;
    ir.channels = { { 1.0f, 0.6f, -0.4f, 0.2f, 0.1f } };
    ConvolutionBuildSpec spec;
    spec.mode = ConvolutionMode::Hybrid;
    spec.smooth = true;
    const auto p = prepareConvolution (ir, spec, kFs);
    REQUIRE (p != nullptr);
    auto node = std::make_unique<ConvolutionNode>();
    node->prepare (kFs);
    node->setPrepared (p.get());
    node->reset();
    std::vector<double> l (48000, 0.0), r (48000, 0.0);
    l[0] = r[0] = 1.0;
    for (std::size_t i = 0; i + 64 <= l.size(); i += 64)
        node->process (l.data() + i, r.data() + i, l.data() + i, r.data() + i, 64);
    double all = 0.0, late = 0.0;
    for (std::size_t i = 0; i < l.size(); ++i)
    {
        all += l[i] * l[i];
        late += i > 480 ? l[i] * l[i] : 0.0;
    }
    INFO ("energy after 10 ms: " << late / all);
    CHECK (all > 0.1);
    CHECK (late < 1.0e-4 * all);
}

TEST_CASE ("Generated responses can be given up", "[review][ir]")
{
    std::atomic<int> asked { 0 };
    for (int source : { plateSource(), roomSource() })
    {
        asked = 0;
        const auto ir = generateIrSource (source, IrRecipe {}, kFs, [&asked] { return ++asked > 1; });
        CHECK (ir.length() == 0);
        CHECK (asked < 40); // (by every thread, once or twice)
        CHECK (generateIrSource (source, IrRecipe {}, kFs, [] { return false; }).channels == generateIrSource (source, IrRecipe {}, kFs).channels);
    }
}

TEST_CASE ("An exception in a parallel loop reaches the caller once every call is done", "[review][threads]")
{
    std::atomic<int> done { 0 };
    CHECK_THROWS_AS (parallelFor (20, 4,
                                  [&] (int i) {
                                      ++done;
                                      if (i % 7 == 3)
                                          throw std::runtime_error ("out of memory");
                                  }),
                     std::runtime_error);
    CHECK (done == 20);
}

TEST_CASE ("The match gives back the decay EQ of the network itself", "[review][ir][decay]")
{
    // Neighbouring octaves far apart: the octave filter alone read 1.1 s at 4 kHz instead of 0.8 s, and 1.6 s
    // instead of 1.2 s between two octaves of 2 s.
    const std::array<float, 10> pattern = GENERATE (std::array<float, 10> { 1, 1, 1.2f, 1.4f, 1.2f, 1, 0.8f, 0.5f, 0.3f, 0.25f },
                                                    std::array<float, 10> { 1, 0.6f, 1, 0.6f, 1, 0.6f, 1, 0.6f, 1, 0.6f });
    auto v = onlyNodes ({ Node::LateTail });
    set (v, decay, 2.0f);
    set (v, lowDecay, 1.0f);
    set (v, highDecay, 1.0f);
    for (int k = 0; k < 10; ++k)
        set (v, decEq01 + k, pattern[(std::size_t) k]);
    const auto s = mapToEngine (v.data(), 120.0, kFs);
    auto e = std::make_unique<ZusteEngine>();
    e->setSettings (s);
    e->prepare (kFs, 480);
    Stereo io { std::vector<float> (192000), std::vector<float> (192000) };
    io.l[0] = io.r[0] = 1.0f;
    run (*e, s, io, 480);
    IrData ir;
    ir.sampleRate = kFs;
    ir.channels = { io.l, io.r };
    const auto m = matchDecay (analyseImpulseResponse (ir));
    REQUIRE (m.valid());
    for (int k = 1; k < 10; ++k) // (at 31 Hz an octave of noise is too narrow to be read well)
    {
        const double hz = DecaySpec::kGraphicCentres[k], asked = s.late.decay.time (hz), got = m.decayS * m.scale[(std::size_t) k];
        INFO (hz << " Hz: set " << asked << " s, matched " << got << " s");
        CHECK (got == Catch::Approx (asked).epsilon (0.25));
    }
}

TEST_CASE ("Below its lowest range the converter adds nothing", "[review][character]")
{
    // Rounding turned 0.51 of a step into a whole one, in a loop for ever.
    VintageConverter c;
    c.prepare (kFs, VintageConverter::Place::Output);
    VintageSettings s;
    s.on = true;
    s.rateHz = 24000.0;
    s.bits = 6;
    s.alias = 0.0;
    c.setSettings (s);
    c.reset();
    const double step = std::ldexp (1.0, -8 + 1 - 6);
    for (double level : { 0.51, 0.9, 1.6 })
    {
        std::vector<double> l (24000, level * step), r = l;
        c.process (l.data(), r.data(), (int) l.size());
        INFO (level << " steps became " << l.back() / step);
        CHECK (l.back() <= level * step * 1.001);
    }
}

TEST_CASE ("A decay rate of 0 dB per second changes nothing, however long the decay", "[review][params][decayeq]")
{
    auto v = defaultValues();
    set (v, decB1On, 1.0f);
    set (v, decB1Freq, 60.0f);
    set (v, decB1Rate, 0.0f);
    set (v, decBandUnit, 1.0f);
    set (v, decay, 30.0f);
    set (v, lowDecay, 4.0f); // 120 s: slower than the 1 dB/s where lengthening stops
    CHECK (mapToEngine (v.data(), 120.0, kFs).late.decay.bands[0].scale == Catch::Approx (1.0));
}
