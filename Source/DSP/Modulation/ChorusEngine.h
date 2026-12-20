#pragma once

#include "DSP/Core/DelayLine.h"
#include "DSP/Core/Smoothing.h"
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
    Feedback (|fb| <= 0.7) returns the voice sum to the inputs; with |H_voice| <= 1 the loop gain
    is at most |fb| < 1. Wet output only. */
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
        Lfo lfo, random;
        double centre = 0.0;
        double panL = 0.7071, panR = 0.7071;
        int source = 0;
    };

    double fs = 48000.0;
    ChorusSettings settings;
    DelayLine<double> lineL, lineR;
    std::array<Voice, kMaxVoices> voices;
    OnePoleSmoother depthSmoothed, feedbackSmoothed;
    double fbL = 0.0, fbR = 0.0;
};

} // namespace zygote::reverb
