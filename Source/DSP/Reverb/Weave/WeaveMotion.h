#pragma once

#include "DSP/Core/Smoothing.h"
#include "DSP/Modulation/Lfo.h"
#include "DSP/Reverb/Weave/WeaveTables.h"

#include <array>
#include <cstdint>
#include <vector>

namespace zygote::reverb
{
struct VectorKernels;

namespace weave
{
/** Movement of the woven tail (docs/WEAVE_THEORY.md section 5): a chain of stages after the tail, each a turn of the
    stereo plane by 45 degrees and two delays that move slowly against each other, one per channel.

    At any moment every stage keeps the energy of the two channels together (it is a unitary matrix at each frequency),
    so the movement costs the tail nothing of its evenness: the level of a held note stays put and its sound wanders
    between the ears, every frequency on a way of its own, like the polarisation of light in a fibre. The delays move
    in opposite directions, so the pitch does not wobble as a whole. Motion turns the plane slowly before and after.

    The chain takes `lead` samples; it is fed that much ahead, so the tail stays where it is. Without depth it gives
    back what it gets, so it can start and stop unnoticed. */
class Motion
{
public:
    static constexpr int kStep = 32;      // samples between two values of the slow courses
    static constexpr int kMaxStages = 7;
    static constexpr int kTaps = 16;

    void prepare (double sampleRate);
    void reset (std::uint64_t seed) noexcept;

    /** 3, 5 or 7. */
    void setStages (int n) noexcept;
    /** `depthSamples`: as for the ring network of v0.6, whose held tones move as much. */
    void setDelays (double depthSamples, double rateHz, bool now) noexcept;
    void setTurn (double depth01, double rateHz, bool now) noexcept;
    void hold (bool shouldHold) noexcept { held = shouldHold; }

    [[nodiscard]] int lead() const noexcept { return leadSamples; }
    /** Samples the chain has to hear before its output is right. */
    [[nodiscard]] int memory() const noexcept { return leadSamples + kTaps * kMaxStages; }
    /** For the coming step: does the chain run, does the plane turn? */
    [[nodiscard]] bool delays() const noexcept { return chainOn; }
    [[nodiscard]] bool turns() const noexcept { return turnOn; }

    /** Next values of the slow courses. True: the chain starts with this step and has to be fed memory() samples first. */
    bool step() noexcept;
    /** n samples from sample `place` of the step on, in place. */
    void process (Complex* x, int place, int n) noexcept;
    /** The same through the chain alone, as it stood at the beginning of the step (to fill it; n <= kStep). */
    void fill (Complex* x, int n) noexcept;

private:
    struct Stage
    {
        std::vector<float> line[2];
        double from = 0.0, to = 0.0; // half the difference of the delays, at the ends of the step
    };
    void run (Complex* x, int place, int n, bool still) noexcept;
    void aim() noexcept; // the depth for the stages at work
    [[nodiscard]] float read (const std::vector<float>& line, int at, double delay) const noexcept;

    double fs = 48000.0;
    int leadSamples = 210, mask = 255, write = 0, stages = 5, stagesNow = 5;
    std::array<Stage, kMaxStages> stage;
    std::array<Lfo, kMaxStages> lfo;
    std::array<double, kMaxStages> spread {};
    std::vector<float> table;
    CriticalSmoother delayRate, turnRate; // per step
    SoftSmoother depth, turn;          // per step
    double asked = 0.0;                // depth, samples, as set
    double phase[2] {}, angle[2][2] {}; // of the turns before and after the chain; angles at the ends of the step
    bool chainOn = false, turnOn = false, held = false;
};
} // namespace weave
} // namespace zygote::reverb
