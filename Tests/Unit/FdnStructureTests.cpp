// Structure of the late network (v0.4, docs/FDN_THEORY.md sections 7-11): vector kernels, the v0.3
// reference, interpolator, scattering, output taps, slopes, freeze modes, shimmer, staged design.
#include "DSP/Core/CpuFeatures.h"
#include "DSP/Core/DelayLine.h"
#include "DSP/Core/MathUtils.h"
#include "DSP/Core/Random.h"
#include "DSP/Reverb/FDN/FeedbackDelayNetwork.h"
#include "DSP/Reverb/FDN/FractionalInterpolator.h"
#include "DSP/Reverb/ReverbSetup.h"
#include "Support/AllocationCounter.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <complex>
#include <cstring>
#include <memory>
#include <vector>

using namespace zygote::reverb;
using Catch::Matchers::WithinAbs;

namespace
{
constexpr double kFs = 48000.0;
constexpr int kLines = 16;

DecaySpec flatDecay (double t60)
{
    DecaySpec d;
    d.t60Low = d.t60Mid = d.t60High = t60;
    return d;
}

FdnStructure currentStructure()
{
    FdnStructure s;
    s.polyphase = true;
    s.scatterMs = 3.0;
    s.outputTaps = 4;
    s.levelled = true;
    return s;
}

std::unique_ptr<FeedbackDelayNetwork> makeNetwork (const FdnStructure& s, const DecaySpec& d, double modMs = 0.0, int lines = kLines)
{
    auto fdn = std::make_unique<FeedbackDelayNetwork>();
    fdn->prepare (kFs, 0.35);
    fdn->setStructure (s);
    setup::configureFdnLines (*fdn, lines, 28.0, 100.0, 0x48414Cu, kFs);
    fdn->setModulation (modMs * 1.0e-3 * kFs, 0.6);
    fdn->setDecay (d);
    fdn->reset();
    return fdn;
}

struct Pair
{
    std::vector<double> l, r;
};

/** Runs `seconds` with a noise burst (or an impulse for burst = 0) at the start. */
Pair run (FeedbackDelayNetwork& fdn, double seconds, double burst = 0.0, unsigned seed = 3u)
{
    const auto n = (std::size_t) (seconds * kFs);
    Pair y { std::vector<double> (n), std::vector<double> (n) };
    Random rng (seed);
    for (std::size_t i = 0; i < n; ++i)
    {
        const bool on = (double) i < burst * kFs;
        const double a = burst > 0.0 ? (on ? rng.nextBipolar() : 0.0) : (i == 0 ? 1.0 : 0.0);
        const double b = burst > 0.0 ? (on ? rng.nextBipolar() : 0.0) : a;
        fdn.process (a, b, y.l[i], y.r[i]);
    }
    return y;
}

double energy (const Pair& y, double from, double to)
{
    double e = 0.0;
    for (auto i = (std::size_t) (from * kFs); i < (std::size_t) (to * kFs) && i < y.l.size(); ++i)
        e += y.l[i] * y.l[i] + y.r[i] * y.r[i];
    return e;
}

/** Decay time from the energies of two windows, seconds per 60 dB. */
double decayTime (const Pair& y, double a, double b, double window)
{
    const double db = 10.0 * std::log10 (energy (y, a, a + window) / energy (y, b, b + window));
    return 60.0 * (b - a) / db;
}

Pair bandPassed (const Pair& y, double hz, double q)
{
    Pair out = y;
    for (auto* c : { &out.l, &out.r })
    {
        Biquad f[2];
        for (auto& x : f)
            x.setCoefficients (designBiquad (FilterType::BandPass, hz, q, 0.0, kFs));
        for (auto& v : *c)
            v = f[1].process (f[0].process (v));
    }
    return out;
}

/** The v0.3 network, sample by sample (its process() with the present output signs). */
struct ReferenceNetwork
{
    struct Line
    {
        DelayLine<double> delay;
        Biquad low, high;
        ControlRateLfo lfo;
        double length = 0.0, gain = 0.0, inL = 0.0, inR = 0.0, outL = 0.0, outR = 0.0;
    };
    std::vector<Line> lines { (std::size_t) kLines };
    double depth = 0.0;

