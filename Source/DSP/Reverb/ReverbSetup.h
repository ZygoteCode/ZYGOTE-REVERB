#pragma once

#include "DSP/Core/MathUtils.h"
#include "DSP/Reverb/Diffusion/AllpassDiffuser.h"
#include "DSP/Reverb/FDN/FdnKernel.h"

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
    inline constexpr unsigned kDiffuserSigns[2] = { 0x5Au, 0x33u }; // v0.6: stages with an inverted coefficient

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
        kDiffuserShape and scaled to `sizeMs`. t60 > 0: every stage loses what that decay time asks for
        during its delay, and the two channels use different signs (v0.6). */
    inline void configureDiffuser (AllpassDiffuser& d, int channel, int stages, double sizeMs, double coefficient, double fs, double t60 = 0.0) noexcept
    {
        int delays[AllpassDiffuser::kMaxStages];
        const int count = std::clamp (stages, 0, AllpassDiffuser::kMaxStages);
        for (int i = 0; i < count; ++i)
            delays[i] = nextPrime (std::max (2, (int) std::lround (kDiffuserShape[channel][i] * sizeMs * 1.0e-3 * fs)));
        d.configure (delays, count, coefficient, t60 > 0.0 ? decayGainForT60 (1.0, t60, fs) : 1.0, t60 > 0.0 ? kDiffuserSigns[channel] : 0u);
    }

    /** Energy that is left of a sound after the diffuser of configureDiffuser() with a decay (mean of the channels): the
        response of (-g + a z^-M) / (1 - g a z^-M) holds g^2 + (1 - g^2)^2 a^2 / (1 - g^2 a^2). */
    [[nodiscard]] inline double diffuserEnergy (int stages, double sizeMs, double coefficient, double t60) noexcept
    {
        const double g2 = coefficient * coefficient;
        double energy = 0.0;
        for (const auto& shape : kDiffuserShape)
        {
            double e = 1.0;
            for (int i = 0; i < std::clamp (stages, 0, AllpassDiffuser::kMaxStages); ++i)
            {
                const double a2 = std::pow (10.0, -6.0e-3 * shape[i] * sizeMs / t60);
                e *= g2 + (1.0 - g2) * (1.0 - g2) * a2 / (1.0 - g2 * a2);
            }
            energy += 0.5 * e;
        }
        return energy;
    }

    /** Line lengths of a late network: primes spread geometrically between minMs and maxMs (docs/FDN_THEORY.md). */
    template <typename Network>
    void configureFdnLines (Network& fdn, int lines, double minMs, double maxMs, std::uint64_t seed, double fs) noexcept
    {
        const int n = Network::supportedLines (lines);
        double lengths[FdnBlock::kMaxLines];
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
