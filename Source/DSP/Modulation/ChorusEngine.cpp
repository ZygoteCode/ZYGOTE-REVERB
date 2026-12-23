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
    for (SoftSmoother* s : { &depthSmoothed, &feedbackSmoothed, &lowDepth, &randomness })
        s->setTimeConstant (0.050, fs);
    for (auto& v : voices)
    {
        v.centre.setTimeConstant (0.060, fs);
        for (SoftSmoother* s : { &v.left, &v.right, &v.share })
            s->setTimeConstant (0.020, fs);
    }
    crossover.prepare (fs);
    configured = false;
    setSettings (requested);
    reset();
}

void ChorusEngine::settle() noexcept
{
    moving = 0;
    voicesRunning = settings.voices;
    for (auto& v : voices)
        for (SoftSmoother* s : { &v.centre, &v.left, &v.right, &v.share })
            s->snapToTarget();
}

void ChorusEngine::reset() noexcept
{
    lineL.reset();
    lineR.reset();
    lowL.reset();
    lowR.reset();
    for (SvfState* st : { &splitLoL[0], &splitLoL[1], &splitLoR[0], &splitLoR[1], &splitHiL[0], &splitHiL[1], &splitHiR[0], &splitHiR[1] })
        st->reset();
    crossover.snap();
    fbSignal = 0.0;
    const int V = settings.voices;
    for (int v = 0; v < kMaxVoices; ++v)
    {
        voices[(std::size_t) v].lfo.reset ((double) v / std::max (V, 1));
        voices[(std::size_t) v].random.reset();
    }
    for (SoftSmoother* s : { &depthSmoothed, &feedbackSmoothed, &lowDepth, &randomness })
        s->snapToTarget();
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
            for (SoftSmoother* s : { &voice.left, &voice.right, &voice.share })
                s->setTarget (0.0);
            continue;
        }
        const double pos = (V > 1) ? (double) v / (V - 1) - 0.5 : 0.0;
        voice.centre.setTarget (std::clamp (in.delayMs + in.spreadMs * pos, 1.0, maxCentreMs) * 1.0e-3 * fs);
        if (voice.share.value() == 0.0 && voice.left.value() == 0.0 && voice.right.value() == 0.0)
            voice.centre.snapToTarget(); // a voice that joins begins where it belongs
        voice.lfo.setShape (in.shape);
        voice.lfo.setRate (std::max (0.0, in.rateHz) * (1.0 + 0.07 * (v - 0.5 * (V - 1))));
        voice.random.setRate (std::max (0.05, in.rateHz * 0.8));
        voice.source = v % 2;
        const double p = (V > 1) ? (2.0 * v / (V - 1) - 1.0) * clamp01 (in.stereoSpread) : 0.0;
        const double angle = 0.25 * kPi * (p + 1.0);
        voice.left.setTarget (norm * std::cos (angle));
        voice.right.setTarget (norm * std::sin (angle));
        voice.share.setTarget (1.0 / V);
        if (V != previousVoices)
            voice.lfo.setPhase ((double) v / V); // keep the phases evenly spread
        if (V != previousVoices || newShape)
            voice.lfo.jump();
    }
    depthSmoothed.setTarget (std::clamp (in.depthMs, 0.0, 20.0) * 1.0e-3 * fs);
    feedbackSmoothed.setTarget (settings.feedback);
    // Modulation EQ: Linkwitz-Riley 4th-order split (LP and HP Butterworth squared: the bands sum to
    // an allpass, flat in magnitude), depth scaled below the crossover.
    crossover.setFrequency (in.crossoverHz, ! running);
    lowDepth.setTarget (clamp01 (in.lowDepth));
    randomness.setTarget (settings.randomness);
    if (running)
    {
        voicesRunning = std::max (voicesRunning, V);
        moving = (int) (0.4 * fs); // every smoother has landed by then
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
    crossover.next();
    lowL.push (splitLoL[1].process (crossover.low, splitLoL[0].process (crossover.low, wL)));
    lowR.push (splitLoR[1].process (crossover.low, splitLoR[0].process (crossover.low, wR)));
    lineL.push (splitHiL[1].process (crossover.high, splitHiL[0].process (crossover.high, wL)));
    lineR.push (splitHiR[1].process (crossover.high, splitHiR[0].process (crossover.high, wR)));

    const double depth = depthSmoothed.next(), low = lowDepth.next();
    const double rho = randomness.next();
    double l = 0.0, r = 0.0, average = 0.0;
    for (int v = 0; v < voicesRunning; ++v)
    {
        auto& voice = voices[(std::size_t) v];
        const double m = (1.0 - rho) * voice.lfo.next() + rho * voice.random.next();
        const double centre = voice.centre.next();
        const double tau = centre + depth * m, tauLow = centre + low * depth * m;
        const double y = (voice.source == 0 ? lineL : lineR).readHermite (std::max (1.0, tau))
                         + (voice.source == 0 ? lowL : lowR).readHermite (std::max (1.0, tauLow));
        l += voice.left.next() * y;
        r += voice.right.next() * y;
        average += voice.share.next() * y; // the shares add up to 1 at every moment
    }
    if (moving > 0 && --moving == 0)
        settle();
    outL = l;
    outR = r;
    fbSignal = average;
}

} // namespace zygote::reverb
