#include "DSP/Reverb/EarlyReflections/EarlyReflections.h"

#include "DSP/Core/VectorKernels.h"
#include "DSP/Reverb/ReverbSetup.h"

namespace zygote::reverb
{
namespace
{
    constexpr double kFadeS = 0.030;
    constexpr double kGroupCutoffScale[3] = { 1.0, 0.6, 0.35 };
    // v0.5 diffusing walls: 4 allpass stages over 8 ms (g = 0.6) smear each scattered reflection
    // over about 10 to 20 ms; they run 0.25 s past the last scattered input (their tail is then
    // below -200 dB) and restart from silence.
    constexpr int kScatterStages = 4;
    constexpr double kScatterSizeMs = 8.0, kScatterCoefficient = 0.6, kScatterHoldS = 0.25, kScatterLagS = 0.0015;
    constexpr int kRoughStages = 8; // v0.6
    constexpr double kRoughDecayS = 1.0e6; // (lossless)
    constexpr double kRoughSizeMs = 2.0, kRoughCoefficient = 0.78; // (by search over models and sizes: full density after 4.5 ms on average)

    int groupOf (int order) noexcept { return std::clamp (order, 1, 3) - 1; }
} // namespace

void EarlyReflections::prepare (double sampleRate, double maxTimeSeconds)
{
    fs = sampleRate;
    input.prepare ((int) std::ceil ((maxTimeSeconds + kScatterLagS) * fs) + 8);
    fadeStep = 1.0 / (kFadeS * fs);
    for (int c = 0; c < 2; ++c)
    {
        scatter[c].prepare (fs, 0.03);
    }
    configureScatter();
    setDampingHz (8000.0);
    reset();
}

void EarlyReflections::reset() noexcept
{
    input.reset();
    for (int g = 0; g < 3; ++g)
    {
        lowpassL[g].reset();
        lowpassR[g].reset();
        scatterLowL[g].reset();
        scatterLowR[g].reset();
    }
    scatter[0].reset();
    scatter[1].reset();
    scatterHold = 0;
    if (hasPending)
        next = pending;
    hasPending = false;
    current = next;
    fade = 1.0;
}

void EarlyReflections::load (TapSet& set, const ReflectionPattern& p) const noexcept
{
    const int maxDelay = input.getMaxDelay();
    set.numL = p.numLeft;
    set.numR = p.numRight;
    set.scattered = false;
    for (int i = 0; i < p.numLeft; ++i)
    {
        set.delayL[(std::size_t) i] = std::clamp ((int) std::lround (p.left[(std::size_t) i].delaySeconds * fs), 1, maxDelay);
        set.gainL[(std::size_t) i] = p.left[(std::size_t) i].gain;
        set.diffuseL[(std::size_t) i] = p.left[(std::size_t) i].diffuse;
        set.scatterDelayL[(std::size_t) i] = std::clamp ((int) std::lround ((p.left[(std::size_t) i].delaySeconds + kScatterLagS) * fs), 1, maxDelay);
        set.orderL[(std::size_t) i] = groupOf (p.left[(std::size_t) i].order);
        set.scattered = set.scattered || p.left[(std::size_t) i].diffuse != 0.0;
    }
    for (int i = 0; i < p.numRight; ++i)
    {
        set.delayR[(std::size_t) i] = std::clamp ((int) std::lround (p.right[(std::size_t) i].delaySeconds * fs), 1, maxDelay);
        set.gainR[(std::size_t) i] = p.right[(std::size_t) i].gain;
        set.diffuseR[(std::size_t) i] = p.right[(std::size_t) i].diffuse;
        set.scatterDelayR[(std::size_t) i] = std::clamp ((int) std::lround ((p.right[(std::size_t) i].delaySeconds + kScatterLagS) * fs), 1, maxDelay);
        set.orderR[(std::size_t) i] = groupOf (p.right[(std::size_t) i].order);
        set.scattered = set.scattered || p.right[(std::size_t) i].diffuse != 0.0;
    }
}

void EarlyReflections::setPattern (const ReflectionPattern& pattern) noexcept
{
    if (fade < 1.0)
    {
        // A fade is running: queue the newest pattern; it starts when the current fade ends, so
        // a tap set is never swapped mid-fade (that would be a discontinuity).
        load (pending, pattern);
        hasPending = true;
        return;
    }
    load (next, pattern);
    fade = 0.0;
}

void EarlyReflections::configureScatter() noexcept
{
    for (int c = 0; c < 2; ++c)
        setup::configureDiffuser (scatter[c], c, roughWalls ? kRoughStages : kScatterStages, roughWalls ? kRoughSizeMs : kScatterSizeMs,
                                  roughWalls ? kRoughCoefficient : kScatterCoefficient, fs, roughWalls ? kRoughDecayS : 0.0);
}

void EarlyReflections::setRoughWalls (bool rough) noexcept
{
    if (rough == roughWalls)
        return;
    roughWalls = rough;
    configureScatter();
}

void EarlyReflections::setDampingHz (double hz) noexcept
{
    for (int g = 0; g < 3; ++g)
    {
        lowpassL[g].setCutoff (hz * kGroupCutoffScale[g], fs);
        lowpassR[g].setCutoff (hz * kGroupCutoffScale[g], fs);
        scatterLowL[g].setCutoff (hz * kGroupCutoffScale[g], fs);
        scatterLowR[g].setCutoff (hz * kGroupCutoffScale[g], fs);
    }
}

void EarlyReflections::scatterStarted() noexcept
{
    if (scatterHold <= 0)
    {
        // (after an idle spell the diffusers restart from silence)
        for (int g = 0; g < 3; ++g)
        {
            scatterLowL[g].reset();
            scatterLowR[g].reset();
        }
        scatter[0].reset();
        scatter[1].reset();
    }
    scatterHold = (int) std::lround (kScatterHoldS * fs);
}

void EarlyReflections::scatterIdle (int n) noexcept
{
    scatterHold = std::max (0, scatterHold - n);
}

void EarlyReflections::accumulate (const TapSet& set, double weight, double (&groupsL)[3], double (&groupsR)[3]) const noexcept
{
    for (int i = 0; i < set.numL; ++i)
        groupsL[set.orderL[(std::size_t) i]] += weight * set.gainL[(std::size_t) i] * input.read (set.delayL[(std::size_t) i]);
    for (int i = 0; i < set.numR; ++i)
        groupsR[set.orderR[(std::size_t) i]] += weight * set.gainR[(std::size_t) i] * input.read (set.delayR[(std::size_t) i]);
}

void EarlyReflections::accumulateScattered (const TapSet& set, double weight, double (&groupsL)[3], double (&groupsR)[3]) const noexcept
{
    if (! set.scattered)
        return;
    for (int i = 0; i < set.numL; ++i)
        groupsL[set.orderL[(std::size_t) i]] += weight * set.diffuseL[(std::size_t) i] * input.read (set.scatterDelayL[(std::size_t) i]);
    for (int i = 0; i < set.numR; ++i)
        groupsR[set.orderR[(std::size_t) i]] += weight * set.diffuseR[(std::size_t) i] * input.read (set.scatterDelayR[(std::size_t) i]);
}

void EarlyReflections::process (double inL, double inR, double& outL, double& outR) noexcept
{
    input.push (0.5 * (inL + inR));
    double gL[3] = { 0.0, 0.0, 0.0 }, gR[3] = { 0.0, 0.0, 0.0 };
    const bool scattering = scatterRunning();
    double sL[3] = { 0.0, 0.0, 0.0 }, sR[3] = { 0.0, 0.0, 0.0 };
    if (scattering)
    {
        if (fade < 1.0)
        {
            accumulateScattered (current, 1.0 - softStep (fade), sL, sR);
            accumulateScattered (next, softStep (fade), sL, sR);
        }
        else
        {
            accumulateScattered (current, 1.0, sL, sR);
        }
        if (current.scattered || (fade < 1.0 && next.scattered))
            scatterStarted();
        else
            scatterIdle (1);
    }
    if (fade < 1.0)
    {
        accumulate (current, 1.0 - softStep (fade), gL, gR);
        accumulate (next, softStep (fade), gL, gR);
        fade = std::min (1.0, fade + fadeStep);
        if (fade >= 1.0)
        {
            current = next;
            if (hasPending)
            {
                next = pending;
                hasPending = false;
                fade = 0.0;
            }
        }
    }
    else
    {
        accumulate (current, 1.0, gL, gR);
    }
    outL = lowpassL[0].process (gL[0]) + lowpassL[1].process (gL[1]) + lowpassL[2].process (gL[2]);
    outR = lowpassR[0].process (gR[0]) + lowpassR[1].process (gR[1]) + lowpassR[2].process (gR[2]);
    if (scattering)
    {
        outL += scatter[0].process (scatterLowL[0].process (sL[0]) + scatterLowL[1].process (sL[1]) + scatterLowL[2].process (sL[2]));
        outR += scatter[1].process (scatterLowR[0].process (sR[0]) + scatterLowR[1].process (sR[1]) + scatterLowR[2].process (sR[2]));
    }
}

void EarlyReflections::process (const double* inL, const double* inR, double* outL, double* outR, int n) noexcept
{
    if (fade < 1.0)
    {
        for (int i = 0; i < n; ++i)
            process (inL[i], inR[i], outL[i], outR[i]);
        return;
    }
    double mono[kMaxBlock], groups[2][3][kMaxBlock] {};
    for (int i = 0; i < n; ++i)
        mono[i] = 0.5 * (inL[i] + inR[i]);
    input.push (mono, n);
    const auto& kernels = vectorKernels();
    auto addTaps = [&] (int count, const auto& delays, const auto& gains, const auto& orders, double (&into)[3][kMaxBlock]) {
        for (std::size_t t = 0; t < (std::size_t) count; ++t)
        {
            double* y = into[orders[t]];
            input.forEachPiece (delays[t], n, [&] (const double* x, int i, int m) { kernels.addScaled (y + i, x, gains[t], m); });
        }
    };
    addTaps (current.numL, current.delayL, current.gainL, current.orderL, groups[0]);
    addTaps (current.numR, current.delayR, current.gainR, current.orderR, groups[1]);
    for (int i = 0; i < n; ++i)
    {
        outL[i] = lowpassL[0].process (groups[0][0][i]) + lowpassL[1].process (groups[0][1][i]) + lowpassL[2].process (groups[0][2][i]);
        outR[i] = lowpassR[0].process (groups[1][0][i]) + lowpassR[1].process (groups[1][1][i]) + lowpassR[2].process (groups[1][2][i]);
    }
    if (! scatterRunning())
        return;
    // v0.5 diffusing walls: the scattered shares, low-passed by order and smeared.
    double scattered[2][3][kMaxBlock] {};
    if (current.scattered)
    {
        addTaps (current.numL, current.scatterDelayL, current.diffuseL, current.orderL, scattered[0]);
        addTaps (current.numR, current.scatterDelayR, current.diffuseR, current.orderR, scattered[1]);
        scatterStarted();
    }
    else
    {
        scatterIdle (n);
    }
    double sum[2][kMaxBlock];
    for (int i = 0; i < n; ++i)
    {
        sum[0][i] = scatterLowL[0].process (scattered[0][0][i]) + scatterLowL[1].process (scattered[0][1][i]) + scatterLowL[2].process (scattered[0][2][i]);
        sum[1][i] = scatterLowR[0].process (scattered[1][0][i]) + scatterLowR[1].process (scattered[1][1][i]) + scatterLowR[2].process (scattered[1][2][i]);
    }
    scatter[0].process (sum[0], n);
    scatter[1].process (sum[1], n);
    for (int i = 0; i < n; ++i)
    {
        outL[i] += sum[0][i];
        outR[i] += sum[1][i];
    }
}

} // namespace zygote::reverb
