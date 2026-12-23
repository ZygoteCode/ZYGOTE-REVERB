#include "DSP/Dynamics/SmartControls.h"

#include "DSP/Core/FastMath.h"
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
    constexpr double deEssShare = 0.31; // just below -10 dB as an amplitude ratio
    constexpr double kLowMidThresholdDb = 3.0;
    constexpr int kControlInterval = 16;
    constexpr double kTiny = 1.0e-20;

    double levelDb (double x) noexcept { return fastAmplitudeToDb (x); }
    double dampThresholdDb (const SmartSettings& s) noexcept { return 12.0 - 10.0 * clamp01 (s.dampSensitivity); }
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
    aCutSmooth = coefficient (0.004, fs);
    for (SoftSmoother* r : { &guardRange, &deEssRange, &duckRange, &duckThreshold })
        r->setTimeConstant (0.020, fs);
    moveLength = std::max (1, (int) std::lround (0.030 * fs));
    lowMid.wetWeight.setTime (0.050, fs);
    damp.wetWeight.setTime (0.050, fs);
    const auto s = settings;
    settings = SmartSettings {};
    settings.deEssHz = -1.0; // force the coefficient set-up
    lowMid.aAttack = damp.aAttack = 0.0;
    setSettings (s);
    reset();
}

void SmartProcessor::reset() noexcept
{
    for (SoftSmoother* r : { &guardRange, &deEssRange, &duckRange, &duckThreshold })
        r->snapToTarget();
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
        b->freqNow = b->qNow = 0.0;
        b->moveLeft = 0;
        b->counter = 0;
        for (auto& c : { &b->from[0], &b->from[1], &b->to[0], &b->to[1] })
            *c = {};
        b->heardDb = b->appliedDb = b->softGr = 0.0;
        b->wasSmooth = settings.smoothCuts;
        b->wetWeight.snap ((b == &damp && settings.dampInLoop) ? 0.0 : 1.0);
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
    // The cut keeps its gain and crossfades to the new frequency (processWet).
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
    guardRange.setTarget (std::max (s.guardDb, 0.0));
    deEssRange.setTarget (std::max (s.deEssDb, 0.0));
    duckRange.setTarget (std::max (s.duckRangeDb, 0.0));
    duckThreshold.setTarget (s.duckThresholdDb);
    if (deEssChanged)
        deEssHp = svfHighPass (std::clamp (s.deEssHz, 1000.0, 0.45 * fs), 0.70710678118654752440, fs);
    if (lowMidChanged || lowMid.aAttack == 0.0)
        configureBand (lowMid, std::clamp (s.lowMidHz, 60.0, 2000.0), 1.0, 0.030, 0.300);
    if (dampChanged || damp.aAttack == 0.0)
        configureBand (damp, std::clamp (s.dampHz, 60.0, 0.45 * fs), std::clamp (s.dampQ, 0.3, 8.0), s.dampAttackS, s.dampReleaseS);
    aGuardRelease = coefficient (s.guardRecoveryS, fs);
    aDuckAtt = coefficient (s.duckAttackS, fs);
    aDuckRel = coefficient (s.duckReleaseS, fs);
    // Below these the reductions are zero: the detectors skip the logarithms.
    duckFloor = 0.999 * dbToAmplitude (std::min (s.duckThresholdDb, duckThreshold.value()) - 0.5 * kDuckKneeDb); // (while it glides)
    lowMid.minimumShare = 0.999 * dbToPower (lowMid.referenceDb + kLowMidThresholdDb);
    damp.minimumShare = 0.999 * dbToPower (damp.referenceDb + dampThresholdDb (s));
}

double SmartProcessor::guardGain (double xL, double xR) noexcept
{
    const double x = std::max (std::abs (xL), std::abs (xR));
    fastEnv = x + ((x > fastEnv) ? aFastAtt : aFastRel) * (fastEnv - x);
    slowEnv = x + ((x > slowEnv) ? aSlowAtt : aSlowRel) * (slowEnv - x);
    const double range = guardRange.next();
    if (range <= 0.0)
    {
        guardGr = 0.0;
        return 1.0;
    }
    const double threshold = 12.0 - 9.0 * clamp01 (settings.guardSensitivity);
    double target = 0.0;
    if (fastEnv > 1.0e-5 && fastEnv > 1.4 * slowEnv) // the threshold is at least 3 dB
        target = range * std::clamp ((levelDb (fastEnv) - levelDb (slowEnv) - threshold) / 6.0, 0.0, 1.0);
    guardGr = (target > guardGr) ? target : target + aGuardRelease * (guardGr - target); // instant attack, set recovery
    guardGr = std::min (guardGr, range);
    if (guardGr < 1.0e-3)
        guardGr = 0.0; // fully recovered: exactly transparent again
    activity.guardDb = std::max (activity.guardDb, (float) guardGr);
    return guardGr > 0.0 ? fastDbToAmplitude (-guardGr) : 1.0;
}

