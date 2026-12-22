#include "DSP/Modulation/FlangerEngine.h"

namespace zygote::reverb
{
void FlangerEngine::prepare (double sampleRate)
{
    fs = sampleRate;
    for (int c = 0; c < 2; ++c)
    {
        line[c].prepare ((int) std::ceil (0.025 * fs) + 8);
        high[c].prepare ((int) std::ceil (0.025 * fs) + 8);
        lfo[c].prepare (fs);
    }
    manual.setTimeConstant (0.012, fs); // 90 % in about 47 ms, as the 30 ms exponential, but smooth at both ends
    for (OnePoleSmoother* s : { &depth, &feedback, &mix, &throughZero, &lowDepth })
        s->setTimeConstant (0.030, fs);
    lagW = 1.0 / (0.025 * fs); // critically damped hand-over (as quick as the former 50 ms exponential)
    lagDecay = std::exp (-lagW);
    splitStep = 1.0 / (0.010 * fs);
    configured = false;
    setSettings (requested);
    reset();
}

void FlangerEngine::reset() noexcept
{
    for (int c = 0; c < 2; ++c)
    {
        line[c].reset();
        high[c].reset();
        fbHigh[c] = 0.0;
        for (int k = 0; k < 2; ++k)
        {
            splitLo[c][k].reset();
            splitHi[c][k].reset();
        }
        fbState[c] = 0.0;
    }
    lfo[0].reset (0.0);
    lfo[1].reset (settings.stereoPhase);
    manual.snapToTarget();
    for (OnePoleSmoother* s : { &depth, &feedback, &mix, &throughZero, &lowDepth })
        s->snapToTarget();
    lag[0] = lag[1] = lagSpeed[0] = lagSpeed[1] = 0.0;
    sweepBefore[0] = sweep[0];
    sweepBefore[1] = sweep[1];
    settleSpeed[0] = settleSpeed[1] = false;
    running = rejoin = false;
    splitting = lowDepth.value() != 1.0; // after a reset everything starts at once
    splitFade = 1.0;
}

void FlangerEngine::setSettings (const FlangerSettings& in) noexcept
{
    if (configured && in == requested)
        return;
    const bool newSweep = ! configured || in.shape != requested.shape || in.stereoPhase != requested.stereoPhase;
    configured = true;
    requested = settings = in;
    for (int c = 0; c < 2; ++c)
    {
        lfo[c].setShape (in.shape);
        lfo[c].setRate (std::clamp (in.rateHz, 0.0, 20.0));
    }
    if (newSweep)
    {
        lfo[1].setPhase (lfo[0].getPhase() + in.stereoPhase);
        lfo[0].jump();
        lfo[1].jump();
        rejoin = running;
    }
    throughZero.setTarget (in.mode == FlangerMode::ThroughZero ? 1.0 : 0.0);
    manual.setTarget (std::clamp (in.manualMs, 0.1, 10.0) * 1.0e-3 * fs);
    depth.setTarget (clamp01 (in.depth));
    feedback.setTarget (std::clamp (in.feedback, -0.95, 0.95));
    mix.setTarget (std::clamp (in.mix, -1.0, 1.0));
    splitLp = svfLowPass (std::clamp (in.crossoverHz, 20.0, 0.45 * fs), 0.70710678118654752440, fs);
    splitHp = svfHighPass (std::clamp (in.crossoverHz, 20.0, 0.45 * fs), 0.70710678118654752440, fs);
    lowDepth.setTarget (in.lowDepth >= 0.999 ? 1.0 : clamp01 (in.lowDepth));
}

double FlangerEngine::processChannel (int c, double x, double lfoValue) noexcept
{
    const double previous = sweep[c], velocity = previous - sweepBefore[c];
    sweepBefore[c] = previous;
    if (rejoin)
    {
        // The sweep goes on from where it is at the speed it had; the speed the new LFO wants is only
        // known one sample later, and then becomes the speed of the lag (v0.5: no corner).
        lag[c] = previous + velocity - lfoValue;
        lagSpeed[c] = 0.0;
        oldVelocity[c] = velocity;
        rejoinLfo[c] = lfoValue;
        settleSpeed[c] = true;
    }
    else if (settleSpeed[c])
    {
        settleSpeed[c] = false;
        lagSpeed[c] = oldVelocity[c] - (lfoValue - rejoinLfo[c]);
        lag[c] += lagSpeed[c];
    }
    else if (lag[c] != 0.0 || lagSpeed[c] != 0.0)
    {
        const double e = lag[c], v = lagSpeed[c];
        lag[c] = (e + (v + lagW * e)) * lagDecay;
        lagSpeed[c] = (v - lagW * (v + lagW * e)) * lagDecay;
        if (std::abs (lag[c]) < 1.0e-7 && std::abs (lagSpeed[c]) < 1.0e-9)
            lag[c] = lagSpeed[c] = 0.0;
    }
    sweep[c] = lfoValue + lag[c];
    const double d0 = manual.value();
    const double tau = std::max (1.0, d0 * (1.0 + depth.value() * sweep[c]));
    const double d0r = std::max (1.0, d0), zero = throughZero.value();
    // Full-band flanger: feedback from the swept path into the delay line. The reference is the input
    // itself, or for through-zero flanging the input delayed by D0.
    line[c].push (x + feedback.value() * fbState[c]);
    const double swept = line[c].readHermite (tau);
    fbState[c] = swept;
    const double reference = zero > 0.0 ? x + zero * (line[c].readHermite (d0r) - x) : x;
    const double full = reference + mix.value() * swept;
    const double low = lowDepth.value();
    if (low == 1.0)
        return full; // exactly the classic comb
    // Modulation EQ: the band below the crossover passes unflanged, the band above it is flanged on
    // its own (same delays and feedback); blended with the full-band flanger by the low depth. A
    // band split inside one comb would rotate the delayed path's phase and move the notches.
    const double lo = splitLo[c][1].process (splitLp, splitLo[c][0].process (splitLp, x));
    const double hi = splitHi[c][1].process (splitHp, splitHi[c][0].process (splitHp, x));
    high[c].push (smoothStep (splitFade) * (hi + feedback.value() * fbHigh[c]));
    const double sweptHigh = high[c].readHermite (tau);
    fbHigh[c] = sweptHigh;
    const double referenceHigh = zero > 0.0 ? hi + zero * (high[c].readHermite (d0r) - hi) : hi;
    const double split = lo + referenceHigh + mix.value() * sweptHigh;
    return low * full + (1.0 - low) * split;
}

void FlangerEngine::process (double inL, double inR, double& outL, double& outR) noexcept
{
    running = true;
    manual.next();
    depth.next();
    feedback.next();
    mix.next();
    throughZero.next();
    lowDepth.next();
    const bool split = lowDepth.value() != 1.0;
    if (split && ! splitting) // it was idle: start from silence, at no weight
    {
        splitFade = 0.0;
        for (int c = 0; c < 2; ++c)
        {
            high[c].reset();
            fbHigh[c] = 0.0;
            for (int k = 0; k < 2; ++k)
            {
                splitLo[c][k].reset();
                splitHi[c][k].reset();
            }
        }
    }
    splitting = split;
    splitFade = std::min (1.0, splitFade + splitStep);
    outL = processChannel (0, inL, lfo[0].next());
    outR = processChannel (1, inR, lfo[1].next());
    rejoin = false;
}

} // namespace zygote::reverb
