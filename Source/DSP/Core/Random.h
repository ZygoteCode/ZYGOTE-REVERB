#pragma once

#include <cmath>
#include <cstdint>

namespace zygote::reverb
{
/** Deterministic pseudo-random generator: xoshiro128** (Blackman & Vigna, public-domain algorithm),
    seeded through SplitMix64. Same seed -> same sequence on every platform, so modulation,
    randomised delay lengths and presets are reproducible (docs/MODULATION.md). Not cryptographic.
    Allocation-free, constant time, real-time safe. */
class Random
{
public:
    explicit Random (std::uint64_t seed = 0x5A59474F54455245ull) noexcept { setSeed (seed); }

    void setSeed (std::uint64_t seed) noexcept
    {
        std::uint64_t x = seed;
        for (auto& w : s)
            w = (std::uint32_t) (splitMix64 (x) >> 32);
        if ((s[0] | s[1] | s[2] | s[3]) == 0u)
            s[0] = 1u; // the all-zero state is the only invalid one
    }

    std::uint32_t nextUInt() noexcept
    {
        const std::uint32_t result = rotl (s[1] * 5u, 7) * 9u;
        const std::uint32_t t = s[1] << 9;
        s[2] ^= s[0];
        s[3] ^= s[1];
        s[1] ^= s[2];
        s[0] ^= s[3];
        s[2] ^= t;
        s[3] = rotl (s[3], 11);
        return result;
    }

    /** Uniform in [0, 1) with 24 bits of resolution (exactly representable as float and double). */
    double nextUniform() noexcept { return (double) (nextUInt() >> 8) * (1.0 / 16777216.0); }

    /** Uniform in [-1, 1). */
    double nextBipolar() noexcept { return 2.0 * nextUniform() - 1.0; }

    /** Uniform integer in [0, n) (n > 0); bias below 2^-24 for n < 256. */
    int nextInt (int n) noexcept { return (int) (nextUniform() * n); }

    /** Standard normal deviate (Box-Muller, one value per call). */
    double nextGaussian() noexcept
    {
        double u1 = nextUniform();
        if (u1 < 1.0e-12)
            u1 = 1.0e-12;
        const double u2 = nextUniform();
        return std::sqrt (-2.0 * std::log (u1)) * std::cos (6.283185307179586 * u2);
    }

private:
    static std::uint32_t rotl (std::uint32_t x, int k) noexcept { return (x << k) | (x >> (32 - k)); }

    static std::uint64_t splitMix64 (std::uint64_t& x) noexcept
    {
        std::uint64_t z = (x += 0x9E3779B97F4A7C15ull);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return z ^ (z >> 31);
    }

    std::uint32_t s[4] {};
};

} // namespace zygote::reverb
