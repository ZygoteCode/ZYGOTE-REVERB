// The ring network of v0.6 (docs/RING_THEORY.md) and the switch between it and the classic network.
#include "DSP/Core/CpuFeatures.h"
#include "DSP/Core/Fft.h"
#include "DSP/Core/MathUtils.h"
#include "DSP/Core/Random.h"
#include "DSP/Engine/AlgorithmModels.h"
#include "DSP/Reverb/LateNetwork.h"
#include "DSP/Reverb/ReverbSetup.h"
#include "Support/AllocationCounter.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <complex>
#include <cstring>
#include <functional>
#include <memory>
#include <string>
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

FdnStructure ringStructure()
{
    FdnStructure s;
    s.ring = s.polyphase = true;
    s.storeMinMs = 6.0;
    s.storeMaxMs = 150.0;
    s.allpass = 0.6;
    return s;
}

struct Setup
{
    FdnStructure structure = ringStructure();
    int lines = 16;
    double shortest = 6.0, longest = 180.0;
    std::uint64_t seed = 7;
    DecaySpec decay = decayOf (2.0);
    double modulationMs = 0.0, motion = 0.0, rateHz = 0.5;
    ShimmerSettings shimmer { 0.0, 12.0, 8000.0 };
};

template <typename Network>
void apply (Network& n, const Setup& s)
{
    n.setStructure (s.structure);
    setup::configureFdnLines (n, s.lines, s.shortest, s.longest, s.seed, kFs);
    n.setModulation (s.modulationMs * 1.0e-3 * kFs, s.rateHz);
    n.setMotion (s.motion, s.rateHz);
    n.setShimmer (s.shimmer);
    n.setDecay (s.decay);
}

std::unique_ptr<RingNetwork> make (const Setup& s)
{
    auto n = std::make_unique<RingNetwork>();
    n->prepare (kFs, 0.35);
    apply (*n, s);
    n->reset();
    return n;
}

struct Pair
{
    std::vector<double> l, r;
};

/** Response to an impulse on both channels, or to a burst of independent noise of `burst` seconds. */
template <typename Network>
Pair run (Network& n, double seconds, double burst = 0.0, unsigned seed = 3u)
{
    const auto count = (std::size_t) (seconds * kFs);
    Pair y { std::vector<double> (count), std::vector<double> (count) };
    Random rng (seed);
    for (std::size_t i = 0; i < count; ++i)
        if (burst > 0.0 ? (double) i < burst * kFs : i == 0)
        {
            y.l[i] = burst > 0.0 ? rng.nextBipolar() : 1.0;
            y.r[i] = burst > 0.0 ? rng.nextBipolar() : 1.0;
        }
    n.process (y.l.data(), y.r.data(), y.l.data(), y.r.data(), (int) count);
    return y;
}

double energy (const Pair& y, double from, double to)
{
    double e = 0.0;
    for (auto i = (std::size_t) (from * kFs); i < std::min (y.l.size(), (std::size_t) (to * kFs)); ++i)
        e += y.l[i] * y.l[i] + y.r[i] * y.r[i];
    return e;
}

Pair bandPassed (Pair y, double hz, double q)
{
    for (auto* c : { &y.l, &y.r })
    {
        Biquad f[2];
        for (auto& x : f)
            x.setCoefficients (designBiquad (FilterType::BandPass, hz, q, 0.0, kFs));
        for (auto& v : *c)
            v = f[1].process (f[0].process (v));
    }
    return y;
}

/** Decay time from the slope of the 20 ms levels between two times, seconds per 60 dB. */
double decayTime (const Pair& y, double from, double to)
{
    double sx = 0.0, sy = 0.0, sxx = 0.0, sxy = 0.0;
    int n = 0;
    for (double t = from; t + 0.02 <= to; t += 0.02, ++n)
    {
        const double v = 10.0 * std::log10 (energy (y, t, t + 0.02) + 1.0e-300);
        sx += t;
        sy += v;
        sxx += t * t;
        sxy += t * v;
    }
    return -60.0 * (n * sxx - sx * sx) / (n * sxy - sx * sy);
}

/** Standard deviation (dB) of the spectrum around its 200 Hz average, 100 Hz .. 8 kHz, of 2^16 samples from `from`
    on with the decay taken off: 5.57 dB for Gaussian noise, more when single resonances stand out. Also the
    largest autocorrelation between 2 and 100 ms (0.02 for noise of this length). */
