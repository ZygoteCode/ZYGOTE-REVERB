#pragma once

#include "DSP/Core/MathUtils.h"

namespace zygote::reverb
{
/** Trapezoidal (TPT / zero-delay-feedback) state-variable filter after A. Simper and V. Zavalishin.
    g = tan(pi f / fs), k = 1/Q. One update gives low-pass, band-pass and high-pass outputs with the
    exact identity lp + k bp + hp = x. Coefficients may change every sample without the transient
    blow-ups of direct forms, which is why every modulated filter (feedback EQs under automation,
    modulation-dependent damping) uses this structure. */
class Svf
{
public:
    struct Out
    {
        double lp, bp, hp;
    };

    void setParameters (double cutoffHz, double q, double sampleRate) noexcept
    {
        const double f = std::clamp (cutoffHz, 1.0, 0.49 * sampleRate);
        g = std::tan (kPi * f / sampleRate);
        k = 1.0 / std::max (q, 1.0e-3);
        a1 = 1.0 / (1.0 + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }

    void reset() noexcept { ic1 = ic2 = 0.0; }

    Out process (double v0) noexcept
    {
        const double v3 = v0 - ic2;
        const double v1 = a1 * ic1 + a2 * v3;
        const double v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0 * v1 - ic1;
        ic2 = 2.0 * v2 - ic2;
        return { v2, v1, v0 - k * v1 - v2 };
    }

    [[nodiscard]] double damping() const noexcept { return k; }

private:
    double g = 0.0, k = 1.0, a1 = 0.0, a2 = 0.0, a3 = 0.0;
    double ic1 = 0.0, ic2 = 0.0;
};

/** First-order TPT low-pass / high-pass pair (one state): lp + hp = x exactly. */
class OnePoleTpt
{
public:
    void setCutoff (double cutoffHz, double sampleRate) noexcept
    {
        const double f = std::clamp (cutoffHz, 1.0, 0.49 * sampleRate);
        const double g = std::tan (kPi * f / sampleRate);
        G = g / (1.0 + g);
    }

    void reset() noexcept { s = 0.0; }

    /** Returns the low-pass output; high-pass = x - lp. */
    double process (double x) noexcept
    {
        const double v = (x - s) * G;
        const double lp = v + s;
        s = lp + v;
        return lp;
    }

private:
    double G = 0.0, s = 0.0;
};

} // namespace zygote::reverb
