// Intelligent controls (docs/SMART.md) and the modulation EQ: behaviour, transparency, real time.
#include "DSP/Core/Fft.h"
#include "DSP/Core/MathUtils.h"
#include "DSP/Core/Random.h"
#include "DSP/Dynamics/SmartControls.h"
#include "DSP/Engine/ZusteEngine.h"
#include "DSP/Modulation/ChorusEngine.h"
#include "Support/AllocationCounter.h"

#include <memory>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <vector>

using namespace zygote::reverb;

namespace
{
constexpr double kFs = 48000.0;

struct Stereo
{
    std::vector<float> l, r;
};

/** Renders `in` through an engine with `s`; optional sidechain. */
Stereo render (const EngineSettings& s, Stereo in, const Stereo* sidechain = nullptr, ZusteEngine* keep = nullptr)
{
    auto owned = std::make_unique<ZusteEngine>();
    ZusteEngine& e = keep != nullptr ? *keep : *owned;
    e.setSettings (s);
    e.prepare (kFs, 512);
    for (std::size_t offset = 0; offset < in.l.size(); offset += 512)
    {
        const int len = (int) std::min<std::size_t> (512, in.l.size() - offset);
        e.setSettings (s);
        e.process (in.l.data() + offset, in.r.data() + offset, len, sidechain ? sidechain->l.data() + offset : nullptr,
                   sidechain ? sidechain->r.data() + offset : nullptr);
    }
    return in;
}

double energy (const std::vector<float>& x, double from, double to)
{
    double e = 0.0;
    for (auto i = (std::size_t) (from * kFs); i < (std::size_t) (to * kFs) && i < x.size(); ++i)
        e += (double) x[i] * x[i];
    return e;
}

Stereo noise (double seconds, double burstEnd, double level, unsigned seed)
{
    Random rng (seed);
    Stereo s { std::vector<float> ((std::size_t) (seconds * kFs)), std::vector<float> ((std::size_t) (seconds * kFs)) };
    for (std::size_t i = 0; i < (std::size_t) (burstEnd * kFs) && i < s.l.size(); ++i)
    {
        s.l[i] = (float) (level * rng.nextBipolar());
        s.r[i] = (float) (level * rng.nextBipolar());
    }
    return s;
}

EngineSettings wetOnly()
{
    EngineSettings s;
    s.dryDb = -120.0;
    s.wetDb = 0.0;
    return s;
}
} // namespace

TEST_CASE ("Smart controls are exactly transparent at zero amounts", "[smart]")
{
    SmartProcessor p;
    p.prepare (kFs);
    SmartSettings s; // all amounts 0
    p.setSettings (s);
    Random rng (1u);
    for (int i = 0; i < 20000; ++i)
    {
        const double x = rng.nextBipolar();
        double l = x, r = -x;
        REQUIRE (p.guardGain (l, r) == 1.0);
        REQUIRE (p.duckGain (l, r) == 1.0);
        p.deEss (l, r);
        p.processWet (l, r);
        REQUIRE (l == x);
        REQUIRE (r == -x);
    }
    const auto a = p.takeActivity();
    REQUIRE (a.duckDb == 0.0f);
    REQUIRE (a.deEssDb == 0.0f);
}

TEST_CASE ("Ducking lowers the wet while the input plays and releases after it", "[smart][duck]")
{
    auto s = wetOnly();
    const auto in = noise (4.0, 1.5, 0.3, 2u); // -10 dBFS bursts for 1.5 s, then silence
    const auto plain = render (s, in);
    s.smart.duckRangeDb = 12.0;
    s.smart.duckThresholdDb = -40.0;
    s.smart.duckReleaseS = 0.2;
    s.smart.duckHoldS = 0.02;
    const auto ducked = render (s, in);
    const double during = 10.0 * std::log10 (energy (ducked.l, 0.5, 1.4) / energy (plain.l, 0.5, 1.4));
    const double tail = 10.0 * std::log10 (energy (ducked.l, 2.6, 3.5) / energy (plain.l, 2.6, 3.5));
    INFO ("during the input " << during << " dB, tail after release " << tail << " dB");
    REQUIRE (during < -10.0);
    REQUIRE (std::abs (tail) < 1.0);

    // Late-only target: an early-reflections-only graph is not ducked at all.
    auto er = s;
    er.routing = RoutingMatrix {};
    er.routing.enabled[(std::size_t) Node::EarlyReflections] = true;
    er.routing.setSend (kInputSource, (int) Node::EarlyReflections, 1.0);
    er.routing.setSend ((int) Node::EarlyReflections, kWetOutput, 1.0);
    er.smart.duckTarget = 2;
    auto erPlain = er;
    erPlain.smart.duckRangeDb = 0.0;
    const auto a = render (er, in), b = render (erPlain, in);
    for (std::size_t i = 0; i < a.l.size(); i += 97)
        REQUIRE (a.l[i] == b.l[i]);
    er.smart.duckTarget = 1; // reverb nodes: now the early reflections duck
    const auto c = render (er, in);
    REQUIRE (energy (c.l, 0.5, 1.4) < 0.2 * energy (b.l, 0.5, 1.4));
}

