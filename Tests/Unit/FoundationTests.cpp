// DSP foundation (milestone M2): FFT, fractional delay lines, filters, smoothing, LFOs, RNG.
// Every reference value below is analytic (closed-form) or computed by a naive O(N^2) algorithm.
#include "DSP/Core/DelayLine.h"
#include "DSP/Core/Fft.h"
#include "DSP/Core/MathUtils.h"
#include "DSP/Core/Random.h"
#include "DSP/Core/Smoothing.h"
#include "DSP/Filters/Biquad.h"
#include "DSP/Filters/Svf.h"
#include "DSP/Modulation/Lfo.h"
#include "Support/AllocationCounter.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <complex>
#include <vector>

using namespace zygote::reverb;
using Catch::Matchers::WithinAbs;

namespace
{
std::vector<std::complex<double>> naiveDft (const std::vector<std::complex<double>>& x)
{
    const int n = (int) x.size();
    std::vector<std::complex<double>> out ((std::size_t) n);
    for (int k = 0; k < n; ++k)
    {
        std::complex<double> acc = 0.0;
        for (int t = 0; t < n; ++t)
            acc += x[(std::size_t) t] * std::polar (1.0, -kTwoPi * (double) k * t / n);
        out[(std::size_t) k] = acc;
    }
    return out;
}

/** Steady-state gain from the RMS over an integer number of periods (the largest sample of a
    sampled sine misses the crest by up to cos(pi fs/f) and would bias high frequencies). */
double steadyStateGainDb (Biquad& f, double hz, double fs)
{
    f.reset();
    const int settle = (int) fs, measure = (int) fs / 2; // 0.5 s: whole periods for 100/700/3000 Hz
    double sumSq = 0.0;
    for (int n = 0; n < settle + measure; ++n)
    {
        const double y = f.process (std::sin (kTwoPi * hz * n / fs));
        if (n >= settle)
            sumSq += y * y;
    }
    return amplitudeToDb (std::sqrt (2.0 * sumSq / measure));
}
} // namespace

//==================================================================================================
TEST_CASE ("Complex FFT matches a naive DFT and inverts exactly", "[fft]")
{
    const int log2n = GENERATE (1, 2, 3, 5, 8, 10);
    const int n = 1 << log2n;
    Random rng (42u + (unsigned) log2n);
    std::vector<std::complex<double>> x ((std::size_t) n);
    for (auto& v : x)
        v = { rng.nextBipolar(), rng.nextBipolar() };

    ComplexFft<double> fft;
    fft.prepare (log2n);
    auto y = x;
    fft.forward (y.data());
    const auto ref = naiveDft (x);
    for (int k = 0; k < n; ++k)
        REQUIRE (std::abs (y[(std::size_t) k] - ref[(std::size_t) k]) < 1.0e-10 * n);

    fft.inverse (y.data());
    for (int k = 0; k < n; ++k)
        REQUIRE (std::abs (y[(std::size_t) k] / (double) n - x[(std::size_t) k]) < 1.0e-12);
}

TEST_CASE ("Real FFT matches a naive DFT, round-trips and satisfies Parseval", "[fft]")
{
    const int log2n = GENERATE (2, 3, 4, 7, 9, 12);
    const int n = 1 << log2n;
    Random rng (7u + (unsigned) log2n);
    std::vector<double> x ((std::size_t) n);
    std::vector<std::complex<double>> xc ((std::size_t) n);
    for (int i = 0; i < n; ++i)
    {
        x[(std::size_t) i] = rng.nextBipolar();
        xc[(std::size_t) i] = x[(std::size_t) i];
    }

    RealFft<double> fft;
    fft.prepare (log2n);
    std::vector<std::complex<double>> bins ((std::size_t) fft.numBins());
    fft.forward (x.data(), bins.data());
    const auto ref = naiveDft (xc);
    double energyTime = 0.0, energyFreq = 0.0;
    for (int k = 0; k <= n / 2; ++k)
    {
        REQUIRE (std::abs (bins[(std::size_t) k] - ref[(std::size_t) k]) < 1.0e-10 * n);
        const double w = (k == 0 || k == n / 2) ? 1.0 : 2.0; // one-sided spectrum
        energyFreq += w * std::norm (bins[(std::size_t) k]);
    }
    for (double v : x)
        energyTime += v * v;
    REQUIRE_THAT (energyFreq / n, WithinAbs (energyTime, 1.0e-9 * energyTime));

    std::vector<double> back ((std::size_t) n);
    fft.inverse (bins.data(), back.data());
    for (int i = 0; i < n; ++i)
        REQUIRE (std::abs (back[(std::size_t) i] - x[(std::size_t) i]) < 1.0e-12);
}

