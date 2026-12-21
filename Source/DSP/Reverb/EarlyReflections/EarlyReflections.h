#pragma once

#include "DSP/Core/DelayLine.h"
#include "DSP/Filters/Svf.h"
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
    reflections; only the late network uses fractional modulated reads. */
class EarlyReflections
{
public:
    void prepare (double sampleRate, double maxTimeSeconds);
    void reset() noexcept;

    void setPattern (const ReflectionPattern& pattern) noexcept;
    void setDampingHz (double hz) noexcept;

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
        int numL = 0, numR = 0;
    };

    void load (TapSet& set, const ReflectionPattern& p) const noexcept;
    void accumulate (const TapSet& set, double weight, double (&groupsL)[3], double (&groupsR)[3]) const noexcept;

    double fs = 48000.0;
    DelayLine<double> input;
    TapSet current, next, pending;
    bool hasPending = false;
    double fade = 1.0, fadeStep = 0.0;
    OnePoleTpt lowpassL[3], lowpassR[3];
};

} // namespace zygote::reverb
