#pragma once

#include "DSP/Core/MathUtils.h"

#include <array>
#include <complex>

namespace zygote::reverb
{
/** Filter types of a parametric EQ band (docs/EQ.md section 2). */
enum class EqBandType : int
{
    Bell = 0,
    LowShelf,
    HighShelf,
    LowCut12,  // 2nd-order high-pass, Q = resonance (0.707 = Butterworth)
    LowCut24,  // 4th-order high-pass (Butterworth stages; resonance on the high-Q stage)
    HighCut12, // 2nd-order low-pass
    HighCut24, // 4th-order low-pass
    Notch,
    BandPass,  // 0 dB at the centre frequency, Q sets the width
    Tilt,      // +gain/2 above the pivot, -gain/2 below (high shelf with a broadband trim)
    Count
};

/** Which signal a band (or a graphic EQ) processes. Mid/Side use M = (L+R)/2, S = (L-R)/2: an EQ
    on S only leaves the mono sum L + R = 2M unchanged. */
enum class EqStereoMode : int
{
    Stereo = 0, // same filter on L and R
    Mid,
    Side,
    Left,
    Right,
    Count
};

/** Coefficients of one trapezoidal (TPT) state-variable filter stage with output mixing
    y = m0 v0 + m1 v1 + m2 v2 (v0 input, v1 band-pass, v2 low-pass), after A. Simper,
    "Linear Trapezoidal Integrated SVF" (Cytomic, 2013). The analog prototypes are identical to the
    RBJ cookbook's and both are bilinear with pre-warping at the centre frequency, so the bell and
    shelves match the RBJ biquads exactly (verified by tests), while the structure stays well
    behaved when coefficients change every few samples. */
struct SvfCoefficients
{
    double g = 0.0, k = 1.0, a1 = 1.0, a2 = 0.0, a3 = 0.0;
    double m0 = 1.0, m1 = 0.0, m2 = 0.0;

    /** Frequency response at normalised angular frequency w (rad/sample). */
    [[nodiscard]] std::complex<double> response (double w) const noexcept { return responseAtTan (std::tan (0.5 * w)); }

    /** Same, from t = tan(w/2) (lets callers evaluate many stages on one frequency grid). */
    [[nodiscard]] std::complex<double> responseAtTan (double t) const noexcept
    {
        const std::complex<double> s (0.0, t / g); // bilinear: s = j tan(w/2) / g
        const std::complex<double> d = s * s + k * s + 1.0;
        return m0 + m1 * s / d + m2 / d;
    }
};

/** Single-stage designs (q = Q of the stage, gainDb where relevant). */
SvfCoefficients svfBell (double freqHz, double q, double gainDb, double sampleRate) noexcept;
SvfCoefficients svfLowShelf (double freqHz, double q, double gainDb, double sampleRate) noexcept;
SvfCoefficients svfHighShelf (double freqHz, double q, double gainDb, double sampleRate) noexcept;
SvfCoefficients svfHighPass (double freqHz, double q, double sampleRate) noexcept;
SvfCoefficients svfLowPass (double freqHz, double q, double sampleRate) noexcept;
SvfCoefficients svfNotch (double freqHz, double q, double sampleRate) noexcept;
SvfCoefficients svfBandPass (double freqHz, double q, double sampleRate) noexcept;
SvfCoefficients svfTilt (double freqHz, double q, double gainDb, double sampleRate) noexcept;

/** State of one SVF stage. */
struct SvfState
{
    double ic1 = 0.0, ic2 = 0.0;

    double process (const SvfCoefficients& c, double v0) noexcept
    {
        const double v3 = v0 - ic2;
        const double v1 = c.a1 * ic1 + c.a2 * v3;
        const double v2 = ic2 + c.a2 * ic1 + c.a3 * v3;
        ic1 = 2.0 * v1 - ic1;
        ic2 = 2.0 * v2 - ic2;
        return c.m0 * v0 + c.m1 * v1 + c.m2 * v2;
    }

    void reset() noexcept { ic1 = ic2 = 0.0; }
};

/** A complete band: one or two SVF stages (two for the 24 dB/octave cuts). */
struct EqBandDesign
{
    std::array<SvfCoefficients, 2> stage {};
    int stages = 1;

    [[nodiscard]] std::complex<double> response (double w) const noexcept
    {
        std::complex<double> h = stage[0].response (w);
        if (stages > 1)
            h *= stage[1].response (w);
        return h;
    }
};

/** Designs a band of `type` (frequency is clamped to [10 Hz, 0.45 fs], Q to [0.1, 40]). */
EqBandDesign designEqBand (EqBandType type, double freqHz, double q, double gainDb, double sampleRate) noexcept;

/** True for the types whose gain parameter has an effect. */
[[nodiscard]] constexpr bool eqTypeUsesGain (EqBandType t) noexcept
{
    return t == EqBandType::Bell || t == EqBandType::LowShelf || t == EqBandType::HighShelf || t == EqBandType::Tilt;
}

} // namespace zygote::reverb
