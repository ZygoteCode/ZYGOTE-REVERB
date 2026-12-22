#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace zygote::reverb
{
/** v0.5 modulation sources of the modulation matrix, advanced once per host block:
    two LFOs (sine, triangle, saw up, saw down, square, smooth random, sample & hold; free rate or
    a note value synchronised to the host's beat position when it plays) and an envelope follower
    of the input (peak, attack / release, -60..0 dBFS -> 0..1). LFO outputs are bipolar (-1..1),
    the envelope unipolar (0..1). Deterministic: the random shapes use a fixed seed. */
class ModSources
{
public:
    enum Shape
    {
        Sine,
        Triangle,
        SawUp,
        SawDown,
        Square,
        SmoothRandom,
        SampleHold,
        kNumShapes
    };
    struct LfoSettings
    {
        int shape = Sine;
        double rateHz = 0.5;
        bool sync = false;
        double beats = 1.0; // note value in quarter notes when synchronised
    };

    void prepare (double sampleRate) noexcept
    {
        fs = sampleRate > 0.0 ? sampleRate : 48000.0;
        reset();
    }
    void reset() noexcept
    {
        for (int k = 0; k < 2; ++k)
        {
            phase[(std::size_t) k] = 0.25 * k;
            seed[(std::size_t) k] = 0x9E3779B97F4A7C15ull * (std::uint64_t) (k + 1);
            from[(std::size_t) k] = random (k);
            to[(std::size_t) k] = random (k);
            value[(std::size_t) k] = 0.0;
        }
        envelope = 0.0;
    }

    /** Moves the sources by `samples`. `ppq` is the host's position in quarter notes (negative: unknown). */
    void advance (const LfoSettings (&lfo)[2], double attackS, double releaseS, float inputPeak, int samples, double bpm, double ppq) noexcept
    {
        for (int k = 0; k < 2; ++k)
        {
            const auto& s = lfo[k];
            double& p = phase[(std::size_t) k];
            const double before = p;
            if (s.sync && ppq >= 0.0 && s.beats > 0.0)
                p = std::fmod (ppq / s.beats, 1.0); // locked to the host's beat
            else
            {
                const double rate = s.sync ? (bpm / 60.0) / std::max (s.beats, 1.0e-3) : std::max (s.rateHz, 0.0);
                p += rate * samples / fs;
                p -= std::floor (p);
            }
            if (p < before) // a new cycle: the next random target
            {
                from[(std::size_t) k] = to[(std::size_t) k];
                to[(std::size_t) k] = random (k);
            }
            value[(std::size_t) k] = shapeValue (s.shape, p, k);
        }
        // Envelope of the input peak in dB, mapped -60..0 dBFS to 0..1.
        const double db = 20.0 * std::log10 (std::max ((double) inputPeak, 1.0e-6));
        const double target = std::clamp ((db + 60.0) / 60.0, 0.0, 1.0);
        const double t = target > envelope ? attackS : releaseS;
        envelope = target + std::exp (-samples / (std::max (t, 1.0e-4) * fs)) * (envelope - target);
    }

    [[nodiscard]] double lfo (int k) const noexcept { return value[(std::size_t) (k & 1)]; }
    [[nodiscard]] double env() const noexcept { return envelope; }

private:
    double random (int k) noexcept
    {
        auto& x = seed[(std::size_t) k];
        x ^= x << 13;
        x ^= x >> 7;
        x ^= x << 17;
        return (double) (x >> 11) * (2.0 / 9007199254740992.0) - 1.0;
    }
    double shapeValue (int shape, double p, int k) const noexcept
    {
        constexpr double twoPi = 6.283185307179586476925286766559;
        switch (shape)
        {
            case Triangle:     return 1.0 - 4.0 * std::abs (p - 0.5);
            case SawUp:        return 2.0 * p - 1.0;
            case SawDown:      return 1.0 - 2.0 * p;
            case Square:       return p < 0.5 ? 1.0 : -1.0;
            case SmoothRandom: return from[(std::size_t) k] + (to[(std::size_t) k] - from[(std::size_t) k]) * (0.5 - 0.5 * std::cos (twoPi * 0.5 * p));
            case SampleHold:   return to[(std::size_t) k];
            case Sine:
            default:           return std::sin (twoPi * p);
        }
    }

    double fs = 48000.0;
    std::array<double, 2> phase {}, from {}, to {}, value {};
    std::array<std::uint64_t, 2> seed {};
    double envelope = 0.0;
};

} // namespace zygote::reverb
