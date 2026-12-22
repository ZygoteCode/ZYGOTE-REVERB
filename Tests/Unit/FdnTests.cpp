// Feedback delay network (docs/FDN_THEORY.md): orthogonality, decay accuracy, stability, freeze.
#include "DSP/Core/MathUtils.h"
#include "DSP/Core/Random.h"
#include "DSP/Convolution/IrTools.h"
#include "DSP/Reverb/FDN/FeedbackDelayNetwork.h"
#include "DSP/Reverb/FDN/FeedbackMatrix.h"
#include "Support/AllocationCounter.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <vector>

using namespace zygote::reverb;
using Catch::Matchers::WithinAbs;

namespace
{
constexpr double kFs = 48000.0;

/** Mutually prime-ish lengths spread geometrically between lo and hi (test fixture only; the
    production delay design lives in the algorithm models). */
std::vector<double> testLengths (int n, double lo, double hi)
{
    std::vector<double> m ((std::size_t) n);
    for (int i = 0; i < n; ++i)
    {
        int v = (int) std::lround (lo * std::pow (hi / lo, (double) i / (n - 1)));
        auto isPrime = [] (int x) {
            if (x < 2)
                return false;
            for (int d = 2; d * d <= x; ++d)
                if (x % d == 0)
                    return false;
            return true;
        };
        while (! isPrime (v))
            ++v;
        m[(std::size_t) i] = v;
    }
    return m;
}

/** T30 from a mono energy decay curve (least squares between -5 and -35 dB). */
double t30 (const std::vector<double>& h, double fs)
{
    std::vector<double> edc (h.size());
    double acc = 0.0;
    for (std::size_t i = h.size(); i-- > 0;)
    {
        acc += h[i] * h[i];
        edc[i] = acc;
    }
    double sx = 0, sy = 0, sxx = 0, sxy = 0;
    int count = 0;
    for (std::size_t i = 0; i < h.size(); ++i)
    {
        const double db = 10.0 * std::log10 (std::max (edc[i] / edc[0], 1e-300));
        if (db <= -5.0 && db >= -35.0)
        {
            const double t = (double) i / fs;
            sx += t; sy += db; sxx += t * t; sxy += t * db;
            ++count;
        }
    }
    const double slope = (count * sxy - sx * sy) / (count * sxx - sx * sx);
    return -60.0 / slope;
}

FeedbackDelayNetwork makeFdn (int lines, const DecaySpec& decay, double modDepth = 0.0)
{
    FeedbackDelayNetwork fdn;
    fdn.prepare (kFs, 0.5);
    fdn.setNumLines (lines);
    const auto m = testLengths (lines, 0.012 * kFs, 0.090 * kFs);
    fdn.setDelayLengths (m.data(), lines);
    fdn.setModulation (modDepth, 0.6);
    fdn.setDecay (decay);
    return fdn;
}
} // namespace

//==================================================================================================
TEST_CASE ("Feedback matrices are orthogonal (norm preserving)", "[fdn][matrix]")
{
    const int n = GENERATE (4, 8, 16, 32);
    Random rng (11u);
    for (auto type : { FeedbackMatrixType::Hadamard, FeedbackMatrixType::Householder })
        for (int trial = 0; trial < 50; ++trial)
        {
            std::vector<double> x ((std::size_t) n);
            double before = 0.0;
            for (auto& v : x)
            {
                v = rng.nextGaussian();
                before += v * v;
            }
            applyFeedbackMatrix (type, x.data(), n);
            double after = 0.0;
            for (double v : x)
                after += v * v;
            REQUIRE_THAT (after, WithinAbs (before, 1.0e-12 * before));
        }

    // Hadamard rows used for the input/output vectors are mutually orthogonal unit vectors.
    for (int r1 = 0; r1 < n; ++r1)
        for (int r2 = 0; r2 < n; ++r2)
        {
            double dot = 0.0;
            for (int c = 0; c < n; ++c)
                dot += hadamardEntry (r1, c, n) * hadamardEntry (r2, c, n);
            REQUIRE_THAT (dot, WithinAbs (r1 == r2 ? 1.0 : 0.0, 1.0e-12));
        }
}

