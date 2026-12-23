#pragma once

#include "DSP/Character/VintageConverter.h"
#include "DSP/Convolution/ConvolutionNode.h"
#include "DSP/Delay/DelayEngine.h"
#include "DSP/Filters/FadingBiquad.h"
#include "DSP/Delay/PingPongEngine.h"
#include "DSP/Dynamics/SmartControls.h"
#include "DSP/Analysis/SpectrumTap.h"
#include "DSP/Filters/Biquad.h"
#include "DSP/Dynamics/ReverbGate.h"
#include "DSP/Eq/GraphicEq.h"
#include "DSP/Eq/ParametricEq.h"
#include "DSP/Modulation/ChorusEngine.h"
#include "DSP/Modulation/FlangerEngine.h"
#include "DSP/Reverb/Diffusion/AllpassDiffuser.h"
#include "DSP/Reverb/EarlyReflections/EarlyReflections.h"
#include "DSP/Reverb/LateNetwork.h"
#include "DSP/Routing/InteractionMatrix.h"

#include <array>
#include <cstdint>

namespace zygote::reverb
{
/** Late-tail node: pre-delay -> input allpass diffusion -> feedback delay network. */
struct LateSettings
{
    int lines = 16;
    FeedbackMatrixType matrix = FeedbackMatrixType::Hadamard;
    double minDelayMs = 25.0;     // shortest and longest FDN line; lengths are primes spread
    double maxDelayMs = 90.0;     // geometrically in between (docs/FDN_THEORY.md section 4)
    DecaySpec decay;
    double diffusion = 0.6;       // input allpass coefficient
    int diffusionStages = 4;
    double diffusionSizeMs = 12.0;
    bool diffusionDecays = false; // v0.6: the all-passes lose what the decay asks for in their time, so the tail does
                                  // not repeat their echoes
    double modDepthMs = 0.25;
    double modRateHz = 0.5;
    double motion = 0.0;          // v0.5: depth of the rotating feedback matrix (0 .. 1), rate modRateHz
    bool toneCorrection = false;  // v0.5: Jot's tonal correction after the network (energy flat over frequency)
    bool freeze = false;
    FreezeMode freezeMode = FreezeMode::Freeze;
    std::uint64_t seed = 1;
    FdnStructure structure;       // v0.4: interpolator, scattering, output taps, decay slopes
    ShimmerSettings shimmer;

    [[nodiscard]] bool operator== (const LateSettings&) const = default;
};

/** Sets every design parameter of a late network at once (displays and tools; the engine applies
    changes one by one). */
void configureLateNetwork (LateNetwork& fdn, const LateSettings& s, double sampleRate) noexcept;

struct EarlySettings
{
    RoomGeometry room;
    double dampingHz = 8000.0;
    bool roughWalls = false; // v0.6 diffusers of the scattered reflections

    [[nodiscard]] bool sameGeometry (const EarlySettings& o) const noexcept
    {
        const auto& a = room;
        const auto& b = o.room;
        return a.lx == b.lx && a.ly == b.ly && a.lz == b.lz && a.sx == b.sx && a.sy == b.sy && a.sz == b.sz && a.rx == b.rx
               && a.ry == b.ry && a.rz == b.rz && a.micSpacing == b.micSpacing && a.reflectivity == b.reflectivity
               && a.balance == b.balance
               && a.maxOrder == b.maxOrder && a.maxTimeSeconds == b.maxTimeSeconds
               && a.micPattern == b.micPattern && a.micAngleRad == b.micAngleRad && a.scattering == b.scattering;
    }
};

/** Stand-alone diffusion node (a stereo allpass cascade). */
struct DiffusionSettings
{
    double amount = 0.6;
    int stages = 6;
    double sizeMs = 18.0;
};

struct EngineSettings
{
    LateSettings late;
    EarlySettings early;
    DelaySettings delay;
    PingPongSettings pingPong;
    ChorusSettings chorus;
    FlangerSettings flanger;
    DiffusionSettings diffusion;
    ConvolutionSettings conv;
    RoutingMatrix routing = makeRoutingPreset (RoutingPreset::ClassicSerial);

