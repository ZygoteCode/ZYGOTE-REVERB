#pragma once

namespace zygote::reverb
{
/** Settings of the intelligent controls (v0.3, docs/SMART.md). Every amount of 0 switches its
    stage off (exactly transparent). None of them is inside a feedback loop except the adaptive
    decay, which may only shorten decay times (always more loss, never less). */
struct SmartSettings
{
    // Reverb ducking: broadband, from the plug-in input or the external sidechain.
    double duckRangeDb = 0.0;
    double duckThresholdDb = -24.0;
    double duckAttackS = 0.010, duckHoldS = 0.050, duckReleaseS = 0.300;
    bool duckFromSidechain = false;
    int duckTarget = 0; // 0 whole wet bus, 1 reverb nodes (early, late, convolution), 2 late field only (late, convolution)

    // Transient guard: brief reduction of the input feeding the reverb nodes on transients.
    double guardDb = 0.0;
    double guardSensitivity = 0.5; // 0 .. 1
    double guardRecoveryS = 0.080;

    // Vocal clarity: de-esser on the reverb feed (self-keyed) and a self-keyed low-mid tamer on the wet.
    double deEssDb = 0.0, deEssHz = 6000.0;
    double lowMidDb = 0.0, lowMidHz = 300.0;

    // Adaptive spectral damping: self-keyed dynamic cut of the wet at one region, plus optional
    // adaptive decay (shorter T60 there while the region builds up).
    double dampDepthDb = 0.0, dampHz = 2500.0, dampQ = 1.0, dampSensitivity = 0.5;
    double dampAttackS = 0.020, dampReleaseS = 0.300;
    double adaptiveDecay = 0.0; // 0 .. 1

    bool freezeModulation = false; // LFOs stop while the late tail is frozen

    [[nodiscard]] bool operator== (const SmartSettings&) const = default;
};

} // namespace zygote::reverb
