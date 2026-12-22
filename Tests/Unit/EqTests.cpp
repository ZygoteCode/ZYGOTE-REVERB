// EQ primitives (docs/EQ.md): SVF bands against the RBJ cookbook, parametric EQ behaviour, the
// least-squares graphic EQ accuracy, gain bounds, smoothing and real-time safety.
#include "DSP/Core/Fft.h"
#include "DSP/Core/MathUtils.h"
#include "DSP/Core/Random.h"
#include "DSP/Eq/EqBand.h"
#include "DSP/Eq/GraphicEq.h"
#include "DSP/Eq/ParametricEq.h"
#include "DSP/Filters/Biquad.h"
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

double magDb (std::complex<double> h)
{
    return 20.0 * std::log10 (std::abs (h));
}

double wOf (double f, double fs = kFs)
{
    return kTwoPi * f / fs;
}
} // namespace

TEST_CASE ("SVF bands equal the RBJ cookbook biquads", "[eq]")
{
    struct Case
    {
        EqBandType eq;
        FilterType rbj;
        double f, q, g;
    };
    const Case cases[] = {
        { EqBandType::Bell, FilterType::Peak, 1000.0, 1.4, 9.0 },     { EqBandType::Bell, FilterType::Peak, 12000.0, 0.7, -12.0 },
        { EqBandType::LowShelf, FilterType::LowShelf, 200.0, 0.707, 6.0 }, { EqBandType::HighShelf, FilterType::HighShelf, 6000.0, 0.9, -8.0 },
        { EqBandType::LowCut12, FilterType::HighPass, 120.0, 0.707, 0.0 }, { EqBandType::HighCut12, FilterType::LowPass, 9000.0, 2.0, 0.0 },
        { EqBandType::Notch, FilterType::Notch, 3000.0, 4.0, 0.0 },   { EqBandType::BandPass, FilterType::BandPass, 800.0, 2.0, 0.0 },
    };
    for (const auto& c : cases)
    {
        const auto band = designEqBand (c.eq, c.f, c.q, c.g, kFs);
        const auto rbj = designBiquad (c.rbj, c.f, c.q, c.g, kFs);
        for (double f = 20.0; f < 23900.0; f *= 1.07)
        {
            INFO ("type " << (int) c.eq << " at " << f << " Hz");
            const double a = magDb (band.response (wOf (f)));
            const double b = rbj.magnitudeDb (f, kFs);
            if (b > -80.0)
                REQUIRE_THAT (a, WithinAbs (b, 1.0e-6));
        }
    }
}

TEST_CASE ("Matched bands follow their analogue prototype up to 20 kHz", "[eq][matched]")
{
    // Reference: the same RBJ prototypes at a very high sample rate, where the bilinear transform
    // is exact over the audio band.
    constexpr double kFine = 48.0e6;
    const double fs = GENERATE (44100.0, 48000.0, 96000.0, 192000.0);
    struct Limits
    {
        EqBandType type;
        double q, gain, limitDb; // worst error between 20 Hz and 20 kHz where the prototype is above -30 dB
    };
    const Limits kinds[] = {
        { EqBandType::Bell, 0.7, 12.0, 1.1 },      { EqBandType::Bell, 4.0, -12.0, 1.1 },     { EqBandType::LowShelf, 0.707, 9.0, 0.6 },
        { EqBandType::HighShelf, 0.707, 9.0, 1.1 }, { EqBandType::HighShelf, 0.707, -9.0, 1.1 }, { EqBandType::HighCut12, 0.707, 0.0, 1.1 },
        { EqBandType::HighCut24, 0.707, 0.0, 2.0 }, { EqBandType::LowCut12, 0.707, 0.0, 1.2 },  { EqBandType::LowCut24, 0.707, 0.0, 2.2 },
        { EqBandType::Tilt, 0.707, 8.0, 1.0 },      { EqBandType::BandPass, 1.4, 0.0, 1.5 },
    };
    for (const auto& k : kinds)
        for (double f0 : { 20.0, 100.0, 1000.0, 5000.0, 10000.0, 15000.0 })
        {
            const auto band = designEqBand (k.type, f0, k.q, k.gain, fs, EqMatching::Matched);
            const auto ideal = designEqBand (k.type, f0, k.q, k.gain, kFine);
            double worst = 0.0;
            for (double f = 20.0; f < 20000.0; f *= 1.03)
            {
                const double want = magDb (ideal.response (wOf (f, kFine)));
                if (want > -30.0)
                    worst = std::max (worst, std::abs (magDb (band.response (wOf (f, fs))) - want));
            }
            INFO ("type " << (int) k.type << " at " << f0 << " Hz, fs " << fs << ": " << worst << " dB");
            CHECK (worst < k.limitDb);
            for (int s = 0; s < band.stages; ++s)
            {
                CHECK (band.stage[(std::size_t) s].g > 0.0); // both conditions of a stable SVF
                CHECK (band.stage[(std::size_t) s].k > 0.0);
            }
        }

    // Exact at DC and at the centre; a cut is the inverse of the same boost; 0 dB is transparent.
    const auto up = designEqBand (EqBandType::Bell, 9000.0, 1.2, 7.0, fs, EqMatching::Matched);
    const auto down = designEqBand (EqBandType::Bell, 9000.0, 1.2, -7.0, fs, EqMatching::Matched);
    REQUIRE_THAT (magDb (up.response (wOf (9000.0, fs))), WithinAbs (7.0, 1.0e-6));
    REQUIRE_THAT (magDb (up.response (1.0e-6)), WithinAbs (0.0, 1.0e-6));
    for (double f = 30.0; f < 0.49 * fs; f *= 1.2)
        REQUIRE (std::abs (up.response (wOf (f, fs)) * down.response (wOf (f, fs)) - 1.0) < 1.0e-9);
    const auto flat = designEqBand (EqBandType::HighShelf, 3000.0, 0.7, 0.0, fs, EqMatching::Matched);
    REQUIRE (flat.stage[0].m0 == 1.0);
    REQUIRE (flat.stage[0].m1 == 0.0);
    REQUIRE (flat.stage[0].m2 == 0.0);
}

