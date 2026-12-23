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

/** One-pole follower of a control signal that moves with the sound itself (a ducking gain), not of a setting:
    y[n] = u[n] + a (y[n-1] - u[n]). Lands on the target once within 1e-9 of it. Settings go through SoftSmoother. */
class SignalFollower
{
public:
    void setTimeConstant (double tauSeconds, double sampleRate) noexcept { a = onePoleCoefficient (tauSeconds, sampleRate); }
    void snap (double v) noexcept { current = v; }
    double next (double target) noexcept
    {
        current = target + a * (current - target);
        if (std::abs (current - target) < 1.0e-9)
            current = target;
        return current;
    }

private:
    double a = 0.0, current = 0.0;
};

/** Place of a tap in a delay line that can be moved while it plays (v0.6): the old and the new place crossfade
    along softStep() instead of the tap gliding from one to the other, which would bend the pitch of what it
    reads. A place that is set during a crossfade waits for its end. */
class FadingTap
{
public:
    void prepare (double sampleRate, double seconds = 0.030) noexcept { length = std::max (1, (int) std::lround (seconds * sampleRate)); }
    void setTarget (double samples) noexcept { wanted = samples; }
    void snapToTarget() noexcept
    {
        from = to = wanted;
        left = 0;
    }
    /** Once per sample: reads are read (from()), and with share() > 0 a mix with read (to()). */
    void next() noexcept
    {
        if (left == 0)
        {
            if (wanted == from)
                return;
            to = wanted;
            left = length;
        }
        if (--left == 0)
        {
            from = to;
            share = 0.0;
            return;
        }
        share = softStep (1.0 - (double) left / length);
    }
    template <typename Read> // double read (double delay)
    [[nodiscard]] double operator() (Read&& read) const noexcept
    {
        const double a = read (from);
        return left == 0 ? a : a + share * (read (to) - a);
    }
    [[nodiscard]] bool isMoving() const noexcept { return left > 0 || wanted != from; }

private:
    double from = 0.0, to = 0.0, wanted = 0.0, share = 0.0;
    int left = 0, length = 1440;
};

/** Parameter smoother (v0.6): four equal one-pole sections in series with a mean delay of tau in all. The step
    response has two continuous derivatives and a third that is bounded, so a gain moved this way adds no audible
    spectrum to what it scales: a single one-pole starts at full speed, and that corner is a click (it takes 56 dB
    off the spectrum of the step 5 kHz away from a tone, tau = 20 ms; this one 176 dB). Lands exactly on the target, so a parameter
    that returns to an "off" value is bit-exact again (needed by transparency tests). */
class SoftSmoother
{
public:
    void setTimeConstant (double tauSeconds, double sampleRate) noexcept { a = onePoleCoefficient (0.25 * tauSeconds, sampleRate); }
    void setTarget (double t) noexcept
    {
        moving = moving || t != target;
        target = t;
    }
    void snap (double v) noexcept
    {
        target = x[0] = x[1] = x[2] = x[3] = v;
        moving = false;
    }
    void snapToTarget() noexcept { snap (target); }

    double next() noexcept
    {
        if (! moving)
            return x[3];
        double u = target;
        for (double& s : x)
            u = s = u + a * (s - u);
        if (std::abs (x[0] - target) < 1.0e-11 && std::abs (x[1] - target) < 1.0e-11 && std::abs (x[2] - target) < 1.0e-11 && std::abs (x[3] - target) < 1.0e-11)
            snap (target);
        return x[3];
    }

    [[nodiscard]] double value() const noexcept { return x[3]; }
    [[nodiscard]] double getTarget() const noexcept { return target; }
    [[nodiscard]] bool isSmoothing() const noexcept { return moving; }

private:
    double a = 0.0, target = 0.0, x[4] {};
    bool moving = false;
};

/** 0 .. 1 switch that moves along softStep() in a fixed time (v0.6). A course that has begun runs to its end
    before it turns back, so its slope never jumps. */
class SoftSwitch
{
public:
    void setTime (double seconds, double sampleRate) noexcept { step = 1.0 / std::max (1.0, seconds * sampleRate); }
    void setTarget (double t) noexcept { wanted = t; }
    void snap (double v) noexcept { wanted = goal = progress = level = v; }

    double next() noexcept
    {
        if (progress == goal)
        {
            if (wanted == goal)
                return level;
            goal = wanted;
        }
        progress = goal > progress ? std::min (goal, progress + step) : std::max (goal, progress - step);
        level = softStep (progress);
        return level;
    }

    [[nodiscard]] double value() const noexcept { return level; }
    /** For the input of an effect that is switched on: it has risen fully when a third of the course has passed,
        so the effect does not meet a sound at full level while its output is already heard. */
    [[nodiscard]] double lead() const noexcept { return softStep (std::min (1.0, 3.0 * progress)); }
    [[nodiscard]] bool isMoving() const noexcept { return progress != goal || wanted != goal; }

private:
    double step = 0.001, wanted = 0.0, goal = 0.0, progress = 0.0, level = 0.0;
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