std::pair<double, double> evenness (const std::vector<double>& y, double from, double t60)
{
    constexpr int kLog = 16, n = 1 << kLog;
    RealFft<double> fft;
    fft.prepare (kLog + 1);
    std::vector<double> x (2 * n, 0.0), plain (2 * n, 0.0);
    const auto start = (std::size_t) (from * kFs);
    for (int i = 0; i < n; ++i)
    {
        const double v = y[start + (std::size_t) i] * std::pow (10.0, 3.0 * i / (kFs * t60));
        plain[(std::size_t) i] = v;
        x[(std::size_t) i] = v * (0.5 - 0.5 * std::cos (kTwoPi * (i + 0.5) / n));
    }
    std::vector<std::complex<double>> X ((std::size_t) fft.numBins()), P ((std::size_t) fft.numBins());
    fft.forward (x.data(), X.data());
    fft.forward (plain.data(), P.data());
    std::vector<double> power, sum { 0.0 };
    for (std::size_t k = 0; k < X.size(); k += 2) // the bins of a transform of n samples
        power.push_back (std::norm (X[k]));
    for (const double p : power)
        sum.push_back (sum.back() + p);
    const double bin = kFs / n;
    const int half = (int) (100.0 / bin);
    double s1 = 0.0, s2 = 0.0;
    int count = 0;
    for (int k = (int) (100.0 / bin) + half; k < (int) (8000.0 / bin); ++k, ++count)
    {
        const double mean = (sum[(std::size_t) (k + half + 1)] - sum[(std::size_t) (k - half)]) / (2 * half + 1), d = 10.0 * std::log10 (power[(std::size_t) k] / mean);
        s1 += d;
        s2 += d * d;
    }
    for (auto& v : P)
        v = std::norm (v);
    std::vector<double> r (2 * n);
    fft.inverse (P.data(), r.data());
    double repetition = 0.0;
    for (int k = (int) (0.002 * kFs); k < (int) (0.1 * kFs); ++k)
        repetition = std::max (repetition, std::abs (r[(std::size_t) k]) / r[0]);
    return { std::sqrt (s2 / count - (s1 / count) * (s1 / count)), repetition };
}

/** Response of the late field of a model with its input diffusers to an impulse on both channels. */
Pair tailOf (const LateSettings& late, double seconds)
{
    auto n = std::make_unique<LateNetwork>();
    n->prepare (kFs, 0.35);
    configureLateNetwork (*n, late, kFs);
    n->reset();
    AllpassDiffuser diffuser[2];
    Pair x { std::vector<double> ((std::size_t) (seconds * kFs), 0.0), {} };
    x.r = x.l;
    x.l[0] = x.r[0] = 1.0;
    for (int ch = 0; ch < 2; ++ch)
    {
        diffuser[ch].prepare (kFs, 0.06);
        setup::configureDiffuser (diffuser[ch], ch, late.diffusionStages, late.diffusionSizeMs, late.diffusion, kFs, late.decay.t60Mid);
        diffuser[ch].process (ch == 0 ? x.l.data() : x.r.data(), (int) x.l.size());
    }
    n->process (x.l.data(), x.r.data(), x.l.data(), x.r.data(), (int) x.l.size());
    return x;
}