TEST_CASE ("External sidechain keys the ducking; without it the input is used", "[smart][duck]")
{
    auto s = wetOnly();
    s.smart.duckRangeDb = 12.0;
    s.smart.duckThresholdDb = -40.0;
    s.smart.duckFromSidechain = true;
    const auto in = noise (3.0, 3.0, 0.2, 3u);           // steady input
    Stereo key = noise (3.0, 0.0, 0.0, 4u);              // silent key for 1.5 s, then loud
    Random rng (5u);
    for (std::size_t i = (std::size_t) (1.5 * kFs); i < key.l.size(); ++i)
        key.l[i] = key.r[i] = (float) (0.5 * rng.nextBipolar());
    auto eOwner = std::make_unique<ZusteEngine>(); // (large: on the heap)
    auto& e = *eOwner;
    const auto out = render (s, in, &key, &e);
    REQUIRE_FALSE (e.getTelemetry().sidechainMissing);
    const double before = energy (out.l, 0.8, 1.4), after = energy (out.l, 2.2, 2.9);
    INFO ("wet before key " << before << ", while key plays " << after);
    REQUIRE (after < 0.2 * before);

    auto fOwner = std::make_unique<ZusteEngine>(); // (large: on the heap)

    auto& f = *fOwner;
    (void) render (s, in, nullptr, &f);
    REQUIRE (f.getTelemetry().sidechainMissing); // reported, input used instead
}

TEST_CASE ("Transient guard reacts to attacks, not to sustained sounds", "[smart][guard]")
{
    SmartProcessor p;
    p.prepare (kFs);
    SmartSettings s;
    s.guardDb = 12.0;
    s.guardSensitivity = 0.6;
    s.guardRecoveryS = 0.08;
    p.setSettings (s);
    double minClick = 1.0, minSine = 1.0;
    for (int i = 0; i < (int) kFs; ++i)
    {
        const double click = (i % 12000 < 200) ? 0.8 * std::sin (kTwoPi * 1500.0 * i / kFs) : 0.001 * std::sin (kTwoPi * 300.0 * i / kFs);
        minClick = std::min (minClick, p.guardGain (click, click));
    }
    p.reset();
    for (int i = 0; i < (int) (3.0 * kFs); ++i)
    {
        const double sine = 0.5 * std::sin (kTwoPi * 220.0 * i / kFs);
        const double g = p.guardGain (sine, sine); // the onset itself is a transient: recovered after ~0.8 s
        if (i > (int) (1.2 * kFs))
            minSine = std::min (minSine, g);
    }
    INFO ("min gain on clicks " << minClick << ", on a settled sine " << minSine);
    REQUIRE (amplitudeToDb (minClick) < -9.0);
    REQUIRE (minSine == 1.0);
}

