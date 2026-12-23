#pragma once

#include "DSP/Core/Smoothing.h"
#include "DSP/Dynamics/EnvelopeFollower.h"
#include "DSP/Eq/EqBand.h"

#include <cmath>

namespace zygote::reverb
{
/** Settings of the intelligent controls (v0.3, docs/SMART.md). Every amount of 0 switches its
    stage off (exactly transparent). None of them is inside a feedback loop. Detectors that shape
    a frequency region are keyed by the signal they process (the reverb feed or the wet bus),
    never by another signal; ducking is broadband. */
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

    // Adaptive spectral damping: self-keyed dynamic cut of the wet at one region.
    double dampDepthDb = 0.0, dampHz = 2500.0, dampQ = 1.0, dampSensitivity = 0.5;
    double dampAttackS = 0.020, dampReleaseS = 0.300;
    bool dampInLoop = false;       // v0.5 Adaptive Decay: the band's decay is shortened inside the late network instead of cutting the wet

    bool freezeModulation = false; // LFOs stop while the late tail is frozen
    bool smoothCuts = false;       // v0.6: the dynamic cuts follow their gain sample by sample, not in steps of 16 samples

    [[nodiscard]] bool operator== (const SmartSettings&) const = default;
};

/** The intelligent controls as one per-sample processor owned by the engine (docs/SMART.md).

    Transient guard (zero latency): fast (0.2 ms / 8 ms) and slow (20 ms / 150 ms) peak followers
    of the input; when the fast one exceeds the slow one by more than a threshold (12 dB at
    sensitivity 0, 3 dB at 1) the gain of the feed into the reverb nodes drops by up to `guardDb`,
    then recovers exponentially. Sustained sounds keep both followers at their peak: no action.
    De-esser (feed, self-keyed): split at deEssHz (complementary SVF), the high band is reduced by
    up to deEssDb when its share of the feed exceeds -10 dB (fast attack, 40 ms release).
    Ducking (broadband): peak envelope of the input or the sidechain with hold, range-limited gain
    reduction above the threshold (12 dB span, 6 dB knee).
    Low-mid tamer and adaptive damping (wet, self-keyed): RMS share of a band (band-pass of the wet)
    against the share pink noise would have in that band; the excess above a threshold drives a
    dynamic bell cut (1 dB per dB, capped), smoothed by attack / release. */
class SmartProcessor
{
public:
    struct Activity
    {
        float duckDb = 0.0f, guardDb = 0.0f, deEssDb = 0.0f, lowMidDb = 0.0f, dampDb = 0.0f;
    };

    void prepare (double sampleRate) noexcept;
    void reset() noexcept;
    void setSettings (const SmartSettings& s) noexcept;

    /** Transient-guard gain for the reverb feed from the input sample (1 when idle). */
    double guardGain (double xL, double xR) noexcept;
    /** De-esses the reverb feed in place. */
    void deEss (double& l, double& r) noexcept;
    /** Ducking gain from the detector signal (input or sidechain). */
    double duckGain (double dL, double dR) noexcept;
    /** Dynamic cuts on the wet bus in place. */
    void processWet (double& l, double& r) noexcept;

    // A stage that is switched off keeps running until its range has come down to zero (20 ms).
    [[nodiscard]] bool guardActive() const noexcept { return isOn (guardRange); }
    [[nodiscard]] bool deEssActive() const noexcept { return isOn (deEssRange); }
    [[nodiscard]] bool duckActive() const noexcept { return isOn (duckRange); }
    [[nodiscard]] bool wetActive() const noexcept { return settings.lowMidDb > 0.0 || settings.dampDepthDb > 0.0 || lowMid.gr > 1.0e-4 || damp.gr > 1.0e-4; }

    /** Largest reductions since the last call (audio thread, once per block). */
    Activity takeActivity() noexcept;
    /** v0.5 Adaptive Decay: the cut the damping asks for (dB), to be turned into a shorter decay
        of its band inside the late network (0 when the damping works on the wet). */
    [[nodiscard]] double adaptiveDecayDb() const noexcept { return settings.dampInLoop ? damp.gr : 0.0; }

private:
    struct DynamicBand
    {
        SvfState detector, cut[2], cutBefore[2];
        SvfCoefficients detectorCoeffs, cutCoeffs, coeffsBefore;
        SvfCoefficients from[2], to[2]; // smoothCuts: the cut (and the one it takes over from) at both ends of the control period
        double softGr = 0.0;                    // smoothCuts: gr without corners
        bool wasSmooth = false;                 // form of the coefficients above
        double heardDb = 0.0, appliedDb = 0.0; // smoothCuts: larger cut of the two ends, cut at the later one
        double bandPower = 0.0, totalPower = 0.0, gr = 0.0, appliedGr = -1.0;
        double referenceDb = -8.5, minimumShare = 0.0, aAttack = 0.0, aRelease = 0.0, aPower = 0.0;
        double freqNow = 0.0, qNow = 0.0; // where the cut is; a new place crossfades from the old one (v0.6)
        double freqBefore = 0.0, qBefore = 0.0;
        int moveLeft = 0;                 // samples of that crossfade
        SoftSwitch wetWeight;             // v0.5: share of the cut applied to the wet (0 in Adaptive Decay mode)
        int counter = 0;
    };
    void configureBand (DynamicBand& b, double freqHz, double q, double attackS, double releaseS) noexcept;
    double runBand (DynamicBand& b, double mono, double maxDb, double thresholdDb) noexcept;
    void designCuts (DynamicBand& b, bool moved) noexcept;

    [[nodiscard]] static bool isOn (const SoftSmoother& range) noexcept { return range.getTarget() > 0.0 || range.value() > 0.0; }

    double fs = 48000.0;
    SmartSettings settings;
    SoftSmoother guardRange, deEssRange, duckRange; // dB
    SoftSmoother duckThreshold; // dB, v0.5: a new threshold glides (a jump engaged the ducking at once)
    // Transient guard
    double fastEnv = 0.0, slowEnv = 0.0, aFastAtt = 0.0, aFastRel = 0.0, aSlowAtt = 0.0, aSlowRel = 0.0;
    double guardGr = 0.0, aGuardRelease = 0.0;
    // De-esser
    SvfState deEssSplit[2], deEssDetector;
    SvfCoefficients deEssHp;
    double envHigh = 0.0, envFull = 0.0, aDeEssAtt = 0.0, aDeEssRel = 0.0, deEssGr = 0.0;
    // Ducking
    double duckEnv = 0.0, duckHoldLeft = 0.0, aDuckAtt = 0.0, aDuckRel = 0.0, duckFloor = 0.0, duckGrSmoothed = 0.0, aDuckSmooth = 0.0;
    double aCutSmooth = 0.0;
    // Wet dynamic bands
    DynamicBand lowMid, damp;
    int moveLength = 1;
    Activity activity;
};

} // namespace zygote::reverb