TEST_CASE ("v0.5 cuts of 24 dB per octave follow their prototype within 1 dB", "[eq][matched]")
{
    // The high cut is fitted as one cascade (both numerators together): within 0.6 dB up to 20 kHz,
    // also close to Nyquist at 44.1 kHz (v0.4: 1.6 dB); the low cut is the matched design: 0.9 dB up
    // to a 15 kHz corner. Known limit (docs/EQ.md): a resonant low cut with its corner at 18 kHz and
    // fs 44.1 kHz puts its peak against Nyquist and misses the prototype by up to 1.8 dB.
    constexpr double kFine = 48.0e6;
    const double fs = GENERATE (44100.0, 48000.0, 96000.0, 192000.0);
    for (const auto type : { EqBandType::HighCut24, EqBandType::LowCut24 })
        for (double q : { 0.5, 0.707, 2.0, 6.0 })
            for (double f0 : { 20.0, 100.0, 1000.0, 5000.0, 10000.0, 12500.0, 15000.0, 18000.0 })
            {
                const auto band = designEqBand (type, f0, q, 0.0, fs, EqMatching::MatchedFit);
                const auto ideal = designEqBand (type, f0, q, 0.0, kFine);
                double worst = 0.0;
                for (double f = 20.0; f < 20000.0; f *= 1.01)
                {
                    const double want = magDb (ideal.response (wOf (f, kFine)));
                    if (want > -30.0)
                        worst = std::max (worst, std::abs (magDb (band.response (wOf (f, fs))) - want));
                }
                INFO ("type " << (int) type << " Q " << q << " at " << f0 << " Hz, fs " << fs << ": " << worst << " dB");
                const bool nearNyquist = type == EqBandType::LowCut24 && f0 > 0.36 * fs;
                CHECK (worst < (type == EqBandType::HighCut24 ? 0.6 : nearNyquist ? 1.8 : 0.9));
                for (int s = 0; s < band.stages; ++s)
                {
                    CHECK (band.stage[(std::size_t) s].g > 0.0);
                    CHECK (band.stage[(std::size_t) s].k > 0.0);
                }
            }
}

