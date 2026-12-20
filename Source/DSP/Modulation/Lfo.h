#pragma once

#include "DSP/Core/MathUtils.h"
#include "DSP/Core/Random.h"

namespace zygote::reverb
{
enum class LfoShape
{
    Sine,
    Triangle,
    Saw,          // rising, smoothed at the wrap (see below)
    SmoothRandom, // cosine-interpolated random targets, one per cycle
    SampleHold,   // random steps, one per cycle, slewed by a short one-pole
};

/** Low-frequency oscillator with a phase accumulator in double precision, output in [-1, 1].
    - Phase offsets give multi-phase (multi-voice, L/R) modulation from one rate.
    - Random shapes draw from a seeded generator: same seed, same movement (reproducible presets).
    - Discontinuous shapes are smoothed (saw wrap and sample-and-hold steps pass a one-pole of
      ~2 ms), because a step in a delay-modulation signal is a step in pitch, i.e. a click.
    Allocation-free. */
class Lfo
{
public:
    void prepare (double sampleRate) noexcept
    {
        fs = sampleRate;
        aSlew = std::exp (-1.0 / (0.002 * fs));
    }

    void setShape (LfoShape s) noexcept { shape = s; }
    void setRate (double hz) noexcept { increment = std::max (0.0, hz) / fs; }
    void setSeed (std::uint64_t seed) noexcept
    {
        rng.setSeed (seed);
        previousTarget = rng.nextBipolar();
        nextTarget = rng.nextBipolar();
    }

    /** Sets the phase in cycles [0, 1). */
    void setPhase (double cycles) noexcept { phase = cycles - std::floor (cycles); }
    [[nodiscard]] double getPhase() const noexcept { return phase; }

    void reset (double phaseCycles = 0.0) noexcept
    {
        setPhase (phaseCycles);
        slewed = 0.0;
        held = 0.0;
    }

    double next() noexcept
    {
        double v = 0.0;
        switch (shape)
        {
            case LfoShape::Sine:     v = std::sin (kTwoPi * phase); break;
            case LfoShape::Triangle: v = 1.0 - 4.0 * std::abs (phase - 0.5); break;
            case LfoShape::Saw:      v = slew (2.0 * phase - 1.0); break;
            case LfoShape::SmoothRandom:
            {
                const double t = 0.5 - 0.5 * std::cos (kPi * phase);
                v = previousTarget + t * (nextTarget - previousTarget);
                break;
            }
            case LfoShape::SampleHold: v = slew (held); break;
        }

        phase += increment;
        if (phase >= 1.0)
        {
            phase -= std::floor (phase);
            previousTarget = nextTarget;
            nextTarget = rng.nextBipolar();
            held = rng.nextBipolar();
        }
        return v;
    }

private:
    double slew (double x) noexcept
    {
        slewed = x + aSlew * (slewed - x);
        return slewed;
    }

    double fs = 48000.0, aSlew = 0.0;
    LfoShape shape = LfoShape::Sine;
    double phase = 0.0, increment = 0.0;
    Random rng;
    double previousTarget = 0.0, nextTarget = 0.0, held = 0.0, slewed = 0.0;
};

} // namespace zygote::reverb
