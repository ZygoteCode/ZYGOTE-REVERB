#include "DSP/Eq/ParametricEq.h"

#include "DSP/Core/Smoothing.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace zygote::reverb
{
namespace
{
    constexpr double kFadeS = 0.030; // from one state of the settings to the next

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

ParametricEqCurve::ParametricEqCurve (const ParametricEqSettings& s, double sampleRate) noexcept : fs (sampleRate)
{
    if (! s.on)
        return;
    for (const auto& b : s.bands)
    {
        if (! b.on)
            continue;
        const auto design = designEqBand (b.type, b.freqHz, b.q, b.gainDb, fs, s.matching);
        if (design.stages == 1 && design.stage[0].g <= 0.0)
            continue; // a band at 0 dB is a wire
        auto& band = bands[(std::size_t) count++];
        band.design = design;
        band.stereo = b.stereo;
        leftRight = leftRight && b.stereo != EqStereoMode::Mid && b.stereo != EqStereoMode::Side;
        midSide = midSide && b.stereo != EqStereoMode::Left && b.stereo != EqStereoMode::Right;
        for (int st = 0; st < band.design.stages; ++st)
        {
            const auto& c = band.design.stage[(std::size_t) st]; // poles at tan(pi f / fs) = g with Q = 1 / k
            band.resonance[st] = std::log (std::max (std::atan (c.g) * fs / kPi, 10.0));
            band.width[st] = 0.3 * std::min (c.k, 1.0);
        }
    }
}

StereoResponse ParametricEqCurve::at (double t) const noexcept
{
    StereoResponse m = identity();
    for (int i = 0; i < count; ++i)
        m = multiply (bandMatrix (bands[(std::size_t) i].design.responseAtTan (t), bands[(std::size_t) i].stereo), m);
    return m;
}

double ParametricEqCurve::gainAt (double t) const noexcept
{
    if (! leftRight && ! midSide)
        return largestSingularValue (at (t));
    // Diagonal in one basis (left/right or mid/side, both orthogonal): the larger of two gains.
    double power[2] = { 1.0, 1.0 };
    for (int i = 0; i < count; ++i)
    {
        const auto& b = bands[(std::size_t) i];
        double p = b.design.stage[0].powerAtTan (t);
        if (b.design.stages > 1)
            p *= b.design.stage[1].powerAtTan (t);
        if (b.stereo != EqStereoMode::Right && b.stereo != EqStereoMode::Side)
            power[0] *= p;
        if (b.stereo != EqStereoMode::Left && b.stereo != EqStereoMode::Mid)
            power[1] *= p;
    }
    return std::sqrt (std::max (power[0], power[1]));
}

StereoResponse ParametricEq::responseOf (const ParametricEqSettings& s, double freqHz, double fs) noexcept
{
    return ParametricEqCurve (s, fs).at (std::tan (kPi * std::clamp (freqHz, 1.0, 0.4999 * fs) / fs));
}

double ParametricEq::maxGainOf (const ParametricEqSettings& s, double fs) noexcept
{
    if (! s.on)
        return 1.0;
    // The small margin keeps the bound conservative.
    return std::max (1.0, ParametricEqCurve (s, fs).peak ([] (double) { return 1.0; })) * dbToAmplitude (0.5);
}

void ParametricEq::prepare (double sampleRate) noexcept
{
    fs = sampleRate;
    maxGainStale = true;
    course.prepare (fs, kFadeS);
    reset();
}

void ParametricEq::reset() noexcept
{
    // Straight to the settings: a reset instance starts from silence, nothing has to fade.
    now = 0;
    fadeLeft = 0;
    pending = running = false;
    course.reset();
    load (chains[0]);
    clearStates (chains[0]);
}

void ParametricEq::clearStates (Chain& c) noexcept
{
    std::memset (c.cascade.ic1, 0, sizeof c.cascade.ic1);
    std::memset (c.cascade.ic2, 0, sizeof c.cascade.ic2);
}

void ParametricEq::load (Chain& c) const noexcept
{
    // Channel 0 is left or mid, channel 1 right or side; identities where the band does nothing.
    c.numRuns = 0;
    for (int i = 0; i < kParametricBands; ++i)
    {
        const auto ui = (std::size_t) i;
        auto& b = c.band[ui];
        b = settings.bands[ui];
        b.freqHz = std::clamp (b.freqHz, 10.0, 0.45 * fs);
        b.q = std::clamp (b.q, 0.1, 40.0);
        c.on[ui] = settings.on && b.on;
        // (through the logarithm, as every earlier version did: the same coefficients to the last bit)
        const auto design = c.on[ui] ? designEqBand (b.type, std::exp (std::log (b.freqHz)), std::exp (std::log (b.q)), b.gainDb, fs, settings.matching) : EqBandDesign {};
        const bool heard[2] = { c.on[ui] && b.stereo != EqStereoMode::Right && b.stereo != EqStereoMode::Side,
                                c.on[ui] && b.stereo != EqStereoMode::Left && b.stereo != EqStereoMode::Mid };
        for (int st = 0; st < 2; ++st)
            for (int ch = 0; ch < 2; ++ch)
                setCascadeStage (c.cascade, 2 * i + st, ch, heard[ch] && st < design.stages ? design.stage[(std::size_t) st] : SvfCoefficients {});
        if (! c.on[ui])
            continue;
        const bool midSide = b.stereo == EqStereoMode::Mid || b.stereo == EqStereoMode::Side;
        if (c.numRuns == 0 || c.runs[(std::size_t) c.numRuns - 1].midSide != midSide)
        {
            auto& fresh = c.runs[(std::size_t) c.numRuns++];
            fresh.firstStage = 2 * i;
            fresh.midSide = midSide;
            fresh.numUsed = 0;
        }
        auto& last = c.runs[(std::size_t) c.numRuns - 1];
        last.stages = 2 * i + 2 - last.firstStage;
        for (int st = 0; st < design.stages; ++st)
            last.used[(std::size_t) last.numUsed++] = 2 * i + st;
    }
}

void ParametricEq::setSettings (const ParametricEqSettings& s) noexcept
{
    if (s == settings)
        return;
    settings = s;
    maxGainStale = true;
    if (running)
    {
        pending = true;
        course.changed();
    }
    else
        load (chains[(std::size_t) now]); // nothing heard yet
}

void ParametricEq::startFade() noexcept
{
    const auto& from = chains[(std::size_t) now];
    auto& to = chains[(std::size_t) (1 - now)];
    pending = false;
    ++taken;
    load (to);
    clearStates (to);
    for (std::size_t i = 0; i < (std::size_t) kParametricBands; ++i)
    {
        // A band that stays near its place goes on from the state it has; elsewhere that state means
        // something else (a low cut moved from 1 kHz to 25 Hz would thump), and silence is the better start.
        const auto &a = from.band[i], &b = to.band[i];
        const double ratio = b.freqHz / a.freqHz;
        if (! from.on[i] || ! to.on[i] || a.type != b.type || a.stereo != b.stereo || ratio < 0.5 || ratio > 2.0)
            continue;
        for (std::size_t st = 2 * i; st < 2 * i + 2; ++st)
            for (int ch = 0; ch < 2; ++ch)
            {
                to.cascade.ic1[st][ch] = from.cascade.ic1[st][ch];
                to.cascade.ic2[st][ch] = from.cascade.ic2[st][ch];
            }
    }
    fadeLeft = from.numRuns > 0 || to.numRuns > 0 ? course.start() : 0; // (from a wire to a wire there is nothing to do)
}

void ParametricEq::run (Chain& c, double* x, double* y, int n) noexcept
{
    const auto& kernels = vectorKernels();
    for (int k = 0; k < c.numRuns; ++k)
    {
        const auto& part = c.runs[(std::size_t) k];
        if (part.midSide)
            for (int i = 0; i < n; ++i)
            {
                const double m = 0.5 * (x[i] + y[i]), sd = 0.5 * (x[i] - y[i]);
                x[i] = m;
                y[i] = sd;
            }
        if (n >= 8)
            kernels.svfCascade (c.cascade, part.firstStage, part.stages, x, y, n);
        else // too short to overlap the stages: one after the other, only those in use
            for (int st = 0; st < part.numUsed; ++st)
                for (int i = 0; i < n; ++i)
                {
                    x[i] = processCascadeStage (c.cascade, part.used[(std::size_t) st], 0, x[i]);
                    y[i] = processCascadeStage (c.cascade, part.used[(std::size_t) st], 1, y[i]);
                }
        if (part.midSide)
            for (int i = 0; i < n; ++i)
            {
                const double m = x[i], sd = y[i];
                x[i] = m + sd;
                y[i] = m - sd;
            }
    }
}

void ParametricEq::process (double* l, double* r, int numSamples) noexcept
{
    constexpr int kChunk = 64;
    running = true;
    course.pass (numSamples);
    for (int done = 0; done < numSamples;)
    {
        if (fadeLeft == 0)
        {
            if (pending)
                startFade();
            if (fadeLeft == 0 && chains[(std::size_t) now].numRuns == 0)
                return;
        }
        double* const x = l + done;
        double* const y = r + done;
        int n = std::min (numSamples - done, kChunk);
        if (fadeLeft == 0)
        {
            run (chains[(std::size_t) now], x, y, n);
        }
        else
        {
            n = std::min (n, fadeLeft);
            double a[kChunk], b[kChunk];
            std::copy (x, x + n, a);
            std::copy (y, y + n, b);
            run (chains[(std::size_t) now], a, b, n);
            run (chains[(std::size_t) (1 - now)], x, y, n);
            for (int i = 0; i < n; ++i)
            {
                const double g = course.weight (--fadeLeft);
                x[i] = a[i] + g * (x[i] - a[i]);
                y[i] = b[i] + g * (y[i] - b[i]);
            }
            if (fadeLeft == 0)
                now = 1 - now;
        }
        done += n;
    }
}

void ParametricEq::skip() noexcept
{
    running = true;
    course.pass (1);
    if (fadeLeft == 0 && pending)
        startFade();
    if (fadeLeft > 0 && --fadeLeft == 0)
        now = 1 - now;
}

StereoResponse ParametricEq::response (double freqHz) const noexcept
{
    return responseOf (settings, freqHz, fs);
}

} // namespace zygote::reverb
