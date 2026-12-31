#pragma once

#include "DSP/Core/MathUtils.h"
#include "DSP/Core/Random.h"
#include "DSP/Core/Smoothing.h"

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
        atStart = { rng, previousTarget, nextTarget };
    }

    /** Sets the phase in cycles [0, 1). */
    void setPhase (double cycles) noexcept { phase = cycles - std::floor (cycles); }
    [[nodiscard]] double getPhase() const noexcept { return phase; }

    /** The same course again from the start: a render after a reset repeats itself. */
    void reset (double phaseCycles = 0.0) noexcept
    {
        setPhase (phaseCycles);
        rng = atStart.rng;
        previousTarget = atStart.previous;
        nextTarget = atStart.next;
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
    struct
    {
        Random rng;
        double previous = 0.0, next = 0.0;
    } atStart; // what the random shapes begin with
};

} // namespace zygote::reverb

namespace zygote::reverb
{
/** LFO evaluated at control rate (every `interval` samples) and linearly interpolated in
    between. Modulation rates are at most a few hertz, so at 1.5 kHz control rate (48 kHz / 32)
    the interpolation error is negligible, while the per-sample cost drops from a trigonometric
    call to one addition (measured with zygote_reverb_perf, docs/VALIDATION.md). The wrapped LFO
    runs at fs / interval, so its rates and its 2 ms slew keep their meaning.

    Its settings can change while it runs (v0.6): a new rate is reached over some 100 ms, a new shape or
    phase takes over from the old course in a crossfade of 50 ms. A new course that is asked for during a
    crossfade waits for its end. */
class ControlRateLfo
{
public:
    static constexpr int kInterval = 32;

    void prepare (double sampleRate) noexcept
    {
        now.lfo.prepare (sampleRate / kInterval);
        aRate = onePoleCoefficient (0.025, sampleRate / kInterval);
        fadeLength = std::max (1, (int) std::lround (0.050 * sampleRate));
    }
    void setShape (LfoShape s) noexcept
    {
        if (running && s != shape)
            waiting = true;
        shape = s;
        if (! running)
            now.lfo.setShape (s);
    }
    void setRate (double hz) noexcept
    {
        rate = hz;
        if (! running)
            settleRate();
    }
    /** For an oscillator that was at rest and joins others: it takes the rate that `other` has at this moment and glides with it, or
        begins with its own (nullptr). */
    void joinRate (const ControlRateLfo* other) noexcept
    {
        rateNow = other != nullptr ? other->rateNow : rate;
        rateStage = other != nullptr ? other->rateStage : rate;
        now.lfo.setRate (rateNow);
    }
    void setSeed (std::uint64_t seed) noexcept { now.lfo.setSeed (seed); }
    void setPhase (double cycles) noexcept
    {
        if (running)
        {
            phase = cycles;
            newPhase = waiting = true;
        }
        else
        {
            now.lfo.setPhase (cycles);
        }
    }
    [[nodiscard]] double getPhase() const noexcept { return now.lfo.getPhase(); }
    /** True while a course takes over from another one. */
    [[nodiscard]] bool isChanging() const noexcept { return waiting || fadeLeft > 0; }

    void reset (double phaseCycles = 0.0) noexcept
    {
        running = waiting = newPhase = false;
        fadeLeft = 0;
        now.lfo.setShape (shape);
        settleRate();
        now.lfo.reset (phaseCycles);
        now.current = now.lfo.next();
        now.step = 0.0;
        now.counter = 0;
    }

    /** Before it runs: goes to the value of the present phase and shape at once instead of within one interval. */
    void jump() noexcept
    {
        if (! running)
            now.start();
    }

    double next() noexcept
    {
        running = true;
        if (waiting && fadeLeft == 0)
        {
            before = now;
            now.lfo.setShape (shape);
            if (newPhase)
                now.lfo.setPhase (phase);
            now.start();
            waiting = newPhase = false;
            fadeLeft = fadeLength;
        }
        if (now.counter == 0 && rateNow != rate)
            glideRate();
        const double value = now.next();
        if (fadeLeft == 0)
            return value;
        const double old = before.next();
        return old + softStep (1.0 - (double) --fadeLeft / fadeLength) * (value - old);
    }

private:
    struct Course
    {
        Lfo lfo;
        double current = 0.0, step = 0.0;
        int counter = 0;

        void start() noexcept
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
    };
    void settleRate() noexcept
    {
        rateNow = rateStage = rate;
        now.lfo.setRate (rate);
    }
    void glideRate() noexcept
    {
        rateStage = rate + aRate * (rateStage - rate);
        rateNow = rateStage + aRate * (rateNow - rateStage);
        if (std::abs (rateNow - rate) + std::abs (rateStage - rate) < 1.0e-9 * (1.0 + rate))
            rateNow = rateStage = rate;
        now.lfo.setRate (rateNow);
        before.lfo.setRate (rateNow);
    }

    Course now, before;
    LfoShape shape = LfoShape::Sine;
    double rate = 0.0, rateNow = 0.0, rateStage = 0.0, aRate = 0.0; // Hz: asked for, in use, on the way
    double phase = 0.0;
    bool running = false, waiting = false, newPhase = false;
    int fadeLeft = 0, fadeLength = 1;
};

} // namespace zygote::reverb