    ReferenceNetwork (const FeedbackDelayNetwork& lengths, const DecaySpec& d, double modSamples, double rate, std::uint64_t seed) : depth (modSamples)
    {
        Random r (seed), spread (0x6D0Du);
        const double inScale = std::sqrt (2.0);
        for (int i = 0; i < kLines; ++i)
        {
            auto& l = lines[(std::size_t) i];
            l.length = lengths.getDelayLength (i);
            l.delay.prepare ((int) (0.35 * kFs) + 8);
            l.gain = decayGainForT60 (l.length, d.t60Mid, kFs);
            const double q = 0.70710678118654752440;
            l.low.setCoefficients (designBiquad (FilterType::LowShelf, d.lowCrossoverHz, q, -60.0 * l.length / kFs * (1.0 / d.t60Low - 1.0 / d.t60Mid), kFs));
            l.high.setCoefficients (designBiquad (FilterType::HighShelf, d.highCrossoverHz, q, -60.0 * l.length / kFs * (1.0 / d.t60High - 1.0 / d.t60Mid), kFs));
            l.lfo.prepare (kFs);
            l.lfo.setShape (LfoShape::SmoothRandom);
            l.lfo.setSeed (r.nextUInt() | ((std::uint64_t) r.nextUInt() << 32));
            l.lfo.reset (r.nextUniform());
            l.inL = (i % 2 == 0) ? inScale * hadamardEntry (1, i, kLines) : 0.0;
            l.inR = (i % 2 == 1) ? inScale * hadamardEntry (2, i, kLines) : 0.0;
            l.outL = outputSign (kLines, i) * hadamardEntry (kLines / 2 + 1, i, kLines);
            l.outR = outputSign (kLines, i) * hadamardEntry (kLines / 2 + 2, i, kLines);
        }
        for (auto& l : lines)
            l.lfo.setRate (rate * (0.8 + 0.4 * spread.nextUniform()));
    }

    void process (double inL, double inR, double& outL, double& outR)
    {
        double w[kLines];
        outL = outR = 0.0;
        for (int i = 0; i < kLines; ++i)
        {
            auto& l = lines[(std::size_t) i];
            const double m = depth > 0.0 ? l.length + depth * l.lfo.next() : l.length;
            w[i] = l.gain * l.high.process (l.low.process (l.delay.readHermite (m)));
            outL += l.outL * w[i];
            outR += l.outR * w[i];
        }
        applyHadamard (w, kLines);
        for (int i = 0; i < kLines; ++i)
            lines[(std::size_t) i].delay.push (w[i] + lines[(std::size_t) i].inL * inL + lines[(std::size_t) i].inR * inR);
    }
};
} // namespace

