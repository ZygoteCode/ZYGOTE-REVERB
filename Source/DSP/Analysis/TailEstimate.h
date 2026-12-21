#pragma once

namespace zygote::reverb
{
/** Longest reverberation time of the late network over frequency (seconds), from the parameter
    values (index order of params::specs()): the three-band decay times the decay EQ, for the slope
    that is heard longest. Slightly on the long side (the decay EQ may overshoot by 10 % between two
    of its centres). Ignores freeze. */
[[nodiscard]] double longestDecaySeconds (const float* values) noexcept;

/** Time until the output falls 60 dB below its level after the input stops, from the parameter
    values. Infinite while a freeze holds a tail for ever. `convolutionTailS` is the convolution
    node's own tail (IR length, or the hybrid tail), used when that node is on.

    Nodes can feed each other. Two exponential decays in cascade need at most the longer time plus
    half of the shorter one to fall 60 dB below their peak (equal times: 1.48 T), so the estimate is
    the longest node tail plus half of the others. It never allocates and costs a few microseconds. */
[[nodiscard]] double estimateTailSeconds (const float* values, double tempoBpm, double convolutionTailS) noexcept;

/** Upper limit of the estimate while nothing is frozen. */
inline constexpr double kMaxTailSeconds = 120.0;

} // namespace zygote::reverb
