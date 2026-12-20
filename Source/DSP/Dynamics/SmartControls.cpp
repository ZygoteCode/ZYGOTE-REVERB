#include "DSP/Dynamics/SmartControls.h"

#include "DSP/Core/MathUtils.h"
#include "DSP/Core/Smoothing.h"

#include <algorithm>
#include <cmath>

namespace zygote::reverb
{
namespace
{
    constexpr double kDuckSpanDb = 12.0, kDuckKneeDb = 6.0;
    constexpr double kDeEssShareDb = -10.0; // high band share above which the feed counts as sibilant
    constexpr double kLowMidThresholdDb = 3.0;
    constexpr int kControlInterval = 16;
    constexpr double kTiny = 1.0e-20;

    double levelDb (double x) noexcept { return 20.0 * std::log10 (std::max (x, 1.0e-6)); }
    double coefficient (double seconds, double fs) noexcept { return onePoleCoefficient (std::max (seconds, 1.0e-5), fs); }
} // namespace

void SmartProcessor::prepare (double sampleRate) noexcept
{
    fs = sampleRate;
    aFastAtt = coefficient (0.0002, fs);
    aFastRel = coefficient (0.008, fs);
    aSlowAtt = coefficient (0.020, fs);
    aSlowRel = coefficient (0.150, fs);
    aDeEssAtt = coefficient (0.0005, fs);
    aDeEssRel = coefficient (0.040, fs);
    aDuckSmooth = coefficient (0.003, fs);
    const auto s = settings;
    settings = SmartSettings {};
    settings.deEssHz = -1.0; // force the coefficient set-up
    setSettings (s);
    reset();
}

void SmartProcessor::reset() noexcept
{
    fastEnv = slowEnv = 0.0;
    guardGr = 0.0;
    for (auto& st : deEssSplit)
        st.reset();
    deEssDetector.reset();
    envHigh = envFull = 0.0;
    deEssGr = 0.0;
    duckEnv = 0.0;
    duckHoldLeft = 0.0;
    duckGrSmoothed = 0.0;
    for (DynamicBand* b : { &lowMid, &damp })
    {
        b->detector.reset();
        b->cut[0].reset();
        b->cut[1].reset();
        b->bandPower = b->totalPower = 0.0;
        b->gr = 0.0;
        b->appliedGr = -1.0;
        b->counter = 0;
    }
    activity = {};
}

void SmartProcessor::configureBand (DynamicBand& b, double freqHz, double q, double attackS, double releaseS) noexcept
{
    b.detectorCoeffs = svfBandPass (freqHz, q, fs);
    // Share of pink noise in the band: bandwidth (octaves) over the ~10 octaves of the audio range.
    const double octaves = 2.0 * std::asinh (1.0 / (2.0 * std::clamp (q, 0.1, 40.0))) / std::log (2.0);
    b.referenceDb = 10.0 * std::log10 (std::max (octaves, 0.05) / 10.0);
    b.aAttack = coefficient (attackS, fs);
    b.aRelease = coefficient (releaseS, fs);
    b.aPower = coefficient (0.010, fs);
    b.appliedGr = -1.0; // redesign the cut
}

void SmartProcessor::setSettings (const SmartSettings& s) noexcept
{
    if (s == settings)
        return;
    const bool deEssChanged = s.deEssHz != settings.deEssHz;
    const bool lowMidChanged = s.lowMidHz != settings.lowMidHz;
    const bool dampChanged = s.dampHz != settings.dampHz || s.dampQ != settings.dampQ || s.dampAttackS != settings.dampAttackS
                             || s.dampReleaseS != settings.dampReleaseS;
    settings = s;
    if (deEssChanged)
        deEssHp = svfHighPass (std::clamp (s.deEssHz, 1000.0, 0.45 * fs), 0.70710678118654752440, fs);
    if (lowMidChanged || lowMid.aAttack == 0.0)
        configureBand (lowMid, std::clamp (s.lowMidHz, 60.0, 2000.0), 1.0, 0.030, 0.300);
    if (dampChanged || damp.aAttack == 0.0)
        configureBand (damp, std::clamp (s.dampHz, 60.0, 0.45 * fs), std::clamp (s.dampQ, 0.3, 8.0), s.dampAttackS, s.dampReleaseS);
    aGuardRelease = coefficient (s.guardRecoveryS, fs);
    aDuckAtt = coefficient (s.duckAttackS, fs);
    aDuckRel = coefficient (s.duckReleaseS, fs);
}

double SmartProcessor::guardGain (double xL, double xR) noexcept
{
    const double x = std::max (std::abs (xL), std::abs (xR));
    fastEnv = x + ((x > fastEnv) ? aFastAtt : aFastRel) * (fastEnv - x);
    slowEnv = x + ((x > slowEnv) ? aSlowAtt : aSlowRel) * (slowEnv - x);
    if (settings.guardDb <= 0.0)
    {
        guardGr = 0.0;
        return 1.0;
    }
    const double threshold = 12.0 - 9.0 * clamp01 (settings.guardSensitivity);
    const double diff = (fastEnv > 1.0e-5) ? levelDb (fastEnv) - levelDb (std::max (slowEnv, 1.0e-6)) : 0.0;
    const double target = settings.guardDb * std::clamp ((diff - threshold) / 6.0, 0.0, 1.0);
    guardGr = (target > guardGr) ? target : target + aGuardRelease * (guardGr - target); // instant attack, set recovery
    if (guardGr < 1.0e-3)
        guardGr = 0.0; // fully recovered: exactly transparent again
    activity.guardDb = std::max (activity.guardDb, (float) guardGr);
    return dbToAmplitude (-guardGr);
}

void SmartProcessor::deEss (double& l, double& r) noexcept
{
    if (settings.deEssDb <= 0.0)
        return;
    const double hl = deEssSplit[0].process (deEssHp, l);
    const double hr = deEssSplit[1].process (deEssHp, r);
    const double high = 0.5 * (std::abs (hl) + std::abs (hr));
    const double full = 0.5 * (std::abs (l) + std::abs (r));
    envHigh = high + ((high > envHigh) ? aDeEssAtt : aDeEssRel) * (envHigh - high);
    envFull = full + ((full > envFull) ? aDeEssAtt : aDeEssRel) * (envFull - full);
    const double share = 20.0 * std::log10 ((envHigh + kTiny) / (envFull + kTiny));
    // Below -100 dBFS there is nothing to de-ess (and the share of two vanishing envelopes is meaningless).
    deEssGr = (envFull > 1.0e-5) ? std::clamp (1.5 * (share - kDeEssShareDb), 0.0, settings.deEssDb) : 0.0;
    activity.deEssDb = std::max (activity.deEssDb, (float) deEssGr);
    const double g = dbToAmplitude (-deEssGr);
    l += (g - 1.0) * hl; // low + g high (complementary split)
    r += (g - 1.0) * hr;
}

double SmartProcessor::duckGain (double dL, double dR) noexcept
{
    if (settings.duckRangeDb <= 0.0)
    {
        duckGrSmoothed = 0.0;
        return 1.0;
    }
    const double x = std::max (std::abs (dL), std::abs (dR));
    if (x > duckEnv)
    {
        duckEnv = x + aDuckAtt * (duckEnv - x);
        duckHoldLeft = settings.duckHoldS * fs;
    }
    else if (duckHoldLeft > 0.0)
        duckHoldLeft -= 1.0;
    else
        duckEnv = x + aDuckRel * (duckEnv - x);
    const double gr = duckingGainReductionDb (levelDb (duckEnv), settings.duckThresholdDb, settings.duckRangeDb, kDuckSpanDb, kDuckKneeDb);
    duckGrSmoothed = gr + aDuckSmooth * (duckGrSmoothed - gr);
    if (duckGrSmoothed < 1.0e-3)
        duckGrSmoothed = 0.0; // released: exactly transparent again
    activity.duckDb = std::max (activity.duckDb, (float) duckGrSmoothed);
    return dbToAmplitude (-duckGrSmoothed);
}

double SmartProcessor::runBand (DynamicBand& b, double mono, double maxDb, double thresholdDb) noexcept
{
    const double band = b.detector.process (b.detectorCoeffs, mono);
    b.bandPower = band * band + b.aPower * (b.bandPower - band * band);
    b.totalPower = mono * mono + b.aPower * (b.totalPower - mono * mono);
    double target = 0.0;
    if (maxDb > 0.0 && b.totalPower > 1.0e-12)
    {
        const double excess = 10.0 * std::log10 ((b.bandPower + kTiny) / b.totalPower) - b.referenceDb;
        target = std::clamp (excess - thresholdDb, 0.0, maxDb);
    }
    b.gr = target + ((target > b.gr) ? b.aAttack : b.aRelease) * (b.gr - target);
    if (++b.counter >= kControlInterval)
    {
        b.counter = 0;
        if (std::abs (b.gr - b.appliedGr) > 0.01)
            b.appliedGr = b.gr; // the caller redesigns the cut (control rate)
    }
    return b.gr;
}

void SmartProcessor::processWet (double& l, double& r) noexcept
{
    if (! wetActive())
        return;
    const double mono = 0.5 * (l + r);
    struct Job
    {
        DynamicBand* band;
        double maxDb, threshold, freq, q;
    };
    const Job jobs[2] = { { &lowMid, settings.lowMidDb, kLowMidThresholdDb, std::clamp (settings.lowMidHz, 60.0, 2000.0), 1.0 },
                          { &damp, settings.dampDepthDb, 12.0 - 10.0 * clamp01 (settings.dampSensitivity), std::clamp (settings.dampHz, 60.0, 0.45 * fs),
                            std::clamp (settings.dampQ, 0.3, 8.0) } };
    for (const auto& job : jobs)
    {
        auto& b = *job.band;
        const double previousApplied = b.appliedGr;
        runBand (b, mono, job.maxDb, job.threshold);
        if (b.appliedGr != previousApplied)
            b.cutCoeffs = svfBell (job.freq, job.q, -b.appliedGr, fs);
        if (b.appliedGr > 0.0)
        {
            l = b.cut[0].process (b.cutCoeffs, l);
            r = b.cut[1].process (b.cutCoeffs, r);
        }
    }
    activity.lowMidDb = std::max (activity.lowMidDb, (float) lowMid.gr);
    activity.dampDb = std::max (activity.dampDb, (float) damp.gr);
}

SmartProcessor::Activity SmartProcessor::takeActivity() noexcept
{
    const auto a = activity;
    activity = {};
    return a;
}

} // namespace zygote::reverb