//==================================================================================================
TEST_CASE ("Vector kernels give the same samples on every instruction set", "[fdn][simd]")
{
    const auto* avx2 = cpuHasAvx2() ? fdnKernelsAvx2() : nullptr;
    if (avx2 == nullptr)
    {
        WARN ("no AVX2 on this machine: only the baseline kernels ran");
        return;
    }
    const auto& base = fdnKernelsBaseline();
    Random rng (17u);
    const int size = 4096;
    std::vector<double> ring ((std::size_t) (FdnBlock::kMaxLines * (size + FdnBlock::kGuard)));
    for (int i = 0; i < FdnBlock::kMaxLines; ++i)
    {
        double* r = ring.data() + i * (size + FdnBlock::kGuard);
        for (int k = 0; k < size; ++k)
            r[k] = rng.nextBipolar();
        std::memcpy (r + size, r, sizeof (double) * FdnBlock::kGuard);
    }
    auto a = std::make_unique<FdnBlock>(), b = std::make_unique<FdnBlock>();
    for (int trial = 0; trial < 60; ++trial)
    {
        auto& p = *a;
        p.lines = 4 << rng.nextInt (4);
        p.stages = rng.nextInt (FdnBlock::kMaxStages + 1);
        p.mask = size - 1;
        p.write = rng.nextInt (size);
        p.polyphase = trial % 2 == 0;
        p.table = interpolator::table().data();
        p.crossfading = rng.nextInt (3) == 0;
        p.holding = rng.nextInt (3) == 0;
        for (int i = 0; i < FdnBlock::kMaxLines; ++i)
        {
            p.buffer[i] = ring.data() + i * (size + FdnBlock::kGuard);
            p.gain[i] = 0.9 + 0.1 * rng.nextUniform();
            p.holdGain[i] = 0.999;
            const auto shelf = designBiquad (FilterType::LowShelf, 100.0 + 400.0 * rng.nextUniform(), 0.7, -6.0 * rng.nextUniform(), kFs);
            for (auto* s : { &p.low, &p.high })
            {
                s->b0[i] = shelf.b0;
                s->b1[i] = shelf.b1;
                s->b2[i] = shelf.b2;
                s->a1[i] = shelf.a1;
                s->a2[i] = shelf.a2;
                s->s1[i] = rng.nextBipolar();
                s->s2[i] = rng.nextBipolar();
            }
            for (auto& e : p.stage)
            {
                const auto c = svfBell (60.0 * std::pow (200.0, rng.nextUniform()), 1.0, 3.0 * rng.nextBipolar(), kFs);
                e.a1[i] = c.a1;
                e.a2[i] = c.a2;
                e.a3[i] = c.a3;
                e.m0[i] = c.m0;
                e.m1[i] = c.m1;
                e.m2[i] = c.m2;
                e.ic1[i] = rng.nextBipolar();
                e.ic2[i] = rng.nextBipolar();
            }
        }
        for (int n = 0; n < FdnBlock::kSamples; ++n)
        {
            p.fade[n] = rng.nextUniform();
            p.hold[n] = rng.nextUniform();
            for (int i = 0; i < FdnBlock::kMaxLines; ++i)
            {
                p.position[n][i] = 26.0 + 3000.0 * rng.nextUniform();
                p.positionB[n][i] = 26.0 + 3000.0 * rng.nextUniform();
            }
        }
        *b = *a;
        base.readAndFilter (*a);
        avx2->readAndFilter (*b);
        const auto bytes = sizeof (double) * FdnBlock::kSamples * (std::size_t) a->lines;
        REQUIRE (std::memcmp (a->y, b->y, bytes) == 0);
        REQUIRE (std::memcmp (a->low.s1, b->low.s1, sizeof (double) * (std::size_t) a->lines) == 0);

        base.hadamard (a->y, 0, a->lines, 1.0 / std::sqrt ((double) a->lines));
        avx2->hadamard (b->y, 0, b->lines, 1.0 / std::sqrt ((double) b->lines));
        REQUIRE (std::memcmp (a->y, b->y, bytes) == 0);

        alignas (32) double outA[2][FdnBlock::kSamples] {}, outB[2][FdnBlock::kSamples] {};
        base.mixDown (a->y, a->gain, a->lines, outA[0]);
        avx2->mixDown (b->y, b->gain, b->lines, outB[0]);
        const double sign[2] = { 0.3, -0.4 };
        double* const intoA[2] = { outA[0], outA[1] };
        double* const intoB[2] = { outB[0], outB[1] };
        base.addTap (a->y[1], 0.7, 0.01, sign, intoA);
        avx2->addTap (b->y[1], 0.7, 0.01, sign, intoB);
        REQUIRE (std::memcmp (outA, outB, sizeof outA) == 0);
    }
}

