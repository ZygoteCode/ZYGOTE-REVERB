#include "DSP/Eq/ParametricEq.h"

#include "DSP/Core/Smoothing.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace zygote::reverb
{
namespace
{
    constexpr int kControlInterval = 16;
    constexpr double kSmoothS = 0.020;
    constexpr double kMaxGainDbPerSecond = 400.0;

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
    aControl = 1.0 - std::exp (-(double) kControlInterval / (kSmoothS * fs));
    gainW = kControlInterval / (0.5 * kSmoothS * fs); // critically damped, as quick as the 20 ms exponential
    gainDecay = std::exp (-gainW);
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
        // Jump to the targets: a reset instance starts from silence, no fade needed.
        b.logF = std::log (b.target.freqHz);
        b.gain = b.target.gainDb;
        b.logQ = std::log (b.target.q);
        b.type = b.target.type;
        b.stereo = b.target.stereo;
        b.mixTarget = (settings.on && b.target.on) ? 1.0 : 0.0;
        b.mix = b.mixTarget;
        b.smoothing = false;
        b.gainSpeed = 0.0;
        if (isFitted (b))
        {
            aimFit (b);
            std::memcpy (b.fit, b.fitTarget, sizeof (b.fit));
        }
        redesign (b);
    }
    for (int i = 0; i < kParametricBands; ++i)
        clearState (i);
    counter = 0;
    active = settings.on;
    settle();
}

void ParametricEq::clearState (int band) noexcept
{
    for (int st = 2 * band; st < 2 * band + 2; ++st)
        for (int c = 0; c < 2; ++c)
            cascade.ic1[st][c] = cascade.ic2[st][c] = 0.0;
}

void ParametricEq::loadBand (int band) noexcept
{
    // Channel 0 is left or mid, channel 1 right or side; identities where the band does nothing.
    const auto& b = bands[(std::size_t) band];
    const bool on[2] = { b.stereo != EqStereoMode::Right && b.stereo != EqStereoMode::Side,
                         b.stereo != EqStereoMode::Left && b.stereo != EqStereoMode::Mid };
    const bool heard = b.mix > 0.0 || b.mixTarget > 0.0;
    for (int st = 0; st < 2; ++st)
        for (int c = 0; c < 2; ++c)
            setCascadeStage (cascade, 2 * band + st, c, heard && on[c] && st < b.design.stages ? b.design.stage[(std::size_t) st] : SvfCoefficients {});
}

void ParametricEq::settle() noexcept
{
    settled = true;
    for (const auto& b : bands)
        settled = settled && ! b.smoothing && b.mix == b.mixTarget && b.type == b.target.type && b.stereo == b.target.stereo;
    if (! settled)
        return;
    numRuns = 0;
    for (int i = 0; i < kParametricBands; ++i)
    {
        loadBand (i);
        const auto& b = bands[(std::size_t) i];
        if (b.mix <= 0.0)
        {
            clearState (i); // switched on again later, it starts from silence
            continue;
        }
        const bool midSide = b.stereo == EqStereoMode::Mid || b.stereo == EqStereoMode::Side;
        if (numRuns == 0 || runs[(std::size_t) numRuns - 1].midSide != midSide)
            runs[(std::size_t) numRuns++] = { 2 * i, 2, midSide };
        auto& run = runs[(std::size_t) numRuns - 1];
        run.stages = 2 * i + 2 - run.firstStage;
        for (int st = 0; st < b.design.stages; ++st)
            run.used[(std::size_t) run.numUsed++] = 2 * i + st;
    }
}

void ParametricEq::redesign (Band& b) noexcept
{
    const bool onTheWay = b.smoothing && isFitted (b);
    b.design = designEqBand (b.type, std::exp (b.logF), std::exp (b.logQ), b.gain, fs, onTheWay ? EqMatching::Matched : settings.matching);
    if (onTheWay)
        for (std::size_t st = 0; st < 2; ++st)
        {
            b.design.stage[st].m0 += b.fit[st][0];
            b.design.stage[st].m1 += b.fit[st][1];
            b.design.stage[st].m2 += b.fit[st][2];
        }
}

void ParametricEq::aimFit (Band& b) noexcept
{
    // What the fit adds to the matched pair at the target.
    const auto fitted = designEqBand (b.type, b.target.freqHz, b.target.q, 0.0, fs, EqMatching::MatchedFit);
    const auto plain = designEqBand (b.type, b.target.freqHz, b.target.q, 0.0, fs, EqMatching::Matched);
    for (std::size_t st = 0; st < 2; ++st)
    {
        b.fitTarget[st][0] = fitted.stage[st].m0 - plain.stage[st].m0;
        b.fitTarget[st][1] = fitted.stage[st].m1 - plain.stage[st].m1;
        b.fitTarget[st][2] = fitted.stage[st].m2 - plain.stage[st].m2;
    }
}

