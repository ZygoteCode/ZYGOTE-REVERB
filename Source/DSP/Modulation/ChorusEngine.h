#pragma once

#include "DSP/Core/DelayLine.h"
#include "DSP/Eq/EqBand.h"
#include "DSP/Core/Smoothing.h"
#include "DSP/Modulation/GlidingSplit.h"
#include "DSP/Modulation/Lfo.h"

#include <array>

namespace zygote::reverb
{
struct ChorusSettings
{
    int voices = 3;              // 1 .. 8
    double delayMs = 14.0;       // centre delay of the voices
    double spreadMs = 6.0;       // voices spread their centre delays over +- spread/2
    double depthMs = 2.5;        // modulation depth (peak)
    double rateHz = 0.35;
    LfoShape shape = LfoShape::Sine;
    double randomness = 0.25;    // 0 .. 1 blend of a per-voice smooth-random LFO
    double stereoSpread = 1.0;   // 0 .. 1 pan spread of the voices
    double feedback = 0.0;       // -0.7 .. 0.7
    // Modulation EQ (v0.3): depth below the crossover, as a fraction of the depth above it.
    double lowDepth = 1.0;       // 0 .. 1
    double crossoverHz = 300.0;

    [[nodiscard]] bool operator== (const ChorusSettings&) const = default;
};

/** Multi-voice chorus (docs/MODULATION.md section 5). Voice v (0 .. V-1):
        tau_v(n) = D + S (v / (V-1) - 1/2) + depth * m_v(n)
        m_v      = (1 - rho) LFO(rate * (1 + 0.07 (v - (V-1)/2)), phase v / V) + rho R_v(n)
    i.e. evenly spread phases (multi-phase LFO), slightly detuned rates and a seeded smooth-random
    component so the movement is not a recognisable single period. Voices read alternately from the
    left and right input lines (stereo is preserved), are panned across the field with a constant-
    power law, and are summed with 1/sqrt(V) so that loudness hardly depends on the voice count.
    The pitch deviation of a voice is Delta f / f = -d tau / dt = -depth 2 pi rate cos(.) for the
    sine, i.e. at most 2 pi depth rate (e.g. 2.5 ms at 0.35 Hz -> 0.55 %, about 9.5 cents).
    Feedback (|fb| <= 0.7) returns the plain average of the voices, (1/V) sum_v y_v, to both input
    lines: an average of |H| <= 1 paths has |H| <= 1, so the loop gain is at most |fb| < 1 for any
    voice count. (Feeding back the panned output instead would be unsafe: with 8 voices the
    panned sum reaches sum_v cos(.) / sqrt(8) ~ 2 at low frequencies, i.e. a loop gain of 1.4 at
    fb = 0.7 — found by the gain-bound analysis of the routing graph, docs/ROUTING.md.)
    Wet output only.
    Changes while running never make a read jump: every voice keeps the delay it had, and the
    distance to its new delay (whatever moved: delay, spread, shape, randomness, phases) dies out
    with a time constant of 50 ms. Voices and pans fade with 20 ms. */
class ChorusEngine
{
public:
    static constexpr int kMaxVoices = 8;

    void prepare (double sampleRate);
    void reset() noexcept;
    void setSettings (const ChorusSettings& s) noexcept;
    void process (double inL, double inR, double& outL, double& outR) noexcept;

private:
    struct Voice
    {
        ControlRateLfo lfo, random;
        double centre = 0.0;
        int source = 0;
        double left = 0.0, right = 0.0, share = 0.0;                   // output gains, part of the feedback average
        double leftTarget = 0.0, rightTarget = 0.0, shareTarget = 0.0;
        double tau = 0.0, tauLow = 0.0;                                // delays of the last sample
        double lag = 0.0, lagLow = 0.0;                                // distance to where they should be
        double lagSpeed = 0.0, lagLowSpeed = 0.0;                      // its speed (critically damped, v0.5)
    };

    void settle() noexcept;

    double fs = 48000.0;
    ChorusSettings settings, requested;
    bool configured = false, running = false, rejoin = false;
    int voicesRunning = 0, moving = 0; // samples until every fade has ended
    double lagW = 0.0, lagDecay = 0.0, aGain = 0.0;
    DelayLine<double> lineL, lineR;       // band above the modulation crossover (all of it at low depth 100 %)
    DelayLine<double> lowL, lowR;         // band below the crossover
    SvfState splitLoL[2], splitLoR[2], splitHiL[2], splitHiR[2]; // Linkwitz-Riley 4th order (two stages each)
    GlidingSplit crossover;
    double lowDepth = 1.0;
    std::array<Voice, kMaxVoices> voices;
    OnePoleSmoother depthSmoothed, feedbackSmoothed;
    double fbSignal = 0.0;
};

} // namespace zygote::reverb
