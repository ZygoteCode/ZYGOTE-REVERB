#pragma once

#include "DSP/Eq/EqBand.h"

#include <array>
#include <complex>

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

/** Parametric EQ with 8 independent bands (type, frequency, gain, Q, stereo mode, enable).
    Frequency, gain and Q are smoothed (20 ms, coefficients recomputed every 16 samples on the TPT
    SVF, which tolerates it); enabling, disabling and changing a band's type or stereo mode
    crossfade the band in and out (20 ms), so automation never clicks. Bands of mode Mid/Side work
    on M = (L+R)/2, S = (L-R)/2. No allocation. */
class ParametricEq
{
public:
    void prepare (double sampleRate) noexcept;
    void reset() noexcept;
    void setSettings (const ParametricEqSettings& s) noexcept;

    void process (double& l, double& r) noexcept;

    /** True while any band is on or fading (otherwise process() is a no-op). */
    [[nodiscard]] bool isActive() const noexcept { return active; }

    /** Response of the target settings at `freqHz` (for displays). */
    [[nodiscard]] StereoResponse response (double freqHz) const noexcept;
    /** Largest gain over frequency of the target settings (cached; for the stability analysis). */
    [[nodiscard]] double maxGain() const noexcept { return cachedMaxGain; }

    /** Response of settings `s` at `freqHz` without an instance (displays, tests). */
    static StereoResponse responseOf (const ParametricEqSettings& s, double freqHz, double sampleRate) noexcept;
    static double maxGainOf (const ParametricEqSettings& s, double sampleRate) noexcept;

private:
    struct Band
    {
        EqBandSettings target;
        EqBandType type = EqBandType::Bell;
        EqStereoMode stereo = EqStereoMode::Stereo;
        double logF = 0.0, gain = 0.0, logQ = 0.0;
        double mix = 0.0, mixTarget = 0.0;
        bool smoothing = false;
        EqBandDesign design;
        SvfState state[2][2]; // [slot][stage]
    };

    void redesign (Band& b) noexcept;
    void updateControl() noexcept;
    double filter (Band& b, int slot, double x) noexcept;

    double fs = 48000.0;
    ParametricEqSettings settings;
    std::array<Band, kParametricBands> bands {};
    double aControl = 0.0, mixStep = 0.0;
    int counter = 0;
    bool active = false;
    double cachedMaxGain = 1.0;
};

} // namespace zygote::reverb
