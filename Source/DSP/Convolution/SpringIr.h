#pragma once

#include "DSP/Convolution/IrTools.h"

namespace zygote::reverb
{
/** A spring reverb tank (docs/CONVOLUTION_ENGINE.md section 6.3). */
struct SpringSettings
{
    double decayS = 2.2;          // T60 at low frequencies
    double echoMs = 42.0;         // time between two echoes of the first spring at low frequencies
    double transitionHz = 4200.0; // highest frequency the springs carry (stiffer, thinner wire: higher)
    int springs = 3;              // 1 .. 3 springs of slightly different length side by side
    double wash = 0.5;            // 0 .. 1: irregularity of the wire; how fast the chirps smear into a wash

    [[nodiscard]] bool operator== (const SpringSettings&) const = default;
};

/** Impulse response of the tank, computed from the dispersion relation of a helical wire and played
    by the convolution node. Not real-time.

    Low-frequency transverse waves of an inextensible helix obey, with x = k R (wave number times
    helix radius),
        w = w_t g(x) / g(x_t),   g(x) = x (1 - x^2) / sqrt(1 + x^2),   0 <= x <= x_t = 0.530,
    x_t being the maximum of g: nothing propagates above the transition frequency w_t on this
    branch. The one-way group delay is t(w) = (T / 2) / g'(x), T the echo time at low frequencies:
    high frequencies arrive later and later up to the transition, which is the chirp of a spring.
    A pulse crosses the wire 1, 3, 5 ... times before it reaches the pick-up:
        H = q / (1 + r q^2),   q = 10^(-3 t / T60) e^{-i (theta + delta)},   d theta / d w = t(w),
    delta a small smooth random phase (the irregularity of a real wire: more smearing with every
    pass, and different for the two pick-ups). Only this one series of chirps is modelled, and
    nothing above the transition frequency. */
IrData generateSpringIr (const SpringSettings& settings, double sampleRate);

} // namespace zygote::reverb
