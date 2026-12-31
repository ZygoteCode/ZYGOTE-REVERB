#include "DSP/Engine/ParameterMapping.h"


#include "DSP/Core/MathUtils.h"

#include <algorithm>

namespace zygote::reverb::params
{
namespace
{
    double pct (const float* v, int i) noexcept { return (double) v[i] * 0.01; }
    bool on (const float* v, int i) noexcept { return v[i] >= 0.5f; }
    int choice (const float* v, int i) noexcept { return (int) std::lround (v[i]); }

    double syncedSeconds (const float* v, int syncIndex, int msIndex, int divIndex, double bpm) noexcept
    {
        if (on (v, syncIndex))
            return noteDivisionBeats (choice (v, divIndex)) * 60.0 / std::clamp (bpm, 20.0, 999.0);
        return (double) v[msIndex] * 1.0e-3;
    }

    LfoShape shapeOf (int i) noexcept { return (LfoShape) std::clamp (i, 0, 4); }

    ParametricEqSettings mapEq (const float* v, int slot) noexcept
    {
        ParametricEqSettings e;
        e.on = on (v, eqOnIndex (slot));
        e.matching = choice (v, engine) == 1 ? EqMatching::Bilinear : (engineGeneration (v) >= 5 ? EqMatching::MatchedFit : EqMatching::Matched);
        for (int b = 0; b < eqSlotBands (slot); ++b)
        {
            auto& band = e.bands[(std::size_t) b];
            band.on = on (v, eqBandIndex (slot, b, EqField::On));
            band.type = (EqBandType) std::clamp (choice (v, eqBandIndex (slot, b, EqField::Type)), 0, (int) EqBandType::Count - 1);
            band.freqHz = v[eqBandIndex (slot, b, EqField::Freq)];
            band.gainDb = v[eqBandIndex (slot, b, EqField::Gain)];
            band.q = v[eqBandIndex (slot, b, EqField::Q)];
            band.stereo = (EqStereoMode) std::clamp (choice (v, eqBandIndex (slot, b, EqField::Stereo)), 0, (int) EqStereoMode::Count - 1);
        }
        return e;
    }