TEST_CASE ("Single-precision real FFT round-trips within float accuracy without allocating", "[fft][realtime]")
{
    RealFft<float> fft;
    fft.prepare (11);
    Random rng (3u);
    std::vector<float> x (2048), back (2048);
    for (auto& v : x)
        v = (float) rng.nextBipolar();
    std::vector<std::complex<float>> bins ((std::size_t) fft.numBins());

    zygote::test::ScopedAllocationCounter counter;
    fft.forward (x.data(), bins.data());
    fft.inverse (bins.data(), back.data());
    REQUIRE (counter.allocations() == 0);
    for (std::size_t i = 0; i < x.size(); ++i)
        REQUIRE (std::abs (back[i] - x[i]) < 2.0e-6f);
}

//==================================================================================================
TEST_CASE ("Delay line: integer reads are exact and every interpolator is exact on the grid", "[delay]")
{
    DelayLine<double> d;
    d.prepare (64);
    for (int n = 0; n < 40; ++n)
        d.push (n == 0 ? 1.0 : 0.0);
    // The impulse was pushed 39 pushes ago.
    REQUIRE (d.read (39) == 1.0);
    REQUIRE (d.read (38) == 0.0);
    REQUIRE (d.readLinear (39.0) == 1.0);
    REQUIRE (d.readHermite (39.0) == 1.0);
    REQUIRE_THAT (d.readLagrange3 (39.0), WithinAbs (1.0, 1.0e-15));
}

TEST_CASE ("Delay line: fractional interpolation error on a sine follows the interpolator order", "[delay]")
{
    const double fs = 48000.0, hz = 1000.0, w = kTwoPi * hz / fs, delay = 10.37;
    DelayLine<double> d;
    d.prepare (64);
    double errLinear = 0.0, errHermite = 0.0, errLagrange = 0.0;
    for (int n = 0; n < 4000; ++n)
    {
        d.push (std::sin (w * n));
        if (n < 100)
            continue;
        const double ref = std::sin (w * (n - delay));
        errLinear = std::max (errLinear, std::abs (d.readLinear (delay) - ref));
        errHermite = std::max (errHermite, std::abs (d.readHermite (delay) - ref));
        errLagrange = std::max (errLagrange, std::abs (d.readLagrange3 (delay) - ref));
    }
    // Linear: error ~ f(1-f) w^2 / 2 = 0.0021 here; cubic interpolators are O(w^4).
    REQUIRE (errLinear < 3.0e-3);
    REQUIRE (errHermite < 1.0e-4);
    REQUIRE (errLagrange < 1.0e-4);
    REQUIRE (errHermite < errLinear / 10.0);
}

TEST_CASE ("Delay line: float storage for long effect buffers", "[delay]")
{
    DelayLine<float> d;
    d.prepare (48000 * 4);
    REQUIRE (d.getBufferSize() >= (std::size_t) (48000 * 4 + 4));
    d.push (0.5);
    REQUIRE (d.read (0) == 0.5);
}

