#pragma once

#include "DSP/Core/Smoothing.h"
#include "DSP/Eq/EqBand.h"

#include <algorithm>
#include <cmath>

namespace zygote::reverb
{
/** The two halves of a Linkwitz-Riley crossover (Butterworth, each run twice) for the modulation EQ of chorus and
    flanger. A new frequency is reached in about 60 ms, sample by sample, through two smoothers in a row on
    its logarithm; set at once it was a click. At rest the coefficients are exactly those of the frequency. */
class GlidingSplit
{
public:
    void prepare (double sampleRate) noexcept
    {
        fs = sampleRate;
        a = onePoleCoefficient (0.010, fs);
        snap();
    }
    /** `atOnce`: nothing sounds yet. */
    void setFrequency (double hz, bool atOnce) noexcept
    {
        targetHz = std::clamp (hz, 20.0, 0.45 * fs);
        if (atOnce)
            snap();
        else
            moving = moving || std::log (targetHz) != now;
    }
    void snap() noexcept
    {
        stage = now = std::log (targetHz);
        moving = false;
        design (targetHz);
    }
    /** Once per sample, before the filters run. */
    void next() noexcept
    {
        if (! moving)
            return;
        const double target = std::log (targetHz);
        stage = target + a * (stage - target);
        now = stage + a * (now - stage);
        if (std::abs (stage - target) + std::abs (now - target) < 1.0e-9)
            snap();
        else
            design (std::exp (now));
    }

    SvfCoefficients low, high;

private:
    void design (double hz) noexcept
    {
        constexpr double q = 0.70710678118654752440;
        low = svfLowPass (hz, q, fs);
        high = svfHighPass (hz, q, fs);
    }

    double fs = 48000.0, a = 0.0, targetHz = 300.0;
    double stage = 0.0, now = 0.0; // natural logarithm of the frequency in Hz
    bool moving = false;
};
} // namespace zygote::reverb
