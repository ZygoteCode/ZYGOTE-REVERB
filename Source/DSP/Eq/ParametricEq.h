#pragma once

#include "DSP/Core/MathUtils.h"
#include "DSP/Eq/EqBand.h"

#include <array>
#include <cmath>
#include <complex>
#include <limits>

namespace zygote::reverb
{
inline constexpr int kParametricBands = 8;

struct EqBandSettings
{
    bool on = false;
    EqBandType type = EqBandType::Bell;
    double freqHz = 1000.0;
    double gainDb = 0.0;
    double q = 0.70710678118654752440;
    EqStereoMode stereo = EqStereoMode::Stereo;

    [[nodiscard]] bool operator== (const EqBandSettings&) const = default;
};

struct ParametricEqSettings
{
    bool on = false;
    std::array<EqBandSettings, kParametricBands> bands {};
    EqMatching matching = EqMatching::Bilinear;

    [[nodiscard]] bool operator== (const ParametricEqSettings&) const = default;
};

/** 2x2 transfer matrix (L/R basis) of a stereo EQ at one frequency. */
using StereoResponse = std::array<std::array<std::complex<double>, 2>, 2>;

/** Largest singular value of a 2x2 complex matrix (the gain bound of a two-channel system). */
double largestSingularValue (const StereoResponse& h) noexcept;

/** Matrix of one band of response h processing `mode` (identity elsewhere). */
StereoResponse bandMatrix (std::complex<double> h, EqStereoMode mode) noexcept;

/** The response of a set of bands: designed once, evaluated at many frequencies. */
class ParametricEqCurve
{
public:
    ParametricEqCurve (const ParametricEqSettings& s, double sampleRate) noexcept;

    /** Response at normalised frequency t = tan(pi f / fs). */
    [[nodiscard]] StereoResponse at (double t) const noexcept;
    /** Its largest singular value: the gain bound at that frequency. */
    [[nodiscard]] double gainAt (double t) const noexcept;

    /** Largest value over frequency of weight(t) * gainAt(t): a logarithmic grid, then a climb from
        its best point and from the poles of every band, whose peaks can be much narrower than the
        grid. Infinite if the curve is not finite somewhere: no feedback is allowed then. */
    template <typename Weight>
    [[nodiscard]] double peak (Weight&& weight) const noexcept
    {
        constexpr int kPoints = 80;
        const double lo = std::log (10.0), step = (std::log (0.4999 * fs) - lo) / (kPoints - 1), hi = lo + step * (kPoints - 1);
        auto valueAt = [&] (double x) {
            const double t = std::tan (kPi * std::exp (std::clamp (x, lo, hi)) / fs), v = weight (t) * gainAt (t);
            return std::isfinite (v) ? v : std::numeric_limits<double>::infinity();
        };
        double worst = 0.0, best = lo;
        for (int p = 0; p < kPoints; ++p)
            if (const double v = valueAt (lo + step * p); v > worst)
            {
                worst = v;
                best = lo + step * p;
            }
        auto climb = [&] (double x, double h) {
            double v = valueAt (x);
            for (int i = 0; i < 40 && h > 1.0e-4; ++i)
            {
                const double below = valueAt (x - h), above = valueAt (x + h);
                if (below <= v && above <= v)
                {
                    h *= 0.3;
                    continue;
                }
                x += above > below ? h : -h;
                v = std::max (below, above);
            }
            worst = std::max (worst, v);
        };
        climb (best, 0.5 * step);
        for (int i = 0; i < count; ++i)
            for (int st = 0; st < bands[(std::size_t) i].design.stages; ++st)
                climb (bands[(std::size_t) i].resonance[st], bands[(std::size_t) i].width[st]);
        return worst;
    }

private:
    struct Band
    {
        EqBandDesign design;
        EqStereoMode stereo = EqStereoMode::Stereo;
        double resonance[2] {}, width[2] {}; // of each stage: logarithm of the pole frequency, scale of its peak
    };
    std::array<Band, kParametricBands> bands {};
    int count = 0;
    bool leftRight = true, midSide = true; // every band is diagonal in that basis
    double fs = 48000.0;
};

/** Parametric EQ with 8 independent bands (type, frequency, gain, Q, stereo mode, enable).
    Frequency, gain and Q are smoothed (20 ms, coefficients recomputed every 16 samples on the TPT
    SVF and, since v0.5, interpolated sample by sample in between: no steps); enabling, disabling and changing a band's type or stereo mode
    crossfade the band in and out (20 ms), so automation never clicks. Bands of mode Mid/Side work
    on M = (L+R)/2, S = (L-R)/2. No allocation. */
class ParametricEq
{
public:
    void prepare (double sampleRate) noexcept;
    void reset() noexcept;
    void setSettings (const ParametricEqSettings& s) noexcept;

