#pragma once

#include "DSP/Filters/Biquad.h"

#include <vector>

namespace zygote::reverb
{
/** A biquad that can be retuned or switched off while it runs: the old and the new filter crossfade
    over 30 ms along softStep() ("off" is a plain wire, which costs nothing once reached). A filter far from the old
    tuning warms up on the last ~10 ms of input before it fades in (v0.5). A change during a
    crossfade waits for its end, so a control that keeps moving is followed in 30 ms steps. Moving
    the coefficients instead would not do: for a cut at a low frequency nearly the whole change of
    the response sits in the last thousandth of the way. Before the first sample after reset() new
    settings apply at once. */
class FadingBiquad
{
public:
    void prepare (double sampleRate)
    {
        increment = 1.0 / (0.030 * sampleRate);
        int size = 1;
        while (size < (int) (0.010 * sampleRate))
            size *= 2;
        history.assign ((std::size_t) size, 0.0); // the last ~10 ms of input, to warm a new filter up
        historyPos = 0;
    }

    void reset() noexcept
    {
        now = next;
        filter.setCoefficients (now.coefficients);
        filter.reset();
        fade = 1.0;
        running = false;
    }

    void set (const BiquadCoefficients& c, bool on = true) noexcept
    {
        next = { c, on };
        if (! running)
        {
            now = next;
            filter.setCoefficients (c);
        }
        else if (fade >= 1.0)
        {
            start();
        }
    }

    double process (double x) noexcept
    {
        running = true;
        remember (x);
        if (fade >= 1.0)
            return now.on ? filter.process (x) : x;
        fade = std::min (1.0, fade + increment);
        const double a = before.on ? old.process (x) : x, b = now.on ? filter.process (x) : x;
        if (fade >= 1.0)
            start(); // towards the newest settings, if they changed meanwhile
        else
            return a + softStep (fade) * (b - a);
        return b;
    }

    void process (double* x, int n) noexcept
    {
        running = true;
        for (int i = 0; i < n; ++i)
        {
            if (fade >= 1.0 && ! now.on)
            {
                for (int j = i; j < n; ++j)
                    remember (x[j]); // a plain wire, but a later filter can warm up on it
                return;
            }
            x[i] = process (x[i]);
        }
    }

private:
    struct Setting
    {
        BiquadCoefficients coefficients;
        bool on = false;

        [[nodiscard]] bool operator== (const Setting& o) const noexcept
        {
            const auto &a = coefficients, &b = o.coefficients;
            return on == o.on && (! on || (a.b0 == b.b0 && a.b1 == b.b1 && a.b2 == b.b2 && a.a1 == b.a1 && a.a2 == b.a2));
        }
    };

    void start() noexcept
    {
        if (next == now)
            return;
        before = now;
        old = filter;
        now = next;
        filter.setCoefficients (now.coefficients);
        // Close to the old tuning the new filter goes on from the old state. Further away that state
        // means something else (a low cut moved from 1 kHz to 25 Hz would thump for longer than the
        // fade): empty is better there, because these cuts settle within the fade or hardly touch
        // what they pass.
        auto poleFrequency = [] (const BiquadCoefficients& c) { return 1.0 + c.a1 + c.a2; }; // squared, roughly
        const double ratio = before.on ? poleFrequency (now.coefficients) / poleFrequency (before.coefficients) : 0.0;
        if (! (ratio > 0.8 && ratio < 1.25))
        {
            // v0.5: rather than empty (its onset was a transient inside the crossfade), the new filter
            // starts as if it had always been there: it runs once over the last ~10 ms of input.
            filter.reset();
            const int size = (int) history.size();
            for (int k = 0; k < size; ++k)
                (void) filter.process (history[(std::size_t) ((historyPos + k) & (size - 1))]);
        }
        fade = 0.0;
    }

    void remember (double x) noexcept
    {
        if (history.empty())
            return;
        history[(std::size_t) historyPos] = x;
        historyPos = (historyPos + 1) & ((int) history.size() - 1);
    }

    Biquad filter, old;
    Setting now, before, next;
    double fade = 1.0, increment = 0.001;
    bool running = false;
    std::vector<double> history; // power-of-two ring
    int historyPos = 0;
};
} // namespace zygote::reverb