    // EQ system (v0.3, docs/EQ.md): input EQ (shapes what enters the graph, not the dry), EQs on
    // the early, late and delay/ping-pong node outputs, output EQ on the wet bus; graphic EQs at
    // the input and the output. The decay EQ is part of late.decay, the feedback EQ of
    // delay.feedbackEq / pingPong.feedbackEq.
    ParametricEqSettings eqInput, eqEarly, eqLate, eqDelay, eqOutput;
    GraphicEqSettings geqInput, geqOutput;
    SmartSettings smart;
    GateSettings gate;            // v0.5 gate on the wet bus (gated reverb)
    double bassMonoHz = 0.0;      // v0.5: the wet's side signal is cut below this (0: off)
    VintageSettings vintage;      // v0.5: converters around the late tail and after the early reflections

    double preDelayS = 0.020;   // reverb pre-delay (early reflections and late tail)
    bool wholeSamplePreDelay = false; // v0.6: the pre-delays are whole samples: no loss of treble in an interpolation
    double lateOffsetS = 0.010; // the late tail starts this much after the early reflections
    bool earlyOnTime = false;   // v0.5: what the early reflections send to the tail, already behind the
                                // pre-delay, does not get it a second time
    double earlyLevelDb = 0.0, lateLevelDb = 0.0;
    double inputGainDb = 0.0, dryDb = 0.0, wetDb = -6.0, outputGainDb = 0.0;
    double width = 1.0;         // 0 .. 2 Mid/Side width of the wet bus
    double wetLowCutHz = 20.0;  // wet-bus 2nd-order high-pass (bypassed at <= 20 Hz)
    double wetHighCutHz = 20000.0; // wet-bus 2nd-order low-pass (bypassed at >= 20 kHz)
    EqMatching matching = EqMatching::Bilinear; // design of the wet-bus cuts (the EQs carry their own)
    bool cycleGuard = true;
    bool outputProtection = true;
};

/** Meters and analysis published once per block (plain data, read by the plug-in wrapper). */
struct EngineTelemetry
{
    float inputPeak[2] {}, outputPeak[2] {}, wetPeak[2] {};
    float wetCorrelation = 1.0f;      // block correlation coefficient of the wet bus
    float outputCorrelation = 1.0f;   // v0.5: the same for the output
    double wetEnergy[3] {};           // v0.5: sums L^2, R^2, LR of the wet in the block (meters integrate them)
    double outputEnergy[3] {};        // v0.5: the same for the output
    float guardReductionDb = 0.0f;    // Cycle Guard attenuation of the back edges (0 when idle)
    float protectionReductionDb = 0.0f; // output protection attenuation (0 when idle)
    // Intelligent controls (v0.3): largest reductions in the block, dB.
    float duckDb = 0.0f, transientGuardDb = 0.0f, deEssDb = 0.0f, lowMidDb = 0.0f, dampingDb = 0.0f;
    bool sidechainMissing = false; // ducking asked for the sidechain but none was connected: input used
    StabilityReport stability;
    std::array<double, kNumNodes> nodeGainBounds {};
};

/** ZYGOTE Unified Spatial & Temporal Engine (ZUSTE, docs/ARCHITECTURE.md).

    Every node is evaluated once per sample in the order of `Node`; node j receives
        u_j = s_in,j x + sum_{i < j} s_ij y_i[n] + g_guard sum_{i > j} s_ij y_i[n - 1]
    so any routing graph — feedback cycles included — is causal and gives the same output for any
    host block size. The wet bus is w = sum_i s_i,out y_i; the output is dry x + wet W(w) with W the
    Mid/Side width. Send levels and node on/off states are smoothed per sample (20 ms), so routing
    changes never click. Stability: analyseStability() on the node gain bounds after every change
    of the routing or of a node's feedback parameters. Two safety stages, both idle (gain exactly 1)
    in normal operation and both reported in the telemetry, never hidden:
      - Cycle Guard: when the back edges or the outputs of nodes on a feedback cycle exceed
        +12 dBFS RMS, the back-edge gain is reduced (5 ms attack, 500 ms release);
      - Output protection (the specification's "clipping prevention"): above +6 dBFS peak a fast
        gain reduction (0.5 ms / 150 ms), plus a hard ceiling at +12 dBFS.
    Processing (v0.4) runs in chunks of up to 64 samples. When the graph has no back edges and no
    level is moving, each node processes the whole chunk at once (vector kernels); otherwise the
    chunk runs sample by sample as in the equation above. Both give the same samples.
    Latency: 0 samples. No allocation after prepare(). */
class ZusteEngine
{
public:
    void prepare (double sampleRate, int maxBlockSize);
    void reset() noexcept;
    /** reset() for the audio thread: everything is silent at once, but the large delay memories are
        cleared a slice at a time by the following calls of process() or, while those pause (bypass),
        of continueReset(). A node sounds again as soon as it is clean (at most a quarter of a second
        at 48 kHz). Nodes that are switched off are cleared the same way. */
    void beginReset() noexcept;
    void continueReset (int numSamples) noexcept { cleanNodes (numSamples); }