TEST_CASE ("The classic structure is the v0.3 network, sample for sample", "[fdn][classic]")
{
    const double modMs = GENERATE (0.0, 0.5);
    DecaySpec d;
    d.t60Low = 2.6;
    d.t60Mid = 2.0;
    d.t60High = 0.9;
    auto fdn = makeNetwork (FdnStructure {}, d, modMs);
    ReferenceNetwork reference (*fdn, d, modMs * 1.0e-3 * kFs, 0.6, 0x48414Cu);
    Random rng (8u);
    double worst = 0.0;
    for (int i = 0; i < (int) (1.5 * kFs); ++i)
    {
        const double a = i < 4800 ? rng.nextBipolar() : 0.0, b = i < 4800 ? rng.nextBipolar() : 0.0;
        double l = 0.0, r = 0.0, rl = 0.0, rr = 0.0;
        fdn->process (a, b, l, r);
        reference.process (a, b, rl, rr);
        worst = std::max ({ worst, std::abs (l - rl), std::abs (r - rr) });
    }
    REQUIRE (worst < 1.0e-12);
}

TEST_CASE ("Each output mixes every entry of the feedback product", "[fdn][matrix]")
{
    // The output rows are Hadamard rows with fixed signs: orthogonal, and never one single row of
    // the feedback matrix.
    const int n = GENERATE (4, 8, 16, 32);
    double dot = 0.0, norm[2] {};
    for (int c = 0; c < 2; ++c)
    {
        double largest = 0.0, smallest = 1.0;
        for (int k = 0; k < n; ++k)
        {
            double w = 0.0;
            for (int i = 0; i < n; ++i)
                w += outputSign (n, i) * hadamardEntry (n / 2 + 1 + c, i, n) * hadamardEntry (k, i, n);
            largest = std::max (largest, std::abs (w));
            smallest = std::min (smallest, std::abs (w));
        }
        REQUIRE (largest < 0.76);
        REQUIRE (smallest > 0.05);
        for (int i = 0; i < n; ++i)
            norm[c] += std::pow (outputSign (n, i) * hadamardEntry (n / 2 + 1 + c, i, n), 2.0);
        REQUIRE_THAT (norm[c], WithinAbs (1.0, 1.0e-12));
    }
    for (int i = 0; i < n; ++i)
        dot += hadamardEntry (n / 2 + 1, i, n) * hadamardEntry (n / 2 + 2, i, n);
    REQUIRE_THAT (dot, WithinAbs (0.0, 1.0e-12));
}

TEST_CASE ("The polyphase interpolator is passive at every fraction and exact on the grid", "[fdn][interpolator]")
{
    const auto& t = interpolator::table();
    constexpr int K = FdnBlock::kTaps, P = FdnBlock::kPhases;
    REQUIRE (t.size() == (std::size_t) ((P + 1) * K));
    double worst = 0.0, lossAt16k = 0.0;
    for (int p = 0; p <= P; ++p)
        for (int f = 0; f <= 400; ++f)
        {
            std::complex<double> h = 0.0;
            for (int k = 0; k < K; ++k)
                h += t[(std::size_t) (p * K + k)] * std::polar (1.0, -kPi * f / 400.0 * k);
            worst = std::max (worst, std::abs (h));
            if (f == 267) // 16 kHz at 48 kHz
                lossAt16k = std::min (lossAt16k, 20.0 * std::log10 (std::abs (h)));
        }
    REQUIRE (worst <= 1.0 + 1.0e-6);
    REQUIRE (lossAt16k > -0.1); // Hermite: down to -5 dB at the half-sample position
    REQUIRE (interpolator::averageLossDb (true, 16000.0 / kFs) > -0.03);
    REQUIRE (interpolator::averageLossDb (false, 16000.0 / kFs) < -1.0);
}

TEST_CASE ("Modulation no longer shortens the decay of the top octaves", "[fdn][decay]")
{
    auto fdn = makeNetwork (currentStructure(), flatDecay (2.0), 0.6);
    const auto y = run (*fdn, 1.8, 0.1);
    for (double hz : { 500.0, 4000.0, 8000.0, 12000.0, 16000.0 })
    {
        const auto b = bandPassed (y, hz, 3.0);
        CAPTURE (hz);
        REQUIRE_THAT (decayTime (b, 0.3, 1.4, 0.3), WithinAbs (2.0, 0.12));
    }
    REQUIRE_THAT (fdn->reverberationTime (16000.0), WithinAbs (2.0, 0.05));
}