    GraphicEqSettings mapGeq (const float* v, int slot) noexcept
    {
        static constexpr int kBands[4] = { 0, 10, 15, 31 };
        static constexpr double kRange[3] = { 6.0, 12.0, 18.0 };
        GraphicEqSettings g;
        g.bands = kBands[std::clamp (choice (v, geqIndex (slot, GeqField::Bands)), 0, 3)];
        g.rangeDb = kRange[std::clamp (choice (v, geqIndex (slot, GeqField::Range)), 0, 2)];
        g.stereo = (EqStereoMode) std::clamp (choice (v, geqIndex (slot, GeqField::Stereo)), 0, (int) EqStereoMode::Count - 1);
        for (int i = 0; i < 31; ++i)
            g.sliders[(std::size_t) i] = std::clamp ((double) v[geqSliderIndex (slot, i)] * 0.01, -1.0, 1.0);
        g.fine = g.rangeDb > 12.5 && engineGeneration (v) >= 5; // v0.5: +-18 dB within a few tenths of a dB
        return g;
    }
} // namespace

int engineGeneration (const float* v) noexcept
{
    switch (choice (v, engine))
    {
        case 1:  return 3;
        case 2:  return 4;
        case 3:  return 5;
        case 4:  return 6;
        default: return 7;
    }
}

std::optional<double> soundThroughFlanger (const float* v) noexcept
{
    constexpr int kFlanger = (int) Node::Flanger, kDiffuser = (int) Node::Diffusion;
    if (v[dry] > -59.9f || v[wet] <= -59.9f || ! on (v, onFlanger))
        return std::nullopt;
    const double out = pct (v, sendIndex (kFlanger, kWetOutput)) + (on (v, onDiffusion) ? pct (v, sendIndex (kFlanger, kDiffuser)) * pct (v, sendIndex (kDiffuser, kWetOutput)) : 0.0);
    const double through = pct (v, sendIndex (kInputSource, kFlanger)) * out;
    if (through < 1.0e-3)
        return std::nullopt;
    return (double) v[wet] + 20.0 * std::log10 (through);
}

std::vector<float> defaultValues()
{
    std::vector<float> d;
    for (const auto& s : specs())
        d.push_back (s.def);
    return d;
}

void applyDecayEq (const float* v, DecaySpec& d) noexcept
{
    for (int k = 0; k < DecaySpec::kGraphicBands; ++k)
        d.graphicScale[(std::size_t) k] = v[decEq01 + k];
    d.bands[0] = { on (v, decB1On), (double) v[decB1Freq], (double) v[decB1Q], (double) v[decB1Scale] };
    d.bands[1] = { on (v, decB2On), (double) v[decB2Freq], (double) v[decB2Q], (double) v[decB2Scale] };
    if (choice (v, decBandUnit) != 1)
        return;
    // v0.5 decay rate: the band adds `rate` dB/s to the decay at its centre (60 / T60 dB/s), so a
    // change of Decay keeps its absolute effect; lengthening stops at 1 dB/s (T60 60 s), and a rate of 0
    // changes nothing.
    const float rates[2] = { v[decB1Rate], v[decB2Rate] };
    for (int b = 0; b < 2; ++b)
    {
        auto& band = d.bands[(std::size_t) b];
        const double base = 60.0 / d.baseTime (std::clamp (band.freqHz, 20.0, 20000.0));
        band.scale = std::clamp (base / std::max (base + (double) rates[b], std::min (base, 1.0)), 0.05, 20.0);
    }
}

EngineSettings mapToEngine (const float* v, double bpm, double fs) noexcept
{
    SpaceModel unused;
    return mapToEngine (v, bpm, fs, unused);
}

EngineSettings mapToEngine (const float* v, double bpm, double fs, SpaceModel& model) noexcept
{
    EngineSettings e;

    // Space (algorithm model).
    SpaceControls c;
    c.algorithm = (Algorithm) std::clamp (choice (v, algorithm), 0, kNumAlgorithms - 1);
    c.size = pct (v, size);
    c.decayS = v[decay];
    c.lowDecayRatio = v[lowDecay];
    c.highDecayRatio = v[highDecay];
    c.lowCrossoverHz = v[lowCross];
    c.highCrossoverHz = v[highCross];
    c.diffusion = pct (v, diffusion);
    c.modulation = pct (v, modulation);
    c.modRateHz = v[modRate];
    c.motion = pct (v, motion);
    c.toneCorrection = on (v, toneCorrection);
    c.earlyShape = pct (v, earlyShape);
    c.sourceDistance = pct (v, earlyDistance);
    c.earlySpread = pct (v, earlySpread);
    c.earlyDampingHz = v[earlyDamping];
    {
        // Omni, wide cardioid, cardioid, supercardioid, hypercardioid, figure-8: a + (1 - a) cos(theta).
        constexpr double kPattern[6] = { 1.0, 0.75, 0.5, 0.37, 0.25, 0.0 };
        c.micPattern = kPattern[std::clamp (choice (v, erMicPattern), 0, 5)];
        c.micAngleRad = v[erMicAngle] * (kPi / 180.0);
        c.scattering = pct (v, erScatter);
    }
    c.quality = std::clamp (choice (v, quality), 0, 2);
    c.freeze = on (v, freeze);
    c.generation = engineGeneration (v);
    c.classic = c.generation <= 3;
    c.slopes = 1 + std::clamp (choice (v, slopes), 0, 2);
    c.slopeTime = { 1.0, (double) v[slope2Time], (double) v[slope3Time] };
    c.slopeLevelDb = { 0.0, (double) v[slope2Level], (double) v[slope3Level] };
    c.shimmer = v[shimAmount] > 0.0f;
    model = buildSpaceModel (c, fs);
    e.late = model.late;
    e.late.freezeMode = (FreezeMode) std::clamp (choice (v, freezeMode), 0, (int) FreezeMode::Count - 1);
    e.late.shimmer = { pct (v, shimAmount), (double) v[shimPitch], (double) v[shimTone] };
    applyDecayEq (v, e.late.decay); // on top of the model's three-band decay
    e.early = model.early;
    e.lateOffsetS = model.lateOffsetS;
    e.earlyOnTime = c.generation >= 5;
    e.wholeSamplePreDelay = c.generation >= 6;
    e.earlyLevelDb = v[earlyLevel] + model.earlyOffsetDb;
    e.lateLevelDb = v[lateLevel];
    // v0.5: the pre-delay may follow the tempo (note values; at most the 500 ms of the delay line).
    e.preDelayS = std::min (syncedSeconds (v, preDelaySync, preDelay, preDelayDiv, bpm), 0.5);
    e.gate.on = on (v, gateOn);
    e.gate.thresholdDb = v[gateThreshold];
    e.gate.holdS = v[gateHold] * 1.0e-3;
    e.gate.releaseS = v[gateRelease] * 1.0e-3;
    e.gate.keyFromWet = choice (v, gateKey) == 1;
    e.bassMonoHz = on (v, bassMono) ? (double) v[bassMonoFreq] : 0.0;
    e.vintage = { on (v, vinOn), v[vinRate], (int) std::lround (v[vinBits]), pct (v, vinAlias) };

    // Delay.
    auto& d = e.delay;
    d.mode = (DelayMode) std::clamp (choice (v, dlyMode), 0, 2);
    d.timeLeftS = std::min (syncedSeconds (v, dlySync, dlyTimeL, dlyDivL, bpm), DelayEngine::kMaxTimeS);
    d.timeRightS = std::min (syncedSeconds (v, dlySync, dlyTimeR, dlyDivR, bpm), DelayEngine::kMaxTimeS);
    d.feedback = pct (v, dlyFeedback);
    d.crossFeedback = pct (v, dlyCross);
    d.lowCutHz = v[dlyLowCut];
    d.highCutHz = v[dlyHighCut];
    d.drive = pct (v, dlyDrive);
    d.diffusion = 0.8 * pct (v, dlyDiffusion);
    d.lagrange = choice (v, dlyInterp) == 1;
    d.wowDepthMs = 3.0 * pct (v, dlyWow);
    d.wowRateHz = 0.7;
    d.flutterDepthMs = 0.25 * pct (v, dlyFlutter);
    d.flutterRateHz = 7.5;
    d.duckRangeDb = v[dlyDuck];
    d.duckThresholdDb = v[dlyDuckThresh];
    static constexpr TimeChange kChanges[] = { TimeChange::Crossfade, TimeChange::Glide, TimeChange::Tape, TimeChange::Jump, TimeChange::Hold };
    d.timeChange = kChanges[std::clamp (choice (v, dlyTimeMode), 0, 4)];
    d.reverse = on (v, dlyReverse);
    d.pitchSemitones = (double) v[dlyPitch];
    d.freeze = on (v, dlyFreeze);
    d.tapLevel = { pct (v, dlyTap1), pct (v, dlyTap2), pct (v, dlyTap3), pct (v, dlyTap4) };

    // Ping-pong.
    auto& p = e.pingPong;
    p.input = (PingPongInput) std::clamp (choice (v, ppInput), 0, 2);
    p.stages = std::clamp (choice (v, ppStages), 2, 4);
    p.timeS = std::min (syncedSeconds (v, ppSync, ppTime, ppDiv, bpm), PingPongEngine::kMaxTimeS);
    p.asymmetry = pct (v, ppAsym);
    p.feedback = pct (v, ppFeedback);
    p.width = pct (v, ppWidth);
    p.monoCompat = pct (v, ppMono);
    p.lowCutHz = v[ppLowCut];
    p.highCutHz = v[ppHighCut];
    p.diffusion = 0.8 * pct (v, ppDiffusion);
    p.modDepthMs = 2.0 * pct (v, ppMod);
    p.freeze = on (v, ppFreeze);

    // Chorus.
    auto& ch = e.chorus;
    ch.voices = std::clamp (choice (v, choVoices), 1, ChorusEngine::kMaxVoices);
    ch.delayMs = v[choDelay];
    ch.spreadMs = v[choSpread];
    ch.depthMs = v[choDepth];
    ch.rateHz = v[choRate];
    ch.shape = shapeOf (choice (v, choShape));
    ch.randomness = pct (v, choRandom);
    ch.stereoSpread = pct (v, choStereo);
    ch.feedback = pct (v, choFeedback);
    ch.classic = choice (v, choMode) == 1;
    ch.stereoPhase = v[choPhase] / 360.0;
    ch.lowDepth = pct (v, modLowDepth);
    ch.crossoverHz = v[modXover];

    // Flanger.
    auto& f = e.flanger;
    f.mode = (choice (v, flaMode) == 1) ? FlangerMode::ThroughZero : FlangerMode::Classic;
    f.manualMs = v[flaManual];
    f.depth = pct (v, flaDepth);
    f.rateHz = v[flaRate];
    f.shape = shapeOf (choice (v, flaShape));
    f.feedback = pct (v, flaFeedback);
    f.mix = pct (v, flaMix);
    f.stereoPhase = v[flaPhase] / 360.0;
    f.lowDepth = pct (v, modLowDepth);
    f.crossoverHz = v[modXover];

    // Diffusion node.
    e.diffusion.amount = 0.85 * pct (v, difAmount);
    e.diffusion.stages = std::clamp (choice (v, difStages), 2, 8);
    e.diffusion.sizeMs = v[difSize];

    // Routing.
    // Convolution node: real-time controls (the IR itself: convolutionBuildSpec()).
    auto& cv = e.conv;
    cv.levelDb = v[convLevel];
    cv.preDelayS = v[convPreDelay] * 1.0e-3;
    cv.lowCutHz = v[convLowCut];
    cv.highCutHz = v[convHighCut];
    cv.matching = c.classic ? EqMatching::Bilinear : (c.generation >= 5 ? EqMatching::MatchedFit : EqMatching::Matched);
    cv.width = pct (v, convWidth);
    cv.tailDecayScale = v[convTailDecay];
    cv.tailLevelDb = v[convTailLevel];

    const int switches[kNumNodes] = { onEarly, onLate, onDelay, onPingPong, onChorus, onFlanger, onDiffusion, onConv };
    for (int n = 0; n < kNumNodes; ++n)
        e.routing.enabled[(std::size_t) n] = on (v, switches[n]);
    for (int s = 0; s < kNumSendSources; ++s)
        for (int dst = 0; dst < kNumSendDestinations; ++dst)
        {
            const int idx = sendIndex (s, dst);
            e.routing.setSend (s, dst, idx >= 0 ? std::clamp ((double) v[idx] * 0.01, 0.0, 1.0) : 0.0);
        }

    // Output.
    e.inputGainDb = v[inputGain];
    e.dryDb = (v[dry] <= -59.9f) ? -120.0 : (double) v[dry];
    e.wetDb = (v[wet] <= -59.9f) ? -120.0 : (double) v[wet];
    e.outputGainDb = v[outputGain];
    e.width = pct (v, width);
    e.wetLowCutHz = v[wetLowCut];
    e.wetHighCutHz = v[wetHighCut];
    e.matching = c.classic ? EqMatching::Bilinear : (c.generation >= 5 ? EqMatching::MatchedFit : EqMatching::Matched);
    e.cycleGuard = on (v, cycleGuard);
    e.outputProtection = on (v, protection);

    // EQ system (v0.3).
    e.eqInput = mapEq (v, (int) EqSlot::Input);
    e.eqEarly = mapEq (v, (int) EqSlot::Early);
    e.eqLate = mapEq (v, (int) EqSlot::Late);
    e.eqDelay = mapEq (v, (int) EqSlot::Delay);
    e.eqOutput = mapEq (v, (int) EqSlot::Output);
    e.delay.feedbackEq = mapEq (v, (int) EqSlot::Feedback);
    e.pingPong.feedbackEq = e.delay.feedbackEq;
    e.pingPong.lagrange = e.delay.lagrange;
    e.geqInput = mapGeq (v, (int) GeqSlot::Input);
    e.geqOutput = mapGeq (v, (int) GeqSlot::Output);

    // Intelligent controls (v0.3).
    auto& sm = e.smart;
    sm.duckRangeDb = v[duckRange];
    sm.duckThresholdDb = v[duckThresh];
    sm.duckAttackS = v[duckAttack] * 1.0e-3;
    sm.duckHoldS = v[duckHold] * 1.0e-3;
    sm.duckReleaseS = v[duckRelease] * 1.0e-3;
    sm.duckFromSidechain = choice (v, duckSource) == 1;
    sm.duckTarget = std::clamp (choice (v, duckTarget), 0, 2);
    sm.guardDb = v[tgAmount];
    sm.guardSensitivity = pct (v, tgSensitivity);
    sm.guardRecoveryS = v[tgRecovery] * 1.0e-3;
    sm.deEssDb = v[clrDeEss];
    sm.deEssHz = v[clrDeEssFreq];
    sm.lowMidDb = v[clrMud];
    sm.lowMidHz = v[clrMudFreq];
    sm.dampDepthDb = v[adDepth];
    sm.dampHz = v[adFreq];
    sm.dampQ = v[adQ];
    sm.dampSensitivity = pct (v, adSensitivity);
    sm.dampAttackS = v[adAttack] * 1.0e-3;
    sm.dampReleaseS = v[adRelease] * 1.0e-3;
    sm.dampInLoop = choice (v, adMode) == 1;
    sm.freezeModulation = on (v, freezeMod);
    sm.smoothCuts = c.generation >= 6;
    e.gate.smooth = c.generation >= 6;
    e.delay.softWindows = c.generation >= 6;
    return e;
}

ParametricEqSettings feedbackEqSettings (const float* v) noexcept { return mapEq (v, (int) EqSlot::Feedback); }

ConvolutionBuildSpec convolutionBuildSpec (const float* v) noexcept
{
    ConvolutionBuildSpec b;
    b.mode = (choice (v, convMode) == 1) ? ConvolutionMode::Hybrid : ConvolutionMode::Convolution;
    b.order = (choice (v, convOrder) == 1) ? TrueStereoOrder::LL_RL_LR_RR : TrueStereoOrder::LL_LR_RL_RR;
    b.splitS = v[convSplit] * 1.0e-3;
    b.classic = b.mode == ConvolutionMode::Hybrid && choice (v, engine) == 1; // (irrelevant without a tail)
    b.smooth = b.mode == ConvolutionMode::Hybrid && engineGeneration (v) >= 5; // v0.5 hand-over (Classic 0.4: as v0.4)
    b.ring = b.mode == ConvolutionMode::Hybrid && engineGeneration (v) >= 6;   // v0.6 network
    const auto recipe = irRecipe (v);
    b.processing.trimOnset = recipe.sourceA != roomSource() || recipe.sourceB != roomSource(); // (its first gap belongs to the room)
    b.processing.startMs = v[convStart];
    b.processing.lengthFraction = std::clamp (pct (v, convLength), 0.01, 1.0);
    b.processing.fadeOutMs = 20.0;
    b.processing.reverse = on (v, convReverse);
    b.processing.normalize = true;
    return b;
}

IrRecipe irRecipe (const float* v) noexcept
{
    IrRecipe r;
    r.sourceA = std::clamp (choice (v, convSource), 0, numIrSources() - 1);
    r.sourceB = std::clamp (choice (v, convSourceB), 0, numIrSources() - 1);
    r.morph = std::clamp (pct (v, convMorph), 0.0, 1.0);
    // What is not heard must not trigger a new build.
    if (! r.usesB())
        r.sourceB = r.sourceA;
    if (! r.usesA())
        r.sourceA = r.sourceB;
    if (r.sourceA == r.sourceB)
        r.morph = 0.0;
    if (r.uses (springSource()))
        r.spring = { v[sprDecay], v[sprEcho], v[sprTone], std::clamp (choice (v, sprCount), 1, 3), pct (v, sprWash) };
    if (r.uses (plateSource()))
        r.plate = { pct (v, plSize), v[plDecay], v[plDamping], pct (v, plWidth) };
    if (r.uses (roomSource()))
        r.room = { v[rdWidth], v[rdLength], v[rdHeight], choice (v, rdWalls), choice (v, rdFloor), choice (v, rdCeiling), pct (v, rdDistance) };
    return r;
}

} // namespace zygote::reverb::params
