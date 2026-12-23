#pragma once

#include "DSP/Core/MathUtils.h"

#include <array>
#include <vector>

namespace zygote::reverb
{
/** Plays a signal backwards in chunks (reverse delay, docs/MODULATION.md section 3.3).

    The input is cut into chunks of L samples. While chunk k + 1 is being recorded, chunk k plays
    from its last sample to its first, so a sound comes back reversed after L samples on average.
    Three separate memories take turns, one chunk each: one records, one plays, one finishes the
    crossfade of the chunk before. Each chunk is recorded with a short lead-in (the last F samples of
    the chunk before it), which is what the ending chunk plays while the next one fades in:
        gains sin(pi m / 2F) and cos(pi m / 2F), F = min(L / 4, 30 ms).
    (v0.6, soft windows: of softStep (m / F) instead of m / F, so the gains have no corners.)
    Every input sample is played with a total energy gain of sin^2 + cos^2 = 1; the operator norm is
    at most sqrt 2 (kGainBound, for the stability analysis). A new length starts with the next
    chunk, so changing the time never clicks. */
class ReverseChunks
{
public:
    static constexpr double kGainBound = 1.41421356237309504880;

    void prepare (double sampleRate, double maxSeconds)
    {
        maxLength = (int) std::ceil (maxSeconds * sampleRate);
        maxFade = std::max (4, (int) std::lround (0.030 * sampleRate));
        for (auto& m : memories)
            m.data.assign ((std::size_t) (maxLength + maxFade), 0.0f);
        length = nextLength = std::min (maxLength, (int) sampleRate / 2);
        reset();
    }

    void reset() noexcept
    {
        for (auto& m : memories)
        {
            m.written = m.left = 0;
            m.fadePhase = m.fadeStep = 0.0;
        }
        current = 0;
        length = nextLength;
        begin (0, fadeOf (length)); // the very first chunk fades out over its own beginning
        position = 0;
    }

    void setSoft (bool s) noexcept { soft = s; }
    void setLength (double samples) noexcept { nextLength = std::clamp ((int) std::lround (samples), 16, maxLength); }

    double process (double x) noexcept
    {
        // The next chunk starts recording its lead-in before this one ends.
        const int next = (current + 1) % 3;
        if (position == length - fadeOf (length))
            begin (next, fadeOf (length));
        push (memories[(std::size_t) current], x);
        if (position >= length - fadeOf (length))
            push (memories[(std::size_t) next], x);

        double y = 0.0;
        for (auto& m : memories)
            if (m.left > 0)
            {
                double g = 1.0;
                if (m.played < m.fadeIn)
                    g = std::sin (0.5 * kPi * shape ((m.played + 0.5) / m.fadeIn));
                if (m.fadeStep == 0.0 && m.left <= m.lead)
                    m.fadeOutWithin (m.left); // the lead-in
                if (m.fadeStep > 0.0)
                    g *= std::cos (0.5 * kPi * shape (std::min (1.0, m.fadePhase + 0.5 * m.fadeStep)));
                y += g * m.data[(std::size_t) m.left - 1];
                --m.left;
                ++m.played;
                m.fadePhase += m.fadeStep;
                if (m.fadePhase > 1.0 - 1.0e-9)
                    m.left = 0;
            }

        if (++position >= length)
        {
            // The finished chunk starts to play; the one before it fades out from where it is
            // (with a constant length: exactly over its lead-in).
            auto& finished = memories[(std::size_t) current];
            auto& before = memories[(std::size_t) ((current + 2) % 3)];
            const int fade = std::max (before.left > 0 ? std::min (before.left, before.lead) : 0, fadeOf (length));
            position = 0;
            current = next;
            length = lengthOf[(std::size_t) next];
            // The memory of the chunk before must be free again when the next lead-in starts.
            const int within = std::min (fade, length - fadeOf (length));
            if (before.left > 0)
                before.fadeOutWithin (std::min (before.left, within));
            finished.left = finished.written;
            finished.played = 0;
            finished.fadeStep = finished.fadePhase = 0.0;
            finished.fadeIn = within;
        }
        return y;
    }

private:
    struct Memory
    {
        std::vector<float> data; // lead-in, then the chunk
        int written = 0, lead = 0;
        int left = 0, played = 0, fadeIn = 1; // playback: samples left (read index + 1), samples played
        double fadePhase = 0.0, fadeStep = 0.0; // 0 .. 1 of the fade-out (step 0: not fading)

        void fadeOutWithin (int samples) noexcept { fadeStep = std::max (fadeStep, (1.0 - fadePhase) / std::max (1, samples)); }
    };

    [[nodiscard]] double shape (double t) const noexcept { return soft ? softStep (t) : t; }
    [[nodiscard]] int fadeOf (int n) const noexcept { return std::min (n / 4, maxFade); }

    void begin (int index, int lead) noexcept
    {
        auto& m = memories[(std::size_t) index];
        m.written = 0;
        m.lead = lead;
        m.left = 0;
        m.fadePhase = m.fadeStep = 0.0;
        lengthOf[(std::size_t) index] = nextLength;
    }

    static void push (Memory& m, double x) noexcept
    {
        if (m.written < (int) m.data.size())
            m.data[(std::size_t) m.written++] = (float) x;
    }

    bool soft = false;
    std::array<Memory, 3> memories;
    std::array<int, 3> lengthOf { 1000, 1000, 1000 };
    int maxLength = 1000, maxFade = 100;
    int current = 0, position = 0, length = 1000, nextLength = 1000;
};
} // namespace zygote::reverb
