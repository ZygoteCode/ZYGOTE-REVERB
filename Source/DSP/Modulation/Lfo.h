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
        const double v = value();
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

    /** Value at the present phase; the phase does not move. */
    double value() noexcept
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

namespace zygote::reverb
{
/** LFO evaluated at control rate (every `interval` samples) and linearly interpolated in
    between. Modulation rates are at most a few hertz, so at 1.5 kHz control rate (48 kHz / 32)
    the interpolation error is negligible, while the per-sample cost drops from a trigonometric
    call to one addition (measured with zygote_reverb_perf, docs/VALIDATION.md). The wrapped LFO
    runs at fs / interval, so its rates and its 2 ms slew keep their meaning. */
class ControlRateLfo
{
public:
    static constexpr int kInterval = 32;

    void prepare (double sampleRate) noexcept { lfo.prepare (sampleRate / kInterval); }
    void setShape (LfoShape s) noexcept { lfo.setShape (s); }
    void setRate (double hz) noexcept { lfo.setRate (hz); }
    void setSeed (std::uint64_t seed) noexcept { lfo.setSeed (seed); }
    void setPhase (double cycles) noexcept { lfo.setPhase (cycles); }
    [[nodiscard]] double getPhase() const noexcept { return lfo.getPhase(); }

    void reset (double phaseCycles = 0.0) noexcept
    {
        lfo.reset (phaseCycles);
        current = lfo.next();
        step = 0.0;
        counter = 0;
    }

    /** Goes to the value of the present phase and shape at once instead of within one interval;
        for owners that smooth the step themselves. */
    void jump() noexcept
    {
        current = lfo.value();
        step = 0.0;
        counter = 0;
    }

    double next() noexcept
    {
        if (counter == 0)
        {
            const double target = lfo.next();
            step = (target - current) / kInterval;
            counter = kInterval;
        }
        --counter;
        current += step;
        return current;
    }

private:
    Lfo lfo;
    double current = 0.0, step = 0.0;
    int counter = 0;
};

} // namespace zygote::reverb
