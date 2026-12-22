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

/** Critically damped second-order smoother (v0.5): x'' = w^2 (target - x) - 2 w x', w = 1 / tau. It
    leaves and reaches the target with zero speed and never overshoots, so a delay time moved this way
    bends the pitch smoothly instead of jumping to a new speed (an exponential starts at full speed:
    a click). The step response is (1 - (1 + t / tau) e^(-t / tau)): 90 % after about 3.9 tau. */
class CriticalSmoother
{
public:
    void setTimeConstant (double tauSeconds, double sampleRate) noexcept
    {
        w = (tauSeconds > 0.0 && sampleRate > 0.0) ? 1.0 / (tauSeconds * sampleRate) : 1.0;
        decay = std::exp (-w);
    }
    void setTarget (double t) noexcept { target = t; }
    void snap (double v) noexcept
    {
        current = target = v;
        speed = 0.0;
    }
    void snapToTarget() noexcept
    {
        current = target;
        speed = 0.0;
    }

    double next() noexcept
    {
        if (current == target && speed == 0.0)
            return current;
        // Exact update of the critically damped system over one sample (no Euler drift).
        const double e = current - target;
        const double newE = (e + (speed + w * e)) * decay;          // (e + (v + w e) t) e^(-w t), t = 1
        speed = (speed - w * (speed + w * e)) * decay;              // derivative of the same
        current = target + newE;
        if (std::abs (newE) < 1.0e-9 && std::abs (speed) < 1.0e-12)
        {
            current = target;
            speed = 0.0;
        }
        return current;
    }

    [[nodiscard]] double value() const noexcept { return current; }
    [[nodiscard]] double getTarget() const noexcept { return target; }
    [[nodiscard]] bool isSmoothing() const noexcept { return current != target || speed != 0.0; }

private:
    double w = 1.0, decay = 0.36787944117144233, current = 0.0, target = 0.0, speed = 0.0;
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
