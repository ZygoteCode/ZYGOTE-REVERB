#pragma once

#include "DSP/Core/DelayLine.h"
#include "DSP/Filters/FadingBiquad.h"

namespace zygote::reverb
{
/** Granular pitch shifter for one recirculating line (shimmer, docs/FDN_THEORY.md section 10).

        y[n] = c sum_k w(p_k) x(n - d_k),   p_k = p + k / K,   w = Hann, normalised so that sum_k w = 1
        d_k  = D (1 - p_k) for ratios r > 1 (the read head catches up), D p_k for r < 1

    so every head reads at r times the speed. Two heads for r >= 1, four below (each input sample
    must be read often enough). With convex weights, Cauchy-Schwarz gives
        ||y||^2 <= sup_t ( sum over the reads of t of w / r ) ||x||^2,
    which is 1 when K r is an integer >= 2 and slightly more otherwise: c = 1 / sqrt(sup) makes the
    shifter passive, so it can sit inside the feedback network without touching its stability
    proof. A second-order Butterworth low-pass keeps the octave-up reads from aliasing. */
class PitchVoice
{
public:
    void prepare (double sampleRate, double grainSeconds)
    {
        fs = sampleRate;
        grain = grainSeconds * fs;
        line.prepare ((int) std::ceil (grain) + 64);
        lowpass.prepare (fs);
        reset();
        setRatio (2.0);
        setCutoff (8000.0);
    }

    void reset() noexcept
    {
        line.reset();
        lowpass.reset();
        age = kSettled;
    }

    /** Starts from silence without clearing the memory: what was written before is never read. */
    void restart() noexcept
    {
        lowpass.reset();
        age = 0;
    }

    void setPhase (double p) noexcept { phase = p - std::floor (p); }

    void setRatio (double r) noexcept
    {
        ratio = std::clamp (r, 0.25, 4.0);
        heads = ratio >= 1.0 ? 2 : 4;
        const double slope = std::abs (ratio - 1.0);
        increment = slope / grain;
        double worst = 1.0;
        const double spacing = 1.0 / (heads * ratio); // phase distance between two reads of the same input sample
        for (int s = 0; s < 64; ++s)
        {
            double sum = 0.0;
            for (double p = spacing * s / 64.0; p < 1.0; p += spacing)
                sum += window (p);
            worst = std::max (worst, sum / ratio);
        }
        scale = slope > 0.0 ? 1.0 / std::sqrt (worst) : 1.0;
        updateFilter();
    }

    void setCutoff (double hz) noexcept
    {
        cutoff = hz;
        updateFilter();
    }

    /** x <- (1 - amount) x + amount shifted(x): a convex combination, hence passive too. */
    void process (double* x, int count, double amount) noexcept
    {
        for (int n = 0; n < count; ++n)
        {
            push (x[n]);
            double sum = 0.0;
            for (int k = 0; k < heads; ++k)
            {
                double p = phase + (double) k / heads;
                if (p >= 1.0)
                    p -= 1.0;
                const double d = 1.0 + grain * (ratio >= 1.0 ? 1.0 - p : p);
                if (d + 2.0 < age)
                    sum += window (p) * line.readHermite (d);
            }
            phase += increment;
            if (phase >= 1.0)
                phase -= 1.0;
            x[n] += amount * (scale * sum - x[n]);
        }
    }

    /** Fills the delay line without producing anything. */
    void listen (const double* x, int count) noexcept
    {
        for (int n = 0; n < count; ++n)
            push (x[n]);
    }

    /** Mean extra delay of the shifted path, and its mean power gain for noise-like signals (dB). */
    [[nodiscard]] double meanDelay() const noexcept { return 0.5 * grain; }
    [[nodiscard]] double meanLossDb() const noexcept { return 10.0 * std::log10 (scale * scale * 0.375 * 4.0 / heads); }

private:
    [[nodiscard]] double window (double p) const noexcept // Hann with unit sum over the heads
    {
        const double s = std::sin (kPi * p);
        return s * s * 2.0 / heads;
    }
    void push (double x) noexcept
    {
        double in = lowpass.process (x);
        if (age < kSettled)
        {
            in *= smoothStep (std::min (1.0, ++age / (0.005 * fs))); // begins softly after restart()
            if (age > (int) grain + 8)
                age = kSettled;
        }
        line.push (in);
    }
    void updateFilter() noexcept
    {
        const double limit = 0.42 * fs / std::max (1.0, ratio);
        lowpass.set (designBiquad (FilterType::LowPass, std::clamp (cutoff, 200.0, limit), 0.70710678118654752440, 0.0, fs));
    }

    DelayLine<double> line;
    FadingBiquad lowpass;
    double fs = 48000.0, grain = 3840.0, ratio = 2.0, increment = 0.0, phase = 0.0, scale = 1.0, cutoff = 8000.0;
    static constexpr int kSettled = 1 << 30;
    int heads = 2, age = kSettled; // samples written since restart()
};
} // namespace zygote::reverb
