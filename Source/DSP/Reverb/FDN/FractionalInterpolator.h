#pragma once

#include <vector>

namespace zygote::reverb
{
/** Interpolator of the modulated delay-line reads (docs/FDN_THEORY.md section 7).

    A read at a fractional position is a low-pass filter whose loss depends on the fraction. In a
    recirculating line that loss is paid at every pass, so with modulation on the 4-point Hermite
    read of v0.3 shortened the decay of the top octaves (measured at 48 kHz, T60 2 s: -7 % at 8 kHz,
    -19 % at 11 kHz, -43 % at 16 kHz). The polyphase table holds 12-tap least-squares fractional
    delays, designed for a flat response up to 0.65 of the Nyquist frequency with exact unity gain
    at DC before normalisation. Every row is then divided by its largest gain over frequency, and
    the rows are interpolated linearly: a convex combination of responses not above 1 is not above
    1, so the read stays passive (needed for the stability of the network) at every fraction. */
namespace interpolator
{
    /** (FdnBlock::kPhases + 1) rows of FdnBlock::kTaps coefficients, oldest tap first. Built once
        (first call allocates: call it from prepare()). */
    const std::vector<double>& table();
    /** Loss per read in dB (<= 0) at `frequency` (cycles per sample), averaged over the fraction. */
    double averageLossDb (bool polyphase, double frequency) noexcept;
} // namespace interpolator
} // namespace zygote::reverb
