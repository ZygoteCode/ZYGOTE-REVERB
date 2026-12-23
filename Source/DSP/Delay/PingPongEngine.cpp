#include "DSP/Delay/PingPongEngine.h"

#include "DSP/Delay/FeedbackEq.h"

namespace zygote::reverb
{
namespace
{
    constexpr double kCrossfadeS = 0.040;
    constexpr double kFreezeFadeS = 0.050;
    constexpr double kSmoothS = 0.020;
    constexpr double kFreezeGain = 1.0 - 1.0e-6;
    constexpr int kDiffuserMs10[4][3] = { { 29, 61, 97 }, { 37, 67, 89 }, { 41, 71, 103 }, { 43, 59, 109 } };
} // namespace

void PingPongEngine::prepare (double sampleRate)
{
    fs = sampleRate;
    for (auto& e : fbEq)
        e.prepare (fs);
    cachedLowCut = -1.0;
    for (int k = 0; k < kMaxStages; ++k)
    {
        auto& s = stages[(std::size_t) k];
        s.line.prepare ((int) std::ceil (kMaxTimeS * 1.5 * fs) + 64);
        s.diffuser.prepare (fs, 0.02);
        for (int i = 0; i < 3; ++i)
            s.diffuserDelays[i] = std::max (1, (int) std::lround (kDiffuserMs10[k][i] * 1.0e-4 * fs));
        for (SoftSmoother* p : { &s.panL, &s.panR, &s.fromL, &s.fromR })
            p->setTimeConstant (kSmoothS, fs);
    }
    lfo.prepare (fs);
    lfo.setShape (LfoShape::SmoothRandom);
    lfo.setSeed (0x9090u);
    xfadeStep = 1.0 / (kCrossfadeS * fs);
    freezeMix.setTime (kFreezeFadeS, fs);
    ringStep = 1.0 / (kSmoothS * fs);
    modDepth.setTimeConstant (0.050, fs);
    loopGain.prepare (fs);
    running = false;
    setSettings (settings);
    reset();
}

void PingPongEngine::reset (bool clearMemory) noexcept
{
    for (auto& s : stages)
    {
        s.line.reset (clearMemory);
        s.lowCut.reset();
        s.highCut.reset();
        s.diffuser.reset();
        s.readA = s.readB;
        for (SoftSmoother* p : { &s.panL, &s.panR, &s.fromL, &s.fromR })
            p->snapToTarget();
        s.age = kSettledAge;
    }
    ring = ringBefore = settings.stages;
    ringFade = 1.0;
    running = false;
    for (auto& e : fbEq)
        e.reset();
    xfade = 1.0;
    xmix = 0.0;
    freezeMix.snap (settings.freeze ? 1.0 : 0.0);
    loopGain.arrive (fbEq[0].changesTaken());
    rearrange = false;
    modDepth.snapToTarget();
    lfo.reset();
}

void PingPongEngine::setSettings (const PingPongSettings& in) noexcept
{
    settings = in;
    settings.stages = std::clamp (in.stages, 2, kMaxStages);
    settings.feedback = std::clamp (in.feedback, 0.0, 0.98);
    settings.asymmetry = std::clamp (in.asymmetry, -0.5, 0.5);
    settings.width = clamp01 (in.width);
    settings.monoCompat = clamp01 (in.monoCompat);
    if (! (in.feedbackEq == cachedEq) || in.lowCutHz != cachedLowCut || in.highCutHz != cachedHighCut)
    {
        const bool eqChanges = ! (in.feedbackEq == cachedEq), cutsMove = in.lowCutHz != cachedLowCut || in.highCutHz != cachedHighCut;
        cachedEq = in.feedbackEq;
        cachedLowCut = in.lowCutHz;
        cachedHighCut = in.highCutHz;
        loopPeak = feedbackLoopPeak (in.feedbackEq, std::clamp (in.lowCutHz, 10.0, 2000.0), std::clamp (in.highCutHz, 500.0, 0.45 * fs), fs);
        fbLimit = LoopGain::limit (loopPeak);
        loopGain.setPath (loopPeak, feedbackLoopPeak (in.feedbackEq, 1.0, 0.45 * fs, fs), eqChanges, cutsMove);
    }
    loopGain.setFeedback (settings.feedback); // (limits it sample by sample)
    settings.feedback = std::min (settings.feedback, fbLimit);
    for (auto& e : fbEq)
        e.setSettings (in.feedbackEq);
    lfo.setRate (std::clamp (in.modRateHz, 0.05, 5.0));
    modDepth.setTarget (in.modDepthMs * 1.0e-3 * fs);

    for (auto& s : stages)
    {
        s.lowCut.setCutoff (std::clamp (in.lowCutHz, 10.0, 2000.0), fs, kLoopCutS);
        s.highCut.setCutoff (std::clamp (in.highCutHz, 500.0, 0.45 * fs), fs, kLoopCutS);
        // Without diffusion the allpasses blend out completely (at g = 0 they would still delay).
        s.diffuser.configure (s.diffuserDelays, in.diffusion > 0.0 ? 3 : 0, std::clamp (in.diffusion, 0.0, 0.8));
    }
    arrange();
    if (! running) // nothing has been played yet: nothing to glide or to fade from
    {
        for (auto& s : stages)
        {
            s.lowCut.reset();
            s.highCut.reset();
        }
        modDepth.snapToTarget();
        freezeMix.snap (settings.freeze ? 1.0 : 0.0);
        loopGain.arrive (fbEq[0].changesTaken());
    }
}

void PingPongEngine::arrange() noexcept
{
    // Number, places and times of the stages. Called with new settings and whenever a crossfade has ended (what
    // was set meanwhile is taken up at that sample, not with the next block of the host).
    const auto& in = settings;
    const int K = settings.stages;
    if (! running)
    {
        ring = ringBefore = K;
    }
    else if (K != ring && ringFade >= 1.0)
    {
        ringBefore = ring;
        ring = K;
        ringFade = 0.0;
        for (int k = ringBefore; k < K; ++k)
        {
            auto& s = stages[(std::size_t) k];
            s.age = 0;
            s.lowCut.reset();
            s.highCut.reset();
            s.diffuser.reset();
        }
        if (ringBefore <= 2)
            fbEq[1].clearMemory(); // (its transitions have kept in step)
    }
    const double maxRead = kMaxTimeS * 1.5 * fs;
    bool needFade = false;
    std::array<double, kMaxStages> targets {};
    for (int k = 0; k < K; ++k)
    {
        auto& s = stages[(std::size_t) k];
        // Pans alternate left/right; with more than two stages they spread inwards.
        const double side = (k % 2 == 0) ? -1.0 : 1.0;
        const double spread = (K <= 2) ? 1.0 : 1.0 - 0.5 * (double) (k / 2) / (double) ((K - 1) / 2);
        const double p = side * spread * settings.width;
        const double angle = 0.25 * kPi * (p + 1.0);
        const double cpL = std::cos (angle), cpR = std::sin (angle);
        const double linL = 0.5 * (1.0 - p), linR = 0.5 * (1.0 + p);
        s.panL.setTarget (cpL + settings.monoCompat * (linL - cpL));
        s.panR.setTarget (cpR + settings.monoCompat * (linR - cpR));
        const double mono = ((in.input == PingPongInput::LeftFirst && k == 0) || (in.input == PingPongInput::RightFirst && k == 1)) ? 0.5 : 0.0;
        const bool stereo = in.input == PingPongInput::StereoInput;
        s.fromL.setTarget (stereo && k == 0 ? 1.0 : mono);
        s.fromR.setTarget (stereo && k == 1 ? 1.0 : mono);

        const double hop = in.timeS * (1.0 + ((k % 2 == 0) ? -settings.asymmetry : settings.asymmetry));
        targets[(std::size_t) k] = std::clamp (hop * fs, 1.0, maxRead);
        if (! running || s.age == 0) // just joined: nothing to glide or to fade from
        {
            for (SoftSmoother* g : { &s.panL, &s.panR, &s.fromL, &s.fromR })
                g->snapToTarget();
            s.readA = s.readB = targets[(std::size_t) k];
        }
        if (std::abs (targets[(std::size_t) k] - s.readA) > 0.5)
            needFade = true;
    }
    // Times change only between crossfades: read heads never jump. (Half a sample is not worth a fade: the heads
    // stay where they are until the difference is larger.)
    if (xfade < 1.0 || ! needFade)
        return;
    for (int k = 0; k < K; ++k)
        stages[(std::size_t) k].readB = targets[(std::size_t) k];
    xfade = xmix = 0.0;
}

double PingPongEngine::readStage (const Stage& s, double position) const noexcept
{
    const double p = std::clamp (position, 1.0, (double) s.line.getMaxDelay() - 3.0);
    if (s.age <= p + 2.0)
        return 0.0; // older content is from before the stage joined
    return settings.lagrange ? s.line.readLagrange3 (p) : s.line.readHermite (p);
}

void PingPongEngine::process (double inL, double inR, double& outL, double& outR) noexcept
{
    running = true;
    freezeMix.setTarget (settings.freeze ? 1.0 : 0.0);
    const double frozen = freezeMix.next();

    const int K = ringFade < 1.0 ? std::max (ring, ringBefore) : ring;
    const double mod = modDepth.next() * lfo.next();
    std::array<double, kMaxStages> r {};
    outL = outR = 0.0;
    for (int k = 0; k < K; ++k)
    {
        auto& s = stages[(std::size_t) k];
        double v = readStage (s, s.readA + mod);
        if (xfade < 1.0)
            v += xmix * (readStage (s, s.readB + mod) - v);
        r[(std::size_t) k] = v;
        const double heard = k < ring ? v : (1.0 - softStep (ringFade)) * v; // a stage that leaves fades out
        outL += s.panL.next() * heard;
        outR += s.panR.next() * heard;
    }
    if (xfade < 1.0)
    {
        xfade = std::min (1.0, xfade + xfadeStep);
        xmix = softStep (xfade);
        if (xfade >= 1.0)
        {
            for (auto& s : stages)
                s.readA = s.readB;
            rearrange = true;
        }
    }

    // What enters each stage: the one before it; the first stage closes the ring.
    std::array<double, kMaxStages> fv {}, previous {};
    for (int k = 1; k < K; ++k)
        previous[(std::size_t) k] = r[(std::size_t) (k - 1)];
    previous[0] = r[(std::size_t) (ring - 1)];
    if (ringFade < 1.0)
    {
        ringFade = std::min (1.0, ringFade + ringStep);
        const double last = r[(std::size_t) (ringBefore - 1)];
        previous[0] = last + softStep (ringFade) * (previous[0] - last);
        rearrange = rearrange || ringFade >= 1.0;
    }
    for (int k = 0; k < K; ++k)
    {
        auto& s = stages[(std::size_t) k];
        const double f = s.highCut.process (s.diffuser.process (previous[(std::size_t) k]));
        fv[(std::size_t) k] = f - s.lowCut.process (f);
    }
    fbEq[0].process (fv[0], fv[1]);
    if (K > 2)
        fbEq[1].process (fv[2], fv[3]);
    else
        fbEq[1].skip();
    const double played = loopGain.next (fbEq[0].changesTaken(), fbEq[0].share());
    const double fb = frozen < 1.0 ? played : kFreezeGain;
    const double inGain = 1.0 - frozen;
    for (int k = 0; k < K; ++k)
    {
        auto& s = stages[(std::size_t) k];
        double f = fv[(std::size_t) k];
        if (frozen >= 1.0)
            f += previous[(std::size_t) k] - f;
        double back = fb * f;
        if (frozen > 0.0 && frozen < 1.0) // from one loop to the other: a mix of two loops below 1 is one below 1
            back += frozen * (kFreezeGain * previous[(std::size_t) k] - back);
        double x = back + inGain * (s.fromL.next() * inL + s.fromR.next() * inR);
        if (s.age < kSettledAge)
        {
            x *= softStep (std::min (1.0, ++s.age * ringStep)); // a stage that joined begins softly
            if (s.age > (int) s.line.getMaxDelay())
                s.age = kSettledAge;
        }
        s.line.push (x);
    }
    if (rearrange)
    {
        rearrange = false;
        arrange();
    }
}

} // namespace zygote::reverb
