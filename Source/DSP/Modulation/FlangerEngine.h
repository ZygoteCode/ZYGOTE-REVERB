#pragma once

#include "DSP/Core/DelayLine.h"
#include "DSP/Core/Smoothing.h"
#include "DSP/Modulation/Lfo.h"

namespace zygote::reverb
{
enum class FlangerMode
{
    Classic,     // y = x + mix * x(t - tau)
    ThroughZero, // y = x(t - D0) + mix * x(t - tau), tau sweeping across D0
};

struct FlangerSettings
{
    FlangerMode mode = FlangerMode::Classic;
    double manualMs = 2.0;       // centre delay D0 (0.1 .. 10 ms)
    double depth = 0.8;          // 0 .. 1, sweep as a fraction of D0
    double rateHz = 0.25;
    LfoShape shape = LfoShape::Triangle;
    double feedback = 0.0;       // -0.95 .. 0.95 (sign = feedback polarity)
    double mix = 1.0;            // -1 .. 1 (sign = polarity of the delayed path)
    double stereoPhase = 0.25;   // right-channel LFO phase offset (cycles)
    // Modulation EQ (v0.3): sweep depth below the crossover, as a fraction of the depth above it.
    double lowDepth = 1.0;       // 0 .. 1
    double crossoverHz = 300.0;
};

/** Flanger (docs/MODULATION.md section 6): a comb filter whose delay is swept.

    Classic feedforward comb y = x + g x(t - tau): notches at f_k = (2k + 1) / (2 tau) for g > 0
    (at f_k = k / tau for g < 0); with feedback v = x + fb y_d the peaks sharpen, |fb| < 1 keeps the
    pole radius |fb|^(1/tau) < 1. Through-zero: the reference path is delayed by D0 and the swept
    path crosses it (tau in [D0 (1 - depth), D0 (1 + depth)]); at tau = D0 with mix = -1 the two
    paths cancel completely, which a classic flanger (reference at zero delay) can never do.
    TZF output therefore lags the input by D0 (at most 10 ms) inside this node — a wet-path delay
    inside the routing graph, not plug-in latency. Hermite fractional reads; the LFO is smoothed at
    its corners (Lfo), so the sweep never steps. Unlike a chorus (5-30 ms, pitch movement) a
    flanger works below ~10 ms where the comb's notches, not the pitch shift, are heard; unlike a
    phaser its notches are harmonically spaced (delay, not allpass phase). */
class FlangerEngine
{
public:
    void prepare (double sampleRate);
    void reset() noexcept;
    void setSettings (const FlangerSettings& s) noexcept;
    void process (double inL, double inR, double& outL, double& outR) noexcept;

private:
    double processChannel (int c, double x, double lfoValue) noexcept;

    double fs = 48000.0;
    FlangerSettings settings;
    DelayLine<double> line[2];
    ControlRateLfo lfo[2];
    double fbState[2] {};
    OnePoleSmoother manual, depth, feedback, mix;
};

} // namespace zygote::reverb
