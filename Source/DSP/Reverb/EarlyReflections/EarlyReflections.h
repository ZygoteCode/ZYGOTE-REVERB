#pragma once

#include "DSP/Core/DelayLine.h"
#include "DSP/Filters/Svf.h"
#include "DSP/Reverb/Diffusion/AllpassDiffuser.h"
#include "DSP/Reverb/EarlyReflections/ImageSourceModel.h"

namespace zygote::reverb
{
/** Temporal Reflection Engine, early part (docs/ARCHITECTURE.md, ZUSTE section 2.2).

    A multi-tap delay fed by the mono sum of the input renders the image-source pattern for two
    receivers. Taps are grouped by reflection order and each group passes a first-order low-pass
    whose cutoff falls with the order (every wall hit removes more high frequencies):
        f_c(order 1) = f_d,  f_c(order 2) = 0.6 f_d,  f_c(order >= 3) = 0.35 f_d.
    A new pattern (room size, positions, absorption) is crossfaded in over 30 ms, so automation of
    the geometry never makes taps jump. Integer tap delays (resolution 1/fs) are adequate for
    reflections; only the late network uses fractional modulated reads.

    v0.5 diffusing walls: the scattered share of every reflection (ReflectionTap::diffuse) is read at
    the same delay, low-passed with its order group and smeared by a short allpass diffuser per
    channel (energy-preserving, different delays left and right), 1.5 ms after the specular path:
    scattered paths are longer, and at the same instant the diffusers' first sample (g^4) would add
    coherently to the mirror reflection (+0.5 dB). Without scattering this path is idle and the
    output is that of v0.4. The rough walls of v0.6 (setRoughWalls) smear with eight shorter all-passes:
    every scattered reflection is a dense burst instead of a flutter of a few echoes. */
class EarlyReflections
{
public:
    void prepare (double sampleRate, double maxTimeSeconds);
    void reset() noexcept;

    void setPattern (const ReflectionPattern& pattern) noexcept;
    void setDampingHz (double hz) noexcept;
    void setRoughWalls (bool rough) noexcept;

    void process (double inL, double inR, double& outL, double& outR) noexcept;
    /** Same for n <= kMaxBlock samples: each tap adds a whole piece of the input at once. */
    void process (const double* inL, const double* inR, double* outL, double* outR, int n) noexcept;
    static constexpr int kMaxBlock = 64;

    [[nodiscard]] bool isCrossfading() const noexcept { return fade < 1.0; }

private:
    struct TapSet
    {
        std::array<int, ReflectionPattern::kMaxTaps> delayL {}, delayR {}, orderL {}, orderR {};
        std::array<double, ReflectionPattern::kMaxTaps> gainL {}, gainR {};
        std::array<double, ReflectionPattern::kMaxTaps> diffuseL {}, diffuseR {}; // v0.5 scattered shares
        std::array<int, ReflectionPattern::kMaxTaps> scatterDelayL {}, scatterDelayR {};
        int numL = 0, numR = 0;
        bool scattered = false;
    };

    void configureScatter() noexcept;
    void load (TapSet& set, const ReflectionPattern& p) const noexcept;
    void accumulate (const TapSet& set, double weight, double (&groupsL)[3], double (&groupsR)[3]) const noexcept;
    void accumulateScattered (const TapSet& set, double weight, double (&groupsL)[3], double (&groupsR)[3]) const noexcept;
    [[nodiscard]] bool scatterRunning() const noexcept { return current.scattered || (fade < 1.0 && next.scattered) || scatterHold > 0; }
    void scatterStarted() noexcept;
    void scatterIdle (int n) noexcept;

    double fs = 48000.0;
    DelayLine<double> input;
    TapSet current, next, pending;
    bool hasPending = false;
    double fade = 1.0, fadeStep = 0.0;
    OnePoleTpt lowpassL[3], lowpassR[3];
    OnePoleTpt scatterLowL[3], scatterLowR[3]; // v0.5 diffusing walls
    AllpassDiffuser scatter[2];
    bool roughWalls = false;
    int scatterHold = 0; // samples the diffusers keep running after the last scattered input
};

} // namespace zygote::reverb
