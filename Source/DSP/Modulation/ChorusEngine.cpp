#include "DSP/Modulation/ChorusEngine.h"

namespace zygote::reverb
{
void ChorusEngine::prepare (double sampleRate)
{
    fs = sampleRate;
    lineL.prepare ((int) std::ceil (0.080 * fs) + 8);
    lineR.prepare ((int) std::ceil (0.080 * fs) + 8);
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
    setSettings (settings);
    reset();
}

void ChorusEngine::reset() noexcept
{
    lineL.reset();
    lineR.reset();
    fbSignal = 0.0;
    const int V = settings.voices;
    for (int v = 0; v < kMaxVoices; ++v)
    {
        voices[(std::size_t) v].lfo.reset ((double) v / std::max (V, 1));
        voices[(std::size_t) v].random.reset();
    }
    depthSmoothed.snapToTarget();
    feedbackSmoothed.snapToTarget();
}

void ChorusEngine::setSettings (const ChorusSettings& in) noexcept
{
    const int previousVoices = settings.voices;
    settings = in;
    settings.voices = std::clamp (in.voices, 1, kMaxVoices);
    settings.feedback = std::clamp (in.feedback, -0.7, 0.7);
    settings.randomness = clamp01 (in.randomness);
    const int V = settings.voices;
    const double maxCentreMs = 70.0 - std::max (in.depthMs, 0.0);
    for (int v = 0; v < V; ++v)
    {
        auto& voice = voices[(std::size_t) v];
        const double pos = (V > 1) ? (double) v / (V - 1) - 0.5 : 0.0;
        voice.centre = std::clamp (in.delayMs + in.spreadMs * pos, 1.0, maxCentreMs) * 1.0e-3 * fs;
        voice.lfo.setShape (in.shape);
        voice.lfo.setRate (std::max (0.0, in.rateHz) * (1.0 + 0.07 * (v - 0.5 * (V - 1))));
        voice.random.setRate (std::max (0.05, in.rateHz * 0.8));
        voice.source = v % 2;
        const double p = (V > 1) ? (2.0 * v / (V - 1) - 1.0) * clamp01 (in.stereoSpread) : 0.0;
        const double angle = 0.25 * kPi * (p + 1.0);
        voice.panL = std::cos (angle);
        voice.panR = std::sin (angle);
        if (V != previousVoices)
            voice.lfo.setPhase ((double) v / V); // keep the phases evenly spread
    }
    depthSmoothed.setTarget (std::clamp (in.depthMs, 0.0, 20.0) * 1.0e-3 * fs);
    feedbackSmoothed.setTarget (settings.feedback);
}

void ChorusEngine::process (double inL, double inR, double& outL, double& outR) noexcept
{
    const double fb = feedbackSmoothed.next();
    lineL.push (inL + fb * fbSignal);
    lineR.push (inR + fb * fbSignal);

    const double depth = depthSmoothed.next();
    const double rho = settings.randomness;
    const int V = settings.voices;
    const double norm = 1.0 / std::sqrt ((double) V);
    double l = 0.0, r = 0.0, sum = 0.0;
    for (int v = 0; v < V; ++v)
    {
        auto& voice = voices[(std::size_t) v];
        const double m = (1.0 - rho) * voice.lfo.next() + rho * voice.random.next();
        const double tau = std::max (1.0, voice.centre + depth * m);
        const double y = (voice.source == 0 ? lineL : lineR).readHermite (tau);
        l += voice.panL * y;
        r += voice.panR * y;
        sum += y;
    }
    outL = norm * l;
    outR = norm * r;
    fbSignal = sum / V;
}

} // namespace zygote::reverb