TEST_CASE ("Scattering keeps the network lossless and the decay on target", "[fdn][scattering]")
{
    SECTION ("held energy")
    {
        auto fdn = makeNetwork (currentStructure(), flatDecay (2.0));
        (void) run (*fdn, 0.5, 0.4);
        fdn->setFreeze (true);
        (void) run (*fdn, 0.5, 0.0);
        const auto a = run (*fdn, 2.0, 1.0e-9), b = run (*fdn, 2.0, 1.0e-9);
        const double ea = energy (a, 0.0, 2.0), eb = energy (b, 0.0, 2.0);
        REQUIRE (ea > 0.0);
        REQUIRE_THAT (10.0 * std::log10 (eb / ea), WithinAbs (0.0, 0.2));
    }
    SECTION ("decay time and loop gain")
    {
        const int lines = GENERATE (8, 16, 32);
        const double t60 = GENERATE (0.7, 3.0);
        auto fdn = makeNetwork (currentStructure(), flatDecay (t60), 0.0, lines);
        REQUIRE (fdn->maxLoopGain() < 1.0);
        const auto y = run (*fdn, 1.1 * t60, 0.05);
        REQUIRE_THAT (decayTime (y, 0.2 * t60, 0.8 * t60, 0.2 * t60), WithinAbs (t60, 0.04 * t60));
    }
}

TEST_CASE ("Output taps let the energy leave from the start", "[fdn][taps]")
{
    auto one = currentStructure(), four = currentStructure();
    one.outputTaps = 1;
    auto a = makeNetwork (one, flatDecay (2.0)), b = makeNetwork (four, flatDecay (2.0));
    const auto ya = run (*a, 1.0), yb = run (*b, 1.0);
    // Same level once both are established, far more energy in the first 40 ms with four taps.
    REQUIRE_THAT (10.0 * std::log10 (energy (yb, 0.3, 1.0) / energy (ya, 0.3, 1.0)), WithinAbs (0.0, 1.0));
    REQUIRE (energy (yb, 0.0, 0.04) > 2.0 * energy (ya, 0.0, 0.04));
    REQUIRE (b->outputNorm() >= 1.0);
}

TEST_CASE ("Decay slopes: each part of the decay has its own rate", "[fdn][slopes]")
{
    auto s = currentStructure();
    s.slopes = 2;
    s.slopeTime = { 1.0, 5.0, 1.0 };
    s.slopeLevelDb = { 0.0, -20.0, -120.0 };
    auto fdn = makeNetwork (s, flatDecay (0.6), 0.0, 32);
    REQUIRE_THAT (fdn->reverberationTime (1000.0, 0), WithinAbs (0.6, 0.01));
    REQUIRE_THAT (fdn->reverberationTime (1000.0, 1), WithinAbs (3.0, 0.05));
    const auto y = run (*fdn, 2.6, 0.02);
    REQUIRE_THAT (decayTime (y, 0.05, 0.12, 0.05), WithinAbs (0.6, 0.12)); // first part: slope 1
    REQUIRE_THAT (decayTime (y, 1.0, 2.2, 0.3), WithinAbs (3.0, 0.3));    // last part: slope 2
    // Level of the second slope, extrapolated back to the start.
    const double start = 10.0 * std::log10 (energy (y, 0.05, 0.1) / 0.05), late = 10.0 * std::log10 (energy (y, 1.6, 1.9) / 0.3);
    REQUIRE_THAT (late + 60.0 * (1.75 - 0.075) / 3.0 - (start + 0.0), WithinAbs (-20.0 + 60.0 * 0.055 / 0.6 - 60.0 * 0.055 / 3.0, 3.0));
}