void SmartProcessor::deEss (double& l, double& r) noexcept
{
    const double range = deEssRange.next();
    if (range <= 0.0)
        return;
    const double hl = deEssSplit[0].process (deEssHp, l);
    const double hr = deEssSplit[1].process (deEssHp, r);
    const double high = 0.5 * (std::abs (hl) + std::abs (hr));
    const double full = 0.5 * (std::abs (l) + std::abs (r));
    envHigh = high + ((high > envHigh) ? aDeEssAtt : aDeEssRel) * (envHigh - high);
    envFull = full + ((full > envFull) ? aDeEssAtt : aDeEssRel) * (envFull - full);
    // Below -100 dBFS there is nothing to de-ess (and the share of two vanishing envelopes is
    // meaningless); below the threshold share the logarithm is not needed.
    deEssGr = 0.0;
    if (envFull > 1.0e-5 && envHigh > deEssShare * envFull)
        deEssGr = std::clamp (1.5 * (2.0 * fastPowerRatioToDb ((envHigh + kTiny) / (envFull + kTiny)) - kDeEssShareDb), 0.0, range);
    if (deEssGr <= 0.0)
        return; // the complementary split adds up to the input
    activity.deEssDb = std::max (activity.deEssDb, (float) deEssGr);
    const double g = fastDbToAmplitude (-deEssGr);
    l += (g - 1.0) * hl; // low + g high (complementary split)
    r += (g - 1.0) * hr;
}

double SmartProcessor::duckGain (double dL, double dR) noexcept
{
    const double range = duckRange.next();
    if (range <= 0.0)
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
    const double threshold = duckThreshold.next();
    const double gr = duckEnv > duckFloor ? duckingGainReductionDb (levelDb (duckEnv), threshold, range, kDuckSpanDb, kDuckKneeDb) : 0.0;
    duckGrSmoothed = gr + aDuckSmooth * (duckGrSmoothed - gr);
    if (duckGrSmoothed < 1.0e-3)
        duckGrSmoothed = 0.0; // released: exactly transparent again
    activity.duckDb = std::max (activity.duckDb, (float) duckGrSmoothed);
    return duckGrSmoothed > 0.0 ? fastDbToAmplitude (-duckGrSmoothed) : 1.0;
}

double SmartProcessor::runBand (DynamicBand& b, double mono, double maxDb, double thresholdDb) noexcept
{
    const double band = b.detector.process (b.detectorCoeffs, mono);
    b.bandPower = band * band + b.aPower * (b.bandPower - band * band);
    b.totalPower = mono * mono + b.aPower * (b.totalPower - mono * mono);
    double target = 0.0;
    if (maxDb > 0.0 && b.totalPower > 1.0e-12 && b.bandPower > b.minimumShare * b.totalPower)
    {
        const double excess = fastPowerRatioToDb ((b.bandPower + kTiny) / b.totalPower) - b.referenceDb;
        target = std::clamp (excess - thresholdDb, 0.0, maxDb);
    }
    b.gr = target + ((target > b.gr) ? b.aAttack : b.aRelease) * (b.gr - target);
    b.softGr = b.gr + aCutSmooth * (b.softGr - b.gr); // (a new target turns the course of gr: this one takes the corner off)
    if (++b.counter >= kControlInterval)
    {
        b.counter = 0;
        if (std::abs (b.gr - b.appliedGr) > 0.01)
            b.appliedGr = b.gr; // the caller redesigns the cut (control rate)
    }
    return b.gr;
}

