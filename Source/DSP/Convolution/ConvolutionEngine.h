#pragma once

#include "DSP/Convolution/ConvolutionKernel.h"
#include "DSP/Core/Fft.h"

#include <array>
#include <atomic>
#include <complex>
#include <vector>

namespace zygote::reverb
{
/** Zero-latency, non-uniformly partitioned convolution, evaluated sample by sample
    (docs/CONVOLUTION_ENGINE.md). Two inputs, two outputs, 2 or 4 paths per kernel (stereo or true
    stereo). Uniformly partitioned overlap-save per segment with a frequency-domain delay line:

        X_j       = FFT_2B(last 2B input samples)                           at each boundary
        Y         = IFFT_2B( sum_k X_{j-k} . H_k )  ->  last B samples      = output of the segment

    The input side (histories and frequency-domain delay lines) does not depend on the kernel, so
    a new kernel can be installed seamlessly: it runs in a second slot until all its segments hold
    valid blocks (at most two periods of the largest segment), then a 50 ms equal-gain crossfade
    replaces the old one — no click, no gap in the tail of the new response. Without a kernel the
    engine is idle (no work); a kernel installed then starts from a cleared input state, exact from
    that sample on, with a 50 ms fade-in if input was already flowing.

    Real-time contract: all buffers are allocated in prepare(); process(), setKernel() and reset()
    never allocate, and reset() costs O(64k samples), not O(FDL size): frequency-domain entries
    older than the reset are masked by a per-segment validity count instead of being cleared.
    Output does not depend on the host block size (boundaries follow a sample counter).
    Kernels are owned by the caller; isInUse() tells when an old one may be freed. */
class ConvolutionEngine
{
public:
    /** Allocates for IRs up to 10 s at `sampleRate`; drops any installed kernel (kernels are
        built for one rate). */
    void prepare (double sampleRate);
    /** Clears the signal state. A kernel switch in progress completes at once (the newest kernel
        stays installed). */
    void reset() noexcept;

    /** Installs a kernel (nullptr removes it, fading to silence). Before any input has arrived
        since reset() the kernel is installed at once (exact output from the first sample);
        afterwards it warms up in the second slot and crossfades in. Audio thread only. */
    void setKernel (const ConvolutionKernel* kernel) noexcept;
    [[nodiscard]] const ConvolutionKernel* getKernel() const noexcept;
    /** Any thread: true while either slot still references `kernel`. */
    [[nodiscard]] bool isInUse (const ConvolutionKernel* kernel) const noexcept;
    [[nodiscard]] bool isSwitching() const noexcept { return incoming >= 0; }
    /** Longest IR this engine runs in full (10 s at the prepared rate); longer kernels are cut. */
    [[nodiscard]] int maxIrSamples() const noexcept { return maxLength; }

    void process (double inL, double inR, double& outL, double& outR) noexcept;

private:
    static constexpr int kSegments = ConvolutionPlan::kNumSegments;
    static constexpr int kHistory = 16384; // >= 2 x largest block
    static constexpr int kHead = ConvolutionPlan::kHeadTaps;

    struct SharedSegment
    {
        int block = 0, capacity = 0;
        RealFft<float> fft;
        std::vector<float> frame;                                   // 2B
        std::array<std::vector<std::complex<float>>, 2> fdl;       // per input: capacity * (B + 1)
        int fdlHead = 0;
        int counter = 0;
        int valid = 0; // FDL entries written since the last reset (older ones read as zero)
    };

    struct SlotSegment
    {
        std::array<std::vector<std::complex<float>>, 2> acc;       // per output: B + 1
        std::array<std::vector<float>, 2> current, pending;         // per output: B
        int jobItem = 0, jobItems = 0;
        bool jobActive = false;
        int boundaries = 0;
    };

    struct Slot
    {
        const ConvolutionKernel* kernel = nullptr;
        std::array<SlotSegment, kSegments> seg;
    };

    void clearSlot (Slot& slot) noexcept;
    void resetState() noexcept;
    [[nodiscard]] bool isWarm (const Slot& slot) const noexcept;
    void slotOutput (const Slot& slot, double& outL, double& outR) const noexcept;
    void macItem (Slot& slot, int s, int item) noexcept;
    void finishBlock (Slot& slot, int s, std::array<std::vector<float>, 2>& destination) noexcept;
    void boundary (int s) noexcept;

    std::array<SharedSegment, kSegments> shared;
    std::array<std::vector<float>, 2> history;
    int historyPos = 0;
    std::array<std::array<float, 2 * kHead>, 2> head {};
    int headPos = 0;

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
