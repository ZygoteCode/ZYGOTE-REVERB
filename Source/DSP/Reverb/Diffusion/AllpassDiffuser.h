#pragma once

#include "DSP/Core/DelayLine.h"

#include <array>

namespace zygote::reverb
{
/** Series of Schroeder allpass sections (docs/FDN_THEORY.md section 5):

        H_k(z) = (-g + z^-M_k) / (1 - g z^-M_k),     |H_k(e^jw)| = 1 for |g| < 1

    implemented as v = x + g v[n - M]; y = -g v + v[n - M]. Each section turns one impulse into a
    decaying train of echoes spaced M_k apart, so a cascade multiplies echo density while leaving
    the long-term magnitude response flat: diffusion is controlled (by g and the number of
    stages) independently of the decay time of the late network.

    A change of delays, stages or coefficient while running crossfades over 20 ms: the reads move
    from the old to the new delays, the coefficient glides, added and removed stages blend with
    their input. A change during a crossfade waits for its end. Allocation happens only in
    prepare(). */
class AllpassDiffuser
{
public:
    static constexpr int kMaxStages = 8;

    void prepare (double sampleRate, double maxDelaySeconds)
    {
        for (auto& l : lines)
            l.prepare ((int) std::ceil (maxDelaySeconds * sampleRate) + 4);
        fadeLength = std::max (1, (int) std::lround (0.020 * sampleRate));
        settle();
    }

    void reset (bool clearMemory = true) noexcept
    {
        for (auto& l : lines)
            l.reset (clearMemory);
        settle();
    }
    template <typename F>
    void forEachBuffer (F&& f) noexcept // see DelayLine
    {
        for (auto& l : lines)
            l.forEachBuffer (f);
    }

    /** Delays in samples (>= 1), count clamped to kMaxStages, allpass coefficient g in [0, 0.85]
        (diffusion amount). */
    void configure (const int* samples, int count, double g) noexcept
    {
        Layout l;
        l.count = std::clamp (count, 0, kMaxStages);
        for (int i = 0; i < l.count; ++i)
            l.delay[(std::size_t) i] = std::clamp (samples[i], 1, lines[(std::size_t) i].getMaxDelay());
        l.g = std::clamp (g, 0.0, 0.85);
        next = l;
        if (! running)
            now = next;
        else if (fade >= fadeLength)
            startFade();
    }
    void setDelays (const int* samples, int count) noexcept { configure (samples, count, next.g); }
    void setCoefficient (double g) noexcept
    {
        const auto l = next;
        configure (l.delay.data(), l.count, g);
    }

    double process (double x) noexcept
    {
        running = true;
        if (fade < fadeLength)
            return processFading (x);
        double y = x;
        for (int i = 0; i < now.count; ++i)
        {
            auto& line = lines[(std::size_t) i];
            const double delayed = line.read (now.delay[(std::size_t) i] - 1); // read before the push: d - 1 after it
            const double v = y + now.g * delayed;
            line.push (v);
            y = delayed - now.g * v;
        }
        return y;
    }

    /** Same for n samples in place: stage by stage, in pieces not longer than the stage's delay
        (within one piece no sample depends on another). */
    void process (double* x, int n) noexcept
    {
        running = true;
        for (; n > 0 && fade < fadeLength; --n, ++x)
            *x = processFading (*x);
        constexpr int kPiece = 64;
        double v[kPiece], delayed[kPiece];
        const double g = now.g;
        for (int k = 0; k < now.count; ++k)
        {
            auto& line = lines[(std::size_t) k];
            const int delay = now.delay[(std::size_t) k];
            for (int done = 0; done < n;)
            {
                const int m = std::min ({ n - done, delay, kPiece });
                double* y = x + done;
                // Delay `delay` of the samples about to be pushed: delay - m of the last m ones.
                line.forEachPiece (delay - m, m, [&] (const double* d, int i, int count) { std::copy (d, d + count, delayed + i); });
                for (int i = 0; i < m; ++i)
                {
                    v[i] = y[i] + g * delayed[i];
                    y[i] = delayed[i] - g * v[i];
                }
                line.push (v, m);
                done += m;
            }
        }
    }

    [[nodiscard]] int getNumStages() const noexcept { return next.count; }

private:
    struct Layout
    {
        std::array<int, kMaxStages> delay {};
        int count = 0;
        double g = 0.0;

        [[nodiscard]] bool operator== (const Layout&) const = default;
    };

    void settle() noexcept
    {
        now = next;
        fade = fadeLength;
        running = false;
    }

    void startFade() noexcept
    {
        if (next == now)
            return;
        before = now;
        now = next;
        for (int i = before.count; i < now.count; ++i)
            lines[(std::size_t) i].reset(); // a stage switched on starts empty, and its input fades in
        fade = 0;
    }

    double processFading (double x) noexcept
    {
        const double f = smoothStep ((double) ++fade / fadeLength);
        const double g = before.g + f * (now.g - before.g);
        double y = x;
        for (std::size_t i = 0; i < (std::size_t) std::max (before.count, now.count); ++i)
        {
            const bool was = (int) i < before.count, is = (int) i < now.count;
            auto& line = lines[i];
            double delayed = line.read ((was ? before : now).delay[i] - 1);
            if (was && is)
                delayed += f * (line.read (now.delay[i] - 1) - delayed);
            const double v = y + g * delayed;
            line.push (was ? v : f * v);
            const double out = delayed - g * v;
            y = (was && is) ? out : y + (is ? f : 1.0 - f) * (out - y);
        }
        if (fade >= fadeLength)
            startFade(); // towards the newest settings, if they changed meanwhile
        return y;
    }

    std::array<DelayLine<double>, kMaxStages> lines;
    Layout now, before, next;
    int fade = 1, fadeLength = 1; // samples; no crossfade is running when they are equal
    bool running = false;
};

} // namespace zygote::reverb
