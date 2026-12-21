#include "DSP/Reverb/EarlyReflections/EarlyReflections.h"

#include "DSP/Core/VectorKernels.h"

namespace zygote::reverb
{
namespace
{
    constexpr double kFadeS = 0.030;
    constexpr double kGroupCutoffScale[3] = { 1.0, 0.6, 0.35 };

    int groupOf (int order) noexcept { return std::clamp (order, 1, 3) - 1; }
} // namespace

void EarlyReflections::prepare (double sampleRate, double maxTimeSeconds)
{
    fs = sampleRate;
    input.prepare ((int) std::ceil (maxTimeSeconds * fs) + 8);
    fadeStep = 1.0 / (kFadeS * fs);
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
    }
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
    for (int i = 0; i < p.numLeft; ++i)
    {
        set.delayL[(std::size_t) i] = std::clamp ((int) std::lround (p.left[(std::size_t) i].delaySeconds * fs), 1, maxDelay);
        set.gainL[(std::size_t) i] = p.left[(std::size_t) i].gain;
        set.orderL[(std::size_t) i] = groupOf (p.left[(std::size_t) i].order);
    }
    for (int i = 0; i < p.numRight; ++i)
    {
        set.delayR[(std::size_t) i] = std::clamp ((int) std::lround (p.right[(std::size_t) i].delaySeconds * fs), 1, maxDelay);
        set.gainR[(std::size_t) i] = p.right[(std::size_t) i].gain;
        set.orderR[(std::size_t) i] = groupOf (p.right[(std::size_t) i].order);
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

void EarlyReflections::setDampingHz (double hz) noexcept
{
    for (int g = 0; g < 3; ++g)
    {
        lowpassL[g].setCutoff (hz * kGroupCutoffScale[g], fs);
        lowpassR[g].setCutoff (hz * kGroupCutoffScale[g], fs);
    }
}

void EarlyReflections::accumulate (const TapSet& set, double weight, double (&groupsL)[3], double (&groupsR)[3]) const noexcept
{
    for (int i = 0; i < set.numL; ++i)
        groupsL[set.orderL[(std::size_t) i]] += weight * set.gainL[(std::size_t) i] * input.read (set.delayL[(std::size_t) i]);
    for (int i = 0; i < set.numR; ++i)
        groupsR[set.orderR[(std::size_t) i]] += weight * set.gainR[(std::size_t) i] * input.read (set.delayR[(std::size_t) i]);
}

void EarlyReflections::process (double inL, double inR, double& outL, double& outR) noexcept
{
    input.push (0.5 * (inL + inR));
    double gL[3] = { 0.0, 0.0, 0.0 }, gR[3] = { 0.0, 0.0, 0.0 };
    if (fade < 1.0)
    {
        accumulate (current, 1.0 - fade, gL, gR);
        accumulate (next, fade, gL, gR);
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
}

} // namespace zygote::reverb
