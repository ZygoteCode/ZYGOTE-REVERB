#pragma once

#include "DSP/Core/MathUtils.h"
#include "DSP/Core/VectorKernels.h"
#include "DSP/Filters/Biquad.h"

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
        if (g <= 0.0)
            return m0; // a plain wire (a band at 0 dB)
        const std::complex<double> s (0.0, t / g); // bilinear: s = j tan(w/2) / g
        const std::complex<double> d = s * s + k * s + 1.0;
        return m0 + m1 * s / d + m2 / d;
    }

    /** Squared magnitude of the same response, in real arithmetic. */
    [[nodiscard]] double powerAtTan (double t) const noexcept
    {
        if (g <= 0.0)
            return m0 * m0;
        const double x = t / g, u = 1.0 - x * x, v = k * x;
        const double re = m0 * u + m2, im = (m0 * k + m1) * x;
        return (re * re + im * im) / (u * u + v * v);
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

/** Writes one stage of a two-channel cascade (coefficients only, the state stays). */
inline void setCascadeStage (SvfCascade& cascade, int stage, int channel, const SvfCoefficients& c) noexcept
{
    cascade.a1[stage][channel] = c.a1;
    cascade.a2[stage][channel] = c.a2;
    cascade.a3[stage][channel] = c.a3;
    cascade.m0[stage][channel] = c.m0;
    cascade.m1[stage][channel] = c.m1;
    cascade.m2[stage][channel] = c.m2;
}

/** One sample through one stage and channel of a cascade (same arithmetic as the kernel). */
inline double processCascadeStage (SvfCascade& c, int s, int channel, double v0) noexcept
{
    double& ic1 = c.ic1[s][channel];
    double& ic2 = c.ic2[s][channel];
    const double v3 = v0 - ic2;
    const double v1 = c.a1[s][channel] * ic1 + c.a2[s][channel] * v3;
    const double v2 = ic2 + c.a2[s][channel] * ic1 + c.a3[s][channel] * v3;
    ic1 = 2.0 * v1 - ic1;
    ic2 = 2.0 * v2 - ic2;
    return c.m0[s][channel] * v0 + c.m1[s][channel] * v1 + c.m2[s][channel] * v2;
}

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

    [[nodiscard]] std::complex<double> response (double w) const noexcept { return responseAtTan (std::tan (0.5 * w)); }
    [[nodiscard]] std::complex<double> responseAtTan (double t) const noexcept // t = tan(w/2)
    {
        std::complex<double> h = stage[0].responseAtTan (t);
        if (stages > 1)
            h *= stage[1].responseAtTan (t);
        return h;
    }
};

/** How a band approximates its analogue prototype (docs/EQ.md section 2).
      Bilinear  the RBJ cookbook's transform (v0.3): exact at the centre frequency, squeezed towards
                Nyquist. At 44.1 kHz a 10 kHz bell is up to 6 dB off by 20 kHz, and a low-pass
                falls to zero at Nyquist instead of at its 12 dB per octave.
      Matched   poles by the matched z-transform, zeros fitted to the prototype's magnitude up to
                Nyquist (M. Vicanek, "Matched Second Order Digital Filters", 2016): bells are exact
                at DC and at the centre, high-passes keep their double zero at DC, the others are a
                least-squares fit of the magnitude. Worst error up to 20 kHz at 44.1 kHz: about
                1 dB, typically 0.5 dB. Cuts are the exact inverse of boosts, as before. Shelves of
                Q > 1 use whichever is closest to the prototype: this fit, matched zeros, or the
                bilinear design (close to Nyquist a resonant shelf may have no stable fit). */
enum class EqMatching : int
{
    Bilinear = 0,
    Matched,
    MatchedFit // v0.5: as Matched, and the high cut of 24 dB/octave fitted as one cascade (within 1 dB)
};

/** Designs a band of `type` (frequency is clamped to [10 Hz, 0.45 fs], Q to [0.1, 40]). */
EqBandDesign designEqBand (EqBandType type, double freqHz, double q, double gainDb, double sampleRate,
                           EqMatching matching = EqMatching::Bilinear) noexcept;

/** The 12 dB per octave Butterworth cuts of the wet buses, as a biquad. */
enum class CutType { LowCut, HighCut };
BiquadCoefficients designCut (CutType type, double freqHz, double sampleRate, EqMatching matching) noexcept;

/** True for the types whose gain parameter has an effect. */
[[nodiscard]] constexpr bool eqTypeUsesGain (EqBandType t) noexcept
{
    return t == EqBandType::Bell || t == EqBandType::LowShelf || t == EqBandType::HighShelf || t == EqBandType::Tilt;
}

} // namespace zygote::reverb