class ClickDetector // eighth-order high-pass
{
public:
    explicit ClickDetector (double hz)
    {
        const double q[4] = { 0.5098, 0.6013, 0.9000, 2.5629 };
        for (int i = 0; i < 4; ++i)
            stage[i].setCoefficients (designBiquad (FilterType::HighPass, hz, q[i], 0.0, kFs));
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
TEST_CASE ("The tail of every model is more even than noise", "[ring][evenness]")
{
    // v0.5 read 5.8 to 6.5 dB here and repeated itself by 0.05 to 0.14; noise reads 5.6 dB and 0.02.
    const auto algorithm = GENERATE (Algorithm::Room, Algorithm::Chamber, Algorithm::Hall, Algorithm::Cathedral, Algorithm::Plate, Algorithm::Ambience);
    const int quality = GENERATE (1, 2);
    const double t60 = algorithm == Algorithm::Cathedral ? 4.0 : 2.0;
    SpaceControls c;
    c.generation = 6;
    c.algorithm = algorithm;
    c.quality = quality;
    c.decayS = t60;
    c.lowDecayRatio = c.highDecayRatio = 1.0;
    c.modulation = 0.0;
    const auto late = buildSpaceModel (c, kFs).late;
    REQUIRE (late.structure.ring);
    const auto x = tailOf (late, 2.0);
    const auto left = evenness (x.l, 0.4, t60), right = evenness (x.r, 0.4, t60);
    INFO (algorithmName (algorithm) << " quality " << quality << ": spread " << left.first << " / " << right.first << " dB, repetition " << left.second << " / " << right.second);
    CHECK (0.5 * (left.first + right.first) < 5.7); // (one tail of 1.4 s scatters by 0.1 dB around its mean of 5.4)
    CHECK (0.5 * (left.second + right.second) < 0.05);
}

TEST_CASE ("Ring decay: on target at every frequency, with slopes and the decay EQ", "[ring][decay]")
{
    Setup s;
    s.lines = GENERATE (8, 16, 32);
    SECTION ("flat")
    {
        const double t60 = GENERATE (0.4, 1.5, 6.0);
        s.decay = decayOf (t60);
        auto n = make (s);
        CHECK_THAT (n->reverberationTime (1000.0), WithinRel (t60, 0.005));
        const auto y = run (*n, 1.1 * t60, 0.05);
        CHECK_THAT (decayTime (y, 0.12 * t60 + 0.05, 0.9 * t60), WithinRel (t60, 0.03));
        CHECK (n->maxLoopGain() < 1.0);
    }
    SECTION ("three bands")
    {
        s.decay = decayOf (1.5, 1.6, 0.4);
        auto n = make (s);
        const auto y = run (*n, 2.6, 0.05);
        for (const double f : { 80.0, 1100.0, 11000.0 })
        {
            const double t = n->reverberationTime (f), wanted = s.decay.time (f);
            INFO (f << " Hz");
            CHECK_THAT (t, WithinRel (wanted, 0.08));
            CHECK_THAT (decayTime (bandPassed (y, f, 1.4), 0.15, 0.15 + 0.7 * t), WithinRel (t, 0.12));
        }
    }
    SECTION ("decay EQ, longer and shorter bands")
    {
        s.decay = decayOf (1.2);
        s.decay.graphicScale[3] = 2.5; // 250 Hz
        s.decay.graphicScale[7] = 0.4; // 4 kHz
        auto n = make (s);
        CHECK (n->maxLoopGain() < 1.0);
        CHECK_THAT (n->reverberationTime (250.0), WithinRel (3.0, 0.08));
        CHECK_THAT (n->reverberationTime (4000.0), WithinRel (0.48, 0.08));
        const auto y = run (*n, 3.0, 0.05);
        CHECK_THAT (decayTime (bandPassed (y, 250.0, 2.0), 0.5, 2.6), WithinRel (3.0, 0.15));
        CHECK (decayTime (bandPassed (y, 5000.0, 6.0), 0.08, 0.4) < 0.8); // (a band of its own among slower ones)
    }
    SECTION ("slopes")
    {
        s.structure.slopes = 2;
        s.structure.slopeTime = { 1.0, 5.0, 1.0 };
        s.structure.slopeLevelDb = { 0.0, -15.0, -120.0 };
        s.decay = decayOf (0.5);
        auto n = make (s);
        const auto y = run (*n, 3.0, 0.05);
        CHECK (decayTime (y, 0.06, 0.2) < 0.9); // (the second slope lies 15 dB below the first)
        CHECK_THAT (decayTime (y, 1.0, 2.6), WithinRel (2.5, 0.08));
        CHECK_THAT (n->reverberationTime (1000.0, 1), WithinRel (2.5, 0.01));
    }
}

TEST_CASE ("Every octave of the ring fades as steadily as noise, damped ones too", "[ring][decay][evenness]")
{
    // A tap in a line of 200 ms hears highs that no filter has damped yet: without the tone of its age group the
    // 8 kHz octave stood still and fell in steps (deviation 1 to 3 dB from its own decay).
    Setup s;
    s.lines = GENERATE (8, 16, 32);
    s.longest = 280.0;
    s.decay = decayOf (2.0, 1.4, 0.3);
    auto n = make (s);
    const auto y = run (*n, 2.0);
    for (const double hz : { 500.0, 2000.0, 8000.0 })
    {
        const auto band = bandPassed (y, hz, 1.4);
        const double t = n->reverberationTime (hz);
        std::vector<double> level;
        for (double at = 0.06; at + 0.02 < 0.06 + 0.55 * t; at += 0.02)
            level.push_back (10.0 * std::log10 (energy (band, at, at + 0.02)) + 60.0 * at / t);
        double mean = 0.0, slope = 0.0, weight = 0.0, square = 0.0;
        const double middle = 0.5 * ((double) level.size() - 1.0);
        for (const double v : level)
            mean += v / (double) level.size();
        for (std::size_t i = 0; i < level.size(); ++i)
        {
            slope += ((double) i - middle) * (level[i] - mean);
            weight += ((double) i - middle) * ((double) i - middle);
        }
        for (std::size_t i = 0; i < level.size(); ++i)
        {
            const double d = level[i] - mean - slope / weight * ((double) i - middle);
            square += d * d / (double) level.size();
        }
        const double noise = 4.343 * std::sqrt (2.0 / (2.0 * 0.02 * 2.0 * hz / 1.4)); // what 20 ms of noise in this band scatter
        INFO (s.lines << " lines, " << hz << " Hz: " << std::sqrt (square) << " dB around the decay, noise " << noise);
        CHECK (std::sqrt (square) < 1.35 * noise + 0.15);
    }
}

TEST_CASE ("The energy of the tail is proportional to its decay time", "[ring][level]")
{
    // Diffusers and first taps take their time: uncorrected, a tail of 0.15 s came out 2.5 dB too weak.
    SpaceControls c;
    c.generation = 6;
    c.algorithm = GENERATE (Algorithm::Room, Algorithm::Hall, Algorithm::Plate);
    c.quality = GENERATE (0, 1);
    c.lowDecayRatio = c.highDecayRatio = 1.0;
    c.modulation = 0.0;
    auto perSecond = [&c] (double t60) {
        c.decayS = t60;
        const auto y = tailOf (buildSpaceModel (c, kFs).late, 1.1 * t60 + 0.1);
        return 10.0 * std::log10 (energy (y, 0.0, 1.1 * t60 + 0.1) / t60);
    };
    const double reference = perSecond (2.0);
    for (const double t60 : { 0.15, 0.3, 0.6, 1.2, 8.0 }) // (v0.5 lost 1 dB at 5 s in the small models, 4 dB at 10 s)
    {
        INFO (algorithmName (c.algorithm) << ", " << t60 << " s: " << perSecond (t60) - reference << " dB");
        CHECK_THAT (perSecond (t60) - reference, WithinAbs (0.0, 0.7));
    }
}

TEST_CASE ("The ring returns the energy of the network it replaces, from the first sample on", "[ring][level]")
{
    const auto algorithm = GENERATE (Algorithm::Room, Algorithm::Chamber, Algorithm::Hall, Algorithm::Cathedral, Algorithm::Plate, Algorithm::Ambience);
    const double size = GENERATE (0.25, 0.6);
    double level[2];
    for (const int generation : { 5, 6 })
    {
        SpaceControls c;
        c.algorithm = algorithm;
        c.size = size;
        c.decayS = 1.5;
        c.lowDecayRatio = c.highDecayRatio = 1.0;
        c.generation = generation;
        const auto late = buildSpaceModel (c, kFs).late;
        auto n = std::make_unique<LateNetwork>();
        n->prepare (kFs, 0.35);
        configureLateNetwork (*n, late, kFs);
        n->reset();
        const auto y = run (*n, 1.6, 0.03);
        level[generation - 5] = 10.0 * std::log10 (energy (y, 0.0, 1.6));
        if (generation == 6) // no build-up: the first 50 ms already lie on the decay
        {
            const double early = 10.0 * std::log10 (energy (y, 0.03, 0.08) / energy (y, 0.4, 0.45)), wanted = 60.0 * 0.37 / 1.5;
            CHECK_THAT (early, WithinAbs (wanted, 2.0));
        }
    }
    INFO (algorithmName (algorithm) << " " << size << ": " << level[1] - level[0] << " dB");
    CHECK_THAT (level[1] - level[0], WithinAbs (0.0, 2.2));
}

TEST_CASE ("The gain bound of the ring holds, and is not far away", "[ring][stability]")
{
    Setup s;
    s.lines = GENERATE (8, 16, 32);
    s.decay = decayOf (GENERATE (0.5, 2.0), 1.3, 0.5);
    s.structure.slopes = GENERATE (1, 2);
    s.structure.slopeTime = { 1.0, 2.0, 1.0 };
    s.structure.slopeLevelDb = { 0.0, -3.0, -120.0 };
    auto n = make (s);
    constexpr int kLog = 18;
    RealFft<double> fft;
    fft.prepare (kLog);
    std::vector<std::complex<double>> H[2][2];
    for (int in = 0; in < 2; ++in) // the 2 x 2 transfer matrix
    {
        n->reset();
        std::vector<double> l ((std::size_t) 1 << kLog, 0.0), r = l;
        (in == 0 ? l : r)[0] = 1.0;
        n->process (l.data(), r.data(), l.data(), r.data(), (int) l.size());
        for (int out = 0; out < 2; ++out)
        {
            H[out][in].resize ((std::size_t) fft.numBins());
            fft.forward (out == 0 ? l.data() : r.data(), H[out][in].data());
        }
    }
    double largest = 0.0;
    for (std::size_t k = 0; k < H[0][0].size(); ++k)
    {
        const double f2 = std::norm (H[0][0][k]) + std::norm (H[0][1][k]) + std::norm (H[1][0][k]) + std::norm (H[1][1][k]);
        const double det = std::abs (H[0][0][k] * H[1][1][k] - H[0][1][k] * H[1][0][k]);
        largest = std::max (largest, std::sqrt (0.5 * (f2 + std::sqrt (std::max (0.0, f2 * f2 - 4.0 * det * det)))));
    }
    INFO ("largest gain " << largest << ", bound " << n->gainBound());
    CHECK (largest <= n->gainBound());
    CHECK (n->gainBound() < 20.0 * largest);
}

TEST_CASE ("The channels of the ring are uncorrelated at any moment", "[ring][stereo]")
{
    Setup s;
    s.lines = GENERATE (16, 32);
    auto n = make (s);
    const auto y = run (*n, 0.5, 0.01);
    double sum = 0.0;
    int count = 0;
    for (double t = 0.015; t < 0.45; t += 0.01, ++count) // 10 ms frames: noise reads 0.045
    {
        double ll = 0.0, rr = 0.0, lr = 0.0;
        for (auto i = (std::size_t) (t * kFs); i < (std::size_t) ((t + 0.01) * kFs); ++i)
        {
            ll += y.l[i] * y.l[i];
            rr += y.r[i] * y.r[i];
            lr += y.l[i] * y.r[i];
        }
        sum += lr * lr / (ll * rr);
    }
    CHECK (std::sqrt (sum / count) < 0.13);
}

//==================================================================================================
TEST_CASE ("The frozen ring is lossless, with Motion too, and mutes new input", "[ring][freeze]")
{
    Setup s;
    s.motion = GENERATE (0.0, 1.0);
    s.rateHz = 3.0;
    s.decay = decayOf (3.0, 1.3, 0.4);
    auto n = make (s);
    run (*n, 0.6, 0.5);
    n->setFreezeMode (FreezeMode::Freeze);
    n->setFreeze (true);
    run (*n, 0.5);
    const double before = energy (run (*n, 1.0, 1.0), 0.0, 1.0); // (the burst must not be heard)
    run (*n, 20.0);
    const double after = energy (run (*n, 1.0), 0.0, 1.0);
    CHECK_THAT (10.0 * std::log10 (after / before), WithinAbs (0.0, 0.6)); // (it sounds a little different at every turn)
    n->setFreeze (false);
    const auto y = run (*n, 2.0);
    CHECK_THAT (decayTime (y, 0.3, 1.8), WithinRel (3.0, 0.25));
}

TEST_CASE ("The Infinite mode of the ring keeps its level while input goes on", "[ring][freeze][stability]")
{
    Setup s;
    auto n = make (s);
    n->setFreezeMode (FreezeMode::Infinite);
    n->setFreeze (true);
    const auto y = run (*n, 30.0, 30.0);
    double peak = 0.0;
    for (const double x : y.l)
        peak = std::max (peak, std::abs (x));
    CHECK (std::isfinite (peak));
    CHECK (peak < 6.0);
    CHECK (energy (y, 29.0, 30.0) > 0.2 * energy (y, 5.0, 6.0));
}

TEST_CASE ("Shimmer on the ring moves energy up and never breaks the decay", "[ring][shimmer]")
{
    Setup s;
    s.decay = decayOf (4.0);
    double high[2], total[2];
    for (const int on : { 0, 1 })
    {
        s.shimmer.amount = on;
        auto n = make (s);
        std::vector<double> l ((std::size_t) (5.0 * kFs), 0.0);
        for (std::size_t i = 0; i < (std::size_t) (0.5 * kFs); ++i)
            l[i] = std::sin (kTwoPi * 500.0 * (double) i / kFs);
        Pair y { l, l };
        n->process (y.l.data(), y.r.data(), y.l.data(), y.r.data(), (int) l.size());
        high[on] = energy (bandPassed (y, 1000.0, 6.0), 0.8, 2.0);
        total[on] = energy (y, 4.0, 5.0) / energy (y, 1.0, 2.0);
    }
    CHECK (10.0 * std::log10 (high[1] / high[0]) > 20.0);
    CHECK (total[1] < 0.2);
}

//==================================================================================================
TEST_CASE ("No setting of the ring clicks when it jumps", "[ring][smoothing]")
{
    // A 1 kHz tone and what appears above 6 kHz: the settings move from one configuration to the other
    // along a curve with three continuous derivatives. (v0.5: -50 to -75 dB.)
    struct Case
    {
        const char* name;
        std::function<void (Setup&)> before, after;
    };
    auto same = [] (Setup&) {};
    const std::vector<Case> cases {
        { "decay up", same, [] (Setup& s) { s.decay = decayOf (20.0); } },
        { "decay down", same, [] (Setup& s) { s.decay = decayOf (0.2); } },
        { "high decay", same, [] (Setup& s) { s.decay = decayOf (2.0, 1.0, 0.1); } },
        { "decay EQ", same, [] (Setup& s) { s.decay.graphicScale[5] = 3.0; s.decay.graphicScale[8] = 0.3; } },
        { "size", same, [] (Setup& s) { s.shortest = 4.0; s.longest = 90.0; s.structure.storeMaxMs = 80.0; } },
        { "all-pass", same, [] (Setup& s) { s.structure.allpass = 0.1; } },
        { "more lines", same, [] (Setup& s) { s.lines = 32; } },
        { "fewer lines", same, [] (Setup& s) { s.lines = 8; } },
        { "slopes", same, [] (Setup& s) { s.structure.slopes = 3; s.structure.slopeTime = { 1.0, 2.0, 0.3 }; s.structure.slopeLevelDb = { 0.0, -6.0, -3.0 }; } },
        { "modulation", same, [] (Setup& s) { s.modulationMs = 1.0; } },
        { "modulation off", [] (Setup& s) { s.modulationMs = 1.0; }, same },
        { "motion", same, [] (Setup& s) { s.motion = 1.0; } },
        { "motion off", [] (Setup& s) { s.motion = 1.0; }, same },
    };
    for (const auto& c : cases)
    {
        Setup from, to;
        c.before (from);
        c.after (to);
        auto n = make (from);
        ClickDetector detector (6000.0);
        double high = 0.0, peak = 0.0, phase = 0.0;
        for (int block = 0; block < 1500; ++block) // 2 s
        {
            if (block == 1050)
                apply (*n, to);
            double l[64], r[64];
            for (int i = 0; i < 64; ++i, phase += kTwoPi * 1000.0 / kFs)
                l[i] = r[i] = 0.25 * std::sin (phase) * std::min (1.0, phase / 1500.0);
            n->process (l, r, l, r, 64);
            for (const double x : l)
            {
                const double h = detector.process (x);
                peak = std::max (peak, std::abs (x));
                if (block > 1000)
                    high = std::max (high, h);
            }
        }
        INFO (c.name << ": " << amplitudeToDb (high / peak) << " dB");
        CHECK (high < dbToAmplitude (-105.0) * peak);
    }
}

TEST_CASE ("A ring changed while running ends up identical to a new one", "[ring][smoothing]")
{
    Random rng (GENERATE (1u, 2u, 3u, 4u));
    auto randomSetup = [&rng] {
        Setup s;
        s.structure.storeMaxMs = 20.0 + 140.0 * rng.nextUniform();
        s.structure.allpass = 0.7 * rng.nextUniform();
        s.structure.slopes = 1 + rng.nextInt (3);
        s.structure.slopeTime = { 1.0, 1.3, 0.6 };
        s.structure.slopeLevelDb = { 0.0, -6.0, -3.0 };
        s.lines = 8 << rng.nextInt (3);
        s.shortest = 3.0 + 6.0 * rng.nextUniform();
        s.longest = s.shortest + 20.0 + 150.0 * rng.nextUniform();
        s.seed = (std::uint64_t) (1 + rng.nextInt (5));
        s.decay = decayOf (0.15 + 0.1 * rng.nextUniform(), 1.4, 0.6);
        if (rng.nextUniform() < 0.5)
            for (double& g : s.decay.graphicScale)
                g = 0.7 + 0.5 * rng.nextUniform();
        return s;
    };
    Setup last = randomSetup();
    auto changed = make (last);
    double bound = 0.0, l = 0.0, r = 0.0;
    for (int change = 0; change < 60; ++change)
    {
        last = randomSetup();
        apply (*changed, last);
        for (int i = 16 * (1 + rng.nextInt (250)); i > 0; --i) // also changes within a running crossfade
        {
            changed->process (0.3 * rng.nextBipolar(), 0.3 * rng.nextBipolar(), l, r);
            bound = std::max ({ bound, std::abs (l), std::abs (r) });
        }
    }
    REQUIRE (std::isfinite (bound));
    REQUIRE (bound < 4.0);
    if (GENERATE (true, false))
    {
        for (int i = 0; i < (int) (8.0 * kFs); ++i) // everything decays far below double precision
            changed->process (0.0, 0.0, l, r);
        REQUIRE (std::abs (l) + std::abs (r) < 1.0e-30);
        REQUIRE_FALSE (changed->isDesigning());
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
    auto fresh = make (last);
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

TEST_CASE ("Ring lines that come back bring no old sound", "[ring][smoothing]")
{
    Setup many, few;
    many.lines = 32;
    many.decay = few.decay = decayOf (0.3);
    few.lines = 8;
    auto n = make (many);
    run (*n, 0.5, 0.5);
    apply (*n, few);
    run (*n, 3.0); // the lines that were dropped held sound when they left
    apply (*n, many);
    Pair y { std::vector<double> (48000, 0.0), std::vector<double> (48000, 0.0) };
    n->process (y.l.data(), y.r.data(), y.l.data(), y.r.data(), 48000);
    CHECK (energy (y, 0.0, 1.0) < 1.0e-24);
}

TEST_CASE ("Lines that were added at rest are cleared like the others", "[ring][smoothing]")
{
    // 16 lines at the last reset, 32 from the first block on: the later 16 kept their sound for good.
    Setup s;
    s.decay = decayOf (20.0);
    auto n = make (s);
    s.lines = 32;
    apply (*n, s);
    (void) run (*n, 1.5, 1.4);
    auto silent = [&n] {
        Pair y { std::vector<double> (72000, 0.0), std::vector<double> (72000, 0.0) };
        n->process (y.l.data(), y.r.data(), y.l.data(), y.r.data(), 72000);
        return energy (y, 0.0, 1.5);
    };
    SECTION ("a reset")
    {
        n->reset();
        CHECK (silent() == 0.0);
    }
    SECTION ("lines dropped and taken back")
    {
        s.lines = 8;
        s.decay = decayOf (0.05);
        apply (*n, s);
        (void) silent(); // what the eight lines hold has died away meanwhile
        s.lines = 32;
        s.decay = decayOf (20.0);
        apply (*n, s);
        CHECK (silent() < 1.0e-20);
    }
}

TEST_CASE ("The first run after a change of settings repeats itself after a reset", "[ring]")
{
    // The modulators had started with the seed and the rate of the settings before.
    Setup s;
    s.modulationMs = 0.8;
    s.motion = 0.5;
    auto n = make (s);
    s.seed = 91;
    s.rateHz = 3.0;
    apply (*n, s);
    const auto first = run (*n, 0.5, 0.2);
    n->reset();
    const auto second = run (*n, 0.5, 0.2);
    CHECK (first.l == second.l);
    CHECK (first.r == second.r);
}

TEST_CASE ("The ring gives the same samples for every division into blocks and after every reset", "[ring]")
{
    Setup s;
    s.modulationMs = 0.4;
    s.motion = 0.5;
    s.shimmer.amount = 0.6;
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
}

TEST_CASE ("The ring stays bounded under random changes and never allocates while it runs", "[ring][stability][realtime]")
{
    auto n = make (Setup {});
    Random rng (GENERATE (11u, 12u, 13u));
    double peak = 0.0;
    const zygote::test::ScopedAllocationCounter allocations;
    for (int step = 0; step < 400; ++step)
    {
        Setup s;
        s.lines = 8 << rng.nextInt (3);
        s.shortest = 2.0 + 10.0 * rng.nextUniform();
        s.longest = 30.0 + 250.0 * rng.nextUniform();
        s.structure.slopes = 1 + rng.nextInt (3);
        s.structure.slopeTime = { 1.0, 0.2 + 4.0 * rng.nextUniform(), 0.3 };
        s.structure.allpass = 0.95 * rng.nextUniform();
        s.decay = decayOf (0.1 * std::pow (300.0, rng.nextUniform()), 0.3 + 3.0 * rng.nextUniform(), 0.1 + 1.5 * rng.nextUniform());
        for (double& g : s.decay.graphicScale)
            g = 0.2 * std::pow (30.0, rng.nextUniform());
        s.modulationMs = 2.0 * rng.nextUniform();
        s.motion = rng.nextUniform();
        s.rateHz = 5.0 * rng.nextUniform();
        s.shimmer = { rng.nextUniform(), 24.0 * rng.nextBipolar(), 6000.0 };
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

TEST_CASE ("Ring kernel: orthogonal, and the same samples on every instruction set", "[ring][simd]")
{
    const auto& base = fdnKernelsBaseline();
    const auto* avx2 = cpuHasAvx2() ? fdnKernelsAvx2() : nullptr;
    Random rng (23u);
    std::vector<double> memory ((std::size_t) (FdnBlock::kMaxLines * FdnBlock::kSamples));
    for (int trial = 0; trial < 50; ++trial)
    {
        auto a = std::make_unique<ChainBlock>();
        const bool lossless = trial % 2 == 0;
        a->lines = 8 << rng.nextInt (3);
        a->holding = trial % 3 == 0;
        alignas (32) double x[FdnBlock::kMaxLines][FdnBlock::kSamples];
        double in = 0.0, out = 0.0;
        for (int i = 0; i < FdnBlock::kMaxLines; ++i)
        {
            const double g = 0.9 * rng.nextBipolar(), t = std::sqrt (1.0 - g * g), flip = rng.nextUniform() < 0.5 ? -1.0 : 1.0;
            a->through[i] = flip * g;
            a->stored[i] = flip * t;
            a->keep[i] = t;
            a->back[i] = -g;
            a->gain[i] = lossless ? 1.0 : 0.5 + 0.5 * rng.nextUniform();
            const auto c = lossless ? BiquadCoefficients {} : designBiquad (FilterType::LowShelf, 200.0, 0.7, -3.0 * rng.nextUniform(), kFs);
            a->tone.b0[i] = c.b0;
            a->tone.b1[i] = c.b1;
            a->tone.b2[i] = c.b2;
            a->tone.a1[i] = c.a1;
            a->tone.a2[i] = c.a2;
            a->read[i] = memory.data() + i * FdnBlock::kSamples;
            for (int n = 0; n < FdnBlock::kSamples; ++n)
            {
                x[i][n] = rng.nextBipolar();
                memory[(std::size_t) (i * FdnBlock::kSamples + n)] = rng.nextBipolar();
                if (i < a->lines)
                    in += x[i][n] * x[i][n] + memory[(std::size_t) (i * FdnBlock::kSamples + n)] * memory[(std::size_t) (i * FdnBlock::kSamples + n)];
            }
        }
        for (double& h : a->hold)
            h = rng.nextUniform();
        auto b = std::make_unique<ChainBlock> (*a);
        base.runChain (x, *a);
        for (int i = 0; i < a->lines; ++i)
            for (int n = 0; n < FdnBlock::kSamples; ++n)
                out += a->out[i][n] * a->out[i][n] + a->next[i][n] * a->next[i][n];
        if (lossless)
            REQUIRE_THAT (out / in, WithinAbs (1.0, 1.0e-12));
        if (avx2 != nullptr)
        {
            avx2->runChain (x, *b);
            const auto bytes = sizeof (double) * FdnBlock::kSamples * (std::size_t) a->lines;
            REQUIRE (std::memcmp (a->out, b->out, bytes) == 0);
            REQUIRE (std::memcmp (a->next, b->next, bytes) == 0);
            REQUIRE (std::memcmp (a->tone.s1, b->tone.s1, sizeof (double) * (std::size_t) a->lines) == 0);
        }
    }
}

//==================================================================================================
TEST_CASE ("The classic network behind the switch is the classic network", "[late][classic]")
{
    SpaceControls c;
    c.generation = GENERATE (3, 4, 5);
    c.classic = c.generation == 3;
    const auto late = buildSpaceModel (c, kFs).late;
    REQUIRE_FALSE (late.structure.ring);
    auto a = std::make_unique<LateNetwork>();
    auto b = std::make_unique<FeedbackDelayNetwork>();
    a->prepare (kFs, 0.35);
    b->prepare (kFs, 0.35);
    configureLateNetwork (*a, late, kFs);
    b->setStructure (late.structure);
    setup::configureFdnLines (*b, late.lines, late.minDelayMs, late.maxDelayMs, late.seed, kFs);
    b->setMatrixType (late.matrix);
    b->setModulation (late.modDepthMs * 1.0e-3 * kFs, late.modRateHz);
    b->setMotion (late.motion, late.modRateHz);
    b->setShimmer (late.shimmer);
    b->setDecay (late.decay);
    a->reset();
    b->reset();
    const auto x = run (*a, 0.5, 0.1), y = run (*b, 0.5, 0.1);
    REQUIRE (x.l == y.l);
    REQUIRE (x.r == y.r);
}

TEST_CASE ("Changing between the ring and the classic network: no click, no gap, no allocation", "[late][smoothing][realtime]")
{
    SpaceControls c;
    c.decayS = 1.5;
    c.modulation = 0.0;
    LateSettings late[2];
    for (const int k : { 0, 1 })
    {
        c.generation = 5 + k;
        late[k] = buildSpaceModel (c, kFs).late;
    }
    auto n = std::make_unique<LateNetwork>();
    n->prepare (kFs, 0.35);
    configureLateNetwork (*n, late[1], kFs);
    n->reset();
    ClickDetector detector (6000.0);
    double high = 0.0, peak = 0.0, phase = 0.0, quietest = 1.0e9;
    int which = 1, changes = 0;
    const zygote::test::ScopedAllocationCounter allocations;
    for (int block = 0; block < 6000; ++block)
    {
        if (block >= 1500 && block % 500 == 0)
            which = 1 - which;
        if (n->usesRing() != (which == 1) && n->use (which == 1)) // (waits while the other one is being cleared)
        {
            configureLateNetwork (*n, late[which], kFs);
            ++changes;
        }
        double l[64], r[64], loudest = 0.0;
        for (int i = 0; i < 64; ++i, phase += kTwoPi * 1000.0 / kFs)
            l[i] = r[i] = 0.25 * std::sin (phase) * std::min (1.0, phase / 1500.0);
        n->process (l, r, l, r, 64);
        for (int i = 0; i < 64; ++i)
        {
            const double h = detector.process (l[i]);
            loudest = std::max ({ loudest, std::abs (l[i]), std::abs (r[i]) });
            if (block > 1400)
                high = std::max (high, h);
        }
        peak = std::max (peak, loudest);
        if (block > 1400)
            quietest = std::min (quietest, loudest);
    }
    REQUIRE (allocations.allocations() == 0);
    CHECK (changes == 9);
    INFO (amplitudeToDb (high / peak) << " dB above 6 kHz, quietest block " << amplitudeToDb (quietest / peak) << " dB");
    CHECK (high < dbToAmplitude (-90.0) * peak);
    CHECK (quietest > 0.01 * peak);
}

TEST_CASE ("Diffusers that decay leave no trace in the tail behind them", "[diffusion]")
{
    // Seen along the decay an all-pass with a lossy memory is exactly all-pass: no autocorrelation at its delays.
    const double t60 = 1.0;
    double worst[2];
    for (const int k : { 0, 1 })
    {
        AllpassDiffuser d;
        d.prepare (kFs, 0.06);
        setup::configureDiffuser (d, 0, 8, 6.0, 0.7, kFs, k == 1 ? t60 : 0.0);
        std::vector<double> x (1 << 14, 0.0);
        x[0] = 1.0;
        d.process (x.data(), (int) x.size());
        for (std::size_t i = 0; i < x.size(); ++i)
            x[i] *= std::pow (10.0, 3.0 * (double) i / (kFs * t60));
        double r0 = 0.0;
        worst[k] = 0.0;
        for (const double v : x)
            r0 += v * v;
        for (int lag = 20; lag < 400; ++lag)
        {
            double r = 0.0;
            for (std::size_t i = (std::size_t) lag; i < x.size(); ++i)
                r += x[i] * x[i - (std::size_t) lag];
            worst[k] = std::max (worst[k], std::abs (r) / r0);
        }
    }
    CHECK (worst[0] > 0.02);
    CHECK (worst[1] < 1.0e-6);
}
