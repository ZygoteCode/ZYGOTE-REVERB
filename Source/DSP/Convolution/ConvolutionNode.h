#pragma once

#include "DSP/Convolution/ConvolutionEngine.h"
#include "DSP/Convolution/ConvolutionKernel.h"
#include "DSP/Convolution/IrTools.h"
#include "DSP/Core/DelayLine.h"
#include "DSP/Core/SlicedClear.h"
#include "DSP/Core/Smoothing.h"
#include "DSP/Eq/EqBand.h"
#include "DSP/Eq/GraphicEq.h"
#include "DSP/Filters/FadingBiquad.h"
#include "DSP/Reverb/Diffusion/AllpassDiffuser.h"
#include "DSP/Reverb/LateNetwork.h"

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

namespace zygote::reverb
{
enum class ConvolutionMode
{
    Convolution = 0, // the whole IR is convolved
    Hybrid = 1,      // IR early part (convolution) + matched algorithmic tail (FDN)
};

/** What the background builder needs to turn an IR into node data. Changing any of these
    rebuilds the kernel (off the audio thread); everything in ConvolutionSettings is real-time. */
struct ConvolutionBuildSpec
{
    ConvolutionMode mode = ConvolutionMode::Convolution;
    IrProcessOptions processing; // trim / start / length / reverse / normalise (targetRate is set by the builder)
    double splitS = 0.080;       // hybrid: IR -> tail transition time (40 .. 500 ms)
    TrueStereoOrder order = TrueStereoOrder::LL_LR_RL_RR;
    bool classic = false;        // hybrid: the tail and the hand-over of v0.3
    bool smooth = true;          // hybrid (v0.5): window from the matched tail, smoother tail onset; false = v0.4
    bool ring = true;            // hybrid (v0.6, with smooth): the tail is the ring network, as even as the noise of a room

    [[nodiscard]] bool operator== (const ConvolutionBuildSpec& o) const noexcept
    {
        const auto& a = processing;
        const auto& b = o.processing;
        return mode == o.mode && splitS == o.splitS && order == o.order && classic == o.classic && smooth == o.smooth && ring == o.ring
               && a.trimOnset == b.trimOnset && a.startMs == b.startMs
               && a.lengthFraction == b.lengthFraction && a.fadeOutMs == b.fadeOutMs && a.reverse == b.reverse
               && a.normalize == b.normalize && a.gainDb == b.gainDb;
    }
};

/** The algorithmic tail of the hybrid mode, matched offline to the IR (docs/CONVOLUTION_ENGINE.md
    section 8). Decay times from the T30 of the IR in ten octave bands (decay EQ of the network),
    levels from the energy the IR's early window leaves out in the same bands (ten-band equaliser),
    and a window that closes exactly as fast as the energy of the rendered tail builds up:
    w^2(t) = 1 - F(t) / F_exp(t). With `smooth` (v0.5) the window is the share of the IR's energy the
    matched tail does not yet carry, w^2(t) = 1 - E_tail(t) / E_IR(t) (5 ms means, monotone), solved
    together with the levels, and the tail's input diffuser is longer (no early hump). With `classic`
    as in v0.3: three bands (broadband gain + 250 Hz / 4 kHz shelves) and a 30 ms raised-cosine window. */
struct HybridTailMatch
{
    static constexpr int kBands = DecaySpec::kGraphicBands;

    bool classic = true;
    bool smooth = false;              // v0.5 hand-over (see above)
    bool ring = false;                // v0.6 network
    DecaySpec decay;
    double gain = 0.0;
    double lowShelfDb = 0.0, highShelfDb = 0.0;  // classic
    std::array<double, kBands> bandDb {};        // level of each octave (graphic EQ)
    double delayS = 0.0;              // input delay of the tail (its first output lands at split - fade)
    double splitS = 0.0, fadeS = 0.0;
    double matchErrorDb[3] {};        // residual energy error at 125 Hz / 1 kHz / 8 kHz (reported)

