#pragma once

#include "DSP/Core/Smoothing.h"

#include <algorithm>
#include <cmath>

namespace zygote::reverb
{
struct GateSettings
{
    bool on = false;
    double thresholdDb = -40.0; // key level that opens the gate
    double holdS = 0.30;        // the gate stays open this long after the key falls below the threshold
    double releaseS = 0.040;    // closing time (63 %)
    bool keyFromWet = false;    // false: the input keys it (classic gated reverb), true: the wet itself
    bool smooth = false;        // v0.6: the gain moves without corners (it opens in 2.5 ms instead of 0.5)

    [[nodiscard]] bool operator== (const GateSettings&) const = default;
};

/** v0.5 gate on the reverb (the "gated reverb" sound): the wet bus is open while the key is above
    the threshold and for `holdS` after, then closes in `releaseS` down to -80 dB. Key: peak
    follower (instant attack, 30 ms release). Opening takes 0.5 ms (no click). Switching the gate
    off glides the gain back to 1 in 20 ms; when off and settled it is exactly transparent. */
class ReverbGate
{
public:
    void prepare (double sampleRate) noexcept
    {
        fs = sampleRate;
        aKey = std::exp (-1.0 / (0.030 * fs));
        aOpen = std::exp (-1.0 / (0.0005 * fs));
        aIdle = std::exp (-1.0 / (0.020 * fs));
        shaped.setTimeConstant (0.002, fs);
        setSettings (settings);
        reset();
    }
    void reset() noexcept
    {
        key = 0.0;
        holdLeft = 0;
        gain = settings.on ? kFloor : 1.0;
        shaped.snap (gain);
    }
    void setSettings (const GateSettings& s) noexcept
    {
        settings = s;
        threshold = std::pow (10.0, s.thresholdDb / 20.0);
        holdSamples = (int) std::lround (std::max (s.holdS, 0.0) * fs);
        aClose = std::exp (-1.0 / (std::max (s.releaseS, 0.001) * fs));
    }
    [[nodiscard]] bool active() const noexcept { return settings.on || gain != 1.0 || (settings.smooth && shaped.value() != 1.0); }
    [[nodiscard]] bool keyFromWet() const noexcept { return settings.keyFromWet; }

    /** Gain for the wet sample, from the key sample. */
    double next (double keyL, double keyR) noexcept
    {
        const double g = follow (keyL, keyR);
        shaped.setTarget (g);
        const double smoothed = shaped.next();
        return settings.smooth ? smoothed : g;
    }
    /** Largest closing since the last call, as a fraction (0 open .. 1 closed). */
    double takeReduction() noexcept
    {
        const double r = reduction;
        reduction = 0.0;
        return r;
    }

private:
    double follow (double keyL, double keyR) noexcept
    {
        if (! settings.on)
        {
            gain = 1.0 + aIdle * (gain - 1.0);
            if (std::abs (gain - 1.0) < 1.0e-6)
                gain = 1.0;
            return gain;
        }
        const double k = std::max (std::abs (keyL), std::abs (keyR));
        key = std::max (k, aKey * key);
        double target = kFloor;
        if (key > threshold)
        {
            holdLeft = holdSamples;
            target = 1.0;
        }
        else if (holdLeft > 0)
        {
            --holdLeft;
            target = 1.0;
        }
        gain = target + (target > gain ? aOpen : aClose) * (gain - target);
        reduction = std::max (reduction, 1.0 - gain);
        return gain;
    }

    static constexpr double kFloor = 1.0e-4; // -80 dB
    SoftSmoother shaped;
    GateSettings settings;
    double fs = 48000.0, threshold = 0.01, aKey = 0.0, aOpen = 0.0, aClose = 0.0, aIdle = 0.0;
    double key = 0.0, gain = 1.0, reduction = 0.0;
    int holdSamples = 0, holdLeft = 0;
};

} // namespace zygote::reverb
