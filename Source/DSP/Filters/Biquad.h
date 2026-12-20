#pragma once

#include "DSP/Core/MathUtils.h"

#include <complex>

namespace zygote::reverb
{
/** Normalised second-order section coefficients: H(z) = (b0 + b1 z^-1 + b2 z^-2) / (1 + a1 z^-1 + a2 z^-2). */
struct BiquadCoefficients
{
    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;

    /** Complex response at normalised angular frequency w = 2 pi f / fs. */
    [[nodiscard]] std::complex<double> response (double w) const noexcept
    {
        const std::complex<double> z1 = std::polar (1.0, -w), z2 = z1 * z1;
        return (b0 + b1 * z1 + b2 * z2) / (1.0 + a1 * z1 + a2 * z2);
    }

    [[nodiscard]] double magnitudeDb (double frequencyHz, double sampleRate) const noexcept
    {
        return amplitudeToDb (std::abs (response (kTwoPi * frequencyHz / sampleRate)));
    }

    /** Both poles strictly inside the unit circle (Jury conditions for a monic quadratic). */
    [[nodiscard]] bool isStable() const noexcept { return std::abs (a2) < 1.0 && std::abs (a1) < 1.0 + a2; }
};

enum class FilterType
{
    LowPass,
    HighPass,
    BandPass,  // constant 0 dB peak gain
    Notch,
    AllPass,
    Peak,      // bell
    LowShelf,
    HighShelf,
};

/** Second-order designs from R. Bristow-Johnson's "Audio EQ Cookbook" (bilinear transform with
    frequency pre-warping): w0 = 2 pi f0 / fs, alpha = sin(w0) / (2Q), A = 10^(gain/40). The shelves
    use the Q form of alpha; Q = 1/sqrt(2) gives the steepest shelf without overshoot (S = 1).
    The cookbook's cramping of bell responses near Nyquist is accepted for decay and tone filters,
    which are applied far below it at 44.1 kHz and above (docs/MATHEMATICAL_MODEL.md section 3). */
[[nodiscard]] inline BiquadCoefficients designBiquad (FilterType type, double f0, double q, double gainDb,
                                                     double sampleRate) noexcept
{
    const double f = std::clamp (f0, 1.0, 0.4999 * sampleRate);
    const double w0 = kTwoPi * f / sampleRate;
    const double c = std::cos (w0), s = std::sin (w0);
    const double alpha = s / (2.0 * std::max (q, 1.0e-3));
    const double A = std::pow (10.0, gainDb / 40.0);
    const double sqA2alpha = 2.0 * std::sqrt (A) * alpha;

    double b0 = 1, b1 = 0, b2 = 0, a0 = 1, a1 = 0, a2 = 0;
    switch (type)
    {
        case FilterType::LowPass:
            b0 = (1.0 - c) * 0.5; b1 = 1.0 - c; b2 = b0; a0 = 1.0 + alpha; a1 = -2.0 * c; a2 = 1.0 - alpha;
            break;
        case FilterType::HighPass:
            b0 = (1.0 + c) * 0.5; b1 = -(1.0 + c); b2 = b0; a0 = 1.0 + alpha; a1 = -2.0 * c; a2 = 1.0 - alpha;
            break;
        case FilterType::BandPass:
            b0 = alpha; b1 = 0.0; b2 = -alpha; a0 = 1.0 + alpha; a1 = -2.0 * c; a2 = 1.0 - alpha;
            break;
        case FilterType::Notch:
            b0 = 1.0; b1 = -2.0 * c; b2 = 1.0; a0 = 1.0 + alpha; a1 = -2.0 * c; a2 = 1.0 - alpha;
            break;
        case FilterType::AllPass:
            b0 = 1.0 - alpha; b1 = -2.0 * c; b2 = 1.0 + alpha; a0 = 1.0 + alpha; a1 = -2.0 * c; a2 = 1.0 - alpha;
            break;
        case FilterType::Peak:
            b0 = 1.0 + alpha * A; b1 = -2.0 * c; b2 = 1.0 - alpha * A;
            a0 = 1.0 + alpha / A; a1 = -2.0 * c; a2 = 1.0 - alpha / A;
            break;
        case FilterType::LowShelf:
            b0 = A * ((A + 1.0) - (A - 1.0) * c + sqA2alpha);
            b1 = 2.0 * A * ((A - 1.0) - (A + 1.0) * c);
            b2 = A * ((A + 1.0) - (A - 1.0) * c - sqA2alpha);
            a0 = (A + 1.0) + (A - 1.0) * c + sqA2alpha;
            a1 = -2.0 * ((A - 1.0) + (A + 1.0) * c);
            a2 = (A + 1.0) + (A - 1.0) * c - sqA2alpha;
            break;
        case FilterType::HighShelf:
            b0 = A * ((A + 1.0) + (A - 1.0) * c + sqA2alpha);
            b1 = -2.0 * A * ((A - 1.0) + (A + 1.0) * c);
            b2 = A * ((A + 1.0) + (A - 1.0) * c - sqA2alpha);
            a0 = (A + 1.0) - (A - 1.0) * c + sqA2alpha;
            a1 = 2.0 * ((A - 1.0) - (A + 1.0) * c);
            a2 = (A + 1.0) - (A - 1.0) * c - sqA2alpha;
            break;
    }
    const double inv = 1.0 / a0;
    return { b0 * inv, b1 * inv, b2 * inv, a1 * inv, a2 * inv };
}

/** Transposed direct form II section in double precision (good numerical behaviour for the
    low-frequency, high-Q settings of decay EQs). Coefficients can be replaced between samples;
    for audio-rate modulation use the TPT state-variable filter instead. */
class Biquad
{
public:
    void setCoefficients (const BiquadCoefficients& c) noexcept { k = c; }
    [[nodiscard]] const BiquadCoefficients& coefficients() const noexcept { return k; }
    void reset() noexcept { s1 = s2 = 0.0; }

    double process (double x) noexcept
    {
        const double y = k.b0 * x + s1;
        s1 = k.b1 * x - k.a1 * y + s2;
        s2 = k.b2 * x - k.a2 * y;
        return y;
    }

private:
    BiquadCoefficients k;
    double s1 = 0.0, s2 = 0.0;
};

} // namespace zygote::reverb
