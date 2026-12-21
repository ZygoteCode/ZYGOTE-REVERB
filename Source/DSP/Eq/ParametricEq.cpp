#include "DSP/Eq/ParametricEq.h"

#include "DSP/Core/Smoothing.h"

#include <algorithm>
#include <cmath>

namespace zygote::reverb
{
namespace
{
    constexpr int kControlInterval = 16;
    constexpr double kSmoothS = 0.020;
    constexpr int kGridPoints = 160;

    using C = std::complex<double>;

    StereoResponse identity() noexcept
    {
        StereoResponse m {};
        m[0][0] = m[1][1] = 1.0;
        return m;
    }

    StereoResponse multiply (const StereoResponse& a, const StereoResponse& b) noexcept
    {
        StereoResponse m {};
        for (int i = 0; i < 2; ++i)
            for (int j = 0; j < 2; ++j)
                m[(std::size_t) i][(std::size_t) j] = a[(std::size_t) i][0] * b[0][(std::size_t) j] + a[(std::size_t) i][1] * b[1][(std::size_t) j];
        return m;
    }
} // namespace

double largestSingularValue (const StereoResponse& h) noexcept
{
    double f2 = 0.0;
    for (const auto& row : h)
        for (const auto& v : row)
            f2 += std::norm (v);
    const double det = std::abs (h[0][0] * h[1][1] - h[0][1] * h[1][0]);
    const double disc = std::max (0.0, f2 * f2 - 4.0 * det * det);
    return std::sqrt (0.5 * (f2 + std::sqrt (disc)));
}

StereoResponse bandMatrix (C h, EqStereoMode mode) noexcept
{
    StereoResponse m = identity();
    switch (mode)
    {
        case EqStereoMode::Stereo: m[0][0] = m[1][1] = h; break;
        case EqStereoMode::Left:   m[0][0] = h; break;
        case EqStereoMode::Right:  m[1][1] = h; break;
        case EqStereoMode::Mid:
            m[0][0] = m[1][1] = 0.5 * (h + 1.0);
            m[0][1] = m[1][0] = 0.5 * (h - 1.0);
            break;
        case EqStereoMode::Side:
            m[0][0] = m[1][1] = 0.5 * (1.0 + h);
            m[0][1] = m[1][0] = 0.5 * (1.0 - h);
            break;
        case EqStereoMode::Count: break;
    }
    return m;
}

StereoResponse ParametricEq::responseOf (const ParametricEqSettings& s, double freqHz, double fs) noexcept
{
    StereoResponse m = identity();
    if (! s.on)
        return m;
    const double w = kTwoPi * std::clamp (freqHz, 1.0, 0.4999 * fs) / fs;
    for (const auto& b : s.bands)
        if (b.on)
            m = multiply (bandMatrix (designEqBand (b.type, b.freqHz, b.q, b.gainDb, fs, s.matching).response (w), b.stereo), m);
    return m;
}

double ParametricEq::maxGainOf (const ParametricEqSettings& s, double fs) noexcept
{
    if (! s.on)
        return 1.0;
    std::array<EqBandDesign, kParametricBands> designs {};
    for (std::size_t i = 0; i < s.bands.size(); ++i)
        if (s.bands[i].on)
            designs[i] = designEqBand (s.bands[i].type, s.bands[i].freqHz, s.bands[i].q, s.bands[i].gainDb, fs, s.matching);
    double worst = 1.0;
    const double lo = std::log (10.0), hi = std::log (0.4999 * fs);
    for (int p = 0; p < kGridPoints; ++p)
    {
        const double f = std::exp (lo + (hi - lo) * p / (kGridPoints - 1));
        const double w = kTwoPi * f / fs;
        StereoResponse m = identity();
        for (std::size_t i = 0; i < s.bands.size(); ++i)
            if (s.bands[i].on)
                m = multiply (bandMatrix (designs[i].response (w), s.bands[i].stereo), m);
        worst = std::max (worst, largestSingularValue (m));
    }
    // Resonant peaks narrower than the grid spacing: a small margin keeps the bound conservative.
    return worst * dbToAmplitude (0.5);
}

void ParametricEq::prepare (double sampleRate) noexcept
{
    fs = sampleRate;
    aControl = 1.0 - std::exp (-(double) kControlInterval / (kSmoothS * fs));
    mixStep = 1.0 / (kSmoothS * fs);
    for (auto& b : bands)
    {
        b.logF = std::log (b.target.freqHz);
        b.gain = b.target.gainDb;
        b.logQ = std::log (b.target.q);
        b.type = b.target.type;
        b.stereo = b.target.stereo;
        redesign (b);
    }
    reset();
}

void ParametricEq::reset() noexcept
{
    for (auto& b : bands)
    {
        for (auto& slot : b.state)
            for (auto& st : slot)
                st.reset();
        // Jump to the targets: a reset instance starts from silence, no fade needed.
        b.logF = std::log (b.target.freqHz);
        b.gain = b.target.gainDb;
        b.logQ = std::log (b.target.q);
        b.type = b.target.type;
        b.stereo = b.target.stereo;
        b.mixTarget = (settings.on && b.target.on) ? 1.0 : 0.0;
        b.mix = b.mixTarget;
        b.smoothing = false;
        redesign (b);
    }
    counter = 0;
    active = settings.on;
}

void ParametricEq::redesign (Band& b) noexcept
{
    b.design = designEqBand (b.type, std::exp (b.logF), std::exp (b.logQ), b.gain, fs, settings.matching);
}

void ParametricEq::setSettings (const ParametricEqSettings& s) noexcept
{
    if (s == settings)
        return;
    settings = s;
    for (std::size_t i = 0; i < bands.size(); ++i)
    {
        auto& b = bands[i];
        b.target = s.bands[i];
        b.target.freqHz = std::clamp (b.target.freqHz, 10.0, 0.45 * fs);
        b.target.q = std::clamp (b.target.q, 0.1, 40.0);
        const bool wantOn = s.on && b.target.on;
        if (b.target.type != b.type || b.target.stereo != b.stereo)
            b.mixTarget = 0.0; // fade out, switch at silence, fade back in (updateControl)
        else
            b.mixTarget = wantOn ? 1.0 : 0.0;
        b.smoothing = true;
    }
    active = true;
    cachedMaxGain = maxGainOf (settings, fs);
}

void ParametricEq::updateControl() noexcept
{
    bool any = false;
    for (auto& b : bands)
    {
        if (b.mix <= 0.0 && b.mixTarget <= 0.0 && (b.target.type != b.type || b.target.stereo != b.stereo))
        {
            b.type = b.target.type;
            b.stereo = b.target.stereo;
            for (auto& slot : b.state)
                for (auto& st : slot)
                    st.reset();
            b.mixTarget = (settings.on && b.target.on) ? 1.0 : 0.0;
            b.smoothing = true;
        }
        if (b.smoothing)
        {
            const double tf = std::log (b.target.freqHz), tq = std::log (b.target.q), tg = b.target.gainDb;
            b.logF += aControl * (tf - b.logF);
            b.logQ += aControl * (tq - b.logQ);
            b.gain += aControl * (tg - b.gain);
            if (std::abs (tf - b.logF) < 1.0e-5 && std::abs (tq - b.logQ) < 1.0e-5 && std::abs (tg - b.gain) < 1.0e-4)
            {
                b.logF = tf;
                b.logQ = tq;
                b.gain = tg;
                b.smoothing = false;
            }
            redesign (b);
        }
        any = any || b.mix > 0.0 || b.mixTarget > 0.0 || b.smoothing;
    }
    active = any;
}

double ParametricEq::filter (Band& b, int slot, double x) noexcept
{
    double y = b.state[slot][0].process (b.design.stage[0], x);
    if (b.design.stages > 1)
        y = b.state[slot][1].process (b.design.stage[1], y);
    return x + b.mix * (y - x);
}

void ParametricEq::process (double& l, double& r) noexcept
{
    if (! active)
        return;
    if (++counter >= kControlInterval)
    {
        counter = 0;
        updateControl();
        if (! active)
            return;
    }
    for (auto& b : bands)
    {
        if (b.mix != b.mixTarget)
            b.mix = (b.mix < b.mixTarget) ? std::min (b.mixTarget, b.mix + mixStep) : std::max (b.mixTarget, b.mix - mixStep);
        if (b.mix <= 0.0)
            continue;
        switch (b.stereo)
        {
            case EqStereoMode::Stereo:
                l = filter (b, 0, l);
                r = filter (b, 1, r);
                break;
            case EqStereoMode::Left:  l = filter (b, 0, l); break;
            case EqStereoMode::Right: r = filter (b, 1, r); break;
            case EqStereoMode::Mid:
            {
                const double s = 0.5 * (l - r);
                const double m = filter (b, 0, 0.5 * (l + r));
                l = m + s;
                r = m - s;
                break;
            }
            case EqStereoMode::Side:
            {
                const double m = 0.5 * (l + r);
                const double s = filter (b, 0, 0.5 * (l - r));
                l = m + s;
                r = m - s;
                break;
            }
            case EqStereoMode::Count: break;
        }
    }
}

StereoResponse ParametricEq::response (double freqHz) const noexcept
{
    return responseOf (settings, freqHz, fs);
}

} // namespace zygote::reverb
