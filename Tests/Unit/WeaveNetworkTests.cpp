// The woven tail of v0.7: evenness, decay, freeze, movement, real-time contract (docs/WEAVE_THEORY.md section 9).
#include "Support/AllocationCounter.h"

#include "DSP/Core/Fft.h"
#include "DSP/Core/Random.h"
#include "DSP/Core/VectorKernels.h"
#include "DSP/Engine/AlgorithmModels.h"
#include "DSP/Filters/Biquad.h"
#include "DSP/Reverb/LateNetwork.h"
#include "DSP/Reverb/ReverbSetup.h"
#include "DSP/Reverb/Weave/WeaveNetwork.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_range.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <memory>
#include <vector>

using namespace zygote::reverb;
using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;

namespace
{
constexpr double kFs = 48000.0;

DecaySpec decayOf (double mid, double low = 1.0, double high = 1.0)
{
    DecaySpec d;
    d.t60Mid = mid;
    d.t60Low = mid * low;
    d.t60High = mid * high;
    return d;
}

struct Setup
{
    DecaySpec decay = decayOf (2.0);
    double passMs = 60.0, grain = 0.0, turn = 0.0;
    int lines = 16;
    double modulationMs = 0.0, motion = 0.0, rateHz = 0.5;
    double fs = kFs;
};

void apply (WeaveNetwork& n, const Setup& s)
{
    FdnStructure f;
    f.weave = true;
    f.passMs = s.passMs;
    f.weaveGrain = s.grain;
    f.weaveTurn = s.turn;
    n.setStructure (f);
    n.setLines (s.lines);
    n.setModulation (s.modulationMs * 1.0e-3 * s.fs, s.rateHz);
    n.setMotion (s.motion, s.rateHz);
    n.setDecay (s.decay);
}

std::unique_ptr<WeaveNetwork> make (const Setup& s)
{
    auto n = std::make_unique<WeaveNetwork>();
    n->prepare (s.fs);
    apply (*n, s);
    n->reset();
    return n;
}

struct Pair
{
    std::vector<double> l, r;
    double fs = kFs;
};

/** Response to an impulse (left, right) at sample `at`. */
Pair impulse (WeaveNetwork& n, double seconds, double left = 1.0, double right = 1.0, std::size_t at = 0, double fs = kFs)
{
    const auto count = (std::size_t) (seconds * fs);
    Pair y { std::vector<double> (count, 0.0), std::vector<double> (count, 0.0), fs };
    y.l[at] = left;
    y.r[at] = right;
    n.process (y.l.data(), y.r.data(), y.l.data(), y.r.data(), (int) count);
    return y;
}

/** `burst` seconds of independent noise, then silence. */
Pair noise (WeaveNetwork& n, double seconds, double burst, unsigned seed = 3u)
{
    const auto count = (std::size_t) (seconds * kFs);
    Pair y { std::vector<double> (count, 0.0), std::vector<double> (count, 0.0) };
    Random rng (seed);
    for (std::size_t i = 0; i < std::min (count, (std::size_t) (burst * kFs)); ++i)
    {
        y.l[i] = 0.2 * rng.nextBipolar();
        y.r[i] = 0.2 * rng.nextBipolar();
    }
    n.process (y.l.data(), y.r.data(), y.l.data(), y.r.data(), (int) count);
    return y;
}

double energy (const Pair& y, double from, double to)
{
    double e = 0.0;
    for (auto i = (std::size_t) (from * y.fs); i < std::min (y.l.size(), (std::size_t) (to * y.fs)); ++i)
        e += y.l[i] * y.l[i] + y.r[i] * y.r[i];
    return e;
}
double levelDb (const Pair& y, double from, double to) { return 10.0 * std::log10 (energy (y, from, to) / ((to - from) * y.fs) + 1.0e-300); }

/** Band hz / width .. hz * width, twelfth-order slopes. */
Pair band (Pair y, double hz, double width)
{
    for (auto* c : { &y.l, &y.r })
        for (const auto type : { FilterType::HighPass, FilterType::LowPass })
            for (const double q : { 0.5043, 0.5412, 0.6302, 0.8213, 1.3066, 3.8306 })
            {
                Biquad f;
                f.setCoefficients (designBiquad (type, type == FilterType::HighPass ? hz / width : std::min (hz * width, 0.45 * y.fs), q, 0.0, y.fs));
                for (auto& v : *c)
                    v = f.process (v);
            }
    return y;
}
Pair octave (Pair y, double hz) { return band (std::move (y), hz, std::sqrt (2.0)); }

struct Line // through the levels of steps of `step` seconds
{
    double decay = 0.0, deviation = 0.0;
};
Line fit (const Pair& y, double from, double to, double step)
{
    std::vector<double> t, v;
    for (double a = from; a + step <= to + 1.0e-9; a += step)
    {
        t.push_back (a);
        v.push_back (levelDb (y, a, a + step));
    }
    const double n = (double) t.size();
    double sx = 0.0, sy = 0.0, sxx = 0.0, sxy = 0.0;
    for (std::size_t i = 0; i < t.size(); ++i)
    {
        sx += t[i];
        sy += v[i];
        sxx += t[i] * t[i];
        sxy += t[i] * v[i];
    }
    const double slope = (n * sxy - sx * sy) / (n * sxx - sx * sx), start = (sy - slope * sx) / n;
    double sum = 0.0;
    for (std::size_t i = 0; i < t.size(); ++i)
        sum += std::pow (v[i] - start - slope * t[i], 2.0);
    return { -60.0 / slope, std::sqrt (sum / n) };
}

/** Largest autocorrelation between 2 and 100 ms, decay taken off, mean of the channels. */
double repetition (const Pair& y, double from, double t60)
{
    constexpr int kLog = 16, n = 1 << kLog;
    RealFft<double> fft;
    fft.prepare (kLog + 1);
    double out = 0.0;
    for (const auto* c : { &y.l, &y.r })
    {
        std::vector<double> x (2 * n, 0.0), r (2 * n);
        for (int i = 0; i < n; ++i)
            x[(std::size_t) i] = (*c)[(std::size_t) (from * kFs) + (std::size_t) i] * std::pow (10.0, 3.0 * i / (kFs * t60));
        std::vector<std::complex<double>> X ((std::size_t) fft.numBins());
        fft.forward (x.data(), X.data());
        for (auto& v : X)
            v = std::norm (v);
        fft.inverse (X.data(), r.data());
        double most = 0.0;
        for (int k = (int) (0.002 * kFs); k < (int) (0.1 * kFs); ++k)
            most = std::max (most, std::abs (r[(std::size_t) k]) / r[0]);
        out += 0.5 * most;
    }
    return out;
}

/** Power of the response at a frequency, both channels: what a held note is reverberated with. */
double heldNote (const Pair& y, double hz)
{
    std::complex<double> l = 0.0, r = 0.0, turn = 1.0;
    const auto step = std::polar (1.0, -kTwoPi * hz / kFs);
    for (std::size_t i = 0; i < y.l.size(); ++i, turn *= step)
    {
        l += y.l[i] * turn;
        r += y.r[i] * turn;
    }
    return std::norm (l) + std::norm (r);
}
double spreadOfNotes (const Pair& y)
{
    std::vector<double> v;
    for (int k = 0; k < 73; ++k) // quarter tones over three octaves from C3 on
        v.push_back (10.0 * std::log10 (heldNote (y, 130.813 * std::pow (2.0, k / 24.0))));
    double mean = 0.0, sum = 0.0;
    for (const double x : v)
        mean += x / (double) v.size();
    for (const double x : v)
        sum += (x - mean) * (x - mean);
    return std::sqrt (sum / (double) v.size());
}

class ClickDetector // eighth-order high-pass at 6 kHz
{
public:
    ClickDetector()
    {
        const double q[4] = { 0.5098, 0.6013, 0.9000, 2.5629 };
        for (int i = 0; i < 4; ++i)
            stage[i].setCoefficients (designBiquad (FilterType::HighPass, 6000.0, q[i], 0.0, kFs));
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
} // namespace

//==================================================================================================
TEST_CASE ("The level of the woven tail wanders a third as much as that of noise, still or moving", "[weave][evenness]")
{
    // Two uncorrelated channels of noise, band B, steps of T: 4.34 / sqrt (2 B T) dB around their decay.
    Setup s;
    s.decay = decayOf (GENERATE (1.2, 2.5));
    s.modulationMs = GENERATE (0.0, 0.3);
    auto n = make (s);
    const auto y = impulse (*n, 1.2 * s.decay.t60Mid);
    const double from = 0.1 * s.decay.t60Mid, to = 0.8 * s.decay.t60Mid;
    double shares = 0.0;
    for (const double hz : { 250.0, 500.0, 1000.0, 2000.0, 4000.0, 8000.0 })
    {
        const double share = fit (octave (y, hz), from, to, 0.02).deviation / (4.343 / std::sqrt (2.0 * hz / std::sqrt (2.0) * 0.02));
        INFO (hz << " Hz: " << share << " of noise");
        CHECK (share < 0.62);
        shares += share / 6.0;
    }
    INFO ("decay " << s.decay.t60Mid << " s, movement " << s.modulationMs << " ms: mean " << shares);
    CHECK (shares < 0.42);
    CHECK (fit (y, from, to, 0.02).deviation < 0.2); // dB, the whole band (noise: 0.15 to 0.4, the ring network 0.2 to 0.4)
}

TEST_CASE ("The woven tail does not repeat itself", "[weave][evenness]")
{
    Setup s;
    s.decay = decayOf (3.0);
    s.modulationMs = GENERATE (0.0, 0.3);
    auto n = make (s);
    const auto y = impulse (*n, 2.0);
    CHECK (repetition (y, 0.3, 3.0) < 0.016); // (noise of this length: 0.02)
}

TEST_CASE ("Every held note gets the same reverberation from the woven tail", "[weave][notes]")
{
    // Noise, and every other dense tail: 3.5 dB. The two channels together; with a movement at rest.
    Setup s;
    s.decay = decayOf (GENERATE (0.7, 1.5, 3.0), 1.2, 0.6);
    auto n = make (s);
    const double left = GENERATE (1.0, 0.0), right = GENERATE (1.0, 0.0);
    if (left + right > 0.0)
    {
        const double spread = spreadOfNotes (impulse (*n, 2.2 * s.decay.t60Mid, left, right));
        INFO ("decay " << s.decay.t60Mid << " s, source " << left << " / " << right << ": " << spread << " dB");
        CHECK (spread < 1.3);
    }
}

TEST_CASE ("A sound from any direction is reverberated alike", "[weave][stereo]")
{
    Setup s;
    s.decay = decayOf (1.5, 1.4, 0.5);
    auto a = make (s), b = make (s), c = make (s);
    const auto left = impulse (*a, 1.0, 1.0, 0.0), right = impulse (*b, 1.0, 0.0, 1.0), centre = impulse (*c, 1.0, std::sqrt (0.5), std::sqrt (0.5));
    for (double t = 0.0; t < 0.9; t += 0.005)
    {
        const double e = energy (left, t, t + 0.005);
        REQUIRE_THAT (energy (right, t, t + 0.005) / e, WithinAbs (1.0, 1.0e-4));
        REQUIRE_THAT (energy (centre, t, t + 0.005) / e, WithinAbs (1.0, 1.0e-4));
    }
    // The channels themselves are as loud and uncorrelated.
    double ll = 0.0, rr = 0.0, lr = 0.0;
    for (std::size_t i = 0; i < left.l.size(); ++i)
    {
        ll += left.l[i] * left.l[i];
        rr += left.r[i] * left.r[i];
        lr += left.l[i] * left.r[i];
    }
    CHECK_THAT (10.0 * std::log10 (ll / rr), WithinAbs (0.0, 0.5));
    CHECK (std::abs (lr) / std::sqrt (ll * rr) < 0.06);
}

TEST_CASE ("Woven decay: on target at every frequency and at any length", "[weave][decay]")
{
    Setup s;
    const double t60 = GENERATE (0.5, 1.5, 4.0, 15.0);
    s.decay = decayOf (t60, 1.3, 0.5);
    auto n = make (s);
    const auto y = impulse (*n, std::min (0.9 * t60 + 0.3, 9.0));
    for (const double hz : { 125.0, 250.0, 500.0, 1000.0, 2000.0, 4000.0, 8000.0 })
    {
        const double wanted = s.decay.time (hz);
        const auto line = fit (octave (y, hz), 0.05 * wanted, std::min (0.6 * wanted, 8.5), std::max (0.02, 0.02 * wanted));
        INFO (t60 << " s, " << hz << " Hz: asked " << wanted << ", got " << line.decay);
        CHECK_THAT (line.decay, WithinRel (wanted, hz < 300.0 && t60 < 1.0 ? 0.12 : 0.05));
    }
}

TEST_CASE ("Woven decay EQ: every octave rings as long as it is told to", "[weave][decay]")
{
    Setup s;
    s.decay = decayOf (2.0);
    s.decay.graphicScale = GENERATE (std::array<double, 10> { 1.0, 1.0, 1.2, 1.4, 1.2, 1.0, 0.8, 0.5, 0.3, 0.25 }, std::array<double, 10> { 1.0, 0.6, 1.0, 0.6, 1.0, 0.6, 1.0, 0.6, 1.0, 0.6 },
                                     std::array<double, 10> { 1.0, 1.0, 1.0, 1.0, 1.0, 0.3, 1.0, 1.0, 1.0, 1.0 });
    auto n = make (s);
    const auto y = impulse (*n, 2.5);
    for (const double hz : { 125.0, 250.0, 500.0, 1000.0, 2000.0, 4000.0, 8000.0 })
    {
        // (A band of an eighth of an octave: next to an octave that rings longer a wider one would hear that.)
        const double wanted = s.decay.time (hz);
        const auto line = fit (band (y, hz, 1.045), 0.05, 0.05 + 0.5 * wanted, 0.05);
        INFO (hz << " Hz: asked " << wanted << ", got " << line.decay);
        CHECK_THAT (line.decay, WithinRel (wanted, hz < 300.0 ? 0.3 : 0.15));
    }
}

TEST_CASE ("The end of the memory passes unnoticed", "[weave][decay]")
{
    // At 2.77 s and 5.55 s the sound comes round again: the level goes on along the same line.
    Setup s;
    s.decay = decayOf (12.0);
    auto n = make (s);
    const auto y = octave (impulse (*n, 8.0), 1000.0);
    std::vector<double> off; // from the exponential
    for (double t = 0.1; t < 7.8; t += 0.1)
        off.push_back (levelDb (y, t, t + 0.1) + 60.0 * t / 12.0);
    std::vector<double> sorted = off;
    std::sort (sorted.begin(), sorted.end());
    const double middle = sorted[sorted.size() / 2];
    for (std::size_t i = 0; i < off.size(); ++i)
    {
        INFO (0.1 * (double) (i + 1) << " s");
        CHECK_THAT (off[i] - middle, WithinAbs (0.0, 0.8));
    }
}

TEST_CASE ("The woven tail is as loud as the ring network it replaces", "[weave][level]")
{
    SpaceControls c;
    c.algorithm = GENERATE (Algorithm::Room, Algorithm::Chamber, Algorithm::Hall, Algorithm::Cathedral, Algorithm::Plate, Algorithm::Ambience);
    c.decayS = GENERATE (0.6, 2.5);
    c.modulation = 0.0;
    double level[2];
    for (const int generation : { 6, 7 })
    {
        c.generation = generation;
        const auto late = buildSpaceModel (c, kFs).late;
        REQUIRE (late.structure.weave == (generation == 7));
        auto n = std::make_unique<LateNetwork>();
        n->prepare (kFs, 0.35, true);
        configureLateNetwork (*n, late, kFs);
        n->reset();
        Pair x { std::vector<double> ((std::size_t) (1.2 * c.decayS * kFs), 0.0), {} };
        x.r = x.l;
        x.l[0] = x.r[0] = 1.0;
        for (int ch = 0; ch < 2; ++ch)
        {
            AllpassDiffuser d;
            d.prepare (kFs, 0.06);
            setup::configureDiffuser (d, ch, late.diffusionStages, late.diffusionSizeMs, late.diffusion, kFs, late.decay.t60Mid);
            d.process (ch == 0 ? x.l.data() : x.r.data(), (int) x.l.size());
        }
        n->process (x.l.data(), x.r.data(), x.l.data(), x.r.data(), (int) x.l.size());
        level[generation - 6] = 10.0 * std::log10 (energy (x, 0.0, 10.0));
    }
    INFO (algorithmName (c.algorithm) << ", " << c.decayS << " s: ring " << level[0] << ", woven " << level[1] << " dB");
    CHECK_THAT (level[1] - level[0], WithinAbs (0.0, 1.0));
}

TEST_CASE ("The gain bound of the woven tail holds, and is not far away", "[weave][stability]")
{
    Setup s;
    s.decay = decayOf (GENERATE (0.4, 2.0, 10.0), 1.5, 0.5);
    auto n = make (s);
    const auto y = impulse (*n, 5.4, 1.0, 0.0);
    constexpr int kLog = 19, size = 1 << kLog;
    ComplexFft<double> fft;
    fft.prepare (kLog);
    std::vector<std::complex<double>> x ((std::size_t) size);
    for (std::size_t i = 0; i < y.l.size(); ++i)
        x[i] = { y.l[i], y.r[i] };
    fft.forward (x.data());
    double most = 0.0;
    for (const auto& v : x)
        most = std::max (most, std::abs (v));
    INFO ("largest gain " << amplitudeToDb (most) << " dB, bound " << amplitudeToDb (n->gainBound()) << " dB");
    CHECK (most <= n->gainBound());
    CHECK (n->gainBound() < 12.0 * most);
}

TEST_CASE ("The frozen woven tail is lossless, moving too, starts where it was and mutes new input", "[weave][freeze]")
{
    Setup s;
    s.motion = GENERATE (0.0, 1.0);
    s.modulationMs = s.motion;
    s.rateHz = 3.0;
    s.decay = decayOf (3.0, 1.3, 0.4);
    auto n = make (s);
    const auto before = noise (*n, 1.0, 1.0);
    n->setFreezeMode (FreezeMode::Freeze);
    n->setFreeze (true);
    const auto start = noise (*n, 1.0, 1.0, 9u); // (the burst must not be heard)
    CHECK_THAT (levelDb (start, 0.0, 0.1) - levelDb (before, 0.9, 1.0), WithinAbs (0.0, 1.2));
    CHECK_THAT (levelDb (start, 0.2, 1.0) - levelDb (before, 0.9, 1.0), WithinAbs (0.0, 1.2));
    noise (*n, 20.0, 20.0, 10u);
    const auto after = noise (*n, 3.0, 0.0);
    CHECK_THAT (levelDb (after, 0.0, 2.9) - levelDb (start, 0.2, 1.0), WithinAbs (0.0, 0.7));
    n->setFreeze (false);
    const auto y = noise (*n, 2.5, 0.0);
    CHECK_THAT (fit (octave (y, 1000.0), 0.3, 1.8, 0.05).decay, WithinRel (s.decay.time (1000.0), 0.12));
}

TEST_CASE ("The Infinite mode of the woven tail keeps its level while input goes on", "[weave][freeze][stability]")
{
    Setup s;
    auto n = make (s);
    n->setFreezeMode (FreezeMode::Infinite);
    n->setFreeze (true);
    std::vector<double> l ((std::size_t) (30.0 * kFs)), r (l.size());
    Random rng (5u);
    for (std::size_t i = 0; i < l.size(); ++i)
    {
        l[i] = rng.nextBipolar();
        r[i] = rng.nextBipolar();
    }
    n->process (l.data(), r.data(), l.data(), r.data(), (int) l.size());
    double peak = 0.0;
    for (const double x : l)
        peak = std::max (peak, std::abs (x));
    const Pair y { l, r };
    CHECK (std::isfinite (peak));
    CHECK (peak < 6.0);
    CHECK (energy (y, 29.0, 30.0) > 0.2 * energy (y, 5.0, 6.0));
}

TEST_CASE ("A freeze that is on from the start holds nothing, Infinite takes the first sound at full level", "[weave][freeze]")
{
    Setup s;
    const bool beforeReset = GENERATE (true, false);
    auto n = make (s);
    n->setFreezeMode (FreezeMode::Freeze);
    n->setFreeze (true);
    if (beforeReset)
        n->reset();
    CHECK (energy (noise (*n, 1.5, 1.0), 0.0, 1.5) == 0.0);

    // From Kill Input to Freeze: what was muted stays muted.
    auto m = make (s);
    m->setFreezeMode (FreezeMode::KillInput);
    m->setFreeze (true);
    m->reset();
    CHECK (energy (noise (*m, 1.0, 1.0), 0.0, 1.0) == 0.0);
    m->setFreezeMode (FreezeMode::Freeze);
    CHECK (energy (noise (*m, 1.0, 1.0), 0.0, 1.0) == 0.0);

    // A render after a reset is the first render, whatever was played before with another decay.
    auto fresh = make (s), used = make (s);
    noise (*used, 1.0, 1.0, 8u);
    for (auto* w : { fresh.get(), used.get() })
    {
        w->setFreezeMode (FreezeMode::Infinite);
        w->setFreeze (true);
        w->reset();
    }
    const auto a = noise (*fresh, 1.0, 0.2), b = noise (*used, 1.0, 0.2);
    CHECK (a.l == b.l);
    CHECK (a.r == b.r);
}

TEST_CASE ("A freeze let go for a moment and caught again takes nothing in", "[weave][freeze]")
{
    // As with repeated notes that hold the freeze: the gaps are shorter than the memory's own step, and lie within it.
    Setup s;
    auto held = make (s), repeated = make (s);
    for (auto* n : { held.get(), repeated.get() })
    {
        n->setFreezeMode (FreezeMode::Freeze);
        noise (*n, 1792.0 * 20 / kFs, 0.1, 4u);
        n->setFreeze (true);
    }
    const int gap = GENERATE (256, 640, 1024);
    Random rng (6u);
    double off = 0.0, loud = 0.0;
    for (int block = 0; block < 28 * 60; ++block)
    {
        const int inHop = 64 * (block % 28);
        if (block >= 28 * 10)
            repeated->setFreeze (inHop < 256 || inHop >= 256 + gap);
        double l[64], r[64], a[64], b[64], c[64], d[64];
        for (int i = 0; i < 64; ++i)
        {
            l[i] = 0.5 * rng.nextBipolar();
            r[i] = 0.5 * rng.nextBipolar();
        }
        held->process (l, r, a, b, 64);
        repeated->process (l, r, c, d, 64);
        for (int i = 0; i < 64; ++i)
        {
            off = std::max ({ off, std::abs (a[i] - c[i]), std::abs (b[i] - d[i]) });
            loud = std::max (loud, std::abs (a[i]));
        }
    }
    CHECK (loud > 1.0e-3);
    CHECK (off == 0.0);
}

TEST_CASE ("A decay that changes while a hop is being worked out is not forgotten", "[weave][decay]")
{
    // The second of two settings comes a few blocks after the first, at any place in the hop.
    Setup shorter, longer;
    shorter.decay = decayOf (0.4);
    longer.decay = decayOf (3.0);
    auto reference = make (longer);
    impulse (*reference, 0.2, 0.0, 0.0);
    const auto wanted = impulse (*reference, 1.2);
    const int place = GENERATE (range (0, 28));
    auto n = make (longer);
    std::vector<double> zero (1792, 0.0), l (zero), r (zero);
    auto rest = [&] (int samples) { n->process (zero.data(), zero.data(), l.data(), r.data(), samples); };
    rest (1792 - 64);
    apply (*n, shorter); // (designed from the next hop on)
    rest (64);
    rest (std::max (0, 64 * place));
    apply (*n, longer);
    for (int k = 0; k < 5; ++k)
        rest (1792);
    const auto y = impulse (*n, 1.2);
    for (const double hz : { 63.0, 1000.0, 8000.0 })
    {
        INFO ("changed " << 64 * place << " samples into the hop, " << hz << " Hz");
        CHECK_THAT (levelDb (octave (y, hz), 0.7, 1.1) - levelDb (octave (wanted, hz), 0.7, 1.1), WithinAbs (0.0, 2.5));
    }
}

TEST_CASE ("A freeze of any length begins and ends without a click", "[weave][freeze][smoothing]")
{
    Setup s;
    s.decay = decayOf (GENERATE (0.5, 2.5));
    const int blocks = GENERATE (3, 8, 12, 17, 22, 28, 40); // of 256 samples: 16 to 213 ms
    auto n = make (s);
    n->setFreezeMode (FreezeMode::Freeze);
    std::array<Biquad, 6> high;
    const double q[6] = { 0.5043, 0.5412, 0.6302, 0.8213, 1.3066, 3.8306 };
    for (std::size_t k = 0; k < 6; ++k)
        high[k].setCoefficients (designBiquad (FilterType::HighPass, 2000.0, q[k], 0.0, kFs));
    double phase = 0.0;
    auto run = [&] (int count, double& loud, double& highest) {
        double l[256], r[256];
        for (int b = 0; b < count; ++b)
        {
            for (int i = 0; i < 256; ++i, phase += kTwoPi * 90.0 / kFs)
                l[i] = r[i] = 0.3 * std::sin (phase) * std::min (1.0, phase / (kTwoPi * 90.0 * 0.2));
            n->process (l, r, l, r, 256);
            for (int i = 0; i < 256; ++i)
            {
                double x = l[i];
                loud = std::max (loud, std::abs (x));
                for (auto& f : high)
                    x = f.process (x);
                highest = std::max (highest, std::abs (x));
            }
        }
    };
    double peak = 0.0, ignored = 0.0, click = 0.0;
    run (300, peak, ignored);
    double before = 0.0;
    run (60, peak, before);
    // Twice in a row, the second right after the first.
    for (int k = 0; k < 2; ++k)
    {
        n->setFreeze (true);
        run (blocks, peak, click);
        n->setFreeze (false);
        run (k == 0 ? 9 : 200, peak, click);
    }
    INFO ("held for " << blocks * 256 / 48.0 << " ms: above 2 kHz " << amplitudeToDb (click / peak) << " dB, before " << amplitudeToDb (before / peak) << " dB");
    CHECK (click < std::max (dbToAmplitude (-85.0) * peak, 3.0 * before));
}

TEST_CASE ("Movement: a held note wanders between the ears, its level stays", "[weave][movement]")
{
    Setup s;
    s.decay = decayOf (1.5);
    s.modulationMs = 0.8;
    s.motion = 0.6;
    s.rateHz = 1.0;
    s.lines = GENERATE (8, 16, 32);
    auto n = make (s);
    Pair y { std::vector<double> ((std::size_t) (12.0 * kFs)), {} };
    for (std::size_t i = 0; i < y.l.size(); ++i)
        y.l[i] = 0.3 * std::sin (kTwoPi * 1500.0 * (double) i / kFs);
    y.r = y.l;
    n->process (y.l.data(), y.r.data(), y.l.data(), y.r.data(), (int) y.l.size());
    double lo = 1.0e9, hi = -1.0e9, leftLo = 1.0e9, leftHi = -1.0e9;
    const Pair left { y.l, std::vector<double> (y.l.size(), 0.0) };
    for (double t = 4.0; t < 11.9; t += 0.05)
    {
        const double both = levelDb (y, t, t + 0.05), one = levelDb (left, t, t + 0.05);
        lo = std::min (lo, both);
        hi = std::max (hi, both);
        leftLo = std::min (leftLo, one);
        leftHi = std::max (leftHi, one);
    }
    INFO (s.lines << ": both ears " << hi - lo << " dB, left ear " << leftHi - leftLo << " dB");
    CHECK (hi - lo < 3.2); // (the first 10 ms of the tail stand still: that is what is left; other tails: 10 dB and more)
    CHECK (leftHi - leftLo > 4.0);
}

TEST_CASE ("Fewer stages of movement while the tail moves: nothing crackles", "[weave][movement]")
{
    Setup s;
    s.decay = decayOf (3.0);
    s.lines = 32;
    s.modulationMs = 2.5;
    s.rateHz = 1.0;
    auto n = make (s);
    double phase = 0.0;
    auto loudestHigh = [&] (double seconds) { // 90 Hz: what lies above 3 kHz does not belong to it
        Pair y { std::vector<double> ((std::size_t) (seconds * kFs)), {} };
        y.r.resize (y.l.size());
        for (std::size_t i = 0; i < y.l.size(); ++i, phase += kTwoPi * 90.0 / kFs)
            y.l[i] = y.r[i] = 0.3 * std::sin (phase) * std::min (1.0, phase / (kTwoPi * 90.0 * 0.2));
        n->process (y.l.data(), y.r.data(), y.l.data(), y.r.data(), (int) y.l.size());
        return levelDb (band (y, 8000.0, 2.6), 0.5, seconds - 0.1) - levelDb (y, 0.5, seconds - 0.1);
    };
    loudestHigh (2.0);
    const double before = loudestHigh (4.0);
    s.lines = GENERATE (16, 8);
    apply (*n, s);
    const double after = loudestHigh (6.0);
    INFO (s.lines << " lines: " << after << " dB above 3 kHz, before " << before << " dB");
    CHECK (after < std::max (before + 6.0, -110.0));
}

TEST_CASE ("No setting of the woven tail clicks when it jumps", "[weave][smoothing]")
{
    // A tone of 1 kHz at full level; what is left above 6 kHz, against the peak of the output.
    const int which = GENERATE (range (0, 11));
    Setup s;
    auto n = make (s);
    ClickDetector detector[2];
    double phase = 0.0, high = 0.0, rest = 0.0, peak = 0.0;
    auto run = [&] (int blocks, double& most) {
        for (int b = 0; b < blocks; ++b)
        {
            double l[64], r[64];
            for (int i = 0; i < 64; ++i, phase += kTwoPi * 1000.0 / kFs)
            {
                l[i] = 0.3 * std::sin (phase) * std::min (1.0, phase / 3000.0);
                r[i] = 0.3 * std::sin (phase + 1.0) * std::min (1.0, phase / 3000.0);
            }
            n->process (l, r, l, r, 64);
            for (int i = 0; i < 64; ++i)
            {
                most = std::max ({ most, detector[0].process (l[i]), detector[1].process (r[i]) });
                peak = std::max ({ peak, std::abs (l[i]), std::abs (r[i]) });
            }
        }
    };
    double start = 0.0;
    run (1500, start);
    run (300, rest);
    const Setup home = s;
    const char* name = "";
    switch (which)
    {
        case 0: name = "decay down"; s.decay = decayOf (0.2); break;
        case 1: name = "decay up"; s.decay = decayOf (20.0); break;
        case 2: name = "decay EQ"; s.decay.graphicScale = { 1.0, 1.0, 4.0, 0.25, 2.0, 0.25, 4.0, 1.0, 0.5, 1.0 }; break;
        case 3: name = "level"; s.passMs = 6.0; break;
        case 4: name = "grain"; s.grain = 1.0; break;
        case 5: name = "turn"; s.turn = 2.5; break;
        case 6: name = "modulation"; s.modulationMs = 1.0; break;
        case 7: name = "motion"; s.motion = 1.0; break;
        case 8: name = "rate"; s.modulationMs = 0.3; s.rateHz = 4.0; break;
        case 9: name = "freeze"; n->setFreeze (true); break;
        case 10: name = "infinite"; n->setFreezeMode (FreezeMode::Infinite); n->setFreeze (true); break;
        default: break;
    }
    apply (*n, s);
    run (300, high);
    INFO (name << ": " << amplitudeToDb (high / peak) << " dB, at rest " << amplitudeToDb (rest / peak) << " dB");
    CHECK (high < std::max (dbToAmplitude (-100.0) * peak, 3.0 * rest));
    n->setFreeze (false);
    apply (*n, home);
    double back = 0.0;
    run (300, back);
    INFO ("and back: " << amplitudeToDb (back / peak) << " dB");
    CHECK (back < std::max (dbToAmplitude (-100.0) * peak, 3.0 * rest));
}

TEST_CASE ("The woven tail gives the same samples for every division into blocks and after every reset", "[weave]")
{
    Setup s;
    s.modulationMs = 0.4;
    s.motion = 0.5;
    auto a = make (s), b = make (s);
    Random rng (5u);
    std::vector<double> x ((std::size_t) (0.7 * kFs));
    for (double& v : x)
        v = 0.3 * rng.nextBipolar();
    auto la = x, ra = x, lb = x, rb = x;
    a->process (la.data(), ra.data(), la.data(), ra.data(), (int) x.size());
    for (int i = 0; i < (int) x.size();)
    {
        const int n = std::min ((int) x.size() - i, 1 + rng.nextInt (100));
        b->process (lb.data() + i, rb.data() + i, lb.data() + i, rb.data() + i, n);
        i += n;
    }
    REQUIRE (la == lb);
    REQUIRE (ra == rb);
    a->reset();
    auto lc = x, rc = x;
    a->process (lc.data(), rc.data(), lc.data(), rc.data(), (int) x.size());
    REQUIRE (la == lc);
    REQUIRE (ra == rc);
}

TEST_CASE ("A woven tail changed while running ends up like a new one", "[weave][smoothing]")
{
    Setup s, t;
    t.decay = decayOf (0.7, 1.4, 0.6);
    t.passMs = 40.0;
    t.grain = 0.5;
    t.turn = 1.0;
    auto a = make (s), b = make (t);
    noise (*a, 1.0, 1.0);
    apply (*a, t);
    noise (*a, 1792.0 * 90.0 / kFs - 1.0, 0.0); // silent again, and at the start of a hop
    REQUIRE (a->isSilent());
    const auto x = impulse (*a, 1.0), y = impulse (*b, 1.0);
    for (std::size_t i = 0; i < x.l.size(); ++i)
        REQUIRE (std::max (std::abs (x.l[i] - y.l[i]), std::abs (x.r[i] - y.r[i])) < 2.0e-6);
}

TEST_CASE ("The woven tail stays bounded under random changes and never allocates while it runs", "[weave][stability][realtime]")
{
    auto n = make (Setup {});
    Random rng ((unsigned) GENERATE (range (11, 35)));
    double peak = 0.0;
    const zygote::test::ScopedAllocationCounter allocations;
    for (int step = 0; step < 400; ++step)
    {
        Setup s;
        s.lines = 8 << rng.nextInt (3);
        s.decay = decayOf (0.1 * std::pow (300.0, rng.nextUniform()), 0.3 + 3.0 * rng.nextUniform(), 0.1 + 1.5 * rng.nextUniform());
        for (double& g : s.decay.graphicScale)
            g = 0.2 * std::pow (30.0, rng.nextUniform());
        s.passMs = 20.0 + 100.0 * rng.nextUniform();
        s.grain = rng.nextUniform();
        s.turn = 6.0 * rng.nextUniform();
        s.modulationMs = 2.0 * rng.nextUniform();
        s.motion = rng.nextUniform();
        s.rateHz = 5.0 * rng.nextUniform();
        n->setFreezeMode ((FreezeMode) rng.nextInt ((int) FreezeMode::Count));
        n->setFreeze (rng.nextUniform() < 0.3);
        apply (*n, s);
        double l[64], r[64];
        for (int b = rng.nextInt (60); b >= 0; --b)
        {
            for (int i = 0; i < 64; ++i)
            {
                l[i] = 0.2 * rng.nextBipolar();
                r[i] = 0.2 * rng.nextBipolar();
            }
            n->process (l, r, l, r, 64);
            for (int i = 0; i < 64; ++i)
                peak = std::max ({ peak, std::abs (l[i]), std::abs (r[i]) });
        }
        CHECK (n->maxLoopGain() < 1.0);
    }
    REQUIRE (allocations.allocations() == 0);
    REQUIRE (std::isfinite (peak));
    REQUIRE (peak < 12.0);
}

TEST_CASE ("The woven tail is the same reverb at every sample rate", "[weave][rates]")
{
    Setup s;
    s.decay = decayOf (1.5, 1.2, 0.6);
    double reference = 0.0;
    for (const double fs : { 48000.0, 44100.0, 88200.0, 96000.0, 192000.0 })
    {
        s.fs = fs;
        auto n = make (s);
        const auto y = impulse (*n, 1.2, 1.0, 1.0, 0, fs);
        for (const double hz : { 500.0, 4000.0 })
        {
            const auto line = fit (octave (y, hz), 0.1, 0.9, 0.05);
            INFO (fs << " Hz, octave " << hz);
            CHECK_THAT (line.decay, WithinRel (s.decay.time (hz), 0.05));
        }
        // An impulse holds the more energy per hertz the lower the rate; the level is per pass, in seconds.
        const double level = levelDb (octave (y, 1000.0), 0.05, 0.3) + 20.0 * std::log10 (fs / 48000.0);
        if (reference == 0.0)
            reference = level;
        INFO (fs << " Hz: " << level - reference << " dB");
        CHECK_THAT (level - reference, WithinAbs (0.0, 0.5));
    }
}

//==================================================================================================
TEST_CASE ("The ring and the woven tail take turns: what was sounding rings out, no click, no allocation", "[late][weave][smoothing][realtime]")
{
    SpaceControls c;
    c.decayS = 1.2;
    c.modulation = 0.0;
    LateSettings late[2];
    for (const int k : { 0, 1 })
    {
        c.generation = 6 + k;
        late[k] = buildSpaceModel (c, kFs).late;
    }
    auto n = std::make_unique<LateNetwork>();
    n->prepare (kFs, 0.35, true);
    configureLateNetwork (*n, late[1], kFs);
    n->reset();

    // The tail of a burst goes on at its own pace when the network changes under it.
    std::vector<double> l ((std::size_t) (0.6 * kFs), 0.0), r = l;
    Random rng (4u);
    for (std::size_t i = 0; i < 9600; ++i)
        l[i] = r[i] = 0.3 * rng.nextBipolar();
    const auto change = (std::size_t) (0.3 * kFs);
    n->process (l.data(), r.data(), l.data(), r.data(), (int) change);
    REQUIRE (n->use (LateNetwork::Kind::Ring));
    configureLateNetwork (*n, late[0], kFs);
    n->process (l.data() + change, r.data() + change, l.data() + change, r.data() + change, (int) (l.size() - change));
    auto alone = std::make_unique<LateNetwork>(); // the same without a change
    alone->prepare (kFs, 0.35, true);
    configureLateNetwork (*alone, late[1], kFs);
    alone->reset();
    std::vector<double> a0 (l.size(), 0.0), b0 = a0;
    Random again (4u);
    for (std::size_t i = 0; i < 9600; ++i)
        a0[i] = b0[i] = 0.3 * again.nextBipolar();
    alone->process (a0.data(), b0.data(), a0.data(), b0.data(), (int) a0.size());
    double off = 0.0;
    for (std::size_t i = 0; i < l.size(); ++i)
        off = std::max ({ off, std::abs (l[i] - a0[i]), std::abs (r[i] - b0[i]) });
    CHECK (off < 1.0e-9);

    // Back and forth under a tone: every switch at once, because the one that was left is still there.
    const zygote::test::ScopedAllocationCounter allocations;
    ClickDetector detector;
    double high = 0.0, peak = 0.0, phase = 0.0, quietest = 1.0e9;
    int which = 0, changes = 0;
    for (int block = 0; block < 5000; ++block)
    {
        if (block >= 1500 && block % 350 == 0)
        {
            which = 1 - which;
            if (n->use (which == 1 ? LateNetwork::Kind::Weave : LateNetwork::Kind::Ring))
            {
                configureLateNetwork (*n, late[which], kFs);
                ++changes;
            }
        }
        double a[64], b[64], loudest = 0.0;
        for (int i = 0; i < 64; ++i, phase += kTwoPi * 1000.0 / kFs)
            a[i] = b[i] = 0.25 * std::sin (phase) * std::min (1.0, phase / 1500.0);
        n->process (a, b, a, b, 64);
        for (int i = 0; i < 64; ++i)
        {
            const double h = detector.process (a[i]);
            loudest = std::max ({ loudest, std::abs (a[i]), std::abs (b[i]) });
            if (block > 1400)
                high = std::max (high, h);
        }
        peak = std::max (peak, loudest);
        if (block > 1400)
            quietest = std::min (quietest, loudest);
    }
    REQUIRE (allocations.allocations() == 0);
    CHECK (changes == 10);
    INFO (amplitudeToDb (high / peak) << " dB above 6 kHz, quietest block " << amplitudeToDb (quietest / peak) << " dB");
    CHECK (high < dbToAmplitude (-90.0) * peak);
    CHECK (quietest > 0.05 * peak);

    // A third network does not wait for the end of a long tail: what rings out is faded, then the change goes on.
    REQUIRE_FALSE (n->use (LateNetwork::Kind::Matrix));
    REQUIRE (n->waiting());
    std::vector<double> silence (4800, 0.0), other (4800, 0.0);
    int waited = 0;
    for (; ! n->ready() && waited < 40; ++waited)
        n->process (silence.data(), other.data(), silence.data(), other.data(), 4800);
    CHECK (waited < 12); // 1.2 s: the clearing of the memory
    CHECK (n->use (LateNetwork::Kind::Matrix));
}

TEST_CASE ("The networks are cleared in the same order whichever of them is in use", "[late][weave]")
{
    LateNetwork late;
    late.prepare (kFs, 0.4, true);
    (void) late.use (LateNetwork::Kind::Weave);
    double l[512] {}, r[512] {};
    late.process (l, r, l, r, 512);
    REQUIRE (late.use (LateNetwork::Kind::Ring));
    late.setDecay (decayOf (2.0));
    for (int k = 0; k < 20; ++k) // (the ring network is worked out first)
        late.process (l, r, l, r, 512);
    auto buffers = [&late] {
        std::vector<void*> all;
        late.forEachBuffer ([&all] (void* p, std::size_t) { all.push_back (p); });
        return all;
    };
    const auto before = buffers();
    REQUIRE (late.use (LateNetwork::Kind::Weave)); // back while the other still rings out
    CHECK (buffers() == before);
}

TEST_CASE ("A ring network with a decay EQ is worked out a little at a time before it takes over", "[late][weave][realtime]")
{
    SpaceControls c;
    c.decayS = 1.5;
    c.modulation = 0.0;
    LateSettings settings[2];
    for (const int k : { 0, 1 })
    {
        c.generation = 6 + k;
        settings[k] = buildSpaceModel (c, kFs).late;
        auto& scale = settings[k].decay.graphicScale;
        for (std::size_t band = 0; band < scale.size(); ++band)
            scale[band] = band % 2 == 0 ? 1.3 : 0.7;
        REQUIRE (settings[k].decay.hasDecayEq());
    }
    const auto late = std::make_unique<std::array<LateNetwork, 2>>();
    auto& [changing, same] = *late;
    for (auto* n : { &changing, &same })
    {
        n->prepare (kFs, 0.35, true);
        configureLateNetwork (*n, settings[1], kFs);
        n->reset();
    }
    Random rng (31u);
    std::vector<double> x (48000), r (x), first, second;
    first.reserve (100000);
    second.reserve (100000);
    auto play = [&] (int samples, bool both) {
        for (int i = 0; i < samples; ++i)
            x[(std::size_t) i] = 0.1 * rng.nextBipolar();
        std::vector<double> y ((std::size_t) samples), other (y);
        changing.process (x.data(), x.data(), y.data(), other.data(), samples);
        first.insert (first.end(), y.begin(), y.end());
        if (! both)
            return;
        same.process (x.data(), x.data(), y.data(), other.data(), samples);
        second.insert (second.end(), y.begin(), y.end());
    };
    play (19200, true);
    REQUIRE (changing.use (LateNetwork::Kind::Ring, true));
    configureLateNetwork (changing, settings[0], kFs);
    play (128, true);
    CHECK (changing.isDesigning());
    CHECK (first == second); // the woven tail is all that is heard, as if nothing had been asked for

    // Taken back meanwhile: nothing has happened.
    REQUIRE (changing.use (LateNetwork::Kind::Weave, true));
    CHECK (changing.ready());
    configureLateNetwork (changing, settings[1], kFs);
    play (9600, true);
    CHECK (first == second);

    // Left alone it is ready after 32 lines at 3000 per second, and from then on it gets the sound.
    REQUIRE (changing.use (LateNetwork::Kind::Ring, true));
    configureLateNetwork (changing, settings[0], kFs);
    play (640, false);
    CHECK_FALSE (changing.isDesigning());
    CHECK_FALSE (changing.ready());
    play (48000, false);
    double least = 1.0e9, most = 0.0;
    for (std::size_t k = 9600; k + 4800 <= first.size(); k += 4800)
    {
        double e = 0.0;
        for (std::size_t i = 0; i < 4800; ++i)
            e += first[k + i] * first[k + i];
        least = std::min (least, e);
        most = std::max (most, e);
    }
    CHECK (10.0 * std::log10 (most / least) < 6.0); // (no gap, no bump)
}

TEST_CASE ("Complex transform in slices, weighted sums and the complex FIR: the same on every instruction set", "[weave][simd]")
{
    Random rng (21u);
    // The sliced transform against the plain one, with a window and a ring that wraps.
    ComplexFft<float> fft;
    fft.prepare (9);
    std::vector<std::complex<float>> ring (1024), bins (512), direct (512, 0.0f), scratch (512), out (1024, 0.0f);
    std::vector<float> window (400);
    for (auto& v : ring)
        v = { (float) rng.nextBipolar(), (float) rng.nextBipolar() };
    for (auto& w : window)
        w = (float) rng.nextUniform();
    for (int i = 0; i < 400; ++i)
        direct[(std::size_t) i] = window[(std::size_t) i] * ring[(std::size_t) ((900 + i) & 1023)];
    fft.forward (direct.data());
    SlicedComplexFft sliced;
    sliced.prepare (fft);
    sliced.beginForward (ring.data(), 1023, 900, window.data(), 400, bins.data());
    while (sliced.isBusy())
        (void) sliced.advance (37);
    REQUIRE (bins == direct);
    sliced.beginInverse (bins.data(), scratch.data(), out.data(), 1023, 900);
    while (sliced.isBusy())
        (void) sliced.advance (101);
    for (int i = 0; i < 512; ++i)
    {
        const auto wanted = i < 400 ? window[(std::size_t) i] * ring[(std::size_t) ((900 + i) & 1023)] : std::complex<float>();
        REQUIRE (std::abs (out[(std::size_t) ((900 + i) & 1023)] - wanted) < 1.0e-6f);
    }

    const auto& base = vectorKernelsBaseline();
    const auto* fast = vectorKernelsAvx2();
    if (fast == nullptr)
        return;
    std::vector<float> x (2 * 77), g (2 * 77), h (2 * 77), a (2 * 77);
    for (std::size_t i = 0; i < x.size(); ++i)
    {
        x[i] = (float) rng.nextBipolar();
        h[i] = (float) rng.nextBipolar();
        a[i] = (float) rng.nextBipolar();
        g[i] = i % 2 == 0 ? (float) rng.nextUniform() : g[i - 1];
    }
    auto x1 = x, x2 = x, a1 = a, a2 = a;
    base.fadeMultiplyAdd (x1.data(), g.data(), h.data(), a1.data(), 77);
    fast->fadeMultiplyAdd (x2.data(), g.data(), h.data(), a2.data(), 77);
    REQUIRE (x1 == x2);
    REQUIRE (a1 == a2);
    base.blendWeighted (a1.data(), x.data(), g.data(), h.data(), g.data(), 77);
    fast->blendWeighted (a2.data(), x.data(), g.data(), h.data(), g.data(), 77);
    REQUIRE (a1 == a2);
    base.complexFir (a1.data(), x.data(), h.data(), 32, 40);
    fast->complexFir (a2.data(), x.data(), h.data(), 32, 40);
    REQUIRE (a1 == a2);
}
