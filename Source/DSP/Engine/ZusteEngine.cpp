#include "DSP/Engine/ZusteEngine.h"

#include "DSP/Core/Denormals.h"
#include "DSP/Reverb/ReverbSetup.h"

namespace zygote::reverb
{
namespace
{
    constexpr double kSmoothS = 0.020;
    constexpr double kPreDelaySmoothS = 0.050;
    constexpr double kMaxPreDelayS = 0.500;
    constexpr double kMaxLateOffsetS = 0.250;
    constexpr double kGuardCeiling = 3.98107170553497250770; // +12 dBFS RMS
    constexpr double kProtectThreshold = 1.99526231496887960135; // +6 dBFS peak
    constexpr double kHardCeiling = 3.98107170553497250770;      // +12 dBFS
    constexpr double kFrozenGainBound = 1.0e6;
} // namespace

void ZusteEngine::prepare (double sampleRate, int /*maxBlockSize*/)
{
    fs = sampleRate;
    early.prepare (fs, 0.15);
    fdn.prepare (fs, 0.35);
    for (int c = 0; c < 2; ++c)
    {
        lateDiffuser[c].prepare (fs, 0.06);
        diffusionNode[c].prepare (fs, 0.08);
        preEarly[c].prepare ((int) std::ceil (kMaxPreDelayS * fs) + 4);
        preLate[c].prepare ((int) std::ceil ((kMaxPreDelayS + kMaxLateOffsetS) * fs) + 4);
    }
    delay.prepare (fs);
    pingPong.prepare (fs);
    chorus.prepare (fs);
    flanger.prepare (fs);
    convNode.prepare (fs);
    for (ParametricEq* e : { &eqInput, &eqEarly, &eqLate, &eqDelay, &eqPing, &eqOutput })
        e->prepare (fs);
    geqInput.prepare (fs);
    geqOutput.prepare (fs);
    smart.prepare (fs);

    for (OnePoleSmoother* s : { &inputGain, &dryGain, &wetGain, &outputGain, &widthSmoothed, &earlyLevel, &lateLevel })
        s->setTimeConstant (kSmoothS, fs);
    preEarlySamples.setTimeConstant (kPreDelaySmoothS, fs);
    preLateSamples.setTimeConstant (kPreDelaySmoothS, fs);
    aSend = onePoleCoefficient (kSmoothS, fs);
    nodeStep = 1.0 / (kSmoothS * fs);
    aGuardPower = onePoleCoefficient (0.050, fs);
    aGuardAttack = onePoleCoefficient (0.005, fs);
    aGuardRelease = onePoleCoefficient (0.500, fs);
    aProtectAttack = onePoleCoefficient (0.0005, fs);
    aProtectRelease = onePoleCoefficient (0.150, fs);

    prepared = true;
    firstSettings = true;
    setSettings (current);
    reset();
}

void ZusteEngine::resetNode (int node) noexcept
{
    switch (static_cast<Node> (node))
    {
        case Node::EarlyReflections: early.reset(); preEarly[0].reset(); preEarly[1].reset(); eqEarly.reset(); break;
        case Node::LateTail:
            fdn.reset();
            eqLate.reset();
            for (int c = 0; c < 2; ++c)
            {
                lateDiffuser[c].reset();
                preLate[c].reset();
            }
            break;
        case Node::Delay:     delay.reset(); eqDelay.reset(); break;
        case Node::PingPong:  pingPong.reset(); eqPing.reset(); break;
        case Node::Chorus:    chorus.reset(); break;
        case Node::Flanger:   flanger.reset(); break;
        case Node::Diffusion: diffusionNode[0].reset(); diffusionNode[1].reset(); break;
        case Node::Convolution: convNode.reset(); break;
        case Node::Count:     break;
    }
    yPrev[node][0] = yPrev[node][1] = 0.0;
}

void ZusteEngine::reset() noexcept
{
    for (int n = 0; n < kNumNodes; ++n)
    {
        resetNode (n);
        nodeGain[n] = nodeGainTarget[n];
    }
    for (int i = 0; i <= kNumNodes; ++i)
        for (int j = 0; j <= kNumNodes; ++j)
            sendNow[i][j] = sendTarget[i][j];
    sendsSettled = true;
    for (OnePoleSmoother* s : { &inputGain, &dryGain, &wetGain, &outputGain, &widthSmoothed, &earlyLevel, &lateLevel,
                                &preEarlySamples, &preLateSamples })
        s->snapToTarget();
    eqInput.reset();
    eqOutput.reset();
    geqInput.reset();
    geqOutput.reset();
    smart.reset();
    guardPower = 0.0;
    guardGain = 1.0;
    protectGain = 1.0;
    for (int c = 0; c < 2; ++c)
    {
        wetLowCut[c].reset();
        wetHighCut[c].reset();
    }
    for (int c = 0; c < 2; ++c)
        telemetry.inputPeak[c] = telemetry.outputPeak[c] = telemetry.wetPeak[c] = 0.0f;
    telemetry.wetCorrelation = 1.0f;
    telemetry.guardReductionDb = 0.0f; // the stability report and gain bounds stay valid
    telemetry.protectionReductionDb = 0.0f;
}

void configureLateNetwork (FeedbackDelayNetwork& fdn, const LateSettings& s, double fs) noexcept
{
    fdn.setStructure (s.structure);
    setup::configureFdnLines (fdn, s.lines, s.minDelayMs, s.maxDelayMs, s.seed, fs);
    fdn.setMatrixType (s.matrix);
    fdn.setModulation (s.modDepthMs * 1.0e-3 * fs, s.modRateHz);
    fdn.setShimmer (s.shimmer);
    fdn.setDecay (s.decay);
}

void ZusteEngine::applyLate (const LateSettings& s, bool force) noexcept
{
    const auto& c = current.late;
    const bool structure = force || s.lines != c.lines || s.minDelayMs != c.minDelayMs || s.maxDelayMs != c.maxDelayMs
                           || s.seed != c.seed;
    const bool layout = force || ! (s.structure == c.structure);
    if (layout)
        fdn.setStructure (s.structure);
    if (structure)
        setup::configureFdnLines (fdn, s.lines, s.minDelayMs, s.maxDelayMs, s.seed, fs);
    // The modulation goes first: the loss of the modulated reads is part of the decay design.
    if (force || s.modDepthMs != c.modDepthMs || s.modRateHz != c.modRateHz)
        fdn.setModulation (s.modDepthMs * 1.0e-3 * fs, s.modRateHz);
    if (structure || layout || s.decay != c.decay || (s.modDepthMs > 0.0) != (c.modDepthMs > 0.0))
        fdn.setDecay (s.decay);
    fdn.setShimmer (s.shimmer);
    fdn.setFreezeMode (s.freezeMode);
    fdn.setMatrixType (s.matrix);
    fdn.setFreeze (s.freeze);
    fdn.setFreezeModulation (current.smart.freezeModulation);
    if (force || s.diffusion != c.diffusion || s.diffusionStages != c.diffusionStages || s.diffusionSizeMs != c.diffusionSizeMs)
        for (int ch = 0; ch < 2; ++ch)
            setup::configureDiffuser (lateDiffuser[ch], ch, s.diffusionStages, s.diffusionSizeMs, s.diffusion, fs);
}

void ZusteEngine::updateGainBounds() noexcept
{
    auto& g = telemetry.nodeGainBounds;
    const auto& s = current;
    g[(std::size_t) Node::EarlyReflections] = earlyPatternGain * dbToAmplitude (s.earlyLevelDb) * eqEarly.maxGain();
    // ||D(z) A|| <= max_i |H_i| for an orthogonal A: the bound is set by the line that loses least
    // per pass, i.e. the shortest line at the longest band decay (conservative, never optimistic).
    const bool held = s.late.freeze && s.late.freezeMode != FreezeMode::KillInput;
    const double loop = held ? 1.0 - 1.0 / kFrozenGainBound : fdn.maxLoopGain();
    g[(std::size_t) Node::LateTail] = dbToAmplitude (s.lateLevelDb) * fdn.outputNorm() / std::max (1.0 - loop, 1.0 / kFrozenGainBound) * eqLate.maxGain();

    double taps = 0.0;
    if (s.delay.mode == DelayMode::MultiTap)
        for (double t : s.delay.tapLevel)
            taps += std::max (t, 0.0);
    // Loop bounds include the feedback EQ (fb x max|EQ HP LP|, see DelayEngine), then the output EQ.
    g[(std::size_t) Node::Delay] = (1.0 + taps) / std::max (1.0 - delay.loopGainBound(), 1.0 / kFrozenGainBound) * eqDelay.maxGain();
    g[(std::size_t) Node::PingPong] = 1.0 / std::max (1.0 - pingPong.loopGainBound(), 1.0 / kFrozenGainBound) * eqPing.maxGain();
    g[(std::size_t) Node::Chorus] = std::sqrt ((double) std::clamp (s.chorus.voices, 1, ChorusEngine::kMaxVoices))
                                    / (1.0 - std::min (std::abs (s.chorus.feedback), 0.7));
    g[(std::size_t) Node::Flanger] = (1.0 + std::min (std::abs (s.flanger.mix), 1.0)) / (1.0 - std::min (std::abs (s.flanger.feedback), 0.95));
    g[(std::size_t) Node::Diffusion] = 1.0;
    g[(std::size_t) Node::Convolution] = convNode.gainBound();
}

void ZusteEngine::setConvolution (const PreparedConvolution* p) noexcept
{
    convNode.setPrepared (p);
    if (! prepared)
        return;
    const auto previous = telemetry.nodeGainBounds;
    updateGainBounds();
    if (previous != telemetry.nodeGainBounds)
        telemetry.stability = analyseStability (current.routing, telemetry.nodeGainBounds);
}

void ZusteEngine::setSettings (const EngineSettings& s) noexcept
{
    if (! prepared)
    {
        current = s;
        return;
    }
    const bool force = firstSettings;
    applyLate (s.late, force);

    if (force || ! s.early.sameGeometry (current.early))
    {
        const auto pattern = computeImageSources (s.early.room);
        early.setPattern (pattern);
        double sumL = 0.0, sumR = 0.0;
        for (int i = 0; i < pattern.numLeft; ++i)
            sumL += std::abs (pattern.left[(std::size_t) i].gain);
        for (int i = 0; i < pattern.numRight; ++i)
            sumR += std::abs (pattern.right[(std::size_t) i].gain);
        earlyPatternGain = std::max (sumL, sumR);
    }
    if (force || s.early.dampingHz != current.early.dampingHz)
        early.setDampingHz (s.early.dampingHz);
    if (force || s.wetLowCutHz != current.wetLowCutHz || s.matching != current.matching)
    {
        wetLowCutOn = s.wetLowCutHz > 20.5;
        for (auto& f : wetLowCut)
            f.setCoefficients (designCut (CutType::LowCut, s.wetLowCutHz, fs, s.matching));
    }
    if (force || s.wetHighCutHz != current.wetHighCutHz || s.matching != current.matching)
    {
        wetHighCutOn = s.wetHighCutHz < 19999.0;
        for (auto& f : wetHighCut)
            f.setCoefficients (designCut (CutType::HighCut, s.wetHighCutHz, fs, s.matching));
    }

    delay.setSettings (s.delay);
    pingPong.setSettings (s.pingPong);
    chorus.setSettings (s.chorus);
    flanger.setSettings (s.flanger);
    convNode.setSettings (s.conv);
    eqInput.setSettings (s.eqInput);
    eqEarly.setSettings (s.eqEarly);
    eqLate.setSettings (s.eqLate);
    eqDelay.setSettings (s.eqDelay);
    eqPing.setSettings (s.eqDelay);
    eqOutput.setSettings (s.eqOutput);
    geqInput.setSettings (s.geqInput);
    geqOutput.setSettings (s.geqOutput);
    smart.setSettings (s.smart);
    fdn.setFreezeModulation (s.smart.freezeModulation);
    if (force || s.diffusion.amount != current.diffusion.amount || s.diffusion.stages != current.diffusion.stages
        || s.diffusion.sizeMs != current.diffusion.sizeMs)
        for (int c = 0; c < 2; ++c)
            setup::configureDiffuser (diffusionNode[c], c, s.diffusion.stages, s.diffusion.sizeMs, s.diffusion.amount, fs);

    for (int i = 0; i <= kNumNodes; ++i)
        for (int j = 0; j <= kNumNodes; ++j)
        {
            sendTarget[i][j] = std::clamp (s.routing.activeSend (i, j), 0.0, 1.0);
            if (sendTarget[i][j] != sendNow[i][j])
                sendsSettled = false;
        }
    for (int n = 0; n < kNumNodes; ++n)
        nodeGainTarget[n] = s.routing.enabled[(std::size_t) n] ? 1.0 : 0.0;

    inputGain.setTarget (dbToAmplitude (s.inputGainDb));
    dryGain.setTarget (s.dryDb <= -96.0 ? 0.0 : dbToAmplitude (s.dryDb));
    wetGain.setTarget (s.wetDb <= -96.0 ? 0.0 : dbToAmplitude (s.wetDb));
    outputGain.setTarget (dbToAmplitude (s.outputGainDb));
    widthSmoothed.setTarget (std::clamp (s.width, 0.0, 2.0));
    earlyLevel.setTarget (dbToAmplitude (s.earlyLevelDb));
    lateLevel.setTarget (dbToAmplitude (s.lateLevelDb));
    preEarlySamples.setTarget (std::clamp (s.preDelayS, 0.0, kMaxPreDelayS) * fs);
    preLateSamples.setTarget ((std::clamp (s.preDelayS, 0.0, kMaxPreDelayS) + std::clamp (s.lateOffsetS, 0.0, kMaxLateOffsetS)) * fs);

    const bool routingChanged = force || ! (s.routing == current.routing);
    const auto previousBounds = telemetry.nodeGainBounds;
    current = s;
    firstSettings = false;
    updateGainBounds();
    if (routingChanged || previousBounds != telemetry.nodeGainBounds)
        telemetry.stability = analyseStability (s.routing, telemetry.nodeGainBounds);
}

void ZusteEngine::processNode (int node, double inL, double inR, double& outL, double& outR) noexcept
{
    switch (static_cast<Node> (node))
    {
        case Node::EarlyReflections:
        {
            preEarly[0].push (inL);
            preEarly[1].push (inR);
            const double d = preEarlySamples.value();
            early.process (preEarly[0].readLinear (d), preEarly[1].readLinear (d), outL, outR);
            const double g = earlyLevel.value();
            outL *= g;
            outR *= g;
            eqEarly.process (outL, outR);
            break;
        }
        case Node::LateTail:
        {
            preLate[0].push (inL);
            preLate[1].push (inR);
            const double d = preLateSamples.value();
            const double a = lateDiffuser[0].process (preLate[0].readLinear (d));
            const double b = lateDiffuser[1].process (preLate[1].readLinear (d));
            fdn.process (a, b, outL, outR);
            const double g = lateLevel.value();
            outL *= g;
            outR *= g;
            eqLate.process (outL, outR);
            break;
        }
        case Node::Delay:
            delay.process (inL, inR, outL, outR);
            eqDelay.process (outL, outR);
            break;
        case Node::PingPong:
            pingPong.process (inL, inR, outL, outR);
            eqPing.process (outL, outR);
            break;
        case Node::Chorus:    chorus.process (inL, inR, outL, outR); break;
        case Node::Flanger:   flanger.process (inL, inR, outL, outR); break;
        case Node::Diffusion:
            outL = diffusionNode[0].process (inL);
            outR = diffusionNode[1].process (inR);
            break;
        case Node::Convolution: convNode.process (inL, inR, outL, outR); break;
        case Node::Count: outL = outR = 0.0; break;
    }
}

void ZusteEngine::process (float* left, float* right, int numSamples, const float* sidechainL, const float* sidechainR) noexcept
{
    const bool useSidechain = current.smart.duckFromSidechain && sidechainL != nullptr;
    telemetry.sidechainMissing = current.smart.duckFromSidechain && sidechainL == nullptr && current.smart.duckRangeDb > 0.0;
    const int duckTarget = current.smart.duckTarget;
    ScopedFlushDenormals noDenormals;
    auto& t = telemetry;
    for (int c = 0; c < 2; ++c)
        t.inputPeak[c] = t.outputPeak[c] = t.wetPeak[c] = 0.0f;
    double sLL = 0.0, sRR = 0.0, sLR = 0.0, guardMinGain = 1.0, protectMinGain = 1.0;
    const bool guardOn = current.cycleGuard;
    const bool protectOn = current.outputProtection;
    const auto& inCycle = telemetry.stability.inCycle;

    for (int n = 0; n < numSamples; ++n)
    {
        const double gIn = inputGain.next(), gDry = dryGain.next(), gWet = wetGain.next(), gOut = outputGain.next();
        const double width = widthSmoothed.next();
        earlyLevel.next();
        lateLevel.next();
        preEarlySamples.next();
        preLateSamples.next();

        if (! sendsSettled)
        {
            bool settled = true;
            for (int i = 0; i <= kNumNodes; ++i)
                for (int j = 0; j <= kNumNodes; ++j)
                {
                    double& s = sendNow[i][j];
                    const double target = sendTarget[i][j];
                    if (s != target)
                    {
                        s = target + aSend * (s - target);
                        if (std::abs (s - target) < 1.0e-7)
                            s = target;
                        else
                            settled = false;
                    }
                }
            sendsSettled = settled;
        }

        const double inL = sanitise ((double) left[n]), inR = sanitise ((double) right[n]);
        const double xL = inL * gIn, xR = inR * gIn;
        // Input EQ: shapes what enters the graph; the dry path stays untouched.
        double fL = xL, fR = xR;
        geqInput.process (fL, fR);
        eqInput.process (fL, fR);
        // Intelligent controls on the feed: de-esser (self-keyed), transient guard for the
        // reverb nodes, ducking gain from the input or the sidechain.
        smart.deEss (fL, fR);
        const double gGuard = smart.guardActive() ? smart.guardGain (xL, xR) : 1.0;
        double gDuck = 1.0;
        if (smart.duckActive())
            gDuck = useSidechain ? smart.duckGain (sanitise ((double) sidechainL[n]), sanitise ((double) (sidechainR != nullptr ? sidechainR[n] : sidechainL[n])))
                                 : smart.duckGain (inL, inR);

        double y[kNumNodes][2] {};
        double backPower = 0.0;
        for (int j = 0; j < kNumNodes; ++j)
        {
            if (nodeGain[j] < nodeGainTarget[j])
                nodeGain[j] = std::min (nodeGainTarget[j], nodeGain[j] + nodeStep);
            else if (nodeGain[j] > nodeGainTarget[j])
            {
                nodeGain[j] = std::max (nodeGainTarget[j], nodeGain[j] - nodeStep);
                if (nodeGain[j] <= 0.0)
                    resetNode (j); // fully faded out: next activation starts from silence
            }
            if (nodeGain[j] <= 0.0)
                continue;

            const bool reverbNode = j == (int) Node::EarlyReflections || j == (int) Node::LateTail || j == (int) Node::Convolution;
            const double feed = sendNow[kInputSource][j] * (reverbNode ? gGuard : 1.0);
            double uL = feed * fL, uR = feed * fR;
            double bL = 0.0, bR = 0.0;
            for (int i = 0; i < kNumNodes; ++i)
            {
                const double s = sendNow[i][j];
                if (s == 0.0 || i == j)
                    continue;
                if (i < j)
                {
                    uL += s * y[i][0];
                    uR += s * y[i][1];
                }
                else
                {
                    bL += s * yPrev[i][0];
                    bR += s * yPrev[i][1];
                }
            }
            backPower += bL * bL + bR * bR;
            uL += guardGain * bL;
            uR += guardGain * bR;

            double oL = 0.0, oR = 0.0;
            processNode (j, uL, uR, oL, oR);
            double g = nodeGain[j];
            if (gDuck != 1.0 && ((duckTarget == 1 && reverbNode) || (duckTarget == 2 && (j == (int) Node::LateTail || j == (int) Node::Convolution))))
                g *= gDuck; // ducking of the reverb nodes or of the late field only
            y[j][0] = g * oL;
            y[j][1] = g * oR;
            if (inCycle[(std::size_t) j])
                backPower = std::max (backPower, y[j][0] * y[j][0] + y[j][1] * y[j][1]);
        }

        double wL = 0.0, wR = 0.0;
        for (int i = 0; i < kNumNodes; ++i)
        {
            wL += sendNow[i][kWetOutput] * y[i][0];
            wR += sendNow[i][kWetOutput] * y[i][1];
            yPrev[i][0] = y[i][0];
            yPrev[i][1] = y[i][1];
        }
        if (wetLowCutOn)
        {
            wL = wetLowCut[0].process (wL);
            wR = wetLowCut[1].process (wR);
        }
        if (wetHighCutOn)
        {
            wL = wetHighCut[0].process (wL);
            wR = wetHighCut[1].process (wR);
        }
        smart.processWet (wL, wR); // self-keyed low-mid tamer and adaptive damping, before the output EQ
        geqOutput.process (wL, wR);
        eqOutput.process (wL, wR);
        if (duckTarget == 0 && gDuck != 1.0)
        {
            wL *= gDuck;
            wR *= gDuck;
        }
        const double mid = 0.5 * (wL + wR), side = 0.5 * (wL - wR) * width;
        wL = gWet * (mid + side);
        wR = gWet * (mid - side);

        // Cycle Guard: idle below +12 dBFS RMS on the back edges.
        if (guardOn)
        {
            guardPower = backPower + aGuardPower * (guardPower - backPower);
            const double rms = std::sqrt (0.5 * guardPower);
            const double target = (rms > kGuardCeiling) ? kGuardCeiling / rms : 1.0;
            const double a = (target < guardGain) ? aGuardAttack : aGuardRelease;
            guardGain = target + a * (guardGain - target);
            guardMinGain = std::min (guardMinGain, guardGain);
        }
        else
        {
            guardGain = 1.0;
        }

        double oL = gOut * (gDry * xL + wL), oR = gOut * (gDry * xR + wR);
        if (protectOn)
        {
            const double peak = std::max (std::abs (oL), std::abs (oR));
            const double target = (peak > kProtectThreshold) ? kProtectThreshold / peak : 1.0;
            protectGain = target + ((target < protectGain) ? aProtectAttack : aProtectRelease) * (protectGain - target);
            if (protectGain > 1.0 - 1.0e-9)
                protectGain = 1.0; // idle: exactly transparent
            oL = std::clamp (oL * protectGain, -kHardCeiling, kHardCeiling);
            oR = std::clamp (oR * protectGain, -kHardCeiling, kHardCeiling);
            protectMinGain = std::min (protectMinGain, protectGain);
        }
        left[n] = (float) oL;
        right[n] = (float) oR;

        t.inputPeak[0] = std::max (t.inputPeak[0], (float) std::abs (inL));
        t.inputPeak[1] = std::max (t.inputPeak[1], (float) std::abs (inR));
        t.outputPeak[0] = std::max (t.outputPeak[0], (float) std::abs (oL));
        t.outputPeak[1] = std::max (t.outputPeak[1], (float) std::abs (oR));
        t.wetPeak[0] = std::max (t.wetPeak[0], (float) std::abs (wL));
        t.wetPeak[1] = std::max (t.wetPeak[1], (float) std::abs (wR));
        sLL += wL * wL;
        sRR += wR * wR;
        sLR += wL * wR;
    }
    t.wetCorrelation = (sLL > 1.0e-20 && sRR > 1.0e-20) ? (float) (sLR / std::sqrt (sLL * sRR)) : 1.0f;
    t.guardReductionDb = (float) -amplitudeToDb (guardMinGain);
    t.protectionReductionDb = (float) -amplitudeToDb (protectMinGain);
    const auto act = smart.takeActivity();
    t.duckDb = act.duckDb;
    t.transientGuardDb = act.guardDb;
    t.deEssDb = act.deEssDb;
    t.lowMidDb = act.lowMidDb;
    t.dampingDb = act.dampDb;
}

} // namespace zygote::reverb
