#pragma once

#include <array>
#include <complex>
#include <memory>
#include <vector>

namespace zygote::reverb
{
/** Partition plan of the convolution engine (docs/CONVOLUTION_ENGINE.md section 3).

        head        direct-form FIR, taps [0, 64)
        segment 0   B = 64,   taps [64, 1024)    15 partitions, computed at its block boundary
        segment 1   B = 512,  taps [1024, 8192)  14 partitions, work spread over its block
        segment 2   B = 4096, taps [8192, N)     up to 126 partitions, work spread over its block

    A segment of block B whose taps start at D >= B produces each output block from input that is
    already available, so the engine has zero latency. With D = 2B (segments 1 and 2) the block is
    known one full block period before it is needed, so its multiply-accumulate work is spread
    evenly over that period instead of landing in one callback (no CPU spikes from long IRs). */
struct ConvolutionPlan
{
    static constexpr int kHeadTaps = 64;
    static constexpr int kNumSegments = 3;
    static constexpr int kBlock[kNumSegments] = { 64, 512, 4096 };
    static constexpr int kOffset[kNumSegments] = { 64, 1024, 8192 };
    static constexpr int kEnd[kNumSegments - 1] = { 1024, 8192 };
    static constexpr bool kSpread[kNumSegments] = { false, true, true };
    static constexpr int kMaxIrSamples = 1 << 19; // 524 288 taps: 10.9 s at 48 kHz, 2.7 s at 192 kHz

    /** Number of partitions of segment s for an IR of `length` taps. */
    static int partitions (int segment, int length) noexcept;
    /** Capacity needed for the longest IR. */
    static int maxPartitions (int segment) noexcept { return partitions (segment, kMaxIrSamples); }
};

/** A prepared impulse response: per path (input -> output), the head taps and the partition
    spectra of every segment. Immutable once built; built off the audio thread (allocates), handed
    to the engine as a const pointer. */
struct ConvolutionKernel
{
    struct Path
    {
        int input = 0, output = 0;
        std::vector<float> head;                                             // kHeadTaps taps
        std::array<std::vector<std::complex<float>>, ConvolutionPlan::kNumSegments> spectra; // P_s * (B_s + 1)
    };

    std::vector<Path> paths;  // 2 (mono or stereo IR) or 4 (true stereo)
    int length = 0;           // taps actually used
    std::array<int, ConvolutionPlan::kNumSegments> partitions {};
    bool trueStereo = false;
};

/** IR channel layouts accepted by buildKernel():
      1 channel  mono IR, applied to each input channel (L -> L, R -> R)
      2 channels stereo IR (L -> L with channel 0, R -> R with channel 1)
      4 channels true stereo: source-receiver paths in the order given by `order`
    A stereo IR is not a true-stereo IR: it has no cross paths (docs/CONVOLUTION_ENGINE.md). */
enum class TrueStereoOrder
{
    LL_LR_RL_RR, // left source to left/right mic, then right source to left/right mic
    LL_RL_LR_RR, // per receiver: left mic from left/right source, then right mic
};

/** Builds a kernel from IR channels already at the processing sample rate (longer IRs are
    truncated to ConvolutionPlan::kMaxIrSamples). Returns nullptr for an empty IR. */
std::unique_ptr<ConvolutionKernel> buildConvolutionKernel (const std::vector<std::vector<float>>& channels,
                                                          TrueStereoOrder order = TrueStereoOrder::LL_LR_RL_RR);

} // namespace zygote::reverb