TEST_CASE ("FDN decays at the specified T60 and its loop gain is contractive", "[fdn][decay]")
{
    const int lines = GENERATE (8, 16, 32);
    const double t60 = GENERATE (0.8, 2.5);
    DecaySpec spec;
    spec.t60Low = spec.t60Mid = spec.t60High = t60;
    auto fdn = makeFdn (lines, spec);
    REQUIRE (fdn.maxLoopGain() < 1.0);

    const int n = (int) ((1.4 * t60 + 0.2) * kFs);
    std::vector<double> h ((std::size_t) n);
    for (int i = 0; i < n; ++i)
    {
        double l = 0.0, r = 0.0;
        fdn.process (i == 0 ? 1.0 : 0.0, 0.0, l, r);
        h[(std::size_t) i] = l + r;
    }
    REQUIRE_THAT (t30 (h, kFs), WithinAbs (t60, 0.05 * t60));
}

TEST_CASE ("FDN three-band decay keeps every line contractive", "[fdn][decay]")
{
    DecaySpec spec { 4.0, 2.0, 0.6, 300.0, 5000.0 };
    auto fdn = makeFdn (16, spec);
    const double g = fdn.maxLoopGain();
    REQUIRE (g < 1.0);
    // The largest per-pass gain belongs to the longest line at the longest band T60 (4 s at DC).
    REQUIRE (g > 0.9);
}

TEST_CASE ("FDN stays bounded under random parameter changes while running", "[fdn][stability]")
{
    auto fdn = makeFdn (16, DecaySpec {}, 8.0);
    Random rng (21u);
    double peak = 0.0;
    for (int block = 0; block < 1500; ++block) // 1500 x 960 samples = 30 s
    {
        if (block % 10 == 0)
        {
            DecaySpec s;
            s.t60Low = 0.2 + 9.8 * rng.nextUniform();
            s.t60Mid = 0.2 + 9.8 * rng.nextUniform();
            s.t60High = 0.2 + 9.8 * rng.nextUniform();
            s.lowCrossoverHz = 100.0 + 400.0 * rng.nextUniform();
            s.highCrossoverHz = 2000.0 + 8000.0 * rng.nextUniform();
            fdn.setDecay (s);
            REQUIRE (fdn.maxLoopGain() < 1.0);
            fdn.setModulation (20.0 * rng.nextUniform(), 0.1 + 3.0 * rng.nextUniform());
        }
        for (int i = 0; i < 960; ++i)
        {
            double l = 0.0, r = 0.0;
            fdn.process (0.5 * rng.nextBipolar(), 0.5 * rng.nextBipolar(), l, r);
            REQUIRE (std::isfinite (l));
            peak = std::max (peak, std::max (std::abs (l), std::abs (r)));
        }
    }
    // Input RMS ~0.29 per channel; even a 10 s T60 keeps the steady state far below this bound.
    REQUIRE (peak < 40.0);
}

TEST_CASE ("FDN freeze sustains the tail without growth and mutes new input", "[fdn][freeze]")
{
    auto fdn = makeFdn (16, DecaySpec {}, 4.0);
    Random rng (5u);
    double l = 0.0, r = 0.0;
    for (int i = 0; i < (int) kFs; ++i)
        fdn.process (rng.nextBipolar(), rng.nextBipolar(), l, r);
    fdn.setFreeze (true);
    auto energyOver = [&] (double seconds, bool feedNoise) {
        double e = 0.0;
        for (int i = 0; i < (int) (seconds * kFs); ++i)
        {
            fdn.process (feedNoise ? rng.nextBipolar() : 0.0, 0.0, l, r);
            e += l * l + r * r;
        }
        return e;
    };
    (void) energyOver (0.2, false); // fade completes
    const double early = energyOver (1.0, true);
    for (int k = 0; k < 18; ++k)
        (void) energyOver (1.0, true);
    const double late = energyOver (1.0, true);
    REQUIRE (late <= early * 1.01);   // never grows (input is muted while frozen)
    REQUIRE (late >= early * 0.25);   // and sustains (modulation interpolation loses only HF)
}

TEST_CASE ("FDN processing does not allocate", "[fdn][realtime]")
{
    auto fdn = makeFdn (32, DecaySpec {}, 6.0);
    zygote::test::ScopedAllocationCounter counter;
    double l = 0.0, r = 0.0;
    for (int i = 0; i < 48000; ++i)
        fdn.process (i == 0 ? 1.0 : 0.0, 0.0, l, r);
    fdn.setDecay (DecaySpec { 3.0, 2.0, 1.0, 200.0, 6000.0 });
    REQUIRE (counter.allocations() == 0);
}


