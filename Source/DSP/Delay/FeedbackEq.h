#pragma once

#include "DSP/Eq/ParametricEq.h"

#include <algorithm>
#include <cmath>

namespace zygote::reverb
{
/** Largest gain over frequency of a delay feedback path: feedback EQ times the TPT one-pole high
    cut and low cut (|LP| = 1/sqrt(1 + x^2), |HP| = x'/sqrt(1 + x'^2), x = tan(w/2)/tan(pi fc/fs)),
    on a log grid. Above 0 dB a margin of min(0.5 dB, peak) covers peaks between grid points; at or
    below 0 dB none is needed (the cuts, shelves, notches and band passes used without boost never
    exceed unity), so the feedback ceiling of 0.98 is unchanged unless something boosts. With loop
    gain fb * peak < 1 the feedback loop stays a contraction (docs/EQ.md section 6). */
[[nodiscard]] inline double feedbackLoopPeak (const ParametricEqSettings& eq, double lowCutHz, double highCutHz, double fs) noexcept
{
    const double gHigh = std::tan (kPi * std::clamp (highCutHz, 10.0, 0.45 * fs) / fs);
    const double gLow = std::tan (kPi * std::clamp (lowCutHz, 1.0, 0.45 * fs) / fs);
    double worst = 0.0;
    constexpr int kPoints = 160;
    const double lo = std::log (10.0), hi = std::log (0.4999 * fs);
    for (int p = 0; p < kPoints; ++p)
    {
        const double f = std::exp (lo + (hi - lo) * p / (kPoints - 1));
        const double t = std::tan (kPi * f / fs);
        const double xl = t / gHigh, xh = t / gLow;
        const double filters = (1.0 / std::sqrt (1.0 + xl * xl)) * (xh / std::sqrt (1.0 + xh * xh));
        const double eqGain = eq.on ? largestSingularValue (ParametricEq::responseOf (eq, f, fs)) : 1.0;
        worst = std::max (worst, filters * eqGain);
    }
    const double peakDb = amplitudeToDb (worst);
    return peakDb <= 0.0 ? worst : dbToAmplitude (peakDb + std::min (0.5, peakDb));
}

} // namespace zygote::reverb