TEST_CASE ("Clarity de-esser cuts sibilance, not voiced sound; low-mid tamer reacts to buildup", "[smart][clarity]")
{
    SmartProcessor p;
    p.prepare (kFs);
    SmartSettings s;
    s.deEssDb = 9.0;
    s.deEssHz = 6000.0;
    p.setSettings (s);
    // Voiced: a 200 Hz tone with weak harmonics -> no reduction once past its onset.
    for (int i = 0; i < (int) kFs; ++i)
    {
        if (i == 4800)
            (void) p.takeActivity(); // the onset (first 100 ms) is bright by nature
        double x = 0.4 * std::sin (kTwoPi * 200.0 * i / kFs) + 0.02 * std::sin (kTwoPi * 2400.0 * i / kFs), y = x;
        p.deEss (x, y);
    }
    REQUIRE (p.takeActivity().deEssDb < 0.5f);
    // Sibilant: high-passed noise -> strong reduction of its high band.
    SvfState hp, measureIn, measureOut;
    const auto hpc = svfHighPass (5000.0, 0.707, kFs), above8k = svfHighPass (8000.0, 0.707, kFs);
    Random rng (6u);
    double inE = 0.0, outE = 0.0;
    for (int i = 0; i < (int) kFs; ++i)
    {
        const double n = hp.process (hpc, 0.3 * rng.nextBipolar());
        double x = n, y = n;
        p.deEss (x, y);
        const double a = measureIn.process (above8k, n), b = measureOut.process (above8k, x);
        if (i > 4800)
        {
            inE += a * a;
            outE += b * b;
        }
    }
    REQUIRE (p.takeActivity().deEssDb > 6.0f);
    REQUIRE (10.0 * std::log10 (outE / inE) < -5.0); // the sibilant band itself is reduced

    // Low-mid tamer: a wet dominated by 300 Hz gets cut there; white noise (bright) is left alone.
    s = {};
    s.lowMidDb = 6.0;
    s.lowMidHz = 300.0;
    p.setSettings (s);
    p.reset();
    for (int i = 0; i < (int) kFs; ++i)
    {
        double x = 0.3 * std::sin (kTwoPi * 300.0 * i / kFs) + 0.01 * rng.nextBipolar(), y = x;
        p.processWet (x, y);
    }
    REQUIRE (p.takeActivity().lowMidDb > 5.0f);
    p.reset();
    for (int i = 0; i < (int) kFs; ++i)
    {
        double x = 0.3 * rng.nextBipolar(), y = x;
        p.processWet (x, y);
    }
    REQUIRE (p.takeActivity().lowMidDb < 1.0f);
}

TEST_CASE ("Modulation EQ: exact at full low depth, steady bass at zero low depth", "[smart][modeq]")
{
    auto run = [] (double lowDepth, double crossover, double freq) {
        ChorusEngine c;
        c.prepare (kFs);
        ChorusSettings s;
        s.voices = 1;
        s.depthMs = 4.0;
        s.rateHz = 2.0;
        s.randomness = 0.0;
        s.lowDepth = lowDepth;
        s.crossoverHz = crossover;
        c.setSettings (s);
        c.reset();
        std::vector<double> y ((std::size_t) kFs);
        for (int i = 0; i < (int) kFs; ++i)
        {
            double l = 0.0, r = 0.0;
            const double x = std::sin (kTwoPi * freq * i / kFs);
            c.process (x, x, l, r);
            y[(std::size_t) i] = l;
        }
        return y;
    };
    // At 100 % the Linkwitz-Riley split sums to an allpass: same level whatever the crossover.
    const auto a = run (1.0, 150.0, 440.0), b = run (1.0, 1200.0, 440.0);
    double ea = 0.0, eb = 0.0;
    for (std::size_t i = a.size() / 2; i < a.size(); ++i)
    {
        ea += a[i] * a[i];
        eb += b[i] * b[i];
    }
    REQUIRE_THAT (10.0 * std::log10 (ea / eb), Catch::Matchers::WithinAbs (0.0, 0.05));
    // A 60 Hz tone below a 300 Hz crossover: sidebands (pitch modulation) disappear at 0 %.
    auto sidebandRatio = [] (const std::vector<double>& y) {
        const int n = 32768;
        std::vector<float> x ((std::size_t) n);
        for (int i = 0; i < n; ++i)
            x[(std::size_t) i] = (float) (y[(std::size_t) (y.size() - n + i)] * (0.5 - 0.5 * std::cos (kTwoPi * i / n)));
        RealFft<float> fft;
        fft.prepare (15);
        std::vector<std::complex<float>> X ((std::size_t) (n / 2 + 1));
        fft.forward (x.data(), X.data());
        const int k0 = (int) std::lround (60.0 * n / kFs);
        double carrier = 0.0, side = 0.0;
        for (int k = 1; k < n / 2; ++k)
            (std::abs (k - k0) <= 3 ? carrier : side) += std::norm (X[(std::size_t) k]);
        return 10.0 * std::log10 (side / carrier);
    };
    const double full = sidebandRatio (run (1.0, 300.0, 60.0)), steady = sidebandRatio (run (0.0, 300.0, 60.0));
    INFO ("sideband energy: low depth 100 % " << full << " dB, 0 % " << steady << " dB");
    REQUIRE (steady < full - 20.0);
}

