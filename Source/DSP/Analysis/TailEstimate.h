#pragma once

namespace zygote::reverb
{
/** Longest reverberation time of the late network over frequency (seconds), from the parameter
    values (index order of params::specs()): the three-band decay times the decay EQ, for the slope
    that is heard longest. Slightly on the long side (the decay EQ may overshoot by 10 % between two
    of its centres). Ignores freeze. */
[[nodiscard]] double longestDecaySeconds (const float* values) noexcept;

/** Loop gains of the delay and the ping-pong at the frequency that rings longest, their feedback EQ
    included, when somebody (the engine) knows them already; negative: not known. */
struct FeedbackGains
{
    double delay = -1.0, pingPong = -1.0;
};

/** Time until the output falls 60 dB below its level after the input stops, from the parameter
    values. Infinite while a freeze holds a tail for ever. `convolutionTailS` is the convolution
    node's own tail (IR length, or the hybrid tail), used when that node is on.

    Nodes can feed each other. Two exponential decays in cascade need at most the longer time plus
    half of the shorter one to fall 60 dB below their peak (equal times: 1.48 T), so the estimate is
    the longest node tail plus half of the others. It never allocates and costs a few microseconds.
    Loops between nodes: loopTailSeconds(). */
[[nodiscard]] double estimateTailSeconds (const float* values, double tempoBpm, double convolutionTailS, FeedbackGains known = {}) noexcept;

/** v0.5: longest time a sound can be on its way through the graph, once along every node that is heard,
    before it comes out: with loops between nodes the output can be silent for that long and still
    have something to play. */
[[nodiscard]] double longestTransitSeconds (const float* values, double tempoBpm, double convolutionTailS) noexcept;

/** v0.5: the same estimate when nodes feed each other: every lap of the loop takes `lapS` at most and
    loses what the small-gain bound leaves. Through the reverb a quarter of that bound counts: it is set
    by the shortest delay line, and signals gain far less (15 % of it measured at most). */
[[nodiscard]] double loopTailSeconds (double tailS, double lapS, double gainBound, bool throughReverb) noexcept;

/** Upper limit of the estimate while nothing is frozen. */
inline constexpr double kMaxTailSeconds = 120.0;

} // namespace zygote::reverb