//==================================================================================================
TEST_CASE ("Biquad designs hit their defining gains", "[filters]")
{
    const double fs = 48000.0;
    const auto ls = designBiquad (FilterType::LowShelf, 200.0, 0.70710678, 6.0, fs);
    REQUIRE_THAT (ls.magnitudeDb (0.1, fs), WithinAbs (6.0, 0.01));
    REQUIRE_THAT (ls.magnitudeDb (23990.0, fs), WithinAbs (0.0, 0.05));

    const auto hs = designBiquad (FilterType::HighShelf, 4000.0, 0.70710678, -9.0, fs);
    REQUIRE_THAT (hs.magnitudeDb (23999.0, fs), WithinAbs (-9.0, 0.01));
    REQUIRE_THAT (hs.magnitudeDb (1.0, fs), WithinAbs (0.0, 0.01));

    const auto pk = designBiquad (FilterType::Peak, 1000.0, 2.0, 12.0, fs);
    REQUIRE_THAT (pk.magnitudeDb (1000.0, fs), WithinAbs (12.0, 1.0e-6));

    const auto nt = designBiquad (FilterType::Notch, 1000.0, 2.0, 0.0, fs);
    REQUIRE (nt.magnitudeDb (1000.0, fs) < -100.0);

    const auto lp = designBiquad (FilterType::LowPass, 2000.0, 0.70710678, 0.0, fs);
    REQUIRE_THAT (lp.magnitudeDb (2000.0, fs), WithinAbs (-3.0103, 0.001));
    const auto hp = designBiquad (FilterType::HighPass, 2000.0, 0.70710678, 0.0, fs);
    REQUIRE_THAT (hp.magnitudeDb (2000.0, fs), WithinAbs (-3.0103, 0.001));

    const auto bp = designBiquad (FilterType::BandPass, 3000.0, 4.0, 0.0, fs);
    REQUIRE_THAT (bp.magnitudeDb (3000.0, fs), WithinAbs (0.0, 1.0e-6));

    const auto ap = designBiquad (FilterType::AllPass, 1500.0, 0.9, 0.0, fs);
    for (double hz : { 20.0, 500.0, 1500.0, 7000.0, 20000.0 })
        REQUIRE_THAT (ap.magnitudeDb (hz, fs), WithinAbs (0.0, 1.0e-9));
}

TEST_CASE ("Biquad designs are stable across their parameter ranges", "[filters]")
{
    for (double fs : { 44100.0, 96000.0, 192000.0 })
        for (auto type : { FilterType::LowPass, FilterType::HighPass, FilterType::BandPass, FilterType::Notch,
                           FilterType::AllPass, FilterType::Peak, FilterType::LowShelf, FilterType::HighShelf })
            for (double f0 : { 10.0, 100.0, 1000.0, 10000.0, 20000.0, 0.49 * fs })
                for (double q : { 0.1, 0.7071, 4.0, 30.0 })
                    for (double g : { -24.0, 0.0, 24.0 })
                        REQUIRE (designBiquad (type, f0, q, g, fs).isStable());
}

TEST_CASE ("Biquad processing reproduces the analytic magnitude response", "[filters]")
{
    const double fs = 48000.0;
    Biquad f;
    f.setCoefficients (designBiquad (FilterType::Peak, 700.0, 1.5, -8.0, fs));
    for (double hz : { 100.0, 700.0, 3000.0 })
        REQUIRE_THAT (steadyStateGainDb (f, hz, fs), WithinAbs (f.coefficients().magnitudeDb (hz, fs), 0.02));
}

TEST_CASE ("TPT state-variable filter keeps lp + k bp + hp = x", "[filters]")
{
    Svf svf;
    svf.setParameters (800.0, 2.0, 48000.0);
    Random rng (9u);
    for (int n = 0; n < 10000; ++n)
    {
        const double x = rng.nextBipolar();
        const auto o = svf.process (x);
        REQUIRE_THAT (o.lp + svf.damping() * o.bp + o.hp, WithinAbs (x, 1.0e-12));
    }
}

