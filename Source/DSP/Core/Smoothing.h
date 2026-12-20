#pragma once

#include "DSP/Core/MathUtils.h"

namespace zygote::reverb
{
/** One-pole coefficient for time constant tau (seconds): a = exp(-1 / (tau fs)). The step response of
    y[n] = a y[n-1] + (1 - a) u[n] reaches 63.2 % after tau; 10-90 % rise time = tau ln 9.
    tau <= 0 means instantaneous (a = 0). */
[[nodiscard]] inline double onePoleCoefficient (double tauSeconds, double sampleRate) noexcept
{
    if (! (tauSeconds > 0.0) || ! (sampleRate > 0.0))
        return 0.0;
    return std::exp (-1.0 / (tauSeconds * sampleRate));
}

/** Exponential parameter smoother. Lands exactly on the target once within 1e-9 of it, so a
    parameter that returns to an "off" value is bit-exact again (needed by transparency tests). */
class OnePoleSmoother
{
public:
    void setTimeConstant (double tauSeconds, double sampleRate) noexcept { a = onePoleCoefficient (tauSeconds, sampleRate); }
    void setTarget (double t) noexcept { target = t; }
    void snap (double v) noexcept { current = target = v; }
    void snapToTarget() noexcept { current = target; }

    double next() noexcept
    {
        current = target + a * (current - target);
        if (std::abs (current - target) < 1.0e-9)
            current = target;
        return current;
    }

    [[nodiscard]] double value() const noexcept { return current; }
    [[nodiscard]] double getTarget() const noexcept { return target; }
    [[nodiscard]] bool isSmoothing() const noexcept { return current != target; }

private:
    double a = 0.0, current = 0.0, target = 0.0;
};

/** Linear ramp smoother: reaches the target exactly after `rampSamples` steps (no overshoot, no
    asymptotic tail). Used where a bounded transition time matters, e.g. delay-time crossfades and
    feedback-gain changes whose stability is checked at both end points (the ramp is a convex
    combination of the two, docs/FDN_THEORY.md section 6). */
class LinearSmoother
{
public:
    void setRampLength (int rampSamples) noexcept { length = std::max (1, rampSamples); }
    void snap (double v) noexcept
    {
        current = target = v;
        remaining = 0;
    }

    void setTarget (double t) noexcept
    {
        if (t == target)
            return;
        target = t;
        remaining = length;
        step = (target - current) / (double) remaining;
    }

    double next() noexcept
    {
        if (remaining > 0)
        {
            --remaining;
            current = (remaining == 0) ? target : current + step;
        }
        return current;
    }

    [[nodiscard]] double value() const noexcept { return current; }
    [[nodiscard]] double getTarget() const noexcept { return target; }
    [[nodiscard]] bool isSmoothing() const noexcept { return remaining > 0; }

private:
    double current = 0.0, target = 0.0, step = 0.0;
    int length = 1, remaining = 0;
};

} // namespace zygote::reverb
