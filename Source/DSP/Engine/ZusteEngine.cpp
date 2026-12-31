#include "DSP/Engine/ZusteEngine.h"

#include "DSP/Core/Denormals.h"
#include "DSP/Core/VectorKernels.h"
#include "DSP/Reverb/ReverbSetup.h"

#include <cstring>

namespace zygote::reverb
{
namespace
{
    constexpr double kSmoothS = 0.020;
    constexpr double kSwitchS = 0.030; // nodes, bass mono and the place of the ducking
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
    fdn.prepare (fs, 0.35, true);
    for (int c = 0; c < 2; ++c)
    {
        lateDiffuser[c].prepare (fs, 0.06);
        diffusionNode[c].prepare (fs, 0.08);
        preEarly[c].prepare ((int) std::ceil (kMaxPreDelayS * fs) + 4);
        preLate[c].prepare ((int) std::ceil ((kMaxPreDelayS + kMaxLateOffsetS) * fs) + 4);
        earlyToLate[c].prepare ((int) std::ceil (kMaxLateOffsetS * fs) + 4);
        wetLowCut[c].prepare (fs);
        wetHighCut[c].prepare (fs);
    }
    delay.prepare (fs);
    pingPong.prepare (fs);
    chorus.prepare (fs);
    flanger.prepare (fs);
    convNode.prepare (fs);
    for (ParametricEq* e : { &eqInput, &eqEarly, &eqLate, &eqDelay, &eqPing, &eqOutput })
        e->prepare (fs);
    geqInput.prepare (fs);
    toneEq.prepare (fs);
    gate.prepare (fs);
    for (FadingBiquad* f : { &bassMonoHp[0], &bassMonoHp[1], &bassMonoAp })
        f->prepare (fs);
    bassMonoNow = 0.0; // (its filters belong to the old rate)
    bassMonoMix.setTime (kSwitchS, fs);
    vintageEarly.prepare (fs, VintageConverter::Place::Output);
    vintageIn.prepare (fs, VintageConverter::Place::Input);
    vintageOut.prepare (fs, VintageConverter::Place::Output);
    geqOutput.prepare (fs);
    smart.prepare (fs);