//==================================================================================================
namespace
{
std::vector<double> impulseResponse (FeedbackDelayNetwork& fdn, double seconds)
{
    const auto n = (std::size_t) (seconds * kFs);
    std::vector<double> h (n);
    for (std::size_t i = 0; i < n; ++i)
    {
        double l = 0.0, r = 0.0;
        fdn.process (i == 0 ? 1.0 : 0.0, i == 0 ? 1.0 : 0.0, l, r);
        h[i] = l + r;
    }
    return h;
}

/** Decay time in a narrow band around `centre` (two band-pass biquads of quality q): close to the
    T60 at that frequency (octave bands mix the slower edges into the late decay). */
double narrowT30 (const std::vector<double>& h, double centre, double q)
{
    Biquad a, b;
    a.setCoefficients (designBiquad (FilterType::BandPass, centre, q, 0.0, kFs));
    b.setCoefficients (designBiquad (FilterType::BandPass, centre, q, 0.0, kFs));
    std::vector<double> y (h.size());
    for (std::size_t i = 0; i < h.size(); ++i)
        y[i] = b.process (a.process (h[i]));
    return t30 (y, kFs);
}

/** Reverberation time of every line at `freqHz` from its per-pass gain (design check). */
std::vector<double> lineT60 (const FeedbackDelayNetwork& fdn, int lines, double freqHz)
{
    std::vector<double> t;
    for (int i = 0; i < lines; ++i)
        t.push_back (-60.0 * fdn.getDelayLength (i) / (kFs * fdn.lineLoopGainDb (i, freqHz)));
    return t;
}
} // namespace

TEST_CASE ("Graphic decay EQ multiplies T60 at its band centres, not the level", "[fdn][decayeq]")
{
    DecaySpec d;
    d.t60Low = d.t60Mid = d.t60High = 2.0;
    d.graphicScale = { 1.0, 1.0, 1.0, 2.0, 1.0, 1.0, 0.5, 1.0, 1.0, 1.0 }; // 250 Hz x2, 2 kHz x0.5
    auto fdn = makeFdn (16, d);
    REQUIRE (fdn.maxLoopGain() < 1.0);
    // Design: every line has the target T60 at the centres (attenuation proportional to m_i).
    for (auto [f, target] : { std::pair { 63.0, 2.0 }, { 250.0, 4.0 }, { 1000.0, 2.0 }, { 2000.0, 1.0 }, { 8000.0, 2.0 } })
        for (double t : lineT60 (fdn, 16, f))
        {
            INFO (f << " Hz: line T60 " << t);
            REQUIRE_THAT (t, Catch::Matchers::WithinRel (target, 0.03));
        }
    // Rendered: narrow-band decay of the network output.
    const auto h = impulseResponse (fdn, 9.0);
    const double t250 = narrowT30 (h, 250.0, 10.0), t2k = narrowT30 (h, 2000.0, 10.0), t8k = narrowT30 (h, 8000.0, 10.0);
    INFO ("narrow-band T30: 250 Hz " << t250 << ", 2 kHz " << t2k << ", 8 kHz " << t8k);
    REQUIRE_THAT (t250, Catch::Matchers::WithinRel (4.0, 0.15));
    REQUIRE_THAT (t2k, Catch::Matchers::WithinRel (1.0, 0.10));
    REQUIRE_THAT (t8k, Catch::Matchers::WithinRel (2.0, 0.10));
}

TEST_CASE ("Parametric decay band shortens only its region", "[fdn][decayeq]")
{
    DecaySpec d;
    d.t60Low = d.t60Mid = d.t60High = 3.0;
    d.bands[0] = { true, 1000.0, 2.0, 0.3 }; // T60 x0.3 at 1 kHz
    auto fdn = makeFdn (16, d);
    for (double t : lineT60 (fdn, 16, 1000.0))
        REQUIRE_THAT (t, Catch::Matchers::WithinRel (0.9, 0.03));
    for (double t : lineT60 (fdn, 16, 125.0))
        REQUIRE_THAT (t, Catch::Matchers::WithinRel (3.0, 0.03));
    const auto h = impulseResponse (fdn, 9.0);
    const double t1k = narrowT30 (h, 1000.0, 10.0), t8k = narrowT30 (h, 8000.0, 10.0);
    INFO ("narrow-band T30: 1 kHz " << t1k << ", 8 kHz " << t8k);
    REQUIRE_THAT (t1k, Catch::Matchers::WithinRel (0.9, 0.15));
    REQUIRE_THAT (t8k, Catch::Matchers::WithinRel (3.0, 0.10));
}