TEST_CASE ("Cuts, tilt and resonance behave as specified", "[eq]")
{
    // 4th-order Butterworth cuts: -3 dB at the corner, 24 dB/octave far from it.
    const auto lc = designEqBand (EqBandType::LowCut24, 1000.0, 0.70710678, 0.0, kFs);
    REQUIRE_THAT (magDb (lc.response (wOf (1000.0))), WithinAbs (-3.0103, 0.01));
    REQUIRE_THAT (magDb (lc.response (wOf (125.0))) - magDb (lc.response (wOf (250.0))), WithinAbs (-24.0, 0.3));
    const auto hc = designEqBand (EqBandType::HighCut24, 2000.0, 0.70710678, 0.0, kFs);
    REQUIRE_THAT (magDb (hc.response (wOf (2000.0))), WithinAbs (-3.0103, 0.01));
    // Resonance raises the corner.
    const auto res = designEqBand (EqBandType::LowCut12, 1000.0, 4.0, 0.0, kFs);
    REQUIRE (magDb (res.response (wOf (1000.0))) > 11.0);
    // Tilt: -g/2 at the bottom, +g/2 at the top.
    const auto tilt = designEqBand (EqBandType::Tilt, 1000.0, 0.70710678, 8.0, kFs);
    REQUIRE_THAT (magDb (tilt.response (wOf (20.0))), WithinAbs (-4.0, 0.05));
    REQUIRE_THAT (magDb (tilt.response (wOf (20000.0))), WithinAbs (4.0, 0.2));
    REQUIRE (eqTypeUsesGain (EqBandType::Tilt));
    REQUIRE_FALSE (eqTypeUsesGain (EqBandType::Notch));
}

TEST_CASE ("Parametric EQ: impulse response is the designed cascade; Side bands leave mono unchanged", "[eq]")
{
    ParametricEqSettings s;
    s.on = true;
    s.bands[0] = { true, EqBandType::LowCut12, 80.0, 0.0, 0.707, EqStereoMode::Stereo };
    s.bands[1] = { true, EqBandType::Bell, 400.0, -6.0, 1.2, EqStereoMode::Stereo };
    s.bands[2] = { true, EqBandType::HighShelf, 8000.0, 4.0, 0.707, EqStereoMode::Stereo };
    s.bands[5] = { true, EqBandType::Bell, 3000.0, 12.0, 2.0, EqStereoMode::Side };
    ParametricEq eq;
    eq.prepare (kFs);
    eq.setSettings (s);
    eq.reset();
    const int n = 8192;
    std::vector<float> h ((std::size_t) n);
    for (int i = 0; i < n; ++i)
    {
        double l = (i == 0) ? 1.0 : 0.0, r = l; // mono: the Side band must do nothing
        eq.process (l, r);
        REQUIRE (std::abs (l - r) < 1.0e-12);
        h[(std::size_t) i] = (float) l;
    }
    RealFft<float> fft;
    fft.prepare (13);
    std::vector<std::complex<float>> H ((std::size_t) (n / 2 + 1));
    fft.forward (h.data(), H.data());
    double worst = 0.0;
    for (int k = 4; k < n / 2; k += 7)
    {
        const double f = k * kFs / n;
        const auto expect = ParametricEq::responseOf (s, f, kFs);
        worst = std::max (worst, std::abs (magDb (H[(std::size_t) k]) - magDb (expect[0][0] + expect[0][1])));
    }
    REQUIRE (worst < 0.05);

    // Gain bound: the Side boost counts (+12 dB at 3 kHz on S only): >= the true peak.
    REQUIRE (eq.maxGain() >= dbToAmplitude (12.0) * 0.999);
    // Mid/Side matrix: singular values are |H_M| and |H_S|.
    const auto mid = bandMatrix (std::complex<double> (2.0, 0.0), EqStereoMode::Mid);
    REQUIRE_THAT (largestSingularValue (mid), WithinAbs (2.0, 1.0e-12));
}

TEST_CASE ("Parametric EQ automation is click-free and allocation-free", "[eq][realtime]")
{
    ParametricEq eq;
    eq.prepare (kFs);
    ParametricEqSettings s;
    s.on = true;
    s.bands[0] = { true, EqBandType::Bell, 1000.0, 0.0, 1.0, EqStereoMode::Stereo };
    eq.setSettings (s);
    eq.reset();
    zygote::test::ScopedAllocationCounter counter;
    double prevL = 0.0, worstStep = 0.0;
    for (int i = 0; i < 96000; ++i)
    {
        if (i % 4800 == 0)
        {
            // Large jumps of every parameter, type and stereo-mode changes, enable toggles.
            const int k = i / 4800;
            s.bands[0].gainDb = (k % 2) ? 15.0 : -15.0;
            s.bands[0].freqHz = (k % 3) ? 300.0 : 6000.0;
            s.bands[1] = { k % 4 != 0, (k % 5) ? EqBandType::LowCut24 : EqBandType::Notch, 150.0, 0.0, 2.0,
                           (k % 6) ? EqStereoMode::Stereo : EqStereoMode::Mid };
            eq.setSettings (s);
        }
        const double x = 0.5 * std::sin (kTwoPi * 220.0 * i / kFs);
        double l = x, r = x;
        eq.process (l, r);
        if (i > 0)
            worstStep = std::max (worstStep, std::abs (l - prevL));
        prevL = l;
    }
    REQUIRE (counter.allocations() == 0);
    // A 220 Hz sine at 0.5 changes by at most ~0.0144 per sample; gain up to +15 dB (x5.6)
    // and filter transients must stay of that order, not jump.
    REQUIRE (worstStep < 0.2);
}

