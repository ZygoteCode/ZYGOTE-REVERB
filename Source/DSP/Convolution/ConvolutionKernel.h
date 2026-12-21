#pragma once

#include <array>
#include <complex>
#include <memory>
#include <vector>

namespace zygote::reverb
{
/** Partition plan of the convolution engine (docs/CONVOLUTION_ENGINE.md section 3).

        head        direct-form FIR, taps [0, 64)
        segment 0   B = 64,    taps [64, 1024)      15 partitions, computed at its block boundary
        segment 1   B = 512,   taps [1024, 8192)    14 partitions, work spread over its block
        segment 2   B = 4096,  taps [8192, 2 L)     work spread over its block
        segment 3   B = L,     taps [2 L, N)        work spread over its block, FFTs in slices
                    L = 8192 up to 50 kHz, 16384 up to 100 kHz, 32768 above; N <= 10 s

    A segment of block B whose taps start at D >= B produces each output block from input that is
    already available, so the engine has zero latency. With D = 2B (segments 1 to 3) the block is
    known one full block period before it is needed, so its work is spread evenly over that period
    instead of landing in one callback (no CPU spikes from long IRs). Segment 3 (v0.4) keeps the
    number of partitions of a 10 s IR between 57 and 71 at every rate; with segments 0 to 2 alone
    it grew to 467 at 192 kHz. */
struct ConvolutionPlan
{
    static constexpr int kHeadTaps = 64;
    static constexpr int kNumSegments = 4;
    static constexpr bool kSpread[kNumSegments] = { false, true, true, true };
    static constexpr double kMaxIrSeconds = 10.0;
    static constexpr int kMaxIrSamples = 1 << 21; // absolute cap: 2 097 152 taps (10.9 s at 192 kHz)
    static constexpr int kMaxBlock = 32768;

    std::array<int, kNumSegments> block { 64, 512, 4096, 8192 };
    std::array<int, kNumSegments> offset { 64, 1024, 8192, 16384 };

    [[nodiscard]] bool operator== (const ConvolutionPlan&) const = default;

    /** The plan used at a sample rate. */
    static ConvolutionPlan forRate (double sampleRate) noexcept;
    /** Longest IR at a sample rate: 10 s, within the absolute cap. */
    static int maxIrSamples (double sampleRate) noexcept;

    /** First tap after segment s (the last one runs to the end of the IR). */
    [[nodiscard]] int end (int segment) const noexcept { return segment < kNumSegments - 1 ? offset[(std::size_t) segment + 1] : kMaxIrSamples; }
    /** Number of partitions of segment s for an IR of `length` taps. */
    [[nodiscard]] int partitions (int segment, int length) const noexcept;
};

/** A prepared impulse response: per path (input -> output), the head taps and the partition
    spectra of every segment. Immutable once built; built off the audio thread (allocates), handed
    to the engine as a const pointer. */
struct ConvolutionKernel
{
    struct Path
    {
        int input = 0, output = 0;
        std::vector<float> headReversed;                                     // taps kHeadTaps - 1 .. 0
        std::array<std::vector<std::complex<float>>, ConvolutionPlan::kNumSegments> spectra; // P_s * (B_s + 1)
    };

    ConvolutionPlan plan;     // the engine only runs kernels built for its own plan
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

/** Builds a kernel from IR channels already at the processing sample rate. Longer IRs are
    truncated to `maxLength` taps (10 s at `sampleRate` when 0). Returns nullptr for an empty IR.
    Not real-time (allocates, FFTs). */
std::unique_ptr<ConvolutionKernel> buildConvolutionKernel (const std::vector<std::vector<float>>& channels,
                                                          TrueStereoOrder order = TrueStereoOrder::LL_LR_RL_RR,
                                                          double sampleRate = 48000.0, int maxLength = 0);

} // namespace zygote::reverb