    /** Any number of samples in place. Once every band has settled, the active bands run together
        as one vectorised cascade (SvfCascade). */
    void process (double* l, double* r, int n) noexcept;
    void process (double& l, double& r) noexcept
    {
        if (active)
            process (&l, &r, 1);
    }

    /** True while any band is on or fading (otherwise process() is a no-op). */
    [[nodiscard]] bool isActive() const noexcept { return active; }

    /** Response of the target settings at `freqHz` (for displays). */
    [[nodiscard]] StereoResponse response (double freqHz) const noexcept;
    /** Largest gain over frequency of the target settings (cached; for the stability analysis). */
    [[nodiscard]] double maxGain() const noexcept
    {
        if (maxGainStale) // computed when it is asked for: some equalisers never are
            cachedMaxGain = maxGainOf (settings, fs);
        maxGainStale = false;
        return cachedMaxGain;
    }

    /** Response of settings `s` at `freqHz` without an instance (displays, tests). */
    static StereoResponse responseOf (const ParametricEqSettings& s, double freqHz, double sampleRate) noexcept;
    static double maxGainOf (const ParametricEqSettings& s, double sampleRate) noexcept;

private:
    struct Band
    {
        EqBandSettings target;
        EqBandType type = EqBandType::Bell;
        EqStereoMode stereo = EqStereoMode::Stereo;
        double logF = 0.0, gain = 0.0, logQ = 0.0, gainSpeed = 0.0; // gainSpeed: dB per control period (v0.5)
        double mix = 0.0, mixTarget = 0.0;
        bool smoothing = false;
        EqBandDesign design;
        EqBandDesign from;          // v0.5: design at the start of the control period while gliding ...
        bool interpolating = false; // ... and the coefficients move to `design` sample by sample
        // The fitted 24 dB/octave high cut is worked out once per change, for the target. On the way
        // the band runs the plain matched pair plus the difference of the output gains (the poles are
        // the same), which glides along.
        double fit[2][3] {}, fitTarget[2][3] {};
    };
    struct Run // neighbouring bands processed together, in left/right or in mid/side
    {
        int firstStage = 0, stages = 0;
        bool midSide = false;
        std::array<int, 2 * kParametricBands> used {}; // the stages that do something, in order
        int numUsed = 0;
    };

    void redesign (Band& b) noexcept;
    void aimFit (Band& b) noexcept;
    [[nodiscard]] bool isFitted (const Band& b) const noexcept { return settings.matching == EqMatching::MatchedFit && b.type == EqBandType::HighCut24; }
    void updateControl() noexcept;
    void clearState (int band) noexcept;
    void loadBand (int band) noexcept;
    void settle() noexcept;

    double fs = 48000.0;
    ParametricEqSettings settings;
    std::array<Band, kParametricBands> bands {};
    double aControl = 0.0, mixStep = 0.0, gainW = 0.0, gainDecay = 0.0;
    SvfCascade cascade {}; // band i: stages 2 i and 2 i + 1; channels left/right or mid/side
    std::array<Run, kParametricBands> runs {};
    int numRuns = 0;
    int counter = 0;
    bool active = false, settled = false;
    mutable double cachedMaxGain = 1.0; // (audio thread, like everything here)
    mutable bool maxGainStale = true;
};

} // namespace zygote::reverb