void SmartProcessor::designCuts (DynamicBand& b, bool moved) noexcept
{
    // The cut at the end of the coming control period; processWet() moves there sample by sample.
    const double before = b.heardDb;
    b.heardDb = std::max (b.softGr, b.appliedDb);
    b.appliedDb = b.softGr;
    if (b.heardDb < 1.0e-4 && before < 1.0e-4)
        return;
    if (moved)
        b.to[1] = b.to[0];
    for (int k = 0; k < (b.moveLeft > 0 ? 2 : 1); ++k)
    {
        b.from[k] = b.to[k];
        b.to[k] = svfBell (k == 0 ? b.freqNow : b.freqBefore, k == 0 ? b.qNow : b.qBefore, -b.softGr, fs);
        if (moved && k == 0)
            b.from[0] = b.to[0]; // (the new cut starts where it belongs, at no weight)
    }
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
                          { &damp, settings.dampDepthDb, dampThresholdDb (settings), std::clamp (settings.dampHz, 60.0, 0.45 * fs),
                            std::clamp (settings.dampQ, 0.3, 8.0) } };
    for (const auto& job : jobs)
    {
        auto& b = *job.band;
        const double previousApplied = b.appliedGr;
        runBand (b, mono, job.maxDb, job.threshold);
        bool moved = false;
        if (b.counter == 0) // control rate
        {
            if (b.freqNow <= 0.0)
            {
                b.freqNow = job.freq;
                b.qNow = job.q;
            }
            else if ((b.freqNow != job.freq || b.qNow != job.q) && b.moveLeft == 0)
            {
                // A new frequency or Q: a second cut with the same gain takes over within 30 ms.
                b.freqBefore = b.freqNow;
                b.qBefore = b.qNow;
                b.coeffsBefore = b.cutCoeffs;
                b.freqNow = job.freq;
                b.qNow = job.q;
                const double ratio = b.freqNow / b.freqBefore;
                for (int ch = 0; ch < 2; ++ch)
                {
                    b.cutBefore[ch] = b.cut[ch];
                    if (ratio < 0.5 || ratio > 2.0) // there the state of the old cut means something else
                        b.cut[ch].reset();
                }
                b.moveLeft = moveLength;
                moved = true;
            }
        }
        if (settings.smoothCuts != b.wasSmooth)
        {
            // Another sound engine: the cut goes on with the reduction it has, in the form the new one works with.
            b.wasSmooth = settings.smoothCuts;
            if (b.freqNow > 0.0)
            {
                b.softGr = b.gr;
                b.appliedGr = b.appliedDb = b.heardDb = b.gr;
                b.cutCoeffs = b.from[0] = b.to[0] = svfBell (b.freqNow, b.qNow, -b.gr, fs);
                if (b.moveLeft > 0)
                    b.coeffsBefore = b.from[1] = b.to[1] = svfBell (b.freqBefore, b.qBefore, -b.gr, fs);
            }
        }
        if (settings.smoothCuts)
        {
            if (b.counter == 0)
                designCuts (b, moved);
        }
        else if (b.appliedGr != previousApplied || (moved && b.appliedGr > 0.0))
        {
            b.cutCoeffs = svfBell (b.freqNow, b.qNow, -b.appliedGr, fs);
            if (b.moveLeft > 0)
                b.coeffsBefore = svfBell (b.freqBefore, b.qBefore, -b.appliedGr, fs);
        }
        // v0.5: in Adaptive Decay mode the damping leaves the wet alone.
        b.wetWeight.setTarget ((&b == &damp && settings.dampInLoop) ? 0.0 : 1.0);
        const double weight = b.wetWeight.next();
        if (b.moveLeft > 0)
            --b.moveLeft;
        if ((settings.smoothCuts ? b.heardDb >= 1.0e-4 : b.appliedGr > 0.0) && weight > 0.0)
        {
            SvfCoefficients now = b.cutCoeffs, before = b.coeffsBefore;
            if (settings.smoothCuts)
            {
                const double t = (b.counter + 1.0) / kControlInterval;
                auto between = [t] (const SvfCoefficients& p, const SvfCoefficients& q) {
                    SvfCoefficients c = q;
                    c.k = p.k + t * (q.k - p.k);
                    c.a1 = 1.0 / (1.0 + c.g * (c.g + c.k));
                    c.a2 = c.g * c.a1;
                    c.a3 = c.g * c.a2;
                    c.m1 = p.m1 + t * (q.m1 - p.m1);
                    return c;
                };
                now = between (b.from[0], b.to[0]);
                if (b.moveLeft > 0)
                    before = between (b.from[1], b.to[1]);
            }
            double x[2] = { l, r };
            for (int ch = 0; ch < 2; ++ch)
            {
                double y = b.cut[ch].process (now, x[ch]);
                if (b.moveLeft > 0)
                {
                    const double old = b.cutBefore[ch].process (before, x[ch]);
                    y = old + softStep (1.0 - (double) b.moveLeft / moveLength) * (y - old);
                }
                x[ch] = weight >= 1.0 ? y : x[ch] + weight * (y - x[ch]);
            }
            l = x[0];
            r = x[1];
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