TEST_CASE ("Graphic EQ hits the slider gains at the band centres", "[eq][graphic]")
{
    const double fs = GENERATE (44100.0, 48000.0, 96000.0, 192000.0);
    const int bands = GENERATE (10, 15, 31);
    GraphicEq eq;
    eq.prepare (fs);
    Random rng (17u);
    double worst = 0.0, worstBetween = 0.0;
    for (int trial = 0; trial < 12; ++trial)
    {
        GraphicEqSettings s;
        s.bands = bands;
        s.rangeDb = 12.0;
        for (int i = 0; i < GraphicEq::kSlots; ++i)
            s.sliders[(std::size_t) i] = trial == 0 ? 1.0 : trial == 1 ? ((i % 2) ? -1.0 : 1.0) : rng.nextBipolar();
        eq.setSettings (s);
        int previous = -1;
        for (int i = 0; i < GraphicEq::kSlots; ++i)
            if (GraphicEq::slotUsed (bands, i))
            {
                const double f = GraphicEq::isoCentres()[(std::size_t) i];
                worst = std::max (worst, std::abs (magDb (eq.response (f)) - 12.0 * s.sliders[(std::size_t) i]));
                if (previous >= 0)
                {
                    // Between two centres the curve follows the mean of their sliders (no ripple).
                    const double fm = std::sqrt (f * GraphicEq::isoCentres()[(std::size_t) previous]);
                    const double expect = 6.0 * (s.sliders[(std::size_t) i] + s.sliders[(std::size_t) previous]);
                    worstBetween = std::max (worstBetween, std::abs (magDb (eq.response (fm)) - expect));
                }
                previous = i;
            }
        REQUIRE (eq.maxGain() >= std::abs (eq.response (1000.0)) * 0.999);
    }
    INFO (bands << " bands at " << fs << " Hz: worst error " << worst << " dB at the centres, " << worstBetween << " dB between them");
    REQUIRE (worst < 1.0);
    REQUIRE (worstBetween < 1.25);
}

TEST_CASE ("Fine graphic EQ (v0.5) hits +-18 dB sliders at the centres and between them", "[eq][graphic]")
{
    // Bells at the centres and at their midpoints: alternating +-18 dB sliders (36 dB steps), steps
    // from -18 to +18 and random settings within 0.5 dB at the centres and the midpoints (the v0.4
    // design: up to 2.9 dB), and no more than 2.3 dB of ripple beyond the two sliders between them.
    const double fs = GENERATE (44100.0, 48000.0, 96000.0, 192000.0);
    const int bands = GENERATE (10, 15, 31);
    GraphicEq eq;
    eq.prepare (fs);
    Random rng (23u);
    double worst = 0.0, worstBetween = 0.0, ripple = 0.0;
    for (int trial = 0; trial < 16; ++trial)
    {
        GraphicEqSettings s;
        s.bands = bands;
        s.rangeDb = 18.0;
        s.fine = true;
        for (int i = 0; i < GraphicEq::kSlots; ++i)
            s.sliders[(std::size_t) i] = trial == 0 ? 1.0 : trial == 1 ? ((i % 2) ? -1.0 : 1.0) : trial == 2 ? (i < 15 ? -1.0 : 1.0) : rng.nextBipolar();
        eq.setSettings (s);
        int previous = -1;
        for (int i = 0; i < GraphicEq::kSlots; ++i)
            if (GraphicEq::slotUsed (bands, i))
            {
                const double f = GraphicEq::isoCentres()[(std::size_t) i];
                worst = std::max (worst, std::abs (magDb (eq.response (f)) - 18.0 * s.sliders[(std::size_t) i]));
                if (previous >= 0)
                {
                    const double f0 = GraphicEq::isoCentres()[(std::size_t) previous];
                    const double a = 18.0 * s.sliders[(std::size_t) previous], b = 18.0 * s.sliders[(std::size_t) i];
                    worstBetween = std::max (worstBetween, std::abs (magDb (eq.response (std::sqrt (f * f0))) - 0.5 * (a + b)));
                    for (int k = 1; k < 16; ++k)
                    {
                        const double y = magDb (eq.response (f0 * std::pow (f / f0, k / 16.0)));
                        ripple = std::max ({ ripple, y - std::max (a, b), std::min (a, b) - y });
                    }
                }
                previous = i;
            }
        REQUIRE (eq.maxGain() >= std::abs (eq.response (1000.0)) * 0.999);
    }
    INFO (bands << " bands at " << fs << " Hz: worst error " << worst << " dB at the centres, " << worstBetween << " dB between them, ripple "
                << ripple << " dB");
    REQUIRE (worst < 0.5);
    REQUIRE (worstBetween < 0.5);
    REQUIRE (ripple < 2.3);
}