TEST_CASE ("Freeze modes", "[fdn][freeze]")
{
    auto fdn = makeNetwork (currentStructure(), flatDecay (1.5), 0.3);
    (void) run (*fdn, 1.0, 0.8);
    const auto db = [] (double a, double b) { return 10.0 * std::log10 (a / b); };
    SECTION ("Infinite holds the tail, adds the input and stays bounded")
    {
        fdn->setFreezeMode (FreezeMode::Infinite);
        fdn->setFreeze (true);
        const auto held = run (*fdn, 1.0, 1.0e-9);
        const auto more = run (*fdn, 1.0, 0.9, 5u);
        REQUIRE (db (energy (more, 0.5, 1.0), energy (held, 0.5, 1.0)) > 0.5);
        double loudest = 0.0;
        for (int k = 0; k < 20; ++k) // full-scale noise for 20 s: the governor keeps the level
            loudest = energy (run (*fdn, 1.0, 1.0, 100u + (unsigned) k), 0.0, 1.0);
        REQUIRE (loudest / (2.0 * kFs) < 4.0);
        const auto after = run (*fdn, 2.0, 1.0e-9);
        REQUIRE_THAT (db (energy (after, 1.0, 2.0), energy (after, 0.2, 1.0) / 0.8), WithinAbs (0.0, 1.5));
    }
    SECTION ("Near-Infinite decays in 90 seconds")
    {
        fdn->setFreezeMode (FreezeMode::NearInfinite);
        fdn->setFreeze (true);
        const auto y = run (*fdn, 7.0, 1.0e-9);
        REQUIRE_THAT (db (energy (y, 1.0, 2.0), energy (y, 6.0, 7.0)), WithinAbs (60.0 * 5.0 / 90.0, 0.8));
    }
    SECTION ("Kill Input mutes the input and lets the tail decay")
    {
        fdn->setFreezeMode (FreezeMode::KillInput);
        fdn->setFreeze (true);
        const auto y = run (*fdn, 1.2, 1.2, 9u);
        REQUIRE_THAT (decayTime (y, 0.2, 0.8, 0.3), WithinAbs (1.5, 0.12));
    }
}

TEST_CASE ("Shimmer moves energy up by its interval and never breaks the decay", "[fdn][shimmer]")
{
    const double semitones = GENERATE (12.0, 7.0, -12.0);
    auto fdn = makeNetwork (currentStructure(), flatDecay (2.0));
    ShimmerSettings s;
    s.amount = 1.0;
    s.semitones = semitones;
    s.cutoffHz = 10000.0;
    fdn->setShimmer (s);
    fdn->reset();
    REQUIRE (fdn->maxLoopGain() < 1.0);
    const auto n = (std::size_t) (2.0 * kFs);
    Pair y { std::vector<double> (n), std::vector<double> (n) };
    for (std::size_t i = 0; i < n; ++i)
    {
        const double x = i < 9600 ? std::sin (kTwoPi * 600.0 * (double) i / kFs) : 0.0;
        fdn->process (x, x, y.l[i], y.r[i]);
    }
    const double shifted = 600.0 * std::exp2 (semitones / 12.0);
    const auto up = bandPassed (y, shifted, 16.0), other = bandPassed (y, shifted * std::exp2 (semitones / 24.0), 16.0); // between two partials
    REQUIRE (energy (up, 0.4, 1.0) > 20.0 * energy (other, 0.4, 1.0));
    // Recirculating pitch shifts never add energy: the tail falls at least as fast as designed.
    REQUIRE (decayTime (y, 0.4, 1.4, 0.3) < 2.3);
}

TEST_CASE ("Decay EQ changes while running: staged, contractive, same final design", "[fdn][decayeq]")
{
    auto live = makeNetwork (currentStructure(), flatDecay (1.0), 0.3), offline = makeNetwork (currentStructure(), flatDecay (1.0), 0.3);
    (void) run (*live, 0.2, 0.1);
    Random rng (77u);
    DecaySpec d = flatDecay (1.0);
    zygote::test::ScopedAllocationCounter counter;
    double l = 0.0, r = 0.0, peak = 0.0;
    for (int step = 0; step < 300; ++step) // the controls move at every host block of 64 samples
    {
        for (auto& g : d.graphicScale)
            g = std::exp2 (2.0 * rng.nextBipolar());
        d.bands[0] = { true, 800.0, 2.0, 0.5 + rng.nextUniform() };
        live->setDecay (d);
        for (int i = 0; i < 64; ++i)
        {
            live->process (rng.nextBipolar(), rng.nextBipolar(), l, r);
            peak = std::max ({ peak, std::abs (l), std::abs (r) });
        }
        REQUIRE (live->maxLoopGain() < 1.0);
    }
    REQUIRE (peak < 60.0);
    for (int i = 0; i < (int) (0.05 * kFs); ++i)
        live->process (0.0, 0.0, l, r);
    REQUIRE (counter.allocations() == 0);
    REQUIRE_FALSE (live->isDesigning());
    offline->setDecay (d);
    for (int i = 0; i < kLines; ++i)
        for (double hz : { 40.0, 250.0, 1000.0, 5000.0, 14000.0 })
            REQUIRE_THAT (live->lineLoopGainDb (i, hz), WithinAbs (offline->lineLoopGainDb (i, hz), 1.0e-9));
}

