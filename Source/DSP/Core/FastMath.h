#pragma once

#include <algorithm>
#include <bit>
#include <cstdint>

namespace zygote::reverb
{
/** Logarithm and exponential for per-sample level detectors: a few nanoseconds instead of a library
    call, accurate to 1e-11 (relative), i.e. far below 1e-9 dB. exact at 1 and 0. */

/** log2 of a positive, normal number: exponent plus 2 / ln 2 atanh((m - 1) / (m + 1)) with the
    mantissa m in [sqrt 1/2, sqrt 2). */
[[nodiscard]] inline double fastLog2 (double x) noexcept
{
    const auto bits = std::bit_cast<std::uint64_t> (x);
    const auto e = (std::int64_t) (bits - 0x3FE6A09E667F3BCDull) >> 52;
    const double m = std::bit_cast<double> (bits - ((std::uint64_t) e << 52));
    const double t = (m - 1.0) / (m + 1.0), u = t * t, v = u * u;
    constexpr double c = 2.88539008177792681472; // 2 / ln 2
    const double series = (1.0 + u / 3.0) + v * ((1.0 / 5.0 + u / 7.0) + v * ((1.0 / 9.0 + u / 11.0) + v * (1.0 / 13.0 + u / 15.0)));
    return (double) e + c * t * series;
}

/** 2^x for |x| < 1000. */
[[nodiscard]] inline double fastExp2 (double x) noexcept
{
    constexpr double magic = 6755399441055744.0; // 1.5 * 2^52: rounds to the nearest integer
    const double shifted = x + magic;
    const double k = shifted - magic;
    const double f = 0.69314718055994530942 * (x - k), g = f * f, h = g * g;
    const double p = (1.0 + f) + g * ((1.0 / 2.0 + f / 6.0) + g * (1.0 / 24.0 + f / 120.0))
                     + h * g * ((1.0 / 720.0 + f / 5040.0) + g * (1.0 / 40320.0 + f / 362880.0) + h * (1.0 / 3628800.0));
    const auto n = (std::int64_t) (std::bit_cast<std::uint64_t> (shifted) - std::bit_cast<std::uint64_t> (magic));
    return p * std::bit_cast<double> ((std::uint64_t) (n + 1023) << 52);
}

[[nodiscard]] inline double fastAmplitudeToDb (double a) noexcept { return 6.02059991327962390427 * fastLog2 (std::max (a, 1.0e-6)); } // floor -120 dB
[[nodiscard]] inline double fastPowerRatioToDb (double p) noexcept { return 3.01029995663981195214 * fastLog2 (p); }
[[nodiscard]] inline double fastDbToAmplitude (double db) noexcept { return fastExp2 (db * 0.16609640474436811739); }

} // namespace zygote::reverb
