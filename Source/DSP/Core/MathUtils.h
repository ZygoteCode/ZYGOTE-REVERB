#pragma once

#include <algorithm>
#include <cmath>
#include <numbers>

/*  Numeric conventions (docs/MATHEMATICAL_MODEL.md, section 0)
    - Recursive state (filters, feedback networks, smoothers) is double precision; audio buffers
      exchanged with the host stay float.
    - Power levels:     L = 10 log10(max(e, 1e-12))   -> floor -120 dB
    - Amplitude levels: L = 20 log10(max(|a|, 1e-6))  -> floor -120 dB                            */

namespace zygote::reverb
{
inline constexpr double kPi           = std::numbers::pi;
inline constexpr double kTwoPi        = 2.0 * std::numbers::pi;
inline constexpr double kMinPower     = 1.0e-12;
inline constexpr double kMinAmplitude = 1.0e-6;
inline constexpr double kFloorDb      = -120.0;
inline constexpr double kDbToNeper    = 0.11512925464970228420; // ln(10) / 20

[[nodiscard]] inline double powerToDb (double power) noexcept { return 10.0 * std::log10 (std::max (power, kMinPower)); }

[[nodiscard]] inline double amplitudeToDb (double amplitude) noexcept
{
    return 20.0 * std::log10 (std::max (std::abs (amplitude), kMinAmplitude));
}

[[nodiscard]] inline double dbToAmplitude (double db) noexcept { return std::exp (db * kDbToNeper); }
[[nodiscard]] inline double dbToPower (double db) noexcept { return std::exp (db * 2.0 * kDbToNeper); }

template <typename T>
[[nodiscard]] constexpr T clamp01 (T x) noexcept
{
    return std::clamp (x, T (0), T (1));
}

/** Smoothstep map: 0 for x <= lo, 1 for x >= hi, t^2 (3 - 2t) between. Monotone and C1. */
[[nodiscard]] inline double smoothstep (double x, double lo, double hi) noexcept
{
    if (! (hi > lo))
        return x >= hi ? 1.0 : 0.0;
    const double t = clamp01 ((x - lo) / (hi - lo));
    return t * t * (3.0 - 2.0 * t);
}

/** Crossfade curve on [0, 1]: no corner at either end, so a fade adds no audible tick. */
[[nodiscard]] constexpr double smoothStep (double t) noexcept { return t * t * (3.0 - 2.0 * t); }
/** 0 .. 1 with three continuous derivatives (v0.6). What a fade adds to a tone falls with the fourth power of
    the distance in frequency: 30 ms of it leave less than -170 dB 5 kHz away (smoothStep over 20 ms: -96 dB). */
[[nodiscard]] constexpr double softStep (double t) noexcept { return t * t * t * t * (35.0 + t * (-84.0 + t * (70.0 - 20.0 * t))); }

/** A fade along smoothStep(t) that does not have to remember where it started: the share of the
    distance still to go that is covered between t0 and t1. */
[[nodiscard]] constexpr double fadeShare (double t0, double t1) noexcept
{
    const double s0 = smoothStep (t0);
    return t1 >= 1.0 ? 1.0 : (smoothStep (t1) - s0) / (1.0 - s0);
}

/** Where such a fade continues when its target changes: one that is running keeps its pace (a
    target that moves all the time is followed with a lag of a few steps). */
[[nodiscard]] constexpr double fadeRestart (double t) noexcept { return t < 1.0 ? std::min (t, 0.5) : 0.0; }

/** Replaces NaN / infinity by zero, so that one corrupt host sample cannot poison recursive state. */
[[nodiscard]] inline double sanitise (double x) noexcept { return std::isfinite (x) ? x : 0.0; }

/** Smallest power of two >= n (n >= 1). */
[[nodiscard]] constexpr int nextPowerOfTwo (int n) noexcept
{
    int p = 1;
    while (p < n)
        p <<= 1;
    return p;
}

/** Gain per pass of a recirculating path of `delaySamples` that yields a 60 dB decay in `t60Seconds`
    (Jot & Chaigne 1991): g = 10^(-3 m / (fs T60)). */
[[nodiscard]] inline double decayGainForT60 (double delaySamples, double t60Seconds, double sampleRate) noexcept
{
    if (! (t60Seconds > 0.0))
        return 0.0;
    return std::pow (10.0, -3.0 * delaySamples / (sampleRate * t60Seconds));
}

} // namespace zygote::reverb
