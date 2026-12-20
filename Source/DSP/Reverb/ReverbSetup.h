#pragma once

#include "DSP/Reverb/Diffusion/AllpassDiffuser.h"
#include "DSP/Reverb/FDN/FeedbackDelayNetwork.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace zygote::reverb
{
/** Shared set-up helpers of the reverberation structures (late tail node and hybrid tail). */
namespace setup
{
    // Allpass delays of the diffusers as fractions of their size (mutually irrational ratios).
    inline constexpr double kDiffuserShape[2][8] = { { 0.153, 0.247, 0.371, 0.539, 0.730, 1.000, 0.611, 0.433 },
                                                     { 0.167, 0.233, 0.389, 0.521, 0.757, 0.971, 0.643, 0.457 } };

    [[nodiscard]] inline bool isPrime (int x) noexcept
    {
        if (x < 2)
            return false;
        for (int d = 2; d * d <= x; ++d)
            if (x % d == 0)
                return false;
        return true;
    }

    [[nodiscard]] inline int nextPrime (int x) noexcept
    {
        while (! isPrime (x))
            ++x;
        return x;
    }

    /** Stereo diffuser channel `channel` (0/1): `stages` allpasses with prime delays shaped by
        kDiffuserShape and scaled to `sizeMs`. */
    inline void configureDiffuser (AllpassDiffuser& d, int channel, int stages, double sizeMs, double coefficient, double fs) noexcept
    {
        int delays[AllpassDiffuser::kMaxStages];
        const int count = std::clamp (stages, 0, AllpassDiffuser::kMaxStages);
        for (int i = 0; i < count; ++i)
            delays[i] = nextPrime (std::max (2, (int) std::lround (kDiffuserShape[channel][i] * sizeMs * 1.0e-3 * fs)));
        d.setDelays (delays, count);
        d.setCoefficient (coefficient);
    }

    /** FDN line lengths: primes spread geometrically between minMs and maxMs (docs/FDN_THEORY.md). */
    inline void configureFdnLines (FeedbackDelayNetwork& fdn, int lines, double minMs, double maxMs, std::uint64_t seed, double fs) noexcept
    {
        fdn.setNumLines (lines);
        const int n = fdn.getNumLines();
        double lengths[FeedbackDelayNetwork::kMaxLines];
        const double lo = std::max (1.0, minMs) * 1.0e-3 * fs;
        const double hi = std::max (maxMs, minMs + 1.0) * 1.0e-3 * fs;
        int previous = 0;
        for (int i = 0; i < n; ++i)
        {
            const double t = (n > 1) ? (double) i / (n - 1) : 0.0;
            const int v = nextPrime (std::max (previous + 1, (int) std::lround (lo * std::pow (hi / lo, t))));
            lengths[i] = v;
            previous = v;
        }
        fdn.setDelayLengths (lengths, n);
        fdn.setSeed (seed);
    }
} // namespace setup

} // namespace zygote::reverb
