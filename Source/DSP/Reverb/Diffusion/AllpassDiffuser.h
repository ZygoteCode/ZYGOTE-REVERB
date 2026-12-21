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
    stages) independently of the decay time of the late network. Allocation happens only in
    prepare(). */
class AllpassDiffuser
{
public:
    static constexpr int kMaxStages = 8;

    void prepare (double sampleRate, double maxDelaySeconds)
    {
        fs = sampleRate;
        for (auto& s : stages)
            s.line.prepare ((int) std::ceil (maxDelaySeconds * fs) + 4);
    }

    void reset() noexcept
    {
        for (auto& s : stages)
            s.line.reset();
    }

    /** Delays in samples (>= 1); count clamped to kMaxStages. */
    void setDelays (const int* samples, int count) noexcept
    {
        numStages = std::clamp (count, 0, kMaxStages);
        for (int i = 0; i < numStages; ++i)
            stages[(std::size_t) i].delay = std::clamp (samples[i], 1, stages[(std::size_t) i].line.getMaxDelay());
    }

    /** Allpass coefficient g in [0, 0.85] (diffusion amount). */
    void setCoefficient (double g) noexcept { coefficient = std::clamp (g, 0.0, 0.85); }

    double process (double x) noexcept
    {
        double y = x;
        for (int i = 0; i < numStages; ++i)
        {
            auto& s = stages[(std::size_t) i];
            const double delayed = s.line.read (s.delay - 1); // read before the push: d - 1 after it
            const double v = y + coefficient * delayed;
            s.line.push (v);
            y = delayed - coefficient * v;
        }
        return y;
    }

    /** Same for n samples in place: stage by stage, in pieces not longer than the stage's delay
        (within one piece no sample depends on another). */
    void process (double* x, int n) noexcept
    {
        constexpr int kPiece = 64;
        double v[kPiece], delayed[kPiece];
        for (int k = 0; k < numStages; ++k)
        {
            auto& s = stages[(std::size_t) k];
            for (int done = 0; done < n;)
            {
                const int m = std::min ({ n - done, s.delay, kPiece });
                double* y = x + done;
                // Delay s.delay of the samples about to be pushed: s.delay - m of the last m ones.
                s.line.forEachPiece (s.delay - m, m, [&] (const double* d, int i, int count) { std::copy (d, d + count, delayed + i); });
                for (int i = 0; i < m; ++i)
                {
                    v[i] = y[i] + coefficient * delayed[i];
                    y[i] = delayed[i] - coefficient * v[i];
                }
                s.line.push (v, m);
                done += m;
            }
        }
    }

    [[nodiscard]] int getNumStages() const noexcept { return numStages; }

private:
    struct Stage
    {
        DelayLine<double> line;
        int delay = 1;
    };

    std::array<Stage, kMaxStages> stages {};
    int numStages = 0;
    double coefficient = 0.0;
    double fs = 48000.0;
};

} // namespace zygote::reverb