void ParametricEq::setSettings (const ParametricEqSettings& s) noexcept
{
    if (s == settings)
        return;
    const bool everything = s.matching != settings.matching, wasFitting = settings.matching == EqMatching::MatchedFit;
    settings = s;
    for (std::size_t i = 0; i < bands.size(); ++i)
    {
        auto& b = bands[i];
        const auto before = b.target;
        b.target = s.bands[i];
        b.target.freqHz = std::clamp (b.target.freqHz, 10.0, 0.45 * fs);
        b.target.q = std::clamp (b.target.q, 0.1, 40.0);
        const bool wantOn = s.on && b.target.on;
        if (b.target.type != b.type || b.target.stereo != b.stereo)
            b.mixTarget = 0.0; // fade out, switch at silence, fade back in (updateControl)
        else
            b.mixTarget = wantOn ? 1.0 : 0.0;
        if (! everything && b.target.freqHz == before.freqHz && b.target.q == before.q && b.target.gainDb == before.gainDb)
            continue; // (a band that stays where it is needs no new design)
        b.smoothing = true;
        if (isFitted (b))
        {
            if (! wasFitting)
                std::memset (b.fit, 0, sizeof (b.fit));
            aimFit (b);
        }
    }
    active = true;
    settled = false;
    maxGainStale = true;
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
            clearState ((int) (&b - bands.data()));
            b.mixTarget = (settings.on && b.target.on) ? 1.0 : 0.0;
            b.smoothing = true;
            if (isFitted (b))
            {
                aimFit (b);
                std::memcpy (b.fit, b.fitTarget, sizeof (b.fit));
            }
        }
        b.interpolating = false;
        if (b.smoothing)
        {
            b.from = b.design; // the coefficients glide from here to the new design over this period
            b.interpolating = b.mix > 0.0 || b.mixTarget > 0.0;
            const double tf = std::log (b.target.freqHz), tq = std::log (b.target.q), tg = b.target.gainDb;
            b.logF += aControl * (tf - b.logF);
            b.logQ += aControl * (tq - b.logQ);
            for (int k = 0; k < 6; ++k)
                b.fit[k / 3][k % 3] += aControl * (b.fitTarget[k / 3][k % 3] - b.fit[k / 3][k % 3]);
            // v0.5: the gain glides as a critically damped system (it starts and lands without a jump in
            // speed) and at most 400 dB per second, so a jump of tens of dB is a glide of about 120 ms
            // instead of most of it in the first milliseconds.
            {
                const double e = b.gain - tg, v = b.gainSpeed;
                double newE = (e + (v + gainW * e)) * gainDecay;
                double speed = (v - gainW * (v + gainW * e)) * gainDecay;
                const double maxStep = kMaxGainDbPerSecond * kControlInterval / fs;
                if (std::abs (speed) > maxStep)
                {
                    speed = std::copysign (maxStep, speed);
                    newE = e + speed;
                    if ((e > 0.0 && newE < 0.0) || (e < 0.0 && newE > 0.0))
                        newE = 0.0;
                }
                b.gain = tg + newE;
                b.gainSpeed = speed;
            }
            if (std::abs (tf - b.logF) < 1.0e-5 && std::abs (tq - b.logQ) < 1.0e-5 && std::abs (tg - b.gain) < 1.0e-4 && std::abs (b.gainSpeed) < 1.0e-4)
            {
                b.logF = tf;
                b.logQ = tq;
                b.gain = tg;
                b.gainSpeed = 0.0;
                b.smoothing = false;
            }
            redesign (b);
        }
        any = any || b.mix > 0.0 || b.mixTarget > 0.0 || b.smoothing;
    }
    active = any;
    if (! active)
        for (int i = 0; i < kParametricBands; ++i)
            clearState (i); // switched on again later, it starts from silence
}

