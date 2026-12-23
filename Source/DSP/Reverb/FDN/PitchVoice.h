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
        fadeStep = 1.0 / (0.030 * fs);
        started = false;
        fade = 1.0;
        setRatio (2.0);
        setCutoff (8000.0);
        reset();
    }

    void reset() noexcept
    {
        line.reset();
        restart();
        age = kSettled;
    }

    /** Starts from silence without clearing the memory: what was written before is never read. The heads
        start where setPhase() put them, at the newest ratio: the same input gives the same output. */
    void restart() noexcept
    {
        if (next.ratio != now.ratio)
            tune (false);
        fade = 1.0;
        now.phase = startPhase;
        lowpass.reset();
        age = 0;
    }

    /** v0.6: begins without corners after restart(). */
    void setSoft (bool s) noexcept { soft = s; }
    void setPhase (double p) noexcept { startPhase = now.phase = p - std::floor (p); }

    /** A new ratio while the voice sounds crossfades from the old heads to the new ones (30 ms, v0.5):
        both read the same line, and a convex mix of two passive shifters is passive. While a crossfade
        runs, the newest ratio waits for its end: across unison the heads read other places. */
    void setRatio (double r) noexcept
    {
        const double wanted = std::clamp (r, 0.25, 4.0);
        if (wanted == next.ratio && started)
            return;
        next = {};
        next.ratio = wanted;
        next.count = next.ratio >= 1.0 ? 2 : 4;
        const double slope = std::abs (next.ratio - 1.0);
        next.increment = slope / grain;
        double worst = 1.0;
        const double spacing = 1.0 / (next.count * next.ratio); // phase distance between two reads of the same input sample
        for (int s = 0; s < 64; ++s)
        {
            double sum = 0.0;
            for (double p = spacing * s / 64.0; p < 1.0; p += spacing)
                sum += window (p, next.count);
            worst = std::max (worst, sum / next.ratio);
        }
        next.scale = slope > 0.0 ? 1.0 / std::sqrt (worst) : 1.0;
        if (fade >= 1.0)
            tune (started);
    }

    void setCutoff (double hz) noexcept
    {
        cutoff = hz;
        updateFilter();
    }

    /** x <- (1 - amount) x + amount shifted(x): a convex combination, hence passive too. */
    void process (double* x, int count, double amount) noexcept
    {
        started = true;
        for (int n = 0; n < count; ++n)
        {
            push (x[n]);
            double shifted = read (now);
            if (fade < 1.0)
            {
                fade = std::min (1.0, fade + fadeStep);
                const double old = read (before);
                shifted = old + softStep (fade) * (shifted - old);
                if (fade >= 1.0 && next.ratio != now.ratio) // it has moved on meanwhile
                    tune (true);
            }
            x[n] += amount * (shifted - x[n]);
        }
    }

    /** Same with an amount of its own for every sample (v0.6). */
    void process (double* x, int count, const double* amount) noexcept
    {
        for (int n = 0; n < count; ++n)
            process (x + n, 1, amount[n]);
    }

    /** Fills the delay line without producing anything. */
    void listen (const double* x, int count) noexcept
    {
        started = true;
        for (int n = 0; n < count; ++n)
            push (x[n]);
        fade = 1.0; // not heard: a ratio change needs no crossfade
        if (next.ratio != now.ratio)
            tune (false);
    }

    /** Mean extra delay of the shifted path, and its mean power gain for noise-like signals (dB). */
    [[nodiscard]] double meanDelay() const noexcept { return 0.5 * grain; }
    [[nodiscard]] double meanLossDb() const noexcept { return 10.0 * std::log10 (next.scale * next.scale * 0.375 * 4.0 / next.count); }

private:
    struct Heads
    {
        double ratio = 2.0, increment = 0.0, scale = 1.0, phase = 0.0;
        int count = 2;
    };

    /** Puts the newest heads to work, at the phase of the present ones. */
    void tune (bool crossfade) noexcept
    {
        if (crossfade)
        {
            before = now;
            fade = 0.0;
        }
        const double phase = now.phase;
        now = next;
        now.phase = phase;
        updateFilter();
    }

    [[nodiscard]] static double window (double p, int heads) noexcept // Hann with unit sum over the heads
    {
        const double s = std::sin (kPi * p);
        return s * s * 2.0 / heads;
    }
    /** One output sample of a set of heads (advances its phase). */
    double read (Heads& h) noexcept
    {
        double sum = 0.0;
        for (int k = 0; k < h.count; ++k)
        {
            double p = h.phase + (double) k / h.count;
            if (p >= 1.0)
                p -= 1.0;
            const double d = 1.0 + grain * (h.ratio >= 1.0 ? 1.0 - p : p);
            if (d + 2.0 < age)
                sum += window (p, h.count) * line.readHermite (d);
        }
        h.phase += h.increment;
        if (h.phase >= 1.0)
            h.phase -= 1.0;
        return h.scale * sum;
    }
    void push (double x) noexcept
    {
        double in = lowpass.process (x);
        if (age < kSettled)
        {
            const double t = std::min (1.0, ++age / (0.005 * fs)); // begins softly after restart()
            in *= soft ? softStep (t) : smoothStep (t);
            if (age > (int) grain + 8)
                age = kSettled;
        }
        line.push (in);
    }
    void updateFilter() noexcept
    {
        const double limit = 0.42 * fs / std::max (1.0, now.ratio);
        lowpass.set (designBiquad (FilterType::LowPass, std::clamp (cutoff, 200.0, limit), 0.70710678118654752440, 0.0, fs));
    }

    DelayLine<double> line;
    FadingBiquad lowpass;
    double fs = 48000.0, grain = 3840.0, cutoff = 8000.0;
    Heads now, before, next;           // the heads in use, during a crossfade the previous ones; the newest asked for
    double fade = 1.0, fadeStep = 0.0; // 0 .. 1 from `before` to `now`
    double startPhase = 0.0;
    bool started = false, soft = false;
    static constexpr int kSettled = 1 << 30;
    int age = kSettled; // samples written since restart()
};
} // namespace zygote::reverb