    /** Longest decay time over frequency (the octave factors included), seconds. */
    [[nodiscard]] double longestDecay() const noexcept
    {
        double scale = 1.0;
        for (double s : decay.graphicScale)
            scale = std::max (scale, s);
        return scale * std::max ({ decay.t60Low, decay.t60Mid, decay.t60High });
    }
};

/** Everything the audio thread needs for one IR. Immutable once built; built off the audio thread;
    owned by the caller, who frees it only when ConvolutionNode::isInUse() is false. */
struct PreparedConvolution
{
    std::unique_ptr<ConvolutionKernel> kernel;
    ConvolutionMode mode = ConvolutionMode::Convolution;
    IrAnalysis analysis;              // of the full processed IR
    HybridTailMatch tail;             // valid in Hybrid mode
    double kernelGainBound = 1.0;     // estimated H-infinity norm of the kernel (see below)
    double sampleRate = 48000.0;
    double irLengthS = 0.0;           // processed IR (before the hybrid split)
    std::vector<float> envelopeDb;    // 1 ms bins: peak of the processed IR (mono excitation), dB
    std::vector<float> tailEnvelopeDb; // Hybrid: the matched tail on the same time axis
    std::uint64_t serial = 0;         // set by the owner (increasing)
};

/** Builds the node data for `ir` at `sampleRate` (resampling, processing, analysis, kernel, hybrid
    tail matching, gain bound). Returns nullptr for an empty IR, or soon after `cancelled` returns true
    (a hybrid match at 192 kHz takes seconds). Not real-time. */
std::unique_ptr<PreparedConvolution> prepareConvolution (const IrData& ir, const ConvolutionBuildSpec& spec, double sampleRate,
                                                         const std::function<bool()>& cancelled = {});

/** Estimated H-infinity norm (largest gain over frequency) of a kernel given by its IR channels:
    stereo / mono kernels: max_w max(|H_LL|, |H_RR|); true stereo: max_w ||H(w)||_F (an upper bound
    of the largest singular value). Sampled on an FFT grid of >= 4x the IR length (>= 2x beyond 2^20
    taps) plus a margin of 1 dB (1.5 dB at 2x) against peaks between grid points. Not real-time. */
double estimateKernelGainBound (const std::vector<std::vector<float>>& channels, TrueStereoOrder order, int maxLength);

/** Real-time controls of the convolution node. */
struct ConvolutionSettings
{
    double levelDb = 0.0;
    double preDelayS = 0.0;
    double lowCutHz = 20.0, highCutHz = 20000.0; // output filters of the node (not a decay EQ)
    EqMatching matching = EqMatching::Bilinear; // design of the two cuts
    double width = 1.0;                         // 0 .. 2 Mid/Side width
    double tailDecayScale = 1.0;                // Hybrid: multiplies the matched decay times
    double tailLevelDb = 0.0;                   // Hybrid: trim of the matched tail level

    [[nodiscard]] bool operator== (const ConvolutionSettings&) const = default;
};

/** The fixed structure of the hybrid tail, shared by the node and the offline matching. v0.6: the ring
    network with 16 lines (5 .. 150 ms) and all-passes of the same range, 8-stage input diffusers. Before:
    a 16-line Hadamard FDN (20 .. 65 ms, prime lengths), 4-stage input diffusers, gentle modulation; since
    v0.4 with scattering, passive interpolation and output taps, and smaller diffusers. */
struct HybridTailStructure
{
    static constexpr int kLines = 16;
    static constexpr double kMinDelayMs = 20.0, kMaxDelayMs = 65.0;
    static constexpr std::uint64_t kSeed = 0x5EEDu;
    static constexpr int kDiffuserStages = 4;
    static constexpr double kDiffuserSizeMs = 8.0, kDiffuserCoefficient = 0.6;
    static constexpr double kModDepthMs = 0.15, kModRateHz = 0.37;

    static constexpr double kScatterMs = 2.5;
    /** Size of the input diffuser against kDiffuserSizeMs: v0.4 0.4 (3.2 ms); v0.5 2.0 (16 ms), so
        the tail's energy rises in about 25 ms without the +2.6 dB hump the first passes of the output
        taps made 10 to 17 ms after its start. */
    static constexpr double kDiffuserScaleV4 = 0.4, kDiffuserScaleSmooth = 2.0;

    static constexpr double kRingMinMs = 5.0, kRingMaxMs = 150.0;
    static constexpr int kRingDiffuserStages = 8;
    static constexpr double kRingDiffuserSizeMs = 1.6;