    for (SoftSmoother* s : { &inputGain, &dryGain, &wetGain, &outputGain, &widthSmoothed, &earlyLevel, &lateLevel })
        s->setTimeConstant (kSmoothS, fs);
    for (FadingTap* t : { &preEarlySamples, &preLateSamples, &lateOffsetSamples })
        t->prepare (fs);
    for (auto& row : sendCourse)
        for (auto& s : row)
            s.setTimeConstant (kSmoothS, fs);
    for (auto& s : nodeSwitch)
        s.setTime (kSwitchS, fs);
    nodeStep = 1.0 / (kSwitchS * fs);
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

void ZusteEngine::resetNode (int node, bool clearMemory) noexcept
{
    dirty[node] = false;
    cleared[node] = 0;
    switch (static_cast<Node> (node))
    {
        case Node::EarlyReflections:
            early.reset();
            vintageEarly.reset();
            eqEarly.reset();
            for (auto& d : preEarly)
                d.reset (clearMemory);
            preEarlySamples.snapToTarget();
            break;
        case Node::LateTail:
            if (adaptiveApplied != 1.0) // Adaptive Decay starts again from the plain decay
            {
                adaptiveApplied = adaptiveSmoothed = 1.0;
                fdn.setDecay (withAdaptive (current.late.decay));
            }
            adaptiveSmoothed = 1.0;
            adaptiveDirty = false;
            adaptiveDue = adaptiveRest = 0;
            fdn.reset (clearMemory);
            vintageIn.reset();
            vintageOut.reset();
            eqLate.reset();
            toneEq.reset();
            for (int c = 0; c < 2; ++c)
            {
                lateDiffuser[c].reset (clearMemory);
                preLate[c].reset (clearMemory);
                earlyToLate[c].reset (clearMemory);
            }
            preLateSamples.snapToTarget();
            lateOffsetSamples.snapToTarget();
            break;
        case Node::Delay:     delay.reset (clearMemory); eqDelay.reset(); break;
        case Node::PingPong:  pingPong.reset (clearMemory); eqPing.reset(); break;
        case Node::Chorus:    chorus.reset(); break;
        case Node::Flanger:   flanger.reset(); break;
        case Node::Diffusion: diffusionNode[0].reset (clearMemory); diffusionNode[1].reset (clearMemory); break;
        case Node::Convolution: convNode.reset (clearMemory); break;
        case Node::Count:     break;
    }
    yPrev[node][0] = yPrev[node][1] = 0.0;
}

template <typename F>
void ZusteEngine::forEachBuffer (int node, F&& f) noexcept
{
    switch (static_cast<Node> (node))
    {
        case Node::EarlyReflections: preEarly[0].forEachBuffer (f); preEarly[1].forEachBuffer (f); break;
        case Node::LateTail:
            fdn.forEachBuffer (f);
            for (int c = 0; c < 2; ++c)
            {
                lateDiffuser[c].forEachBuffer (f);
                preLate[c].forEachBuffer (f);
                earlyToLate[c].forEachBuffer (f);
            }
            break;
        case Node::Delay:       delay.forEachBuffer (f); break;
        case Node::PingPong:    pingPong.forEachBuffer (f); break;
        case Node::Diffusion:   diffusionNode[0].forEachBuffer (f); diffusionNode[1].forEachBuffer (f); break;
        case Node::Convolution: convNode.forEachBuffer (f); break;
        case Node::Chorus:
        case Node::Flanger:
        case Node::Count:       break; // small: cleared by reset()
    }
}

void ZusteEngine::cleanNodes (int numSamples) noexcept
{
    std::size_t budget = kClearBytesPerSample * (std::size_t) numSamples;
    for (int j = 0; j < kNumNodes && budget > 0; ++j)
        if (dirty[j] && clearSlice (cleared[j], budget, [this, j] (auto&& f) { forEachBuffer (j, f); }))
        {
            resetNode (j, false);
            sendsSettled = false; // its sends were held at zero
        }
}

void ZusteEngine::beginReset() noexcept
{
    for (int n = 0; n < kNumNodes; ++n)
    {
        if (nodeGain[n] > 0.0)
        {
            dirty[n] = true;
            cleared[n] = 0;
        }
        nodeGain[n] = 0.0; // fades in when it is clean
        nodeSwitch[n].snap (0.0);
        yPrev[n][0] = yPrev[n][1] = 0.0;
    }
    resetControls();
    // What enters the empty memories fades in too, or the first repeat would begin with a step.
    for (int i = 0; i <= kNumNodes; ++i)
        for (int j = 0; j < kNumNodes; ++j)
        {
            sendNow[i][j] = 0.0;
            sendCourse[i][j].snap (0.0);
        }
    sendsSettled = false;
    played = true; // (the nodes come back as soon as they are clean)
}

void ZusteEngine::reset() noexcept
{
    for (int n = 0; n < kNumNodes; ++n)
    {
        resetNode (n);
        nodeGain[n] = nodeGainTarget[n];
        nodeSwitch[n].snap (nodeGain[n]);
    }
    resetControls();
    networkDue = 0;
    played = false;
}

void ZusteEngine::resetControls() noexcept
{
    for (int i = 0; i <= kNumNodes; ++i)
        for (int j = 0; j <= kNumNodes; ++j)
        {
            sendNow[i][j] = sendTarget[i][j];
            sendCourse[i][j].snap (sendTarget[i][j]);
        }
    sendsSettled = true;
    for (SoftSmoother* s : { &inputGain, &dryGain, &wetGain, &outputGain, &widthSmoothed, &earlyLevel, &lateLevel })
        s->snapToTarget();
    for (FadingTap* t : { &preEarlySamples, &preLateSamples, &lateOffsetSamples })
        t->snapToTarget();
    eqInput.reset();
    eqOutput.reset();
    geqInput.reset();
    geqOutput.reset();
    smart.reset();
    gate.reset();
    resetBassMono();
    bassMonoMix.snap (current.bassMonoHz > 0.0 ? 1.0 : 0.0);
    guardPower = 0.0;
    guardGain = 1.0;
    protectGain = 1.0;
    duckTarget = duckTargetBefore = current.smart.duckTarget;
    duckTargetFade = 1.0;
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

void configureLateNetwork (LateNetwork& fdn, const LateSettings& s, double fs) noexcept
{
    (void) fdn.use (LateNetwork::kindFor (s.structure)); // (not running: at once)
    fdn.setStructure (s.structure);
    setup::configureFdnLines (fdn, s.lines, s.minDelayMs, s.maxDelayMs, s.seed, fs);
    fdn.setMatrixType (s.matrix);
    fdn.setModulation (s.modDepthMs * 1.0e-3 * fs, s.modRateHz);
    fdn.setMotion (s.motion, s.modRateHz);
    fdn.setShimmer (s.shimmer);
    fdn.setDecay (s.decay);
}

void ZusteEngine::applyLate (const LateSettings& s, bool force, bool looking) noexcept
{
    const auto& c = current.late;
    const auto kind = LateNetwork::kindFor (s.structure);
    if (lateWaiting && ! looking && kind == LateNetwork::kindFor (c.structure))
        return; // process() looks for the network at its own times and applies the newest settings then
    // Another sound engine, another network: it gets every setting. So does the one that stays when a switch that had
    // to wait is taken back: what arrived meanwhile has reached neither.
    const bool missed = lateWaiting;
    if (fdn.use (kind, true) || missed)
        force = true;
    lateWaiting = fdn.waiting(); // the network wanted is still being cleared: process() comes back here
    if (lateWaiting)
        return;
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
    if (force || s.motion != c.motion || s.modRateHz != c.modRateHz)
        fdn.setMotion (s.motion, s.modRateHz);
    if (fdn.usesRing()) // before the decay, so that one design holds them all
    {
        fdn.setShimmer (s.shimmer);
        fdn.setFreezeMode (s.freezeMode);
    }
    if (structure || layout || s.decay != c.decay || (s.modDepthMs > 0.0) != (c.modDepthMs > 0.0))
        fdn.setDecay (withAdaptive (s.decay));
    fdn.setShimmer (s.shimmer);
    fdn.setFreezeMode (s.freezeMode);
    fdn.setMatrixType (s.matrix);
    fdn.setFreeze (s.freeze);
    fdn.setFreezeModulation (current.smart.freezeModulation);
    fdn.settle();
    if (force || s.diffusion != c.diffusion || s.diffusionStages != c.diffusionStages || s.diffusionSizeMs != c.diffusionSizeMs
        || s.diffusionDecays != c.diffusionDecays || (s.diffusionDecays && s.decay.t60Mid != c.decay.t60Mid))
        for (int ch = 0; ch < 2; ++ch)
            setup::configureDiffuser (lateDiffuser[ch], ch, s.diffusionStages, s.diffusionSizeMs, s.diffusion, fs, s.diffusionDecays ? s.decay.t60Mid : 0.0);
}

DecaySpec ZusteEngine::withAdaptive (const DecaySpec& d) const noexcept
{
    DecaySpec out = d;
    out.adaptive = { adaptiveApplied < 1.0, adaptiveHz, adaptiveQ, adaptiveApplied };
    return out;
}

void ZusteEngine::updateAdaptiveDecay (int samples) noexcept
{
    // The cut the damping asks for (dB) becomes a decay multiplier of its band, m = 10^(-cut/20),
    // at least 0.2 and never above 1: the network only loses more. (A sustained band's energy
    // follows T60, so m adds about cut/2 dB of reduction and the band also stops ringing sooner.)
    // Smoothed over 150 ms in the log domain and redesigned at most every 50 ms when it has moved by
    // 3 %: slow enough that the loop stays contractive at every instant without pumping.
    const double cut = adaptiveInLoop() ? smart.adaptiveDecayDb() : 0.0;
    const double target = std::clamp (std::pow (10.0, -cut / 20.0), 0.2, 1.0);
    const double a = std::exp (-samples / (0.150 * fs));
    adaptiveSmoothed = std::exp (std::log (target) + a * (std::log (adaptiveSmoothed) - std::log (target)));
    if (std::abs (std::log (adaptiveSmoothed)) < 0.005)
        adaptiveSmoothed = target == 1.0 ? 1.0 : adaptiveSmoothed;
    adaptiveRest = std::max (0, adaptiveRest - samples);
    if (adaptiveRest > 0 && ! adaptiveDirty)
        return;
    if (adaptiveDirty || std::abs (std::log (adaptiveSmoothed / adaptiveApplied)) > 0.03 || (adaptiveSmoothed == 1.0 && adaptiveApplied != 1.0))
    {
        adaptiveApplied = adaptiveSmoothed;
        adaptiveDirty = false;
        fdn.setDecay (withAdaptive (current.late.decay));
        adaptiveRest = (int) (0.050 * fs);
    }
}

void ZusteEngine::updateToneCorrection (bool wanted) noexcept
{
    // Jot (1992): the energy of the tail at f grows with T60(f); a correction of 10 log10(T60(1 kHz) /
    // T60(f)) dB per octave makes it flat, so a band that rings longer does not also sound louder.
    // Outside the loop: no effect on stability. Switching off glides to flat, then stops.
    GraphicEqSettings g;
    g.bands = 10;
    g.rangeDb = 24.0;
    if (wanted)
    {
        const auto& d = current.late.decay;
        const double reference = d.time (1000.0);
        for (int k = 0; k < DecaySpec::kGraphicBands; ++k)
        {
            const double f = std::min (DecaySpec::kGraphicCentres[k], 0.45 * fs);
            const double db = 10.0 * std::log10 (reference / d.time (f));
            g.sliders[(std::size_t) (3 * k + 2)] = std::clamp (db, -12.0, 12.0) / g.rangeDb;
        }
    }
    if (wanted || toneActive)
    {
        if (wanted && ! toneActive)
            toneEq.resetToWire();
        toneEq.setSettings (g);
        toneActive = true;
    }
}

void ZusteEngine::updateGainBounds() noexcept
{
    auto& g = telemetry.nodeGainBounds;
    const auto& s = current;
    g[(std::size_t) Node::EarlyReflections] = earlyPatternGain * dbToAmplitude (s.earlyLevelDb) * eqEarly.maxGain() * vintageEarly.gainBound();
    // ||D(z) A|| <= max_i |H_i| for an orthogonal A: the bound is set by the line that loses least
    // per pass, i.e. the shortest line at the longest band decay (conservative, never optimistic).
    const bool held = s.late.freeze && s.late.freezeMode != FreezeMode::KillInput;
    const double network = held ? kFrozenGainBound : fdn.gainBound (1.0 / kFrozenGainBound);
    g[(std::size_t) Node::LateTail] = dbToAmplitude (s.lateLevelDb) * network * eqLate.maxGain()
                                      * (toneActive ? toneEq.maxGain() : 1.0) * vintageIn.gainBound() * vintageOut.gainBound();

    double taps = 0.0;
    if (s.delay.mode == DelayMode::MultiTap)
        for (double t : s.delay.tapLevel)
            taps += std::max (t, 0.0);
    // Loop bounds include the feedback EQ (fb x max|EQ HP LP|, see DelayEngine), then the output EQ.
    const double heard = s.delay.reverse ? ReverseChunks::kGainBound : 1.0;
    g[(std::size_t) Node::Delay] = (heard + taps) / std::max (1.0 - delay.loopGainBound(), 1.0 / kFrozenGainBound) * eqDelay.maxGain();
    g[(std::size_t) Node::PingPong] = 1.0 / std::max (1.0 - pingPong.loopGainBound(), 1.0 / kFrozenGainBound) * eqDelay.maxGain(); // (the same settings)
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
    if (s.smart.dampHz != adaptiveHz || s.smart.dampQ != adaptiveQ)
    {
        adaptiveHz = std::clamp (s.smart.dampHz, 60.0, 0.45 * fs);
        adaptiveQ = std::clamp (s.smart.dampQ, 0.3, 8.0);
        adaptiveDirty = adaptiveApplied < 1.0; // the band moves with the damping controls
    }
    const bool toneChanged = force || s.late.toneCorrection != current.late.toneCorrection
                             || (s.late.toneCorrection && ! (s.late.decay == current.late.decay));
    applyLate (s.late, force);

    if (force || ! s.early.sameGeometry (current.early))
    {
        const auto pattern = computeImageSources (s.early.room);
        early.setPattern (pattern);
        double sumL = 0.0, sumR = 0.0;
        for (int i = 0; i < pattern.numLeft; ++i) // (specular and scattered part of every reflection)
            sumL += std::abs (pattern.left[(std::size_t) i].gain) + std::abs (pattern.left[(std::size_t) i].diffuse);
        for (int i = 0; i < pattern.numRight; ++i)
            sumR += std::abs (pattern.right[(std::size_t) i].gain) + std::abs (pattern.right[(std::size_t) i].diffuse);
        earlyPatternGain = std::max (sumL, sumR);
    }
    early.setRoughWalls (s.early.roughWalls);
    if (force || s.early.dampingHz != current.early.dampingHz)
        early.setDampingHz (s.early.dampingHz);
    if (force || s.wetLowCutHz != current.wetLowCutHz || s.matching != current.matching)
        for (auto& f : wetLowCut)
            f.set (designCut (CutType::LowCut, s.wetLowCutHz, fs, s.matching), s.wetLowCutHz > 20.5);
    if (force || s.wetHighCutHz != current.wetHighCutHz || s.matching != current.matching)
        for (auto& f : wetHighCut)
            f.set (designCut (CutType::HighCut, s.wetHighCutHz, fs, s.matching), s.wetHighCutHz < 19999.0);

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
    gate.setSettings (s.gate);
    for (VintageConverter* v : { &vintageEarly, &vintageIn, &vintageOut })
        v->setSettings (s.vintage);
    if (s.bassMonoHz > 0.0 && s.bassMonoHz != bassMonoNow)
    {
        // Linkwitz-Riley 4th order: two Butterworth sections at the same frequency.
        constexpr double q = 0.70710678118654752440;
        const double f0 = std::clamp (s.bassMonoHz, 20.0, 1000.0);
        const auto c = designBiquad (FilterType::HighPass, f0, q, 0.0, fs);
        for (auto& f : bassMonoHp)
            f.set (c);
        bassMonoAp.set (designBiquad (FilterType::AllPass, f0, q, 0.0, fs));
        bassMonoNow = s.bassMonoHz;
    }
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
    // (the delay of the vintage converters is taken off the pre-delay, as far as there is one)
    auto rest = [&s] (double samples) { return s.wholeSamplePreDelay ? std::round (std::max (0.0, samples)) : std::max (0.0, samples); };
    preEarlySamples.setTarget (rest (std::clamp (s.preDelayS, 0.0, kMaxPreDelayS) * fs - vintageEarly.latencySamples()));
    const double converters = vintageIn.latencySamples() + vintageOut.latencySamples();
    preLateSamples.setTarget (rest ((std::clamp (s.preDelayS, 0.0, kMaxPreDelayS) + std::clamp (s.lateOffsetS, 0.0, kMaxLateOffsetS)) * fs - converters));
    lateOffsetSamples.setTarget (rest (std::clamp (s.lateOffsetS, 0.0, kMaxLateOffsetS) * fs - converters));

    const bool routingChanged = force || ! (s.routing == current.routing);
    const auto previousBounds = telemetry.nodeGainBounds;
    current = s;
    firstSettings = false;
    if (toneChanged)
        updateToneCorrection (s.late.toneCorrection);
    if (! played) // nothing has sounded since the reset: every node starts with these settings, nothing has to fade
    {
        if (lateWaiting && fdn.ready())
            applyLate (current.late, true, true);
        for (int n = 0; n < kNumNodes; ++n)
        {
            resetNode (n, false); // (the memories are empty)
            nodeGain[n] = nodeGainTarget[n];
            nodeSwitch[n].snap (nodeGain[n]);
        }
        resetControls();
    }
    updateGainBounds();
    if (routingChanged || previousBounds != telemetry.nodeGainBounds)
        telemetry.stability = analyseStability (s.routing, telemetry.nodeGainBounds);
    lateDesigning = fdn.isDesigning();
}

void ZusteEngine::processNode (int node, const Chunk& c, int first, int n, double* l, double* r) noexcept
{
    // In place on l, r (samples first .. first + n - 1 of the chunk).
    switch (static_cast<Node> (node))
    {
        case Node::EarlyReflections:
            preDelay (preEarly, preEarlySamples, l, r, n);
            early.process (l, r, l, r, n);
            if (vintageEarly.active())
                vintageEarly.process (l, r, n);
            for (int i = 0; i < n; ++i)
            {
                l[i] *= c.earlyLevel[first + i];
                r[i] *= c.earlyLevel[first + i];
            }
            eqEarly.process (l, r, n);
            break;
        case Node::LateTail:
            preDelay (preLate, preLateSamples, l, r, n);
            if (current.earlyOnTime)
            {
                double share[2][kChunk];
                std::copy (c.fromEarly[0] + first, c.fromEarly[0] + first + n, share[0]);
                std::copy (c.fromEarly[1] + first, c.fromEarly[1] + first + n, share[1]);
                preDelay (earlyToLate, lateOffsetSamples, share[0], share[1], n);
                for (int i = 0; i < n; ++i)
                {
                    l[i] += share[0][i];
                    r[i] += share[1][i];
                }
            }
            if (vintageIn.active())
                vintageIn.process (l, r, n);
            lateDiffuser[0].process (l, n);
            lateDiffuser[1].process (r, n);
            fdn.process (l, r, l, r, n);
            if (vintageOut.active())
                vintageOut.process (l, r, n);
            for (int i = 0; i < n; ++i)
            {
                l[i] *= c.lateLevel[first + i];
                r[i] *= c.lateLevel[first + i];
            }
            if (toneActive)
                toneEq.process (l, r, n);
            eqLate.process (l, r, n);
            break;
        case Node::Delay:
            for (int i = 0; i < n; ++i)
                delay.process (l[i], r[i], l[i], r[i]);
            eqDelay.process (l, r, n);
            break;
        case Node::PingPong:
            for (int i = 0; i < n; ++i)
                pingPong.process (l[i], r[i], l[i], r[i]);
            eqPing.process (l, r, n);
            break;
        case Node::Chorus:
            for (int i = 0; i < n; ++i)
                chorus.process (l[i], r[i], l[i], r[i]);
            break;
        case Node::Flanger:
            for (int i = 0; i < n; ++i)
                flanger.process (l[i], r[i], l[i], r[i]);
            break;
        case Node::Diffusion:
            diffusionNode[0].process (l, n);
            diffusionNode[1].process (r, n);
            break;
        case Node::Convolution:
            convNode.process (l, r, l, r, n);
            break;
        case Node::Count:
            break;
    }
}

bool ZusteEngine::graphRunsInBlocks() const noexcept
{
    // Node by node is exact when nothing in the graph moves during the chunk and no route goes
    // back: node j then needs only the finished blocks of the nodes before it.
    if (! sendsSettled)
        return false;
    for (int j = 0; j < kNumNodes; ++j)
    {
        if (nodeSwitch[j].isMoving() || nodeGain[j] != nodeGainTarget[j])
            return false;
        for (int i = j; i < kNumNodes; ++i)
            if (sendNow[i][j] != 0.0)
                return false;
    }
    return true;
}

void ZusteEngine::runGraphInBlocks (Chunk& c, int n) noexcept
{
    const auto& kernels = vectorKernels();
    std::memset (c.wet, 0, sizeof c.wet);
    std::memset (c.fromEarly, 0, sizeof c.fromEarly);
    alignas (32) double y[kNumNodes][2][kChunk];
    for (int j = 0; j < kNumNodes; ++j)
    {
        if (nodeGain[j] <= 0.0)
            continue;
        const bool reverbNode = isReverbNode (j);
        for (int ch = 0; ch < 2; ++ch)
        {
            double* u = y[j][ch];
            const double send = sendNow[kInputSource][j];
            for (int i = 0; i < n; ++i)
                u[i] = send * (reverbNode ? c.guard[i] : 1.0) * c.feed[ch][i];
            for (int i = 0; i < j; ++i)
                if (sendNow[i][j] != 0.0 && nodeGain[i] > 0.0)
                    kernels.addScaled (current.earlyOnTime && isEarlyToLate (i, j) ? c.fromEarly[ch] : u, y[i][ch], sendNow[i][j], n);
        }
        processNode (j, c, 0, n, y[j][0], y[j][1]);
        const bool ducked = isDucked (duckTarget, j) || isDucked (duckTargetBefore, j);
        for (int ch = 0; ch < 2; ++ch)
        {
            if (ducked)
                for (int i = 0; i < n; ++i)
                    y[j][ch][i] *= duckGain (c, j, i);
            if (sendNow[j][kWetOutput] != 0.0)
                kernels.addScaled (c.wet[ch], y[j][ch], sendNow[j][kWetOutput], n);
            yPrev[j][ch] = y[j][ch][n - 1];
        }
    }
    // No back edges: the Cycle Guard only recovers.
    if (current.cycleGuard)
    {
        guardPower *= std::pow (aGuardPower, n);
        guardGain = 1.0 + std::pow (aGuardRelease, n) * (guardGain - 1.0);
        guardMinGain = std::min (guardMinGain, guardGain);
    }
    else
    {
        guardGain = 1.0;
    }
}

void ZusteEngine::runGraphBySamples (Chunk& c, int numSamples) noexcept
{
    const auto& inCycle = telemetry.stability.inCycle;
    for (int n = 0; n < numSamples; ++n)
    {
        if (! sendsSettled)
        {
            bool settled = true;
            for (int i = 0; i <= kNumNodes; ++i)
                for (int j = 0; j <= kNumNodes; ++j)
                {
                    auto& course = sendCourse[i][j];
                    course.setTarget ((j < kNumNodes && dirty[j]) ? 0.0 : sendTarget[i][j]);
                    if (! course.isSmoothing())
                        continue;
                    sendNow[i][j] = course.next();
                    settled = settled && ! course.isSmoothing();
                }
            sendsSettled = settled;
        }

        double y[kNumNodes][2] {};
        double backPower = 0.0;
        for (int j = 0; j < kNumNodes; ++j)
        {
            nodeSwitch[j].setTarget (dirty[j] ? 0.0 : nodeGainTarget[j]);
            if (nodeSwitch[j].isMoving())
            {
                nodeGain[j] = nodeSwitch[j].next();
                if (! nodeSwitch[j].isMoving() && nodeGain[j] <= 0.0)
                {
                    // Fully faded out: it is cleared in slices and starts from silence the next time.
                    dirty[j] = true;
                    cleared[j] = 0;
                    yPrev[j][0] = yPrev[j][1] = 0.0;
                }
            }
            if (nodeGain[j] <= 0.0 && ! nodeSwitch[j].isMoving())
                continue;

            const double lead = nodeSwitch[j].lead(); // a node that is switched on meets a rising input
            const double feed = lead * sendNow[kInputSource][j] * (isReverbNode (j) ? c.guard[n] : 1.0);
            double u[2] = { feed * c.feed[0][n], feed * c.feed[1][n] }, back[2] {};
            for (int i = 0; i < kNumNodes; ++i)
            {
                const double s = lead * sendNow[i][j];
                if (current.earlyOnTime && isEarlyToLate (i, j))
                {
                    c.fromEarly[0][n] = s * y[i][0];
                    c.fromEarly[1][n] = s * y[i][1];
                    continue;
                }
                if (s == 0.0 || i == j)
                    continue;
                for (int ch = 0; ch < 2; ++ch)
                    (i < j ? u[ch] : back[ch]) += s * (i < j ? y[i][ch] : yPrev[i][ch]);
            }
            backPower += back[0] * back[0] + back[1] * back[1];
            for (int ch = 0; ch < 2; ++ch)
                u[ch] += guardGain * back[ch];
            processNode (j, c, n, 1, &u[0], &u[1]);
            const double g = nodeGain[j] * duckGain (c, j, n);
            y[j][0] = g * u[0];
            y[j][1] = g * u[1];
            if (inCycle[(std::size_t) j])
                backPower = std::max (backPower, y[j][0] * y[j][0] + y[j][1] * y[j][1]);
        }
        c.wet[0][n] = c.wet[1][n] = 0.0;
        for (int i = 0; i < kNumNodes; ++i)
            for (int ch = 0; ch < 2; ++ch)
            {
                c.wet[ch][n] += sendNow[i][kWetOutput] * y[i][ch];
                yPrev[i][ch] = y[i][ch];
            }

        // Cycle Guard: idle below +12 dBFS RMS on the back edges.
        if (current.cycleGuard)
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
    }
}

void ZusteEngine::process (float* left, float* right, int numSamples, const float* sidechainL, const float* sidechainR) noexcept
{
    if (spectrumTap != nullptr)
        spectrumTap->push (SpectrumTap::Input, left, right, numSamples);
    const bool useSidechain = current.smart.duckFromSidechain && sidechainL != nullptr;
    telemetry.sidechainMissing = current.smart.duckFromSidechain && sidechainL == nullptr && current.smart.duckRangeDb > 0.0;
    ScopedFlushDenormals noDenormals;
    auto& t = telemetry;
    for (int c = 0; c < 2; ++c)
        t.inputPeak[c] = t.outputPeak[c] = t.wetPeak[c] = 0.0f;
    double sLL = 0.0, sRR = 0.0, sLR = 0.0, protectMinGain = 1.0;
    double oLL = 0.0, oRR = 0.0, oLR = 0.0; // v0.5 output correlation
    guardMinGain = 1.0;
    const bool protectOn = current.outputProtection;
    float* const io[2] = { left, right };
    played = true;

    Chunk& c = chunk;
    const int adaptiveStep = std::max (kChunk, (int) (0.005 * fs));
    for (int offset = 0, n = 0; offset < numSamples; offset += n)
    {
        n = std::min (kChunk, numSamples - offset);
        const bool adapting = adaptiveRuns();
        if (adapting)
        {
            if (adaptiveDue <= 0)
                adaptiveDue = adaptiveStep;
            n = std::min (n, adaptiveDue); // a step falls between two chunks
        }
        if (lateWaiting || convNode.waitsForNetwork())
        {
            // Another late network takes over as soon as it is clean: looked at every 64 samples from the change on,
            // wherever the blocks of the host begin.
            if (networkDue <= 0)
            {
                networkDue = kChunk;
                if (lateWaiting && fdn.ready())
                {
                    applyLate (current.late, true, true);
                    lateDesigning = true; // (its gain bound: at the end of the block)
                }
                convNode.takeNetwork();
            }
            n = std::min (n, networkDue);
            networkDue -= n;
        }
        else
        {
            networkDue = 0;
        }
        cleanNodes (n);

        // 1. Input: gain, input EQ (shapes what enters the graph, the dry path stays untouched),
        //    intelligent controls on the feed (de-esser, transient guard of the reverb nodes) and
        //    ducking gain from the input or the sidechain.
        for (int i = 0; i < n; ++i)
        {
            c.inputGain[i] = inputGain.next();
            c.dryGain[i] = dryGain.next();
            c.wetGain[i] = wetGain.next();
            c.outputGain[i] = outputGain.next();
            c.width[i] = widthSmoothed.next();
            c.earlyLevel[i] = earlyLevel.next();
            c.lateLevel[i] = lateLevel.next();
        }
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < n; ++i)
            {
                c.in[ch][i] = sanitise ((double) io[ch][offset + i]);
                c.dry[ch][i] = c.in[ch][i] * c.inputGain[i];
                c.feed[ch][i] = c.dry[ch][i];
                t.inputPeak[ch] = std::max (t.inputPeak[ch], (float) std::abs (c.in[ch][i]));
            }
        geqInput.process (c.feed[0], c.feed[1], n);
        eqInput.process (c.feed[0], c.feed[1], n);
        if (smart.deEssActive())
            for (int i = 0; i < n; ++i)
                smart.deEss (c.feed[0][i], c.feed[1][i]);
        for (int i = 0; i < n; ++i)
            c.guard[i] = smart.guardActive() ? smart.guardGain (c.dry[0][i], c.dry[1][i]) : 1.0;
        if (duckTargetFade >= 1.0) // the ducking moves to another place of the graph
        {
            duckTargetBefore = duckTarget;
            duckTarget = current.smart.duckTarget;
            duckTargetFade = duckTarget != duckTargetBefore ? 0.0 : 1.0;
        }
        for (int i = 0; i < n; ++i)
        {
            const int k = offset + i;
            c.duck[i] = ! smart.duckActive() ? 1.0
                        : useSidechain       ? smart.duckGain (sanitise ((double) sidechainL[k]), sanitise ((double) (sidechainR != nullptr ? sidechainR[k] : sidechainL[k])))
                                             : smart.duckGain (c.in[0][i], c.in[1][i]);
            duckTargetFade = std::min (1.0, duckTargetFade + nodeStep);
            c.duckMove[i] = softStep (duckTargetFade);
        }

        // 2. The graph of the eight nodes.
        if (graphRunsInBlocks())
            runGraphInBlocks (c, n);
        else
            runGraphBySamples (c, n);

        // 3. Wet bus: cuts, self-keyed dynamic cuts, output EQs, ducking, width, level.
        for (int ch = 0; ch < 2; ++ch)
        {
            wetLowCut[ch].process (c.wet[ch], n);
            wetHighCut[ch].process (c.wet[ch], n);
        }
        if (smart.wetActive())
            for (int i = 0; i < n; ++i)
                smart.processWet (c.wet[0][i], c.wet[1][i]);
        geqOutput.process (c.wet[0], c.wet[1], n);
        eqOutput.process (c.wet[0], c.wet[1], n);
        if (gate.active()) // v0.5 gated reverb, keyed by the input or the wet itself
            for (int i = 0; i < n; ++i)
            {
                const double g = gate.keyFromWet() ? gate.next (c.wet[0][i], c.wet[1][i]) : gate.next (c.in[0][i], c.in[1][i]);
                c.wet[0][i] *= g;
                c.wet[1][i] *= g;
            }
        const bool duckWet = duckTarget == 0 || duckTargetBefore == 0;

        // 4. Mix with the dry signal, output protection, meters.
        for (int i = 0; i < n; ++i)
        {
            double wL = c.wet[0][i], wR = c.wet[1][i];
            if (duckWet)
            {
                const double g = duckGain (c, kWetOutput, i);
                wL *= g;
                wR *= g;
            }
            double mid = 0.5 * (wL + wR);
            double side = 0.5 * (wL - wR) * c.width[i];
            if (bassMonoMix.value() > 0.0 || current.bassMonoHz > 0.0)
            {
                // v0.5 bass mono: a Linkwitz-Riley crossover of which the side keeps the high band and the mid
                // both, i.e. the all-pass they add up to. (With an untouched mid the side would be
                // out of phase around the crossover, and what sits left would lean to the right.)
                if (bassMonoMix.value() <= 0.0 && ! bassMonoMix.isMoving())
                    resetBassMono();
                bassMonoMix.setTarget (current.bassMonoHz > 0.0 ? 1.0 : 0.0);
                const double share = bassMonoMix.next();
                side += share * (bassMonoHp[1].process (bassMonoHp[0].process (side)) - side);
                mid += share * (bassMonoAp.process (mid) - mid);
            }
            wL = c.wetGain[i] * (mid + side);
            wR = c.wetGain[i] * (mid - side);
            double oL = c.outputGain[i] * (c.dryGain[i] * c.dry[0][i] + wL), oR = c.outputGain[i] * (c.dryGain[i] * c.dry[1][i] + wR);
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
            left[offset + i] = (float) oL;
            right[offset + i] = (float) oR;
            t.outputPeak[0] = std::max (t.outputPeak[0], (float) std::abs (oL));
            t.outputPeak[1] = std::max (t.outputPeak[1], (float) std::abs (oR));
            t.wetPeak[0] = std::max (t.wetPeak[0], (float) std::abs (wL));
            t.wetPeak[1] = std::max (t.wetPeak[1], (float) std::abs (wR));
            tapWet[0][i] = wL;
            tapWet[1][i] = wR;
            sLL += wL * wL;
            sRR += wR * wR;
            sLR += wL * wR;
            oLL += oL * oL;
            oRR += oR * oR;
            oLR += oL * oR;
        }
        if (spectrumTap != nullptr)
            spectrumTap->push (SpectrumTap::Wet, tapWet[0], tapWet[1], n);
        if (adapting && (adaptiveDue -= n) <= 0)
            updateAdaptiveDecay (adaptiveStep); // v0.5 Adaptive Decay
    }
    if (spectrumTap != nullptr && tapOutput)
        spectrumTap->push (SpectrumTap::Output, left, right, numSamples);
    if (lateDesigning && ! fdn.isDesigning())
    {
        // The network has reached its new decay times: its gain bound is the new one from here on.
        lateDesigning = false;
        const auto before = telemetry.nodeGainBounds;
        updateGainBounds();
        if (before != telemetry.nodeGainBounds)
            telemetry.stability = analyseStability (current.routing, telemetry.nodeGainBounds);
    }
    t.wetCorrelation = (sLL > 1.0e-20 && sRR > 1.0e-20) ? (float) (sLR / std::sqrt (sLL * sRR)) : 1.0f;
    t.outputCorrelation = (oLL > 1.0e-20 && oRR > 1.0e-20) ? (float) (oLR / std::sqrt (oLL * oRR)) : 1.0f;
    t.wetEnergy[0] = sLL;
    t.wetEnergy[1] = sRR;
    t.wetEnergy[2] = sLR;
    t.outputEnergy[0] = oLL;
    t.outputEnergy[1] = oRR;
    t.outputEnergy[2] = oLR;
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
