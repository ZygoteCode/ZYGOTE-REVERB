#include "DSP/Modulation/ChorusEngine.h"

namespace zygote::reverb
{
int ChorusEngine::voicesIn (int bank) const noexcept
{
    if (settings.classic != (bank == Classic))
        return 0;
    return bank == Classic ? 2 * settings.voices : settings.voices;
}

double ChorusEngine::phaseOf (int bank, int v) const noexcept
{
    const int V = std::max (settings.voices, 1);
    return bank == Classic ? (double) (v / 2) / V + (v % 2) * settings.stereoPhase : (double) v / V;
}

void ChorusEngine::prepare (double sampleRate)
{
    fs = sampleRate;
    lineL.prepare ((int) std::ceil (0.080 * fs) + 8);
    lineR.prepare ((int) std::ceil (0.080 * fs) + 8);
    lowL.prepare ((int) std::ceil (0.080 * fs) + 8);
    lowR.prepare ((int) std::ceil (0.080 * fs) + 8);
    fullL.prepare ((int) std::ceil (0.080 * fs) + 8);
    fullR.prepare ((int) std::ceil (0.080 * fs) + 8);
    Random seeds (0xC0405u);
    for (auto& v : voices)
    {
        v.lfo.prepare (fs);
        v.random.prepare (fs);
        v.random.setShape (LfoShape::SmoothRandom);
        v.random.setSeed (seeds.nextUInt());
    }
    for (SoftSmoother* s : { &depthSmoothed, &feedbackSmoothed, &lowDepth, &randomness, &pure })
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
    for (int b = 0; b < kBanks; ++b)
        atWork[(std::size_t) b] = voicesIn (b);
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
    fullL.reset();
    fullR.reset();
    for (SvfState* st : { &splitLoL[0], &splitLoL[1], &splitLoR[0], &splitLoR[1], &splitHiL[0], &splitHiL[1], &splitHiR[0], &splitHiR[1] })
        st->reset();
    crossover.snap();
    fbSignal = 0.0;
    for (int b = 0; b < kBanks; ++b)
        for (int v = 0; v < kMaxVoices; ++v)
        {
            auto& voice = voices[(std::size_t) (b * kMaxVoices + v)];
            voice.lfo.reset (phaseOf (b, v));
            voice.random.reset();
        }
    phasesWaiting = false;
    for (SoftSmoother* s : { &depthSmoothed, &feedbackSmoothed, &lowDepth, &randomness, &pure })
        s->snapToTarget();
    running = false;
    settle();
}

void ChorusEngine::setSettings (const ChorusSettings& in) noexcept
{
    if (configured && in == requested)
        return;
    const bool newShape = ! configured || in.shape != requested.shape;
    const bool newMode = ! configured || in.classic != requested.classic;
    const bool newPhase = newMode || in.stereoPhase != requested.stereoPhase;
    const int previousVoices = settings.voices;
    configured = true;
    requested = settings = in;
    settings.voices = std::clamp (in.voices, 1, in.classic ? kMaxPerSide : kMaxVoices);
    settings.feedback = std::clamp (in.feedback, -0.7, 0.7);
    settings.randomness = clamp01 (in.randomness);
    const int V = settings.voices;
    const double maxCentreMs = 70.0 - std::max (in.depthMs, 0.0), norm = 1.0 / std::sqrt ((double) V), spread = clamp01 (in.stereoSpread);
    for (int b = 0; b < kBanks; ++b)
        for (int v = 0; v < kMaxVoices; ++v)
        {
            auto& voice = voices[(std::size_t) (b * kMaxVoices + v)];
            if (b == Classic)
                voice.lfo.setRate (std::max (0.0, in.rateHz)); // (all of them, or those that come back would be out of step)
            if (v >= voicesIn (b)) // fades out where it is
            {
                for (SoftSmoother* s : { &voice.left, &voice.right, &voice.share })
                    s->setTarget (0.0);
                continue;
            }
            const int place = b == Classic ? v / 2 : v;
            const double pos = (V > 1) ? (double) place / (V - 1) - 0.5 : 0.0;
            voice.centre.setTarget (std::clamp (in.delayMs + in.spreadMs * pos, 1.0, maxCentreMs) * 1.0e-3 * fs);
            if (voice.share.value() == 0.0 && voice.left.value() == 0.0 && voice.right.value() == 0.0) // a voice that joins
            {
                voice.centre.snapToTarget(); // begins where it belongs
                if (b == Classic)
                    voice.lfo.joinRate (v > 0 ? &voices[(std::size_t) kMaxVoices].lfo : nullptr);
            }
            voice.lfo.setShape (in.shape);
            if (b == Ensemble)
                voice.lfo.setRate (std::max (0.0, in.rateHz) * (1.0 + 0.07 * (v - 0.5 * (V - 1))));
            voice.random.setRate (std::max (0.05, in.rateHz * 0.8));
            voice.source = v % 2;
            if (b == Classic)
            {
                const double own = 0.5 * (1.0 + spread), other = 0.5 * (1.0 - spread);
                voice.left.setTarget (norm * (v % 2 == 0 ? own : other));
                voice.right.setTarget (norm * (v % 2 == 0 ? other : own));
                voice.share.setTarget (0.5 / V);
            }
            else
            {
                const double p = (V > 1) ? (2.0 * v / (V - 1) - 1.0) * spread : 0.0;
                const double angle = 0.25 * kPi * (p + 1.0);
                voice.left.setTarget (norm * std::cos (angle));
                voice.right.setTarget (norm * std::sin (angle));
                voice.share.setTarget (1.0 / V);
            }
            if (b == Classic && running) // they take their places together: takePlaces()
            {
                phasesWaiting = phasesWaiting || newPhase || V != previousVoices;
                continue;
            }
            if (V != previousVoices || newMode)
                voice.lfo.setPhase (phaseOf (b, v)); // keep the phases evenly spread
            if (V != previousVoices || newShape || newMode)
                voice.lfo.jump();
        }
    depthSmoothed.setTarget (std::clamp (in.depthMs, 0.0, 20.0) * 1.0e-3 * fs);
    feedbackSmoothed.setTarget (settings.feedback);
    // Modulation EQ: Linkwitz-Riley 4th-order split (LP and HP Butterworth squared: the bands sum to
    // an allpass, flat in magnitude), depth scaled below the crossover.
    crossover.setFrequency (in.crossoverHz, ! running);
    lowDepth.setTarget (clamp01 (in.lowDepth));
    pure.setTarget (in.lowDepth >= 0.999 ? 1.0 : 0.0);
    randomness.setTarget (settings.randomness);
    if (running)
    {
        for (int b = 0; b < kBanks; ++b)
            atWork[(std::size_t) b] = std::max (atWork[(std::size_t) b], voicesIn (b));
        moving = (int) (0.4 * fs); // every smoother has landed by then
    }
    else
    {
        settle();
    }
}

void ChorusEngine::takePlaces() noexcept
{
    // Classic voices keep step: their new places are counted from the first one, at a moment when all can take a new course.
    const int n = voicesIn (Classic);
    for (int v = 0; v < n; ++v)
        if (voices[(std::size_t) (kMaxVoices + v)].lfo.isChanging())
            return;
    const double first = n > 0 ? voices[kMaxVoices].lfo.getPhase() : 0.0;
    for (int v = 1; v < n; ++v)
        voices[(std::size_t) (kMaxVoices + v)].lfo.setPhase (first + phaseOf (Classic, v));
    phasesWaiting = false;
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

    fullL.push (wL);
    fullR.push (wR);

    const double depth = depthSmoothed.next(), low = lowDepth.next(), whole = pure.next();
    const double rho = randomness.next();
    if (phasesWaiting)
        takePlaces();
    double l = 0.0, r = 0.0, average = 0.0;
    for (int b = 0; b < kBanks; ++b)
        for (int v = 0; v < atWork[(std::size_t) b]; ++v)
        {
            auto& voice = voices[(std::size_t) (b * kMaxVoices + v)];
            const double m = (1.0 - rho) * voice.lfo.next() + rho * voice.random.next();
            const double centre = voice.centre.next();
            const double tau = centre + depth * m, tauLow = centre + low * depth * m;
            double y = 0.0;
            if (b == Ensemble || whole < 1.0)
                y = (voice.source == 0 ? lineL : lineR).readHermite (std::max (1.0, tau))
                    + (voice.source == 0 ? lowL : lowR).readHermite (std::max (1.0, tauLow));
            if (b == Classic && whole > 0.0)
                y += whole * ((voice.source == 0 ? fullL : fullR).readHermite (std::max (1.0, tau)) - y);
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
