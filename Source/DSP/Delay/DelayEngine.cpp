#include "DSP/Delay/DelayEngine.h"

#include "DSP/Core/FastMath.h"
#include "DSP/Delay/FeedbackEq.h"

namespace zygote::reverb
{
namespace
{
    constexpr double kCrossfadeS = 0.040;
    constexpr double kJumpS = 0.003;
    constexpr double kHoldS = 0.150, kHoldFadeS = 0.015; // Hold: rest of the control, then a short fade
    constexpr double kTapeInertiaS = 0.040;
    constexpr double kReverseFadeS = 0.030;
    constexpr double kPitchGrainS = 2.0 * DelayEngine::kPitchDelayS, kPitchFadeS = 0.050;
    constexpr double kFreezeFadeS = 0.050;
    constexpr double kFreezeGain = 1.0 - 1.0e-6;
    constexpr double kDuckSpanDb = 12.0;
    constexpr double kDuckKneeDb = 6.0;
    constexpr int kDiffuserMs10[2][4] = { { 31, 47, 73, 113 }, { 37, 53, 79, 107 } }; // tenths of ms
} // namespace

void DelayEngine::prepare (double sampleRate)
{
    fs = sampleRate;
    fbEq.prepare (fs);
    cachedLowCut = -1.0; // recompute the loop peak for this rate
    for (int c = 0; c < 2; ++c)
    {
        auto& k = ch[(std::size_t) c];
        k.line.prepare ((int) std::ceil (kMaxTimeS * fs) + 64);
        k.backwards.prepare (fs, kMaxTimeS);
        for (auto* p : { &k.pitch, &k.pitchBackwards })
        {
            p->prepare (fs, kPitchGrainS);
            p->setCutoff (0.42 * fs); // (lower for upward shifts: PitchVoice keeps them free of aliasing)
        }
        k.diffuser.prepare (fs, 0.02);
        for (int s = 0; s < 4; ++s)
            k.diffuserDelays[s] = std::max (1, (int) std::lround (kDiffuserMs10[c][s] * 1.0e-4 * fs));
    }
    wow.prepare (fs);
    wow.setShape (LfoShape::SmoothRandom);
    wow.setSeed (0x770Bu);
    flutter.prepare (fs);
    flutter.setShape (LfoShape::Sine);
    xfadeStep = 1.0 / (kCrossfadeS * fs);
    freezeStep = 1.0 / (kFreezeFadeS * fs);
    reverseStep = 1.0 / (kReverseFadeS * fs);
    pitchStep = 1.0 / (kPitchFadeS * fs);
    tunedTo = 0.0;
    aTape = onePoleCoefficient (kTapeInertiaS, fs);
    for (OnePoleSmoother* s : { &feedbackGain, &crossGain, &duckGain, &monoMix, &driveAmount, &driveMix })
        s->setTimeConstant (0.020, fs);
    for (auto& g : tapGain)
        g.setTimeConstant (0.020, fs);
    wowDepth.setTimeConstant (0.050, fs);
    flutterDepth.setTimeConstant (0.050, fs);
    setSettings (settings);
    reset();
}

void DelayEngine::reset (bool clearMemory) noexcept
{
    for (auto& k : ch)
    {
        k.line.reset (clearMemory);
        k.lowCut.reset();
        k.highCut.reset();
        k.diffuser.reset();
        k.speed = 0.0;
    }
    fbEq.reset();
    const double tl = std::clamp (settings.timeLeftS * fs, 1.0, kMaxTimeS * fs);
    const double tr = std::clamp ((settings.mode == DelayMode::Mono ? settings.timeLeftS : settings.timeRightS) * fs, 1.0, kMaxTimeS * fs);
    ch[0].readA = ch[0].readB = ch[0].glideTarget = tl;
    ch[1].readA = ch[1].readB = ch[1].glideTarget = tr;
    lastTargets[0] = tl;
    lastTargets[1] = tr;
    settledFor = sinceRepeat = 0;
    for (auto& k : ch)
    {
        k.backwards.setLength (k.readA);
        k.backwards.reset();
        k.pitch.restart();
        k.pitchBackwards.restart();
    }
    reverseMix = settings.reverse ? 1.0 : 0.0;
    reversing = settings.reverse;
    transposing = settings.pitchSemitones != 0.0;
    pitchMix = transposing ? 1.0 : 0.0;
    transposingBackwards = transposing && reversing;
    xfade = 1.0;
    freezeMix = settings.freeze ? 1.0 : 0.0;
    for (OnePoleSmoother* s : { &feedbackGain, &crossGain, &wowDepth, &flutterDepth, &monoMix, &driveAmount, &driveMix })
        s->snapToTarget();
    for (auto& g : tapGain)
        g.snapToTarget();
    duckGain.snap (1.0);
    duckDetector.reset();
    wow.reset();
    flutter.reset();
}

void DelayEngine::setSettings (const DelaySettings& s) noexcept
{
    settings = s;
    settings.feedback = std::clamp (s.feedback, 0.0, 0.98);
    settings.crossFeedback = std::clamp (s.crossFeedback, 0.0, 1.0);
    settings.drive = std::clamp (s.drive, 0.0, 1.0);
    settings.diffusion = std::clamp (s.diffusion, 0.0, 0.8);
    if (! (s.feedbackEq == cachedEq) || s.lowCutHz != cachedLowCut || s.highCutHz != cachedHighCut)
    {
        cachedEq = s.feedbackEq;
        cachedLowCut = s.lowCutHz;
        cachedHighCut = s.highCutHz;
        loopPeak = feedbackLoopPeak (s.feedbackEq, std::clamp (s.lowCutHz, 10.0, 2000.0), std::clamp (s.highCutHz, 500.0, 0.45 * fs), fs);
        fbLimit = std::min (0.98, 0.98 / std::max (loopPeak, 1.0e-6));
    }
    settings.feedback = std::min (settings.feedback, fbLimit);
    fbEq.setSettings (s.feedbackEq);

    for (auto& k : ch)
    {
        k.lowCut.setCutoff (std::clamp (s.lowCutHz, 10.0, 2000.0), fs);
        k.highCut.setCutoff (std::clamp (s.highCutHz, 500.0, 0.45 * fs), fs);
        // Without diffusion the allpasses blend out completely (at g = 0 they would still delay).
        const bool diffuse = settings.diffusion > 0.0;
        k.diffuser.configure (k.diffuserDelays, diffuse ? 4 : 0, settings.diffusion);
    }
    settings.pitchSemitones = std::clamp (s.pitchSemitones, -24.0, 24.0);
    if (settings.pitchSemitones != 0.0 && settings.pitchSemitones != tunedTo) // switched off, it fades out at the interval it had
    {
        tunedTo = settings.pitchSemitones;
        for (auto& k : ch)
            for (auto* p : { &k.pitch, &k.pitchBackwards })
                p->setRatio (std::exp2 (tunedTo / 12.0));
    }
    wowDepth.setTarget (1.0e-3 * fs * s.wowDepthMs);
    flutterDepth.setTarget (1.0e-3 * fs * s.flutterDepthMs);
    monoMix.setTarget (s.mode == DelayMode::Mono ? 1.0 : 0.0);
    driveMix.setTarget (settings.drive > 0.0 ? 1.0 : 0.0);
    if (settings.drive > 0.0) // switched off, the saturation blends out at the drive it had
        driveAmount.setTarget (settings.drive);
    for (std::size_t t = 0; t < tapGain.size(); ++t)
        tapGain[t].setTarget (s.mode == DelayMode::MultiTap ? std::max (s.tapLevel[t], 0.0) : 0.0);
    wow.setRate (std::clamp (s.wowRateHz, 0.05, 5.0));
    flutter.setRate (std::clamp (s.flutterRateHz, 2.0, 30.0));
    duckDetector.setTimes (std::max (s.duckAttackS, 0.0005), std::max (s.duckReleaseS, 0.005), fs);
    aGlide = onePoleCoefficient (std::max (s.glideS, 0.005), fs);
    feedbackGain.setTarget (settings.feedback);
    crossGain.setTarget (settings.crossFeedback);

    const double maxRead = kMaxTimeS * fs;
    const double targets[2] = { std::clamp (s.timeLeftS * fs, 1.0, maxRead),
                                std::clamp ((s.mode == DelayMode::Mono ? s.timeLeftS : s.timeRightS) * fs, 1.0, maxRead) };
    for (int c = 0; c < 2; ++c)
    {
        auto& k = ch[(std::size_t) c];
        k.glideTarget = targets[c];
        k.backwards.setLength (targets[c]);
    }
    const bool moved = std::abs (targets[0] - ch[0].readA) > 0.5 || std::abs (targets[1] - ch[1].readA) > 0.5;
    if (moved && xfade >= 1.0)
    {
        if (s.timeChange == TimeChange::Crossfade)
            startCrossfade (kCrossfadeS);
        else if (s.timeChange == TimeChange::Jump)
            startCrossfade (kJumpS);
        else if (s.timeChange == TimeChange::Hold && (targets[0] != lastTargets[0] || targets[1] != lastTargets[1]))
            settledFor = 0; // still moving: process() counts the rest and waits for the repeat to end
    }
    lastTargets[0] = targets[0];
    lastTargets[1] = targets[1];
}

void DelayEngine::startCrossfade (double seconds) noexcept
{
    // Both channels share one crossfade towards their new read positions.
    for (auto& k : ch)
    {
        k.readB = k.glideTarget;
        k.speed = 0.0;
    }
    xfadeStep = 1.0 / (seconds * fs);
    xfade = 0.0;
}

double DelayEngine::saturate (double x, double drive) noexcept
{
    const double k = 1.0 + 4.0 * drive; // tanh(k x) / k: unit slope at 0, slope <= 1 everywhere
    return std::tanh (k * x) / k;
}

double DelayEngine::fractional (const DelayLine<float>& line, double d) const noexcept
{
    return settings.lagrange ? line.readLagrange3 (d) : line.readHermite (d);
}

double DelayEngine::readChannel (Channel& k, double modulation) noexcept
{
    const double maxRead = (double) k.line.getMaxDelay() - 3.0;
    if (settings.timeChange == TimeChange::Glide)
    {
        k.readA = k.glideTarget + aGlide * (k.readA - k.glideTarget);
        return fractional (k.line, std::clamp (k.readA + modulation, 1.0, maxRead));
    }
    if (settings.timeChange == TimeChange::Tape && xfade >= 1.0)
    {
        // The head heads for the new place at a speed proportional to the distance, limited to one
        // octave down (0.5) and up (-1), and reaches that speed with inertia. The two time
        // constants (160 and 40 ms) make the approach critically damped: no overshoot.
        const double wanted = std::clamp ((k.glideTarget - k.readA) / (4.0 * kTapeInertiaS * fs), -1.0, 0.5);
        k.speed = wanted + aTape * (k.speed - wanted);
        k.readA += k.speed;
        if (std::abs (k.glideTarget - k.readA) < 1.0e-4 && std::abs (k.speed) < 1.0e-6)
        {
            k.readA = k.glideTarget;
            k.speed = 0.0;
        }
        return fractional (k.line, std::clamp (k.readA + modulation, 1.0, maxRead));
    }
    const double a = fractional (k.line, std::clamp (k.readA + modulation, 1.0, maxRead));
    if (xfade >= 1.0)
        return a;
    const double b = fractional (k.line, std::clamp (k.readB + modulation, 1.0, maxRead));
    return a + xfade * (b - a);
}

double DelayEngine::readOffset (const Channel& k, double offset) const noexcept
{
    const double maxRead = (double) k.line.getMaxDelay() - 3.0;
    const double a = fractional (k.line, std::clamp (k.readA + offset, 1.0, maxRead));
    if (settings.timeChange == TimeChange::Glide || xfade >= 1.0)
        return a;
    return a + xfade * (fractional (k.line, std::clamp (k.readB + offset, 1.0, maxRead)) - a);
}

void DelayEngine::process (double inL, double inR, double& outL, double& outR) noexcept
{
    const double freezeTarget = settings.freeze ? 1.0 : 0.0;
    if (freezeMix < freezeTarget)
        freezeMix = std::min (freezeTarget, freezeMix + freezeStep);
    else if (freezeMix > freezeTarget)
        freezeMix = std::max (freezeTarget, freezeMix - freezeStep);

    const double modulation = wowDepth.next() * wow.next() + flutterDepth.next() * flutter.next();
    const double reads[2] = { readChannel (ch[0], modulation), readChannel (ch[1], modulation) };

    // Repeat Pitch: the shifters read ahead by their own mean delay.
    double repeats[2] = { reads[0], reads[1] };
    if (const double wanted = settings.pitchSemitones != 0.0 ? 1.0 : 0.0; pitchMix != wanted)
        pitchMix = pitchMix < wanted ? std::min (wanted, pitchMix + pitchStep) : std::max (wanted, pitchMix - pitchStep);
    if (pitchMix > 0.0)
        for (int c = 0; c < 2; ++c)
        {
            auto& k = ch[(std::size_t) c];
            if (! transposing)
                k.pitch.restart(); // from silence, faded in with pitchMix
            double shifted = readOffset (k, modulation - k.pitch.meanDelay());
            k.pitch.process (&shifted, 1, 1.0);
            repeats[c] += pitchMix * (shifted - repeats[c]);
        }
    transposing = pitchMix > 0.0;

    if (settings.timeChange == TimeChange::Hold && xfade >= 1.0)
    {
        ++settledFor;
        if (++sinceRepeat >= (int) ch[0].readA)
        {
            sinceRepeat = 0;
            const bool moved = std::abs (ch[0].glideTarget - ch[0].readA) > 0.5 || std::abs (ch[1].glideTarget - ch[1].readA) > 0.5;
            if (moved && settledFor >= (int) (kHoldS * fs))
                startCrossfade (kHoldFadeS);
        }
    }

    // Multi-tap outputs (read-only taps, they do not feed back).
    double tapsL = 0.0, tapsR = 0.0;
    {
        const double maxRead = (double) ch[0].line.getMaxDelay() - 3.0;
        for (std::size_t t = 0; t < 4; ++t)
        {
            const double level = tapGain[t].next();
            if (level <= 0.0)
                continue;
            const double posA = std::clamp (settings.tapTime[t] * ch[0].readA, 1.0, maxRead);
            double v = 0.5 * (fractional (ch[0].line, posA) + fractional (ch[1].line, posA));
            if (settings.timeChange != TimeChange::Glide && xfade < 1.0)
            {
                const double posB = std::clamp (settings.tapTime[t] * ch[0].readB, 1.0, maxRead);
                const double vb = 0.5 * (fractional (ch[0].line, posB) + fractional (ch[1].line, posB));
                v += xfade * (vb - v);
            }
            const double pan = std::clamp (settings.tapPan[t], -1.0, 1.0);
            const double angle = 0.25 * kPi * (pan + 1.0); // constant-power pan law
            tapsL += level * std::cos (angle) * v;
            tapsR += level * std::sin (angle) * v;
        }
    }
    if (xfade < 1.0)
    {
        xfade = std::min (1.0, xfade + xfadeStep);
        if (xfade >= 1.0)
            for (auto& k : ch)
                k.readA = k.readB;
    }

    // Feedback path.
    double v[2], fbOut[2];
    for (int c = 0; c < 2; ++c)
    {
        auto& k = ch[(std::size_t) c];
        const double x = k.highCut.process (k.diffuser.process (repeats[c]));
        v[c] = x - k.lowCut.process (x);
    }
    fbEq.process (v[0], v[1]);
    const double drive = driveAmount.next(), driven = driveMix.next();
    for (int c = 0; c < 2; ++c)
    {
        const double sat = driven > 0.0 ? v[c] + driven * (saturate (v[c], drive) - v[c]) : v[c];
        fbOut[c] = sat + freezeMix * (reads[c] - sat);
    }
    const double fb = feedbackGain.next() * (1.0 - freezeMix) + kFreezeGain * freezeMix;
    const double kx = crossGain.next();
    const double inGain = 1.0 - freezeMix;
    const double toMono = monoMix.next(), mono = 0.5 * (inL + inR);
    const double xL = (1.0 - toMono) * inL + toMono * mono, xR = (1.0 - toMono) * inR + toMono * mono;
    const double w[2] = { inGain * xL + fb * ((1.0 - kx) * fbOut[0] + kx * fbOut[1]),
                          inGain * xR + fb * ((1.0 - kx) * fbOut[1] + kx * fbOut[0]) };
    ch[0].line.push (w[0]);
    ch[1].line.push (w[1]);

    // Reverse: the output plays what goes into the lines backwards, chunk by chunk. The loop itself
    // keeps running forwards, so every repeat is heard reversed.
    double heard[2] = { repeats[0], repeats[1] };
    const double reverseTarget = settings.reverse ? 1.0 : 0.0;
    if (reverseMix != reverseTarget)
        reverseMix = reverseMix < reverseTarget ? std::min (reverseTarget, reverseMix + reverseStep) : std::max (reverseTarget, reverseMix - reverseStep);
    if (reverseMix > 0.0)
        for (int c = 0; c < 2; ++c)
        {
            auto& k = ch[(std::size_t) c];
            double back = k.backwards.process (w[c]);
            if (pitchMix > 0.0) // what is played backwards has not been transposed for this repeat yet
            {
                if (! transposingBackwards)
                    k.pitchBackwards.restart();
                double shifted = back;
                k.pitchBackwards.process (&shifted, 1, 1.0);
                back += pitchMix * (shifted - back);
            }
            heard[c] += reverseMix * (back - heard[c]);
        }
    else if (reversing)
        for (auto& k : ch)
            k.backwards.reset(); // starts from silence the next time
    reversing = reverseMix > 0.0;
    transposingBackwards = reversing && pitchMix > 0.0;

    // Ducking of the output by the input level.
    double duck = 1.0;
    if (settings.duckRangeDb > 0.0)
    {
        const double env = duckDetector.process (std::max (std::abs (inL), std::abs (inR)));
        duck = fastDbToAmplitude (-duckingGainReductionDb (fastAmplitudeToDb (env), settings.duckThresholdDb, settings.duckRangeDb,
                                                       kDuckSpanDb, kDuckKneeDb));
    }
    duckGain.setTarget (duck);
    const double d = duckGain.next();
    outL = d * (heard[0] + tapsL);
    outR = d * (heard[1] + tapsR);
}

} // namespace zygote::reverb
