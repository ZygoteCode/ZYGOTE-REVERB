#include "DSP/Modulation/FlangerEngine.h"

namespace zygote::reverb
{
void FlangerEngine::prepare (double sampleRate)
{
    fs = sampleRate;
    for (int c = 0; c < 2; ++c)
    {
        line[c].prepare ((int) std::ceil (0.025 * fs) + 8);
        lfo[c].prepare (fs);
    }
    for (OnePoleSmoother* s : { &manual, &depth, &feedback, &mix })
        s->setTimeConstant (0.030, fs);
    setSettings (settings);
    reset();
}

void FlangerEngine::reset() noexcept
{
    for (int c = 0; c < 2; ++c)
    {
        line[c].reset();
        fbState[c] = 0.0;
    }
    lfo[0].reset (0.0);
    lfo[1].reset (settings.stereoPhase);
    for (OnePoleSmoother* s : { &manual, &depth, &feedback, &mix })
        s->snapToTarget();
}

void FlangerEngine::setSettings (const FlangerSettings& in) noexcept
{
    const double previousPhase = settings.stereoPhase;
    settings = in;
    for (int c = 0; c < 2; ++c)
    {
        lfo[c].setShape (in.shape);
        lfo[c].setRate (std::clamp (in.rateHz, 0.0, 20.0));
    }
    if (in.stereoPhase != previousPhase)
        lfo[1].setPhase (lfo[0].getPhase() + in.stereoPhase);
    manual.setTarget (std::clamp (in.manualMs, 0.1, 10.0) * 1.0e-3 * fs);
    depth.setTarget (clamp01 (in.depth));
    feedback.setTarget (std::clamp (in.feedback, -0.95, 0.95));
    mix.setTarget (std::clamp (in.mix, -1.0, 1.0));
}

double FlangerEngine::processChannel (int c, double x, double lfoValue) noexcept
{
    const double d0 = manual.value();
    const double tau = std::max (1.0, d0 * (1.0 + depth.value() * lfoValue));
    // Feedback from the swept path into the delay line.
    line[c].push (x + feedback.value() * fbState[c]);
    const double swept = line[c].readHermite (tau);
    fbState[c] = swept;
    const double reference = (settings.mode == FlangerMode::ThroughZero) ? line[c].readHermite (std::max (1.0, d0)) : x;
    return reference + mix.value() * swept;
}

void FlangerEngine::process (double inL, double inR, double& outL, double& outR) noexcept
{
    manual.next();
    depth.next();
    feedback.next();
    mix.next();
    outL = processChannel (0, inL, lfo[0].next());
    outR = processChannel (1, inR, lfo[1].next());
}

} // namespace zygote::reverb