TEST_CASE ("Size changes crossfade the reads instead of jumping", "[fdn][structure]")
{
    auto fdn = makeNetwork (currentStructure(), flatDecay (3.0));
    const auto n = (std::size_t) kFs;
    std::vector<double> y (n);
    double inner = 0.0, steady = 0.0, change = 0.0;
    for (std::size_t i = 0; i < n; ++i)
    {
        const double x = std::sin (kTwoPi * 110.0 * (double) i / kFs); // slow signal: a jump would stand out
        if (i == n / 2)
        {
            setup::configureFdnLines (*fdn, kLines, 45.0, 160.0, 0x48414Cu, kFs);
            fdn->setDecay (flatDecay (3.0));
        }
        fdn->process (x, x, y[i], inner);
        if (i > 0)
        {
            const double step = std::abs (y[i] - y[i - 1]);
            auto& worst = (i >= n / 2 && i < n / 2 + 1920) ? change : steady;
            worst = std::max (worst, step);
        }
    }
    REQUIRE (change < 2.0 * steady); // the response itself changes; without the crossfades: 50 times
}

TEST_CASE ("Structure and mode changes while running stay bounded and do not allocate", "[fdn][stability][realtime]")
{
    auto fdn = makeNetwork (currentStructure(), flatDecay (2.0), 0.4);
    Random rng (41u);
    zygote::test::ScopedAllocationCounter counter;
    double peak = 0.0, l = 0.0, r = 0.0;
    for (int step = 0; step < 120; ++step)
    {
        FdnStructure s = currentStructure();
        s.polyphase = rng.nextInt (4) != 0;
        s.scatterMs = rng.nextInt (4) == 0 ? 0.0 : 4.0 * rng.nextUniform();
        s.outputTaps = 1 + rng.nextInt (4);
        s.slopes = 1 + rng.nextInt (3);
        s.slopeTime = { 1.0, 0.1 + 5.0 * rng.nextUniform(), 0.1 + 5.0 * rng.nextUniform() };
        s.slopeLevelDb = { 0.0, -30.0 * rng.nextUniform(), -30.0 * rng.nextUniform() };
        fdn->setStructure (s);
        setup::configureFdnLines (*fdn, 8 << rng.nextInt (3), 20.0 + 20.0 * rng.nextUniform(), 80.0 + 80.0 * rng.nextUniform(), 0x48414Cu, kFs);
        fdn->setDecay (flatDecay (0.3 + 4.0 * rng.nextUniform()));
        fdn->setShimmer ({ rng.nextInt (2) == 0 ? 0.0 : rng.nextUniform(), (double) (rng.nextInt (49) - 24), 2000.0 + 8000.0 * rng.nextUniform() });
        fdn->setFreezeMode ((FreezeMode) rng.nextInt (4));
        fdn->setFreeze (rng.nextInt (4) == 0);
        REQUIRE (fdn->maxLoopGain() < 1.0);
        for (int i = 0; i < 4800; ++i)
        {
            fdn->process (0.3 * rng.nextBipolar(), 0.3 * rng.nextBipolar(), l, r);
            peak = std::max ({ peak, std::abs (l), std::abs (r) });
        }
        REQUIRE (std::isfinite (l));
    }
    REQUIRE (counter.allocations() == 0);
    REQUIRE (peak < 40.0);
}