void ParametricEq::process (double* l, double* r, int numSamples) noexcept
{
    constexpr int kChunk = 64;
    auto toMidSide = [] (double* a, double* b, int n) {
        for (int i = 0; i < n; ++i)
        {
            const double m = 0.5 * (a[i] + b[i]), sd = 0.5 * (a[i] - b[i]);
            a[i] = m;
            b[i] = sd;
        }
    };
    auto toLeftRight = [] (double* a, double* b, int n) {
        for (int i = 0; i < n; ++i)
        {
            const double m = a[i], sd = b[i];
            a[i] = m + sd;
            b[i] = m - sd;
        }
    };
    const auto& kernels = vectorKernels();
    for (int done = 0; done < numSamples && active;)
    {
        double* const x = l + done;
        double* const y = r + done;
        if (settled)
        {
            const int n = std::min (numSamples - done, kChunk);
            for (int k = 0; k < numRuns; ++k)
            {
                const auto& run = runs[(std::size_t) k];
                if (run.midSide)
                    toMidSide (x, y, n);
                if (n >= 8)
                    kernels.svfCascade (cascade, run.firstStage, run.stages, x, y, n);
                else // too short to overlap the stages: one after the other, only those in use
                    for (int st = 0; st < run.numUsed; ++st)
                        for (int i = 0; i < n; ++i)
                        {
                            x[i] = processCascadeStage (cascade, run.used[(std::size_t) st], 0, x[i]);
                            y[i] = processCascadeStage (cascade, run.used[(std::size_t) st], 1, y[i]);
                        }
                if (run.midSide)
                    toLeftRight (x, y, n);
            }
            done += n;
            continue;
        }
        if (counter == 0)
        {
            updateControl();
            if (! active)
                return;
            settle();
            if (settled)
                continue;
        }
        const int n = std::min (numSamples - done, kControlInterval - counter);
        for (int k = 0; k < kParametricBands; ++k)
        {
            auto& b = bands[(std::size_t) k];
            if (b.mix <= 0.0 && b.mixTarget <= 0.0)
                continue;
            if (counter == 0)
                loadBand (k);
            const bool midSide = b.stereo == EqStereoMode::Mid || b.stereo == EqStereoMode::Side;
            if (midSide)
                toMidSide (x, y, n);
            double dryL[kControlInterval], dryR[kControlInterval];
            std::copy (x, x + n, dryL);
            std::copy (y, y + n, dryR);
            if (b.interpolating && b.from.stages == b.design.stages)
            {
                // Gliding: the coefficients move linearly from the previous design to the new one, sample
                // by sample (a step every 16 samples was a click on large changes).
                const bool on[2] = { b.stereo != EqStereoMode::Right && b.stereo != EqStereoMode::Side,
                                     b.stereo != EqStereoMode::Left && b.stereo != EqStereoMode::Mid };
                for (int i = 0; i < n; ++i)
                {
                    const double t = (double) (counter + i + 1) / kControlInterval;
                    for (int st = 0; st < b.design.stages; ++st)
                    {
                        const auto& p = b.from.stage[(std::size_t) st];
                        const auto& q = b.design.stage[(std::size_t) st];
                        SvfCoefficients c;
                        c.g = p.g + t * (q.g - p.g);
                        c.k = p.k + t * (q.k - p.k);
                        c.a1 = 1.0 / (1.0 + c.g * (c.g + c.k));
                        c.a2 = c.g * c.a1;
                        c.a3 = c.g * c.a2;
                        c.m0 = p.m0 + t * (q.m0 - p.m0);
                        c.m1 = p.m1 + t * (q.m1 - p.m1);
                        c.m2 = p.m2 + t * (q.m2 - p.m2);
                        for (int ch = 0; ch < 2; ++ch)
                            setCascadeStage (cascade, 2 * k + st, ch, on[ch] ? c : SvfCoefficients {});
                        x[i] = processCascadeStage (cascade, 2 * k + st, 0, x[i]);
                        y[i] = processCascadeStage (cascade, 2 * k + st, 1, y[i]);
                    }
                }
            }
            else
            {
                kernels.svfCascade (cascade, 2 * k, 2, x, y, n);
            }
            for (int i = 0; i < n; ++i)
            {
                if (b.mix != b.mixTarget)
                    b.mix = (b.mix < b.mixTarget) ? std::min (b.mixTarget, b.mix + mixStep) : std::max (b.mixTarget, b.mix - mixStep);
                x[i] = dryL[i] + b.mix * (x[i] - dryL[i]);
                y[i] = dryR[i] + b.mix * (y[i] - dryR[i]);
            }
            if (midSide)
                toLeftRight (x, y, n);
        }
        counter = (counter + n) % kControlInterval;
        done += n;
    }
}

StereoResponse ParametricEq::response (double freqHz) const noexcept
{
    return responseOf (settings, freqHz, fs);
}

} // namespace zygote::reverb