TEST_CASE ("Engine with every intelligent control and EQ active does not allocate", "[smart][realtime]")
{
    auto s = wetOnly();
    s.smart.duckRangeDb = 6.0;
    s.smart.guardDb = 6.0;
    s.smart.deEssDb = 6.0;
    s.smart.lowMidDb = 4.0;
    s.smart.dampDepthDb = 6.0;
    s.smart.freezeModulation = true;
    s.eqOutput.on = true;
    s.eqOutput.bands[2] = { true, EqBandType::Bell, 2000.0, -3.0, 1.0, EqStereoMode::Mid };
    s.geqInput.bands = 31;
    s.geqInput.sliders[10] = 0.5;
    auto eOwner = std::make_unique<ZusteEngine>(); // (large: on the heap)
    auto& e = *eOwner;
    e.setSettings (s);
    e.prepare (kFs, 512);
    std::vector<float> l (512), r (512), sc (512);
    Random rng (9u);
    zygote::test::ScopedAllocationCounter counter;
    for (int b = 0; b < 200; ++b)
    {
        for (int i = 0; i < 512; ++i)
        {
            l[(std::size_t) i] = (float) (0.2 * rng.nextBipolar());
            r[(std::size_t) i] = (float) (0.2 * rng.nextBipolar());
            sc[(std::size_t) i] = (float) (0.5 * rng.nextBipolar());
        }
        s.smart.duckFromSidechain = (b % 2) == 0;
        s.eqOutput.bands[2].gainDb = -3.0 + 0.05 * b;
        e.setSettings (s);
        e.process (l.data(), r.data(), 512, sc.data(), sc.data());
    }
    REQUIRE (counter.allocations() == 0);
}

TEST_CASE ("v0.5 Adaptive Decay shortens the ringing band inside the tail, leaves the rest and stays stable", "[smart][adaptive]")
{
    // A 2.5 kHz tone with some noise rings into a 2.5 s tail; the damping watches 2.5 kHz.
    Stereo in = noise (6.0, 1.5, 0.05, 9u);
    for (std::size_t i = 0; i < (std::size_t) (1.5 * kFs); ++i)
    {
        const float s = (float) (0.3 * std::sin (kTwoPi * 2500.0 * (double) i / kFs));
        in.l[i] += s;
        in.r[i] += s;
    }
    auto bandLevelDb = [] (const std::vector<float>& x, double hz, double from, double to) {
        // Goertzel-style projection on a 0.1 s grid: energy at hz relative to the total.
        double e = 0.0;
        for (double t = from; t + 0.1 <= to; t += 0.1)
        {
            double c = 0.0, s = 0.0;
            for (auto i = (std::size_t) (t * kFs); i < (std::size_t) ((t + 0.1) * kFs); ++i)
            {
                c += x[i] * std::cos (kTwoPi * hz * (double) i / kFs);
                s += x[i] * std::sin (kTwoPi * hz * (double) i / kFs);
            }
            e += c * c + s * s;
        }
        return 10.0 * std::log10 (e + 1.0e-30);
    };
    auto run = [&] (bool damping, bool inLoop, double& tone, double& other, double& peak) {
        auto s = wetOnly();
        s.late.decay.t60Low = s.late.decay.t60Mid = s.late.decay.t60High = 2.5;
        if (damping)
        {
            s.smart.dampDepthDb = 12.0;
            s.smart.dampHz = 2500.0;
            s.smart.dampQ = 2.0;
            s.smart.dampSensitivity = 1.0;
            s.smart.dampInLoop = inLoop;
        }
        auto owner = std::make_unique<ZusteEngine>();
        const auto out = render (s, in, nullptr, owner.get());
        tone = bandLevelDb (out.l, 2500.0, 2.0, 3.5);  // the tone's tail after the input stopped
        other = bandLevelDb (out.l, 700.0, 2.0, 3.5);  // elsewhere
        peak = 0.0;
        for (float v : out.l)
            peak = std::max (peak, (double) std::abs (v));
        REQUIRE (std::isfinite (peak));
    };
    double t0, o0, p0, t1, o1, p1;
    run (false, false, t0, o0, p0);
    run (true, true, t1, o1, p1);
    INFO ("tone tail " << t0 << " -> " << t1 << " dB, elsewhere " << o0 << " -> " << o1 << " dB, peak " << p0 << " -> " << p1);
    REQUIRE (t1 < t0 - 3.0);                  // the ringing band dies sooner
    REQUIRE_THAT (o1 - o0, Catch::Matchers::WithinAbs (0.0, 1.5)); // the rest of the tail is left alone
    REQUIRE (p1 <= p0 * 1.05);                 // never louder
}

