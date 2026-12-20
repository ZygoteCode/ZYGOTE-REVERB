#include "DSP/Eq/EqBand.h"

#include <algorithm>
#include <cmath>

namespace zygote::reverb
{
namespace
{
    constexpr double kButterQ4[2] = { 0.54119610014619698, 1.30656296487637652 };

    SvfCoefficients base (double g, double k) noexcept
    {
        SvfCoefficients c;
        c.g = g;
        c.k = k;
        c.a1 = 1.0 / (1.0 + g * (g + k));
        c.a2 = g * c.a1;
        c.a3 = g * c.a2;
        return c;
    }

    double warp (double freqHz, double fs) noexcept
    {
        return std::tan (kPi * std::clamp (freqHz, 10.0, 0.45 * fs) / fs);
    }

    double clampQ (double q) noexcept { return std::clamp (q, 0.1, 40.0); }
} // namespace

SvfCoefficients svfBell (double f, double q, double gainDb, double fs) noexcept
{
    const double A = std::pow (10.0, gainDb / 40.0);
    auto c = base (warp (f, fs), 1.0 / (clampQ (q) * A));
    c.m0 = 1.0;
    c.m1 = c.k * (A * A - 1.0);
    c.m2 = 0.0;
    return c;
}

SvfCoefficients svfLowShelf (double f, double q, double gainDb, double fs) noexcept
{
    const double A = std::pow (10.0, gainDb / 40.0);
    auto c = base (warp (f, fs) / std::sqrt (A), 1.0 / clampQ (q));
    c.m0 = 1.0;
    c.m1 = c.k * (A - 1.0);
    c.m2 = A * A - 1.0;
    return c;
}

SvfCoefficients svfHighShelf (double f, double q, double gainDb, double fs) noexcept
{
    const double A = std::pow (10.0, gainDb / 40.0);
    auto c = base (warp (f, fs) * std::sqrt (A), 1.0 / clampQ (q));
    c.m0 = A * A;
    c.m1 = c.k * (1.0 - A) * A;
    c.m2 = 1.0 - A * A;
    return c;
}

SvfCoefficients svfHighPass (double f, double q, double fs) noexcept
{
    auto c = base (warp (f, fs), 1.0 / clampQ (q));
    c.m0 = 1.0;
    c.m1 = -c.k;
    c.m2 = -1.0;
    return c;
}

SvfCoefficients svfLowPass (double f, double q, double fs) noexcept
{
    auto c = base (warp (f, fs), 1.0 / clampQ (q));
    c.m0 = 0.0;
    c.m1 = 0.0;
    c.m2 = 1.0;
    return c;
}

SvfCoefficients svfNotch (double f, double q, double fs) noexcept
{
    auto c = base (warp (f, fs), 1.0 / clampQ (q));
    c.m0 = 1.0;
    c.m1 = -c.k;
    c.m2 = 0.0;
    return c;
}

SvfCoefficients svfBandPass (double f, double q, double fs) noexcept
{
    auto c = base (warp (f, fs), 1.0 / clampQ (q));
    c.m0 = 0.0;
    c.m1 = c.k; // k * BP(s) = 1 at the centre: 0 dB peak
    c.m2 = 0.0;
    return c;
}

SvfCoefficients svfTilt (double f, double q, double gainDb, double fs) noexcept
{
    // High shelf of +gain followed by a broadband -gain/2: lows -gain/2, highs +gain/2.
    auto c = svfHighShelf (f, q, gainDb, fs);
    const double trim = std::pow (10.0, -gainDb / 40.0);
    c.m0 *= trim;
    c.m1 *= trim;
    c.m2 *= trim;
    return c;
}

EqBandDesign designEqBand (EqBandType type, double f, double q, double gainDb, double fs) noexcept
{
    EqBandDesign d;
    switch (type)
    {
        case EqBandType::Bell:      d.stage[0] = svfBell (f, q, gainDb, fs); break;
        case EqBandType::LowShelf:  d.stage[0] = svfLowShelf (f, q, gainDb, fs); break;
        case EqBandType::HighShelf: d.stage[0] = svfHighShelf (f, q, gainDb, fs); break;
        case EqBandType::LowCut12:  d.stage[0] = svfHighPass (f, q, fs); break;
        case EqBandType::HighCut12: d.stage[0] = svfLowPass (f, q, fs); break;
        case EqBandType::LowCut24:
            d.stage[0] = svfHighPass (f, kButterQ4[0], fs);
            d.stage[1] = svfHighPass (f, kButterQ4[1] * clampQ (q) / 0.70710678118654752440, fs);
            d.stages = 2;
            break;
        case EqBandType::HighCut24:
            d.stage[0] = svfLowPass (f, kButterQ4[0], fs);
            d.stage[1] = svfLowPass (f, kButterQ4[1] * clampQ (q) / 0.70710678118654752440, fs);
            d.stages = 2;
            break;
        case EqBandType::Notch:     d.stage[0] = svfNotch (f, q, fs); break;
        case EqBandType::BandPass:  d.stage[0] = svfBandPass (f, q, fs); break;
        case EqBandType::Tilt:      d.stage[0] = svfTilt (f, q, gainDb, fs); break;
        case EqBandType::Count:     break;
    }
    return d;
}

} // namespace zygote::reverb
