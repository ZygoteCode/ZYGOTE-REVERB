#pragma once

#include "DSP/Convolution/IrTools.h"

namespace zygote::reverb
{
/** Morph between two impulse responses of the same sample rate (docs/CONVOLUTION_ENGINE.md section
    6.4): a designed response between a and b, not the response of a real space. `amount` 0 gives a,
    1 gives b, both unchanged.

    A plain crossfade of two responses is just both spaces at once: with decay times of 1 s and 4 s
    it has a fast and a slow slope. Here each octave band k of each response is split into its energy
    envelope e_k(t) and its fine structure s_k(t) = x_k(t) / e_k(t), then
        y_k = e_a^(1 - m) e_b^m ( cos(pi m / 2) s_a + sin(pi m / 2) s_b ) / norm:
    levels and decay rates move linearly in decibels (1 / T60 = (1 - m) / T60_a + m / T60_b), the
    fine structures - reflections and diffuse tail - mix at constant power. Single reflections are
    not matched or moved. The envelope of the shorter response goes on with its own decay rate after
    its end. Mono responses count as two equal channels; with a true-stereo response on one side the
    other one gets silent cross paths. Not real-time. */
IrData morphImpulseResponses (const IrData& a, const IrData& b, double amount);

} // namespace zygote::reverb
