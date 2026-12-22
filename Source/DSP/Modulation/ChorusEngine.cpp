#include "DSP/Modulation/ChorusEngine.h"

namespace zygote::reverb
{
void ChorusEngine::prepare (double sampleRate)
{
    fs = sampleRate;
    lineL.prepare ((int) std::ceil (0.080 * fs) + 8);
    lineR.prepare ((int) std::ceil (0.080 * fs) + 8);
    lowL.prepare ((int) std::ceil (0.080 * fs) + 8);
    lowR.prepare ((int) std::ceil (0.080 * fs) + 8);
    Random seeds (0xC0405u);
    for (auto& v : voices)
    {
        v.lfo.prepare (fs);
        v.random.prepare (fs);
        v.random.setShape (LfoShape::SmoothRandom);
        v.random.setSeed (seeds.nextUInt());
    }
    depthSmoothed.setTimeConstant (0.050, fs);
    feedbackSmoothed.setTimeConstant (0.050, fs);
    lagW = 1.0 / (0.025 * fs); // critically damped (v0.5): no jump in pitch when a delay moves
    lagDecay = std::exp (-lagW);
    aGain = onePoleCoefficient (0.020, fs);
    configured = false;
    setSettings (requested);
    reset();
}

void ChorusEngine::settle() noexcept
{
    moving = 0;
    rejoin = false;
    voicesRunning = settings.voices;
    for (auto& v : voices)
    {
        v.left = v.leftTarget;
        v.right = v.rightTarget;
        v.share = v.shareTarget;
        v.lag = v.lagLow = v.lagSpeed = v.lagLowSpeed = 0.0;
    }
}

void ChorusEngine::reset() noexcept
{
    lineL.reset();
    lineR.reset();
    lowL.reset();
    lowR.reset();
    for (SvfState* st : { &splitLoL[0], &splitLoL[1], &splitLoR[0], &splitLoR[1], &splitHiL[0], &splitHiL[1], &splitHiR[0], &splitHiR[1] })
        st->reset();
    fbSignal = 0.0;
    const int V = settings.voices;
    for (int v = 0; v < kMaxVoices; ++v)
    {
        voices[(std::size_t) v].lfo.reset ((double) v / std::max (V, 1));
        voices[(std::size_t) v].random.reset();
    }
    depthSmoothed.snapToTarget();
    feedbackSmoothed.snapToTarget();
    running = false;
    settle();
}

void ChorusEngine::setSettings (const ChorusSettings& in) noexcept
{
    if (configured && in == requested)
        return;
    const bool newShape = ! configured || in.shape != requested.shape;
    const int previousVoices = settings.voices;
    configured = true;
    requested = settings = in;
    settings.voices = std::clamp (in.voices, 1, kMaxVoices);
    settings.feedback = std::clamp (in.feedback, -0.7, 0.7);
    settings.randomness = clamp01 (in.randomness);
    const int V = settings.voices;
    const double maxCentreMs = 70.0 - std::max (in.depthMs, 0.0), norm = 1.0 / std::sqrt ((double) V);
    for (int v = 0; v < kMaxVoices; ++v)
    {
        auto& voice = voices[(std::size_t) v];
        if (v >= V) // fades out where it is
        {
            voice.leftTarget = voice.rightTarget = voice.shareTarget = 0.0;
            continue;
        }
        const double pos = (V > 1) ? (double) v / (V - 1) - 0.5 : 0.0;
        voice.centre = std::clamp (in.delayMs + in.spreadMs * pos, 1.0, maxCentreMs) * 1.0e-3 * fs;
        voice.lfo.setShape (in.shape);
        voice.lfo.setRate (std::max (0.0, in.rateHz) * (1.0 + 0.07 * (v - 0.5 * (V - 1))));
        voice.random.setRate (std::max (0.05, in.rateHz * 0.8));
        voice.source = v % 2;
        const double p = (V > 1) ? (2.0 * v / (V - 1) - 1.0) * clamp01 (in.stereoSpread) : 0.0;
        const double angle = 0.25 * kPi * (p + 1.0);
        voice.leftTarget = norm * std::cos (angle);
        voice.rightTarget = norm * std::sin (angle);
        voice.shareTarget = 1.0 / V;
        if (V != previousVoices)
            voice.lfo.setPhase ((double) v / V); // keep the phases evenly spread
        if (V != previousVoices || newShape)
            voice.lfo.jump();
    }
    depthSmoothed.setTarget (std::clamp (in.depthMs, 0.0, 20.0) * 1.0e-3 * fs);
    feedbackSmoothed.setTarget (settings.feedback);
    // Modulation EQ: Linkwitz-Riley 4th-order split (LP and HP Butterworth squared: the bands sum to
    // an allpass, flat in magnitude), depth scaled below the crossover.
    splitLp = svfLowPass (std::clamp (in.crossoverHz, 20.0, 0.45 * fs), 0.70710678118654752440, fs);
    splitHp = svfHighPass (std::clamp (in.crossoverHz, 20.0, 0.45 * fs), 0.70710678118654752440, fs);
    lowDepth = clamp01 (in.lowDepth);
    if (running)
    {
        voicesRunning = std::max (voicesRunning, V);
        moving = (int) (0.8 * fs); // 16 time constants
        rejoin = true;
    }
    else
    {
        settle();
    }
}

void ChorusEngine::process (double inL, double inR, double& outL, double& outR) noexcept
{
    running = true;
    const double fb = feedbackSmoothed.next();
    const double wL = inL + fb * fbSignal, wR = inR + fb * fbSignal;
    lowL.push (splitLoL[1].process (splitLp, splitLoL[0].process (splitLp, wL)));
    lowR.push (splitLoR[1].process (splitLp, splitLoR[0].process (splitLp, wR)));
    lineL.push (splitHiL[1].process (splitHp, splitHiL[0].process (splitHp, wL)));
    lineR.push (splitHiR[1].process (splitHp, splitHiR[0].process (splitHp, wR)));

    const double depth = depthSmoothed.next();
    const double rho = settings.randomness;
    double l = 0.0, r = 0.0, average = 0.0;
    for (int v = 0; v < voicesRunning; ++v)
    {
        auto& voice = voices[(std::size_t) v];
        const double m = (1.0 - rho) * voice.lfo.next() + rho * voice.random.next();
        double tau = voice.centre + depth * m, tauLow = voice.centre + lowDepth * depth * m;
        if (moving > 0)
        {
            if (rejoin && voice.share > 0.0)
            {
                voice.lag = voice.tau - tau;
                voice.lagLow = voice.tauLow - tauLow;
            }
            else if (rejoin)
            {
                voice.lag = voice.lagLow = voice.lagSpeed = voice.lagLowSpeed = 0.0;
            }
            else
            {
                auto glide = [this] (double& e, double& v) {
                    const double e0 = e, v0 = v;
                    e = (e0 + (v0 + lagW * e0)) * lagDecay;
                    v = (v0 - lagW * (v0 + lagW * e0)) * lagDecay;
                };
                glide (voice.lag, voice.lagSpeed);
                glide (voice.lagLow, voice.lagLowSpeed);
            }
            tau += voice.lag;
            tauLow += voice.lagLow;
            voice.left = voice.leftTarget + aGain * (voice.left - voice.leftTarget);
            voice.right = voice.rightTarget + aGain * (voice.right - voice.rightTarget);
            voice.share = voice.shareTarget + aGain * (voice.share - voice.shareTarget);
        }
        voice.tau = tau;
        voice.tauLow = tauLow;
        const double y = (voice.source == 0 ? lineL : lineR).readHermite (std::max (1.0, tau))
                         + (voice.source == 0 ? lowL : lowR).readHermite (std::max (1.0, tauLow));
        l += voice.left * y;
        r += voice.right * y;
        average += voice.share * y; // the shares add up to 1 at every moment
    }
    rejoin = false;
    if (moving > 0 && --moving == 0)
        settle();
    outL = l;
    outR = r;
    fbSignal = average;
}

} // namespace zygote::reverb
