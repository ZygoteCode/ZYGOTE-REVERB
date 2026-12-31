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
    // v0.7: the chorus of the classic boxes. All voices keep step with one LFO; left and right have the same voices, the
    // right ones `stereoPhase` (cycles) ahead. `voices` counts those of one side (at most 4).
    bool classic = false;
    double stereoPhase = 0.25;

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
    Classic mode (v0.7): y_c = 1/sqrt(V) sum_v x_c(t - D - S pos_v - depth m(t; v / V + c phase)), c = 0 (left), 1 (right), one
    rate for all: a fixed picture that repeats, as in bucket-brigade choruses. Width mixes the two sides.
    Changes while running never make a read jump (v0.6): delays, depths and gains move through
    SoftSmoothers, and a new shape, rate or phase of the LFOs takes over as ControlRateLfo describes. */
class ChorusEngine
{
public:
    static constexpr int kMaxVoices = 8, kMaxPerSide = 4;

    void prepare (double sampleRate);
    void reset() noexcept;
    void setSettings (const ChorusSettings& s) noexcept;
    void process (double inL, double inR, double& outL, double& outR) noexcept;

private:
    struct Voice
    {
        ControlRateLfo lfo, random;
        int source = 0;
        SoftSmoother centre;             // delay in the middle of the movement, samples
        SoftSmoother left, right, share; // output gains, part of the feedback average
    };

    void settle() noexcept;
    void takePlaces() noexcept;

    double fs = 48000.0;
    ChorusSettings settings, requested;
    bool configured = false, running = false;
    enum Bank { Ensemble, Classic, kBanks };
    [[nodiscard]] int voicesIn (int bank) const noexcept;
    [[nodiscard]] double phaseOf (int bank, int v) const noexcept;
    std::array<int, kBanks> atWork {};  // voices at work in each bank, those that fade out included
    int moving = 0;                        // samples until every fade has ended
    bool phasesWaiting = false;            // the classic voices get their new places when their LFOs are free
    DelayLine<double> lineL, lineR;       // band above the modulation crossover (all of it at low depth 100 %)
    DelayLine<double> lowL, lowR;         // band below the crossover
    DelayLine<double> fullL, fullR;       // Classic: all of it, without the turn of phase the two bands add up to
    SoftSmoother pure;                    // Classic: 1 while the modulation EQ has nothing to do
    SvfState splitLoL[2], splitLoR[2], splitHiL[2], splitHiR[2]; // Linkwitz-Riley 4th order (two stages each)
    GlidingSplit crossover;
    std::array<Voice, kBanks * kMaxVoices> voices; // one bank per mode: a change of mode fades from one to the other
    SoftSmoother depthSmoothed, feedbackSmoothed, lowDepth, randomness;
    double fbSignal = 0.0;
};

} // namespace zygote::reverb