    enum class Kind { V3, V4, V5, Ring };
    [[nodiscard]] static Kind kindOf (const HybridTailMatch& m) noexcept { return m.classic ? Kind::V3 : (! m.smooth ? Kind::V4 : (m.ring ? Kind::Ring : Kind::V5)); }
    static void configure (LateNetwork& fdn, AllpassDiffuser (&diffusers)[2], double sampleRate, Kind kind) noexcept;
    static void configureDiffusers (AllpassDiffuser (&diffusers)[2], double sampleRate, Kind kind, double t60) noexcept;
    static constexpr double kMaxLineS = 0.2, kMaxDiffuserS = 0.03;
    /** The levels of `m` as settings of the tail's graphic EQ. */
    static GraphicEqSettings equaliser (const HybridTailMatch& m) noexcept;
};

/** CONV node of the ZUEIM graph: pre-delay -> partitioned convolution (+ hybrid tail) -> low/high
    cut -> Mid/Side width -> level. Zero latency. No allocation after prepare(). */
class ConvolutionNode
{
public:
    static constexpr double kMaxPreDelayS = 0.5;

    void prepare (double sampleRate);
    void reset (bool clearMemory = true) noexcept;
    template <typename F>
    void forEachBuffer (F&& f) noexcept // the large memories (see DelayLine)
    {
        engine.forEachBuffer (f);
        for (auto& d : preDelay)
            d.forEachBuffer (f);
        forEachTailBuffer (f);
    }
    void setSettings (const ConvolutionSettings& s) noexcept;

    /** Installs new node data (nullptr removes the IR). Audio thread only. */
    void setPrepared (const PreparedConvolution* p) noexcept;
    [[nodiscard]] const PreparedConvolution* getPrepared() const noexcept { return prepared; }
    /** Any thread: true while the node may still read `p` (current, or its kernel still fading). */
    [[nodiscard]] bool isInUse (const PreparedConvolution* p) const noexcept;

    /** n <= kMaxBlock samples (in and out may be the same arrays). */
    void process (const double* inL, const double* inR, double* outL, double* outR, int n) noexcept;
    /** A new response may need the other late network, which has to be clean first. The owner asks at times that do not
        depend on the blocks of the host. */
    [[nodiscard]] bool waitsForNetwork() const noexcept { return tailWaiting; }
    void takeNetwork() noexcept
    {
        if (tailWaiting && tail.ready())
            applyTail();
    }
    void process (double inL, double inR, double& outL, double& outR) noexcept { process (&inL, &inR, &outL, &outR, 1); }
    static constexpr int kMaxBlock = 64;

    /** Gain bound gamma of the node for the stability analysis (docs/ROUTING.md). */
    [[nodiscard]] double gainBound() const noexcept;
    [[nodiscard]] const ConvolutionEngine& getEngine() const noexcept { return engine; }

private:
    void applyTail() noexcept;
    void arrive() noexcept; // every control where it belongs
    void resetTail (bool clearMemory) noexcept;
    template <typename F>
    void forEachTailBuffer (F&& f) noexcept
    {
        tail.forEachBuffer (f);
        for (auto& d : tailDelay)
            d.forEachBuffer (f);
        for (auto& d : tailDiffuser)
            d.forEachBuffer (f);
    }

    double fs = 48000.0;
    ConvolutionSettings settings;
    const PreparedConvolution* prepared = nullptr;
    std::atomic<const PreparedConvolution*> preparedAtomic { nullptr };

    ConvolutionEngine engine;
    DelayLine<float> preDelay[2];
    FadingTap preDelaySamples, tailDelaySamples;
    SoftSmoother level, widthSmoothed;

    LateNetwork tail;
    AllpassDiffuser tailDiffuser[2];
    DelayLine<float> tailDelay[2];
    SoftSmoother tailGain;
    Biquad tailLowShelf[2], tailHighShelf[2]; // classic
    GraphicEq tailEq;
    HybridTailStructure::Kind tailKind = HybridTailStructure::Kind::V3;
    double tailGainTarget = 0.0, tailShelfMax = 1.0;
    bool tailActive = false;
    bool tailDirty = false;         // faded out, being cleared: it can start again when it is clean
    bool tailWaiting = false;       // the IR asks for the other network, which is not clean yet
    bool running = false;           // something was played since the last reset
    std::size_t tailCleared = 0;    // bytes
    double boundBefore = 0.0;       // gain bound of the kernel that is being replaced

    void setCuts() noexcept;
    FadingBiquad lowCut[2], highCut[2];
};

} // namespace zygote::reverb
