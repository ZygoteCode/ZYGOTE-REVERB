#include "DSP/Delay/PingPongEngine.h"

#include "DSP/Delay/FeedbackEq.h"

namespace zygote::reverb
{
namespace
{
    constexpr double kCrossfadeS = 0.040;
    constexpr double kFreezeFadeS = 0.050;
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
        int delays[3];
        for (int i = 0; i < 3; ++i)
            delays[i] = std::max (1, (int) std::lround (kDiffuserMs10[k][i] * 1.0e-4 * fs));
        s.diffuser.setDelays (delays, 3);
    }
    lfo.prepare (fs);
    lfo.setShape (LfoShape::SmoothRandom);
    lfo.setSeed (0x9090u);
    xfadeStep = 1.0 / (kCrossfadeS * fs);
    freezeStep = 1.0 / (kFreezeFadeS * fs);
    feedbackGain.setTimeConstant (0.020, fs);
    setSettings (settings);
    reset();
}

void PingPongEngine::reset() noexcept
{
    for (auto& s : stages)
    {
        s.line.reset();
        s.lowCut.reset();
        s.highCut.reset();
        s.diffuser.reset();
        s.readA = s.readB;
    }
    for (auto& e : fbEq)
        e.reset();
    xfade = 1.0;
    freezeMix = settings.freeze ? 1.0 : 0.0;
    feedbackGain.snapToTarget();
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
        cachedEq = in.feedbackEq;
        cachedLowCut = in.lowCutHz;
        cachedHighCut = in.highCutHz;
        loopPeak = feedbackLoopPeak (in.feedbackEq, std::clamp (in.lowCutHz, 10.0, 2000.0), std::clamp (in.highCutHz, 500.0, 0.45 * fs), fs);
        fbLimit = std::min (0.98, 0.98 / std::max (loopPeak, 1.0e-6));
    }
    settings.feedback = std::min (settings.feedback, fbLimit);
    for (auto& e : fbEq)
        e.setSettings (in.feedbackEq);
    feedbackGain.setTarget (settings.feedback);
    lfo.setRate (std::clamp (in.modRateHz, 0.05, 5.0));

    const int K = settings.stages;
    const double maxRead = kMaxTimeS * 1.5 * fs;
    bool needFade = false;
    std::array<double, kMaxStages> targets {};
    for (int k = 0; k < K; ++k)
    {
        auto& s = stages[(std::size_t) k];
        s.lowCut.setCutoff (std::clamp (in.lowCutHz, 10.0, 2000.0), fs);
        s.highCut.setCutoff (std::clamp (in.highCutHz, 500.0, 0.45 * fs), fs);
        s.diffuser.setCoefficient (std::clamp (in.diffusion, 0.0, 0.8));

        // Pans alternate left/right; with more than two stages they spread inwards.
        const double side = (k % 2 == 0) ? -1.0 : 1.0;
        const double spread = (K <= 2) ? 1.0 : 1.0 - 0.5 * (double) (k / 2) / (double) ((K - 1) / 2);
        const double p = side * spread * settings.width;
        const double angle = 0.25 * kPi * (p + 1.0);
        const double cpL = std::cos (angle), cpR = std::sin (angle);
        const double linL = 0.5 * (1.0 - p), linR = 0.5 * (1.0 + p);
        s.panL = cpL + settings.monoCompat * (linL - cpL);
        s.panR = cpR + settings.monoCompat * (linR - cpR);

        const double hop = in.timeS * (1.0 + ((k % 2 == 0) ? -settings.asymmetry : settings.asymmetry));
        targets[(std::size_t) k] = std::clamp (hop * fs, 1.0, maxRead);
        if (std::abs (targets[(std::size_t) k] - s.readA) > 0.5)
            needFade = true;
    }
    // Times change only between crossfades (this is called every block, so a change requested
    // during a fade is picked up as soon as it completes; read heads never jump mid-fade).
    if (xfade < 1.0)
        return;
    for (int k = 0; k < K; ++k)
        stages[(std::size_t) k].readB = targets[(std::size_t) k];
    if (needFade)
        xfade = 0.0;
    else
        for (int k = 0; k < K; ++k)
            stages[(std::size_t) k].readA = targets[(std::size_t) k];
}

void PingPongEngine::process (double inL, double inR, double& outL, double& outR) noexcept
{
    const double freezeTarget = settings.freeze ? 1.0 : 0.0;
    if (freezeMix < freezeTarget)
        freezeMix = std::min (freezeTarget, freezeMix + freezeStep);
    else if (freezeMix > freezeTarget)
        freezeMix = std::max (freezeTarget, freezeMix - freezeStep);

    const int K = settings.stages;
    const double mod = settings.modDepthMs * 1.0e-3 * fs * lfo.next();
    std::array<double, kMaxStages> r {};
    outL = outR = 0.0;
    for (int k = 0; k < K; ++k)
    {
        auto& s = stages[(std::size_t) k];
        const double maxRead = (double) s.line.getMaxDelay() - 3.0;
        double v = s.line.readHermite (std::clamp (s.readA + mod, 1.0, maxRead));
        if (xfade < 1.0)
            v += xfade * (s.line.readHermite (std::clamp (s.readB + mod, 1.0, maxRead)) - v);
        r[(std::size_t) k] = v;
        outL += s.panL * v;
        outR += s.panR * v;
    }
    if (xfade < 1.0)
    {
        xfade = std::min (1.0, xfade + xfadeStep);
        if (xfade >= 1.0)
            for (auto& s : stages)
                s.readA = s.readB;
    }

    const double fb = feedbackGain.next() * (1.0 - freezeMix) + kFreezeGain * freezeMix;
    const double inGain = 1.0 - freezeMix;
    const double mono = 0.5 * (inL + inR);
    std::array<double, kMaxStages> fv {};
    for (int k = 0; k < K; ++k)
    {
        auto& s = stages[(std::size_t) k];
        const double prev = r[(std::size_t) ((k + K - 1) % K)];
        double f = (settings.diffusion > 0.0) ? s.diffuser.process (prev) : prev;
        f = s.highCut.process (f);
        fv[(std::size_t) k] = f - s.lowCut.process (f);
    }
    fbEq[0].process (fv[0], fv[1]);
    if (K > 2)
        fbEq[1].process (fv[2], fv[3]);
    for (int k = 0; k < K; ++k)
    {
        auto& s = stages[(std::size_t) k];
        const double prev = r[(std::size_t) ((k + K - 1) % K)];
        double f = fv[(std::size_t) k];
        f += freezeMix * (prev - f);

        double injection = 0.0;
        switch (settings.input)
        {
            case PingPongInput::LeftFirst:   injection = (k == 0) ? mono : 0.0; break;
            case PingPongInput::RightFirst:  injection = (k == 1) ? mono : 0.0; break;
            case PingPongInput::StereoInput: injection = (k == 0) ? inL : (k == 1 ? inR : 0.0); break;
        }
        s.line.push (fb * f + inGain * injection);
    }
}

} // namespace zygote::reverb