TEST_CASE ("Decay EQ boosts never break contractivity; setDecay and process do not allocate", "[fdn][decayeq][stability][realtime]")
{
    DecaySpec d;
    d.t60Low = d.t60Mid = d.t60High = 30.0;
    d.graphicScale.fill (4.0);
    d.bands[0] = { true, 300.0, 0.7, 4.0 };
    d.bands[1] = { true, 5000.0, 6.0, 4.0 };
    auto fdn = makeFdn (16, d);
    REQUIRE (fdn.maxLoopGain() <= 0.9995 + 1.0e-12);
    double early = 0.0, late = 0.0;
    for (int i = 0; i < (int) (12.0 * kFs); ++i)
    {
        double l = 0.0, r = 0.0;
        fdn.process (i == 0 ? 1.0 : 0.0, 0.0, l, r);
        REQUIRE (std::isfinite (l));
        if (i >= (int) (1.0 * kFs) && i < (int) (2.0 * kFs))
            early += l * l;
        if (i >= (int) (11.0 * kFs))
            late += l * l;
    }
    REQUIRE (late <= early); // never growing

    zygote::test::ScopedAllocationCounter counter;
    DecaySpec e = d;
    for (int k = 0; k < 20; ++k)
    {
        e.graphicScale[(std::size_t) (k % 10)] = 0.5 + 0.1 * k;
        e.bands[1].freqHz = 1000.0 + 200.0 * k;
        fdn.setDecay (e);
        double l = 0.0, r = 0.0;
        for (int i = 0; i < 256; ++i)
            fdn.process (0.1, -0.1, l, r);
    }
    REQUIRE (counter.allocations() == 0);
}

TEST_CASE ("v0.5 motion: the rotating feedback matrix is lossless and keeps the decay times", "[fdn][motion]")
{
    // Frozen: the loop is lossless, so the turning matrix must neither add nor remove energy.
    auto frozenDrift = [] (double motion) {
        auto fdn = makeFdn (16, DecaySpec {}, 0.0);
        fdn.setMotion (motion, 3.0);
        Random rng (7u);
        double l = 0.0, r = 0.0;
        for (int i = 0; i < (int) (0.5 * kFs); ++i)
            fdn.process (rng.nextBipolar(), rng.nextBipolar(), l, r);
        fdn.setFreeze (true);
        auto energyOver = [&] (double seconds) {
            double e = 0.0;
            for (int i = 0; i < (int) (seconds * kFs); ++i)
            {
                fdn.process (0.0, 0.0, l, r);
                e += l * l + r * r;
            }
            return e;
        };
        (void) energyOver (0.3); // fade completes
        const double early = energyOver (1.0);
        for (int k = 0; k < 4; ++k)
            (void) energyOver (1.0);
        return 10.0 * std::log10 (energyOver (1.0) / early);
    };
    const double still = frozenDrift (0.0), moving = frozenDrift (1.0);
    INFO ("frozen drift over 5 s: still " << still << " dB, moving " << moving << " dB");
    REQUIRE (moving <= 0.25);                         // never grows
    REQUIRE_THAT (moving - still, WithinAbs (0.0, 0.1)); // the rotation itself loses nothing to speak of

    // Decay: the same T30 with and without motion.
    auto decayWith = [] (double motion) {
        DecaySpec spec;
        spec.t60Low = spec.t60Mid = spec.t60High = 1.5;
        auto fdn = makeFdn (16, spec);
        fdn.setMotion (motion, 2.0);
        const int n = (int) (2.3 * kFs);
        std::vector<double> h ((std::size_t) n);
        for (int i = 0; i < n; ++i)
        {
            double l = 0.0, r = 0.0;
            fdn.process (i == 0 ? 1.0 : 0.0, 0.0, l, r);
            h[(std::size_t) i] = l + r;
        }
        return t30 (h, kFs);
    };
    REQUIRE_THAT (decayWith (1.0), WithinAbs (decayWith (0.0), 0.03 * 1.5));

    // Motion 0 is the network of v0.4, sample for sample.
    auto render = [] (bool callSetMotion) {
        auto fdn = makeFdn (16, DecaySpec {}, 2.0);
        if (callSetMotion)
            fdn.setMotion (0.0, 1.0);
        std::vector<double> out;
        for (int i = 0; i < 4096; ++i)
        {
            double l = 0.0, r = 0.0;
            fdn.process (i == 0 ? 1.0 : 0.0, 0.0, l, r);
            out.push_back (l);
        }
        return out;
    };
    REQUIRE (render (true) == render (false));
}