    /** Call from the audio thread before process(); cheap when nothing changed. */
    void setSettings (const EngineSettings& s) noexcept;

    /** Processes in place. `sidechainL/R` (optional, may be null) feed the ducking detector when
        the settings ask for the external sidechain; without them the plug-in input is used. */
    void process (float* left, float* right, int numSamples, const float* sidechainL = nullptr, const float* sidechainR = nullptr) noexcept;
    /** v0.5: the live analyser feed (input, wet bus, output); null: none. Not owned. */
    void setSpectrumTap (SpectrumTap* tap, bool withOutput = true) noexcept
    {
        spectrumTap = tap;
        tapOutput = withOutput; // (false: the owner mixes the output itself and feeds it)
    }

    [[nodiscard]] const EngineTelemetry& getTelemetry() const noexcept { return telemetry; }
    [[nodiscard]] int getLatencySamples() const noexcept { return 0; }
    [[nodiscard]] const LateNetwork& getLateNetwork() const noexcept { return fdn; }
    /** v0.5: loop gains of the delay and the ping-pong, their feedback EQ included. */
    [[nodiscard]] double delayLoopGain() const noexcept { return delay.loopGainBound(); }
    [[nodiscard]] double pingPongLoopGain() const noexcept { return pingPong.loopGainBound(); }

    /** Installs the convolution node's data (IR kernel, hybrid tail match), built off the audio
        thread by the owner; nullptr removes the IR. Audio thread only. The owner frees an object
        only when isConvolutionInUse() is false (docs/CONVOLUTION_ENGINE.md section 10). */
    void setConvolution (const PreparedConvolution* p) noexcept;
    [[nodiscard]] const PreparedConvolution* getConvolution() const noexcept { return convNode.getPrepared(); }
    /** True while one IR crossfades into another: wait with the next one, or the fade is cut off. */
    [[nodiscard]] bool isConvolutionCrossfading() const noexcept { return convNode.getEngine().isCrossfading(); }
    /** Any thread. */
    [[nodiscard]] bool isConvolutionInUse (const PreparedConvolution* p) const noexcept { return convNode.isInUse (p); }
    /** v0.5 (audio thread, lock-free): tail of the IR in use, seconds (hybrid: split + longest decay). */
    [[nodiscard]] double convolutionTailSeconds (double hybridDecayScale) const noexcept
    {
        const auto* p = convNode.getPrepared();
        if (p == nullptr)
            return 0.0;
        if (p->mode == ConvolutionMode::Hybrid)
            return p->tail.splitS + p->tail.longestDecay() * std::clamp (hybridDecayScale, 0.1, 10.0);
        return p->irLengthS;
    }

private:
    static constexpr int kChunk = 64;
    /** Signals and smoothed controls of up to 64 samples on their way through the engine. */
    struct Chunk
    {
        alignas (32) double in[2][kChunk], dry[2][kChunk], feed[2][kChunk], wet[2][kChunk];
        double guard[kChunk], duck[kChunk], duckMove[kChunk];
        double inputGain[kChunk], dryGain[kChunk], wetGain[kChunk], outputGain[kChunk], width[kChunk];
        double earlyLevel[kChunk], lateLevel[kChunk];
        double fromEarly[2][kChunk]; // earlyOnTime: the tail's share of the early reflections
    };

