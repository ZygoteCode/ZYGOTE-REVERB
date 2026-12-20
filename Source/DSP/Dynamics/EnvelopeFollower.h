#pragma once

#include "DSP/Core/Smoothing.h"

namespace zygote::reverb
{
/** Peak envelope follower with branching attack/release (dB-free, linear amplitude):
        e[n] = |x| + a (e[n-1] - |x|),  a = a_attack when |x| > e, else a_release.
    Each step is a convex combination of the previous state and the rectified input, so the output
    is bounded by the input range. Used by ducking (delay and reverb tails) and transient detection. */
class EnvelopeFollower
{
public:
    void setTimes (double attackSeconds, double releaseSeconds, double sampleRate) noexcept
    {
        aAttack = onePoleCoefficient (attackSeconds, sampleRate);
        aRelease = onePoleCoefficient (releaseSeconds, sampleRate);
    }

    void reset() noexcept { e = 0.0; }

    double process (double x) noexcept
    {
        const double r = std::abs (x);
        const double a = (r > e) ? aAttack : aRelease;
        e = r + a * (e - r);
        return e;
    }

    [[nodiscard]] double value() const noexcept { return e; }

private:
    double aAttack = 0.0, aRelease = 0.0, e = 0.0;
};

/** Gain reduction (dB, >= 0) of a range-limited ducker:
        over = L - T,   GR = clamp((rangeDb / spanDb) * over, 0, rangeDb)
    i.e. the reduction grows linearly with the level above the threshold T and reaches the full
    `rangeDb` when the level is `spanDb` above it. A quadratic knee of width `kneeDb` centred on T
    joins the two segments with a continuous slope. */
[[nodiscard]] inline double duckingGainReductionDb (double levelDb, double thresholdDb, double rangeDb, double spanDb,
                                                    double kneeDb) noexcept
{
    const double over = levelDb - thresholdDb;
    const double slope = rangeDb / std::max (spanDb, 1.0e-3);
    double gr = 0.0;
    if (kneeDb > 0.0 && std::abs (over) < 0.5 * kneeDb)
    {
        const double t = over + 0.5 * kneeDb;
        gr = slope * t * t / (2.0 * kneeDb);
    }
    else if (over > 0.0)
    {
        gr = slope * over;
    }
    return std::clamp (gr, 0.0, std::max (rangeDb, 0.0));
}

} // namespace zygote::reverb
