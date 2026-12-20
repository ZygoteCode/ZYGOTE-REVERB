#pragma once

#include "DSP/Engine/ParameterSpecs.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace zygote::reverb::plugin
{
/** Time until the output falls 60 dB below its level after the input stops, from the parameter
    values (index order of params::specs()). Infinite while any freeze is on. `convolutionTailS` is
    the convolution node's own tail (IR length, or the hybrid tail), 0 when the node is off. */
inline double estimateTailSeconds (const float* v, double convolutionTailS) noexcept
{
    using namespace params;
    if (v[freeze] >= 0.5f || v[dlyFreeze] >= 0.5f || v[ppFreeze] >= 0.5f)
        return std::numeric_limits<double>::infinity();
    const double t60 = v[decay] * std::max ({ 1.0f, v[lowDecay], v[highDecay] });
    // Delay tails: repeats fall by 20 log10(fb) dB per period; time to -60 dB.
    auto echoTail = [] (double period, double fb) { return fb > 0.001 ? period * std::log (1.0e-3) / std::log (fb) : period; };
    const double delayTail = echoTail (std::max (v[dlyTimeL], v[dlyTimeR]) * 1.0e-3, v[dlyFeedback] * 0.01);
    const double ppTail = echoTail (v[ppTime] * 1.0e-3, v[ppFeedback] * 0.01);
    const double conv = (v[onConv] >= 0.5f) ? v[convPreDelay] * 1.0e-3 + convolutionTailS : 0.0;
    return std::min (120.0, std::max (v[preDelay] * 1.0e-3 + std::max ({ t60, delayTail, ppTail }), conv));
}

} // namespace zygote::reverb::plugin
