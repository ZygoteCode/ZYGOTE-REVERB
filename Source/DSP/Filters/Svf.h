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
    /** The first setting applies at once; later ones glide sample by sample (time constant 10 ms,
        v0.5): a jump of the cutoff was a step in the output. The filter is passive at every point of
        the way (0 <= G < 1). */
    void setCutoff (double cutoffHz, double sampleRate) noexcept
    {
        const double f = std::clamp (cutoffHz, 1.0, 0.49 * sampleRate);
        const double g = std::tan (kPi * f / sampleRate);
        target = g / (1.0 + g);
        if (! tuned)
        {
            G = target;
            tuned = true;
        }
        glide = 1.0 - std::exp (-1.0 / (0.010 * sampleRate));
    }

    void reset() noexcept
    {
        s = 0.0;
        G = target; // a reset filter starts from silence: nothing to glide
    }

    /** Returns the low-pass output; high-pass = x - lp. */
    double process (double x) noexcept
    {
        if (G != target)
            G = std::abs (target - G) < 1.0e-12 ? target : G + glide * (target - G);
        const double v = (x - s) * G;
        const double lp = v + s;
        s = lp + v;
        return lp;
    }

private:
    double G = 0.0, s = 0.0, target = 0.0, glide = 0.0;
    bool tuned = false;
};

} // namespace zygote::reverb
