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

    In front of a tail with the decay time T60 (v0.6) the memory of each stage also loses what that decay
    asks for during its delay, 10^(-3 M_k / (T60 fs)). Seen along the decay the cascade is then exactly
    all-pass; with lossless stages the tail keeps faint echoes at M_k (an autocorrelation of 0.04).

    A change of delays, stages or coefficient while running crossfades over 30 ms along softStep(): the
    reads move from the old to the new delays, the coefficient glides, added and removed stages blend
    with their input. A change during a crossfade waits for its end. Allocation happens only in
    prepare(). */
class AllpassDiffuser
{
public:
    static constexpr int kMaxStages = 8;

    void prepare (double sampleRate, double maxDelaySeconds)
    {
        for (auto& l : lines)
            l.prepare ((int) std::ceil (maxDelaySeconds * sampleRate) + 4);
        fadeLength = std::max (1, (int) std::lround (0.030 * sampleRate));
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
        (diffusion amount), gain per sample of the stages' memories (1: lossless), stages that use -g (bit k: stage
        k): two channels with different patterns stay uncorrelated at low frequencies too. */
    void configure (const int* samples, int count, double g, double lossPerSample = 1.0, unsigned inverted = 0u) noexcept
    {
        Layout l;
        l.count = std::clamp (count, 0, kMaxStages);
        for (int i = 0; i < l.count; ++i)
        {
            const auto k = (std::size_t) i;
            l.delay[k] = std::clamp (samples[i], 1, lines[k].getMaxDelay());
            l.loss[k] = lossPerSample >= 1.0 ? 1.0 : std::pow (std::max (lossPerSample, 0.5), l.delay[k]);
            l.sign[k] = ((inverted >> i) & 1u) != 0u ? -1.0 : 1.0;
        }
        l.g = std::clamp (g, 0.0, 0.85);
        l.lossPerSample = lossPerSample;
        l.inverted = inverted;
        next = l;
        if (! running)
            now = next;
        else if (fade >= fadeLength)
            startFade();
    }
    void setDelays (const int* samples, int count) noexcept { configure (samples, count, next.g, next.lossPerSample, next.inverted); }
    void setCoefficient (double g) noexcept
    {
        const auto l = next;
        configure (l.delay.data(), l.count, g, l.lossPerSample, l.inverted);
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
            const double delayed = now.loss[(std::size_t) i] * line.read (now.delay[(std::size_t) i] - 1); // read before the push: d - 1 after it
            const double g = now.sign[(std::size_t) i] * now.g, v = y + g * delayed;
            line.push (v);
            y = delayed - g * v;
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
        for (int k = 0; k < now.count; ++k)
        {
            const double g = now.sign[(std::size_t) k] * now.g;
            auto& line = lines[(std::size_t) k];
            const int delay = now.delay[(std::size_t) k];
            const double loss = now.loss[(std::size_t) k];
            for (int done = 0; done < n;)
            {
                const int m = std::min ({ n - done, delay, kPiece });
                double* y = x + done;
                // Delay `delay` of the samples about to be pushed: delay - m of the last m ones.
                line.forEachPiece (delay - m, m, [&] (const double* d, int i, int count) { std::copy (d, d + count, delayed + i); });
                if (loss != 1.0)
                    for (int i = 0; i < m; ++i)
                        delayed[i] *= loss;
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
        std::array<double, kMaxStages> loss { 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0 }, sign { 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0 };
        int count = 0;
        double g = 0.0, lossPerSample = 1.0;
        unsigned inverted = 0u;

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
        const double f = softStep ((double) ++fade / fadeLength);
        double y = x;
        for (std::size_t i = 0; i < (std::size_t) std::max (before.count, now.count); ++i)
        {
            const bool was = (int) i < before.count, is = (int) i < now.count;
            auto& line = lines[i];
            const auto& from = was ? before : now;
            const auto& to = is ? now : before;
            const double a = from.sign[i] * before.g, b = to.sign[i] * now.g, g = a + f * (b - a);
            double delayed = from.loss[i] * line.read (from.delay[i] - 1);
            if (was && is)
                delayed += f * (now.loss[i] * line.read (now.delay[i] - 1) - delayed);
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
