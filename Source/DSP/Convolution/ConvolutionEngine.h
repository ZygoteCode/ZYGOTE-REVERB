#pragma once

#include "DSP/Convolution/ConvolutionKernel.h"
#include "DSP/Core/Fft.h"

#include <array>
#include <atomic>
#include <complex>
#include <vector>

namespace zygote::reverb
{
struct VectorKernels;

/** Zero-latency, non-uniformly partitioned convolution (docs/CONVOLUTION_ENGINE.md). Two inputs, two
    outputs, 2 or 4 paths per kernel (stereo or true stereo). Uniformly partitioned overlap-save per
    segment with a frequency-domain delay line:

        X_j       = FFT_2B(last 2B input samples)                           at each boundary
        Y         = IFFT_2B( sum_k X_{j-k} . H_k )  ->  last B samples      = output of the segment

    The input side (histories and frequency-domain delay lines) does not depend on the kernel, so
    a new kernel can be installed seamlessly: it runs in a second slot until all its segments hold
    valid blocks (at most two periods of the largest segment it uses), then a 50 ms equal-gain
    crossfade replaces the old one — no click, no gap in the tail of the new response. Without a
    kernel the engine is idle (no work); a kernel installed then starts from a cleared input state,
    exact from that sample on, with a 50 ms fade-in if input was already flowing.

    Load: all work happens at ticks of 64 samples. A block of the spread segments has T ticks: its
    two input FFTs take S = max(1, T / 16) ticks each, the multiply-accumulate work is spread over
    the following T - 4 S, the two output IFFTs take the last 2 S. Transforms are done in slices
    (SlicedRealFft), so no tick computes a whole large FFT.

    Real-time contract: all buffers are allocated in prepare(); process(), setKernel() and reset()
    never allocate, and reset() clears histories and blocks, not the frequency-domain delay lines:
    entries older than the reset are masked by a per-segment validity count. Output does not depend
    on the host block size (ticks follow a sample counter). Kernels are owned by the caller;
    isInUse() tells when an old one may be freed. */
class ConvolutionEngine
{
public:
    /** Allocates for IRs up to 10 s at `sampleRate`; drops any installed kernel (kernels are
        built for one rate). */
    void prepare (double sampleRate);
    /** Clears the signal state. A kernel switch in progress completes at once (the newest kernel
        stays installed). */
    void reset (bool clearMemory = true) noexcept;
    /** f(pointer, bytes) for the memory reset() clears, so that it can be done in slices before
        reset (false). */
    template <typename F>
    void forEachBuffer (F&& f) noexcept
    {
        for (auto& h : history)
            f ((void*) h.data(), h.size() * sizeof (float));
        for (auto& slot : slots)
            for (auto& seg : slot.seg)
                for (auto* pair : { &seg.current, &seg.pending })
                    for (auto& v : *pair)
                        f ((void*) v.data(), v.size() * sizeof (float));
    }

    /** Installs a kernel (nullptr removes it, fading to silence). Before any input has arrived
        since reset() the kernel is installed at once (exact output from the first sample);
        afterwards it warms up in the second slot and crossfades in. A kernel built for the
        partition plan of another sample rate is ignored. Audio thread only. */
    void setKernel (const ConvolutionKernel* kernel) noexcept;
    [[nodiscard]] const ConvolutionKernel* getKernel() const noexcept;
    /** Any thread: true while either slot still references `kernel`. */
    [[nodiscard]] bool isInUse (const ConvolutionKernel* kernel) const noexcept;
    [[nodiscard]] bool isSwitching() const noexcept { return incoming >= 0; }
    /** True during the audible part of a switch: a kernel installed now would cut it off. */
    [[nodiscard]] bool isCrossfading() const noexcept { return incoming >= 0 && fading; }
    /** Longest IR this engine runs in full (10 s at the prepared rate); longer kernels are cut. */
    [[nodiscard]] int maxIrSamples() const noexcept { return maxLength; }
    [[nodiscard]] const ConvolutionPlan& getPlan() const noexcept { return plan; }

    void process (const double* inL, const double* inR, double* outL, double* outR, int numSamples) noexcept;
    void process (double inL, double inR, double& outL, double& outR) noexcept { process (&inL, &inR, &outL, &outR, 1); }

private:
    static constexpr int kSegments = ConvolutionPlan::kNumSegments;
    static constexpr int kHead = ConvolutionPlan::kHeadTaps;
    static constexpr int kTick = 64;
    static constexpr int kBinsPerItem = 1024; // slice of the spectra per multiply-accumulate item (cache friendly)

    struct SharedSegment
    {
        int block = 0, ticks = 0, capacity = 0;
        RealFft<float> fft;
        SlicedRealFft forward;                                      // spread segments
        std::array<std::vector<std::complex<float>>, 2> fdl;       // per input: capacity * (B + 1)
        int fdlHead = 0;
        int tick = 0;       // position in the block, in ticks
        int valid = 0;      // FDL entries written since the last reset (older ones read as zero)
        int windowEnd = 0;  // history position of the last boundary
        bool fed = false;   // spread segments: a boundary has passed since the reset

        [[nodiscard]] int slice() const noexcept { return ticks < 32 ? 1 : ticks / 16; } // S
    };

    struct SlotSegment
    {
        std::array<std::vector<std::complex<float>>, 2> acc;       // per output: B + 1
        std::array<std::vector<float>, 2> current, pending;         // per output: B
        SlicedRealFft inverse;
        int jobItem = 0, jobItems = 0;
        bool jobActive = false;
        int boundaries = 0;
    };

    struct Slot
    {
        const ConvolutionKernel* kernel = nullptr;
        std::array<SlotSegment, kSegments> seg;
    };

    void clearSlot (Slot& slot, bool clearMemory = true) noexcept;
    void resetState (bool clearMemory = true) noexcept;
    [[nodiscard]] bool isWarm (const Slot& slot) const noexcept;
    void slotOutput (const Slot& slot, double* outL, double* outR, int n) const noexcept;
    [[nodiscard]] int partitionsOf (const Slot& slot, int s) const noexcept;
    void multiplyAdd (Slot& slot, int s, int partition, int path, int firstBin, int bins) noexcept;
    void runItems (Slot& slot, int s, int until) noexcept;
    void tick() noexcept;
    void shortSegment() noexcept;
    void boundary (int s) noexcept;
    void spreadWork (int s) noexcept;

    ConvolutionPlan plan;
    const VectorKernels* kernels = nullptr;
    std::array<SharedSegment, kSegments> shared;
    std::array<std::vector<float>, 2> history;
    int historyMask = 0, historyPos = 0;
    std::array<std::array<float, kHead + kTick>, 2> line {}; // last kHead - 1 samples, then those of the tick
    int tickPos = 0;
    std::vector<float> frame; // of the shortest segment

    std::array<Slot, 2> slots;
    int active = 0, incoming = -1;
    int maxLength = 0;
    double fade = 1.0, fadeStep = 0.0;
    double startGain = 1.0; // fade-in of a kernel installed while input was flowing
    bool fading = false;
    bool inputSeen = false; // any non-zero input since reset(): kernel changes must then crossfade
    std::atomic<const ConvolutionKernel*> slotKernel[2] { nullptr, nullptr };
};

} // namespace zygote::reverb