TEST_CASE ("Graphic EQ keeps working after its stereo mode or size changes while running", "[eq][graphic]")
{
    GraphicEq eq;
    eq.prepare (kFs);
    GraphicEqSettings s;
    s.bands = 10;
    s.sliders.fill (0.5); // +6 dB everywhere
    eq.setSettings (s);
    eq.reset();
    double phase = 0.0;
    auto levels = [&] (double side) { // last 20 ms of 200 ms: peak of L + R and of L - R
        double mid = 0.0, diff = 0.0;
        for (int i = 0; i < 9600; ++i)
        {
            const double x = 0.1 * std::sin (phase);
            phase += kTwoPi * 1000.0 / kFs;
            double l = x + side * x, r = x - side * x;
            eq.process (l, r);
            if (i > 8600)
            {
                mid = std::max (mid, std::abs (0.5 * (l + r)));
                diff = std::max (diff, std::abs (0.5 * (l - r)));
            }
        }
        return std::pair { 20.0 * std::log10 (mid / 0.1), 20.0 * std::log10 (std::max (diff, 1.0e-9) / 0.1) };
    };
    REQUIRE_THAT (levels (0.5).first, WithinAbs (6.0, 1.0));
    s.stereo = EqStereoMode::Side; // v0.3 stayed silent (bypassed) after this change
    eq.setSettings (s);
    const auto side = levels (1.0);
    REQUIRE_THAT (side.first, WithinAbs (0.0, 0.05));
    REQUIRE_THAT (side.second, WithinAbs (6.0, 1.0));
    s.stereo = EqStereoMode::Stereo; // there and back within the fade
    eq.setSettings (s);
    double l = 0.0, r = 0.0;
    eq.process (l, r);
    s.stereo = EqStereoMode::Side;
    eq.setSettings (s);
    REQUIRE_THAT (levels (1.0).second, WithinAbs (6.0, 1.0));
    s.bands = 0;
    eq.setSettings (s);
    REQUIRE_THAT (levels (1.0).second, WithinAbs (0.0, 1.0e-6));
    s.bands = 31;
    eq.setSettings (s);
    REQUIRE_THAT (levels (1.0).second, WithinAbs (6.0, 1.2));
}

TEST_CASE ("Graphic EQ processes the designed response; changes glide without allocation", "[eq][graphic][realtime]")
{
    GraphicEq eq;
    eq.prepare (kFs);
    GraphicEqSettings s;
    s.bands = 31;
    s.rangeDb = 12.0;
    for (int i = 0; i < GraphicEq::kSlots; ++i)
        s.sliders[(std::size_t) i] = std::sin (0.4 * i);
    eq.setSettings (s);
    eq.reset();
    const int n = 16384;
    std::vector<float> h ((std::size_t) n);
    for (int i = 0; i < n; ++i)
    {
        double l = (i == 0) ? 1.0 : 0.0, r = l;
        eq.process (l, r);
        h[(std::size_t) i] = (float) l;
    }
    RealFft<float> fft;
    fft.prepare (14);
    std::vector<std::complex<float>> H ((std::size_t) (n / 2 + 1));
    fft.forward (h.data(), H.data());
    for (int k = 8; k < n / 2; k += 11)
    {
        const double f = k * kFs / n;
        REQUIRE_THAT (magDb (H[(std::size_t) k]), WithinAbs (magDb (eq.response (f)), 0.05));
    }

    zygote::test::ScopedAllocationCounter counter;
    double l = 0.0, r = 0.0;
    for (int i = 0; i < 48000; ++i)
    {
        if (i == 10000)
            s.sliders[17] = -1.0;
        if (i == 20000)
            s.bands = 10; // size change: fade out, switch, fade in
        if (i == 30000)
            s.stereo = EqStereoMode::Side;
        eq.setSettings (s);
        l = r = 0.1 * std::sin (kTwoPi * 1000.0 * i / kFs);
        eq.process (l, r);
    }
    REQUIRE (counter.allocations() == 0);
    REQUIRE (eq.activeBands() == 10);
}