//==================================================================================================
TEST_CASE ("Random: seeded sequences are reproducible and uniform", "[random]")
{
    Random a (123u), b (123u), c (124u);
    bool differs = false;
    for (int i = 0; i < 1000; ++i)
    {
        const auto va = a.nextUInt();
        REQUIRE (va == b.nextUInt());
        differs = differs || (va != c.nextUInt());
    }
    REQUIRE (differs);

    Random r (5u);
    double sum = 0.0, sumSq = 0.0;
    const int n = 200000;
    for (int i = 0; i < n; ++i)
    {
        const double u = r.nextUniform();
        REQUIRE (u >= 0.0);
        REQUIRE (u < 1.0);
        sum += u;
        sumSq += u * u;
    }
    const double mean = sum / n, var = sumSq / n - mean * mean;
    REQUIRE_THAT (mean, WithinAbs (0.5, 0.005));
    REQUIRE_THAT (var, WithinAbs (1.0 / 12.0, 0.002));
}

TEST_CASE ("LFO: sine period, phase offsets and range", "[lfo]")
{
    const double fs = 48000.0;
    Lfo lfo;
    lfo.prepare (fs);
    lfo.setShape (LfoShape::Sine);
    lfo.setRate (2.0);
    lfo.reset (0.25);
    REQUIRE_THAT (lfo.next(), WithinAbs (1.0, 1.0e-12));

    lfo.reset (0.0);
    int crossings = 0;
    double prev = lfo.next();
    for (int n = 1; n < (int) (10.0 * fs); ++n)
    {
        const double v = lfo.next();
        REQUIRE (std::abs (v) <= 1.0);
        if ((prev < 0.0) != (v < 0.0))
            ++crossings;
        prev = v;
    }
    REQUIRE (crossings >= 39);
    REQUIRE (crossings <= 41);
}

TEST_CASE ("LFO: random shapes are reproducible and free of steps", "[lfo]")
{
    const double fs = 48000.0;
    for (auto shape : { LfoShape::SmoothRandom, LfoShape::SampleHold, LfoShape::Saw })
    {
        Lfo a, b;
        for (Lfo* l : { &a, &b })
        {
            l->prepare (fs);
            l->setShape (shape);
            l->setRate (3.0);
            l->setSeed (77u);
            l->reset();
        }
        double prev = a.next();
        (void) b.next();
        double maxStep = 0.0;
        for (int n = 1; n < (int) (5.0 * fs); ++n)
        {
            const double v = a.next();
            REQUIRE (v == b.next());
            REQUIRE (std::abs (v) <= 1.0);
            maxStep = std::max (maxStep, std::abs (v - prev));
            prev = v;
        }
        // A 2 ms one-pole limits a full-scale step (2.0) to 2 (1 - e^{-1/96}) = 0.0207 per sample.
        REQUIRE (maxStep < 0.021);
    }
}

TEST_CASE ("Smoothers land exactly and have the documented time constant", "[smoothing]")
{
    LinearSmoother lin;
    lin.setRampLength (100);
    lin.snap (0.0);
    lin.setTarget (1.0);
    for (int i = 0; i < 99; ++i)
        REQUIRE (lin.next() < 1.0);
    REQUIRE (lin.next() == 1.0);
    REQUIRE_FALSE (lin.isSmoothing());

    const double fs = 48000.0;
    OnePoleSmoother op;
    op.setTimeConstant (0.010, fs);
    op.snap (0.0);
    op.setTarget (1.0);
    double v = 0.0;
    for (int i = 0; i < (int) (0.010 * fs); ++i)
        v = op.next();
    REQUIRE_THAT (v, WithinAbs (1.0 - std::exp (-1.0), 1.0e-3));
    for (int i = 0; i < (int) fs; ++i)
        v = op.next();
    REQUIRE (v == 1.0);
}

TEST_CASE ("Recirculating gain for a target T60 decays by exactly 60 dB", "[math]")
{
    const double fs = 48000.0, m = 1789.0, t60 = 2.5;
    const double g = decayGainForT60 (m, t60, fs);
    const double passes = fs * t60 / m;
    REQUIRE_THAT (20.0 * std::log10 (std::pow (g, passes)), WithinAbs (-60.0, 1.0e-9));
}