TEST_CASE ("v0.5 gate on the reverb: open while the key plays and for the hold, then closed", "[smart][gate]")
{
    const auto in = noise (1.5, 0.05, 0.3, 21u); // a 50 ms hit
    auto s = wetOnly();
    s.late.decay.t60Low = s.late.decay.t60Mid = s.late.decay.t60High = 3.0;
    auto plain = in;
    {
        auto owner = std::make_unique<ZusteEngine>();
        plain = render (s, in, nullptr, owner.get());
    }
    s.gate.on = true;
    s.gate.thresholdDb = -40.0;
    s.gate.holdS = 0.20;
    s.gate.releaseS = 0.010;
    auto owner = std::make_unique<ZusteEngine>();
    const auto gated = render (s, in, nullptr, owner.get());
    // While the hit and the hold last, the wet is untouched; 100 ms after the hold it is 60 dB down.
    REQUIRE_THAT (10.0 * std::log10 (energy (gated.l, 0.06, 0.2) / energy (plain.l, 0.06, 0.2)), Catch::Matchers::WithinAbs (0.0, 0.5));
    REQUIRE (energy (gated.l, 0.45, 1.0) < 1.0e-6 * energy (plain.l, 0.45, 1.0));
}

TEST_CASE ("v0.5 wet bass mono removes the side below its frequency, leaves the mid", "[smart][bassmono]")
{
    const auto in = noise (2.0, 0.3, 0.3, 33u);
    auto lowEnergy = [] (const std::vector<float>& a, const std::vector<float>& b, double sign) {
        // (a + sign b) / 2 through four one-pole low-passes at 60 Hz, energy from 0.3 to 1.8 s.
        double y[4] {}, e = 0.0;
        const double k = 1.0 - std::exp (-kTwoPi * 60.0 / kFs);
        for (std::size_t i = 0; i < a.size(); ++i)
        {
            double x = 0.5 * ((double) a[i] + sign * (double) b[i]);
            for (double& s : y)
                x = s += k * (x - s);
            if (i > (std::size_t) (0.3 * kFs) && i < (std::size_t) (1.8 * kFs))
                e += x * x;
        }
        return e;
    };
    auto s = wetOnly();
    auto owner = std::make_unique<ZusteEngine>();
    const auto plain = render (s, in, nullptr, owner.get());
    s.bassMonoHz = 150.0;
    auto owner2 = std::make_unique<ZusteEngine>();
    const auto mono = render (s, in, nullptr, owner2.get());
    const double sidePlain = lowEnergy (plain.l, plain.r, -1.0), sideMono = lowEnergy (mono.l, mono.r, -1.0);
    const double midPlain = lowEnergy (plain.l, plain.r, 1.0), midMono = lowEnergy (mono.l, mono.r, 1.0);
    INFO ("low side " << 10.0 * std::log10 (sideMono / sidePlain) << " dB, low mid " << 10.0 * std::log10 (midMono / midPlain) << " dB");
    REQUIRE (sideMono < 0.05 * sidePlain);                              // at least 13 dB less side below 60 Hz
    REQUIRE_THAT (10.0 * std::log10 (midMono / midPlain), Catch::Matchers::WithinAbs (0.0, 0.1)); // mid unchanged
}
