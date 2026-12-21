#pragma once

#include "DSP/Eq/ParametricEq.h"

#include <algorithm>
#include <cmath>

namespace zygote::reverb
{
/** Largest gain over frequency of a delay feedback path: feedback EQ times the TPT one-pole high
    cut and low cut (|LP| = 1/sqrt(1 + x^2), |HP| = x'/sqrt(1 + x'^2), x = tan(w/2)/tan(pi fc/fs)),
    with the narrow peaks of the bands found by ParametricEqCurve::peak(). Above 0 dB a margin of
    min(0.5 dB, peak) stays on top; at or below 0 dB none is needed (the cuts, shelves, notches and
    band passes used without boost never exceed unity), so the feedback ceiling of 0.98 is unchanged
    unless something boosts. With loop gain fb * peak < 1 the feedback loop stays a contraction
    (docs/EQ.md section 6). */
[[nodiscard]] inline double feedbackLoopPeak (const ParametricEqSettings& eq, double lowCutHz, double highCutHz, double fs) noexcept
{
    const double gHigh = std::tan (kPi * std::clamp (highCutHz, 10.0, 0.45 * fs) / fs);
    const double gLow = std::tan (kPi * std::clamp (lowCutHz, 1.0, 0.45 * fs) / fs);
    const double worst = ParametricEqCurve (eq, fs).peak ([&] (double t) {
        const double xl = t / gHigh, xh = t / gLow;
        return (1.0 / std::sqrt (1.0 + xl * xl)) * (xh / std::sqrt (1.0 + xh * xh));
    });
    const double peakDb = amplitudeToDb (worst);
    return peakDb <= 0.0 ? worst : dbToAmplitude (peakDb + std::min (0.5, peakDb));
}

} // namespace zygote::reverb