    void processNode (int node, const Chunk& c, int first, int n, double* l, double* r) noexcept;
    [[nodiscard]] bool graphRunsInBlocks() const noexcept;
    void runGraphInBlocks (Chunk& c, int n) noexcept;
    void runGraphBySamples (Chunk& c, int n) noexcept;
    [[nodiscard]] static constexpr bool isReverbNode (int j) noexcept
    {
        return j == (int) Node::EarlyReflections || j == (int) Node::LateTail || j == (int) Node::Convolution;
    }
    [[nodiscard]] static constexpr bool isEarlyToLate (int i, int j) noexcept
    {
        return i == (int) Node::EarlyReflections && j == (int) Node::LateTail;
    }
    /** Ducking of the whole wet bus (target 0, `j` = kWetOutput), of the reverb nodes (1) or of the
        late field only (2). */
    [[nodiscard]] static constexpr bool isDucked (int target, int j) noexcept
    {
        return target == 0 ? j == kWetOutput
                           : (target == 1 && isReverbNode (j)) || (target == 2 && (j == (int) Node::LateTail || j == (int) Node::Convolution));
    }
    /** Two channels of a pre-delay, sample by sample in place: push, then read where the tap is. */
    static void preDelay (DelayLine<float> (&lines)[2], FadingTap& tap, double* l, double* r, int n) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            lines[0].push ((float) l[i]);
            lines[1].push ((float) r[i]);
            tap.next();
            l[i] = tap ([&] (double d) { return lines[0].readLinear (d); });
            r[i] = tap ([&] (double d) { return lines[1].readLinear (d); });
        }
    }
    /** Ducking gain of place j at sample i of the chunk (it moves in 30 ms when the target changes). */
    [[nodiscard]] double duckGain (const Chunk& c, int j, int i) const noexcept
    {
        const bool was = isDucked (duckTargetBefore, j), is = isDucked (duckTarget, j);
        return was && is ? c.duck[i] : 1.0 + (is ? c.duckMove[i] : was ? 1.0 - c.duckMove[i] : 0.0) * (c.duck[i] - 1.0);
    }
    void applyLate (const LateSettings& s, bool force, bool looking = false) noexcept;
    void updateGainBounds() noexcept;
    void resetNode (int node, bool clearMemory = true) noexcept;
    void resetControls() noexcept;
    void cleanNodes (int numSamples) noexcept;
    template <typename F>
    void forEachBuffer (int node, F&& f) noexcept;

    double fs = 48000.0;
    bool prepared = false;
    EngineSettings current;
    bool firstSettings = true;
    bool lateDesigning = false; // the network is on its way to new decay times: its gain bound is still the old one

    // Nodes
    EarlyReflections early;
    LateNetwork fdn;
    bool lateWaiting = false; // the other late network is wanted but still busy: it gets the settings when it is ready
    int networkDue = 0;       // samples until the next look at a network that is waited for
    bool played = false;      // something was processed since the last reset
    AllpassDiffuser lateDiffuser[2], diffusionNode[2];
    DelayEngine delay;
    PingPongEngine pingPong;
    ChorusEngine chorus;
    FlangerEngine flanger;
    ConvolutionNode convNode;
    ParametricEq eqInput, eqEarly, eqLate, eqDelay, eqPing, eqOutput;
    GraphicEq geqInput, geqOutput;
    ReverbGate gate;              // v0.5
    FadingBiquad bassMonoHp[2];   // v0.5: 4th-order Linkwitz-Riley high-pass of the wet's side ...
    FadingBiquad bassMonoAp;      // ... and the all-pass its two bands add up to, for the mid
    double bassMonoNow = 0.0;     // frequency the filters are set to (0: not set)
    SoftSwitch bassMonoMix;
    SpectrumTap* spectrumTap = nullptr; // v0.5 live analyser feed (owned by the plug-in)
    bool tapOutput = true;
    double tapWet[2][kChunk] {};
    VintageConverter vintageEarly, vintageIn, vintageOut; // v0.5: after the early reflections, around the late network
    GraphicEq toneEq;             // v0.5 tonal correction of the late network (LateSettings::toneCorrection)
    bool toneActive = false;
    void updateToneCorrection (bool wanted) noexcept;
    void resetBassMono() noexcept
    {
        for (FadingBiquad* f : { &bassMonoHp[0], &bassMonoHp[1], &bassMonoAp })
            f->reset();
    }
    // v0.5 Adaptive Decay: the smart damping's cut becomes a shorter decay of its band in the network.
    double adaptiveApplied = 1.0, adaptiveSmoothed = 1.0, adaptiveHz = 2500.0, adaptiveQ = 1.0;
    int adaptiveDue = 0;  // samples until its next step (steps lie at fixed distances, whatever the blocks)
    int adaptiveRest = 0; // samples until the network may be redesigned again
    bool adaptiveDirty = false;
    [[nodiscard]] bool adaptiveInLoop() const noexcept { return current.smart.dampInLoop && current.smart.dampDepthDb > 0.0; }
    [[nodiscard]] bool adaptiveRuns() const noexcept { return adaptiveInLoop() || adaptiveApplied != 1.0 || adaptiveSmoothed != 1.0; }
    [[nodiscard]] DecaySpec withAdaptive (const DecaySpec& d) const noexcept;
    void updateAdaptiveDecay (int samples) noexcept;
    SmartProcessor smart;
    DelayLine<float> preEarly[2], preLate[2], earlyToLate[2];
    FadingTap preEarlySamples, preLateSamples, lateOffsetSamples;
    double earlyPatternGain = 1.0;

    // Graph state
    double sendNow[kNumNodes + 1][kNumNodes + 1] {};
    double sendTarget[kNumNodes + 1][kNumNodes + 1] {};
    SoftSmoother sendCourse[kNumNodes + 1][kNumNodes + 1]; // of sendNow
    double nodeGain[kNumNodes] {}, nodeGainTarget[kNumNodes] {};
    SoftSwitch nodeSwitch[kNumNodes]; // of nodeGain
    bool dirty[kNumNodes] {};           // faded out, being cleared: silent until clean
    std::size_t cleared[kNumNodes] {};  // bytes
    double yPrev[kNumNodes][2] {};
    double nodeStep = 0.0;
    bool sendsSettled = true; // all sendNow == sendTarget: the per-sample smoothing loop is skipped

    // Output stage
    SoftSmoother inputGain, dryGain, wetGain, outputGain, widthSmoothed, earlyLevel, lateLevel;
    FadingBiquad wetLowCut[2], wetHighCut[2];
    int duckTarget = 0, duckTargetBefore = 0;
    double duckTargetFade = 1.0;

    // Cycle Guard and output protection
    double guardMinGain = 1.0; // of the current process() call
    double guardPower = 0.0, guardGain = 1.0, aGuardPower = 0.0, aGuardAttack = 0.0, aGuardRelease = 0.0;
    double protectGain = 1.0, aProtectAttack = 0.0, aProtectRelease = 0.0;

    EngineTelemetry telemetry;
    Chunk chunk;
};

} // namespace zygote::reverb
