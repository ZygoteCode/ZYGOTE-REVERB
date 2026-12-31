#pragma once

#include "DSP/Core/Random.h"
#include "DSP/Core/Smoothing.h"
#include "DSP/Core/ZeroedBuffer.h"
#include "DSP/Modulation/Lfo.h"
#include "DSP/Reverb/FDN/DecayFilters.h"
#include "DSP/Reverb/FDN/DecaySpec.h"
#include "DSP/Reverb/FDN/FdnKernel.h"
#include "DSP/Reverb/FDN/PitchVoice.h"

#include <array>
#include <cstdint>

namespace zygote::reverb
{
/** Late field of v0.6: a closed chain of all-pass layers (docs/RING_THEORY.md).

        line i of layer k:   y_i[n] = H_i( x_i[n - m_i(n)] )                     modulated fractional delay, attenuation filter
        all-pass:            [ z_i ]   [ g_i   t_i ] [ y_i           ]
                             [ v_i ] = [ t_i  -g_i ] [ a_i v_i[n-q_i] ]          t = sqrt(1 - g^2): orthogonal at every sample
        two lanes per layer: x_2k+2 = (z_2k + z_2k+1) / sqrt 2,  x_2k+3 = (z_2k - z_2k+1) / sqrt 2,  the last layer feeds the first

    Why a chain. The resonances of a feedback network with one mixing matrix are excited very unevenly:
    how strongly mode k takes part in the response is a product of two random projections of its
    eigenvector, so at 1 to 2 modes per hertz some modes stand out (a spectral spread of 6.2 dB where
    noise has 5.6: the "metallic" residue). In a chain of all-passes every mode passes every layer, so
    its excitation is 1 / (group delay of the whole chain at its frequency), which hardly varies: the
    group delays of 4 to 16 layers add up and average out (standard deviation 1.0 dB against 8.0 dB in a
    network with one matrix; Heldmann & Schlecht 2021: a narrow distribution of modal excitation is what
    listeners call colourless). The taps of the output bring one random projection back, so the tail has
    the statistics of decaying noise. Nothing returns to the place where it entered before it has crossed
    the whole chain: the tail does not repeat itself.

    Order. The layers go from short to long delays and the input enters the first one, so the echo
    density grows within a few milliseconds while the long layers behind give the modal density.

    Output. 64 to 128 taps inside the lines and all-passes, more of them where the sections are longer. Each
    weighs the time it stands for, so the energy leaves at a constant rate from the first pass on: the decay
    is exponential from its first sample. The signs of the two lanes of a layer are complementary sequences
    (Golay): the autocorrelations of the two sets of taps cancel, so the sum neither rings nor repeats, and
    the spectrum of the tail is more even than that of noise (spread 5.2 instead of 5.5 dB). The other
    channel takes the same places with the two sequences exchanged and reversed: uncorrelated at any moment,
    not only on average. The gain of a tap takes off the decay that is due at its place; lows and highs, which
    decay at other rates, get theirs from the tone of the tap's age group.

    Decay. A section must lose 60 (m_i + q_i) / (fs T60(f)) dB, and line and all-pass each lose their own
    share of it at every frequency (a_i is a gain and a biquad): seen along the decay the all-passes are
    all-pass in every band, so what is damped fades as evenly as what is not. With a decay EQ the memories
    follow it in three bands and the filter of the line does the rest; its loss is never negative, so every
    element of the loop is a contraction and the network is stable for any setting. Where the EQ shortens a
    narrower band, the coefficient of a long all-pass is lowered until its own echoes die as fast.

    Changes. Whatever a setting changes (lengths, filters, taps, gains, modulation depths), the network
    builds a complete second configuration, lets it read the same memories and moves from one to the
    other within 30 ms along a curve with three continuous derivatives, sample by sample. A convex mix of
    two contractions is a contraction: the tail stays stable, and nothing jumps, not even the slope of a
    gain. Settings that arrive meanwhile wait for the end of the running change.

    Processing in blocks of 16 samples without latency (every delay is longer than a block). */
class RingNetwork
{
public:
    static constexpr int kMaxLines = FdnBlock::kMaxLines;
    static constexpr int kLanes = 2;
    static constexpr int kBlock = FdnBlock::kSamples;
    static constexpr double kMinDelay = kBlock + FdnBlock::kTaps / 2 + 2; // samples
    static constexpr double kNearInfiniteS = 90.0;
    static constexpr double kMaxStoreS = 0.165; // longest all-pass memory

    void prepare (double sampleRate, double maxDelaySeconds);
    /** Without signal memory: only the design and the queries work, not process(). */
    void prepareForDesign (double sampleRate, double maxDelaySeconds);
    void reset (bool clearMemory = true) noexcept;
    /** f(pointer, bytes) for the memory a reset has to clear (what was used since the last one), so that
        it can be done in slices before reset (false). */
    template <typename F>
    void forEachBuffer (F&& f) noexcept
    {
        f ((void*) lineMemory.data(), (std::size_t) linesUsed * (std::size_t) (lineSize + FdnBlock::kGuard) * sizeof (double));
        f ((void*) storeMemory.data(), (std::size_t) linesUsed * (std::size_t) (storeSize + kBlock) * sizeof (double));
    }

    /** 8, 16 or 32 lines: the first number >= n. */
    [[nodiscard]] static int supportedLines (int n) noexcept { return n <= 8 ? 8 : (n <= 16 ? 16 : 32); }
    [[nodiscard]] int getNumLines() const noexcept { return wantedLines; }
    /** Delay lengths in samples, ascending; `count` also sets the number of lines. */
    void setDelayLengths (const double* samples, int count) noexcept;
    [[nodiscard]] double getDelayLength (int line) const noexcept { return target().length[(std::size_t) line]; }
    /** Delays and coefficient of the all-passes, decay slopes, level (FdnStructure::ring and what follows it). */
    void setStructure (const FdnStructure& s) noexcept;
    [[nodiscard]] const FdnStructure& getStructure() const noexcept { return structure; }
    void setDecay (const DecaySpec& spec) noexcept;
    void setModulation (double depthSamples, double rateHz) noexcept;
    /** Turns the two lanes of every layer against each other: a time-varying orthogonal matrix, no Doppler. */
    void setMotion (double depth01, double rateHz) noexcept;
    void setFreeze (bool shouldFreeze) noexcept { freezeOn = shouldFreeze; }
    void setFreezeMode (FreezeMode m) noexcept;
    void setFreezeModulation (bool hold) noexcept { holdModulation = hold; }
    void setShimmer (const ShimmerSettings& s) noexcept;
    /** After a row of settings: builds what they have changed, once, if the network is not running. */
    void settle() noexcept;
    /** For a network at rest while another one plays: from here on its settings are not built at once but by prepareSome(), a few lines
        at a time (with a decay EQ they cost a lot). prepareSome() says when it is ready to sound. */
    void prepareInSlices() noexcept
    {
        if (running)
            return;
        inSlices = stale = true;
        building = pending = false;
    }
    [[nodiscard]] bool prepareSome (int samples) noexcept;
    /** Pattern of the taps, signs and all-passes, and the course of the modulation from the next reset() on. */
    void setSeed (std::uint64_t seed) noexcept;

    void process (double inL, double inR, double& outL, double& outR) noexcept
    {
        if (position == 0)
            beginBlock();
        outL = outBlock[0][position];
        outR = outBlock[1][position];
        inBlock[0][position] = inL;
        inBlock[1][position] = inR;
        if (++position == kBlock)
        {
            endBlock();
            position = 0;
        }
    }
    /** Same for n samples (in and out may be the same arrays). */
    void process (const double* inL, const double* inR, double* outL, double* outR, int n) noexcept;

    /** Largest gain of one pass over all lines, all-pass memories and frequencies: < 1, the loop contracts. */
    [[nodiscard]] double maxLoopGain() const noexcept;
    /** Upper bound of the gain of the whole network, input to output, at any frequency. One turn of the chain
        multiplies a signal by at most Lambda = prod_k sigma_k (sigma_k: largest gain of layer k), so what enters
        the first layer is at most 1 / (1 - Lambda) times the input, and the taps add up from there. */
    [[nodiscard]] double gainBound() const noexcept;
    /** Gain of line `line` per pass at `freqHz`, in dB, the share of its all-pass included. */
    [[nodiscard]] double lineLoopGainDb (int line, double freqHz) const noexcept;
    [[nodiscard]] double reverberationTime (double freqHz, int slope = 0) const noexcept;
    /** True while a change of settings is still on its way. */
    [[nodiscard]] bool isDesigning() const noexcept { return pending || stage != Stage::Idle || inSlices; }

private:
    static constexpr int kMaxTaps = 128;
    static constexpr int kMostSteps = 8;  // taps in one section
    static constexpr int kShades = 4;     // groups of taps by age that get a tone
    using Signal = double[kBlock];      // of one line

    struct Tap
    {
        int line = 0, delay = 0;
        bool stored = false;           // in the memory of the all-pass, not in the line
        int shade = -1;                // group by age (shadeTaps), -1: as it is
        double gain[2] {}, held[2] {}; // with the decay due at that place, and without (frozen)
    };
    /** What lows and highs lose more or less than the mids until a group of taps hears them. */
    struct Shade
    {
        BiquadCoefficients tone;
        double most = 1.0; // largest gain
        double s1[2] {}, s2[2] {};
    };
    /** Everything a setting can change: a complete network that reads the common memories. */
    struct Voice
    {
        FdnBlock block; // read positions, attenuation filters and their states, line outputs
        int lines = 8;
        std::array<int, kMaxLines> slope {}, feeds {}; // group of the line; the line its lane pair goes on to
        std::array<double, kMaxLines> length {}, pass {}; // delay of the line; of the whole section
        std::array<int, kMaxLines> store {};              // all-pass delay
        std::array<double, kMaxLines> extraGain {}, ratio {};
        std::array<StoreDecay, kMaxLines> storeDecay {};
        std::array<double, kMaxLines> in[2] {}; // gains of the input
        std::array<Tap, kMaxTaps> taps {};
        int numTaps = 0;
        std::array<Shade, kShades> shades {};
        std::array<LineFilter, kMaxLines> filter {};
        std::array<double, kMaxLines> loopGain {};
        ChainBlock chain; // all-pass coefficients, reads and results
        DecaySpec spec;
        double modDepth = 0.0, motion = 0.0;
        double bound = 1.0; // gain bound of the whole network
        bool nearInfinite = false;
    };
    enum class Stage
    {
        Idle,
        Designing, // the filters of the next configuration, a few lines per block
        Fading
    };

    void configure (double sampleRate, double maxDelaySeconds, bool withSignal);
    [[nodiscard]] const Voice& target() const noexcept { return voices[(std::size_t) (stage == Stage::Idle ? active : 1 - active)]; }
    void changed() noexcept;
    void buildNow() noexcept;
    [[nodiscard]] int linesDue (const Voice& v, int samples) noexcept;
    void layOut (Voice& v) const noexcept;
    void placeTaps (Voice& v, int first, int count, int budget, double energy, Random& rng) const noexcept;
    void shadeTaps (Voice& v) const noexcept;
    void designLine (Voice& v, int line) noexcept;
    void advance() noexcept;
    void startFade() noexcept;
    static void clearFilters (Voice& v) noexcept;
    void updateBound (Voice& v) const noexcept;
    void cleanLines() noexcept;
    void restartModulators() noexcept;
    void readLines (Voice& v) noexcept;
    void addOutputs (Voice& v, Signal* out, bool held) const noexcept;
    const Signal* turnLanes (const Voice& v, const Signal* y, Signal* turned) const noexcept;
    void runChain (Voice& v, const Signal* y) noexcept;
    void beginBlock() noexcept;
    void endBlock() noexcept;
    [[nodiscard]] double shimmerShare (int voice, int lines) const noexcept { return clamp01 (shimmer.amount * (lines / 4) - (double) voice); }
    [[nodiscard]] double slopeRatio (int slope) const noexcept;

    double fs = 48000.0;
    const FdnKernels* kernels = nullptr;

    // Settings
    FdnStructure structure;
    std::array<double, kMaxLines> nominal {};
    int wantedLines = 32;
    std::uint64_t layoutSeed = 0;
    DecaySpec decay;
    double modDepth = 0.0, modRate = 0.5, motion = 0.0, motionRate = 0.5;
    ShimmerSettings shimmer;

    // Configurations
    std::array<Voice, 2> voices;
    int active = 0;
    Stage stage = Stage::Idle;
    bool pending = false, stale = true, running = false;
    bool inSlices = false, building = false; // at rest: prepareSome() does the work; it has begun
    int designCursor = 0;
    double designShare = 0.0; // lines due
    double fade = 1.0, fadeStep = 0.0;
    DecayFilterDesigner designer;
    alignas (32) double mixNow[kBlock] {}; // course of the running change over this block, 0 .. 1

    // Memories, common to both configurations
    ZeroedBuffer<double> lineMemory, storeMemory;
    int lineSize = 0, storeSize = 0, maxLineDelay = 0;
    int linesUsed = kMaxLines; // since the last reset
    int cleanFrom = 0;         // lines from here on are silent; those between the running ones and it wait to be cleared
    std::size_t cleaned = 0;
    int writeIndex = 0, storeWrite = 0;

    // Modulation
    std::array<Lfo, kMaxLines> lfos;
    std::array<double, kMaxLines> rateSpread {}, modCurrent {}, modStep {};
    alignas (32) double offset[kBlock][kMaxLines] {};
    int modCounter = 0;
    CriticalSmoother modRateNow, motionRateNow;
    std::array<double, kMaxLines / kLanes> motionPhase {}, motionSin0 {}, motionSin1 {};
    bool holdModulation = false;

    // Freeze
    bool freezeOn = false;
    FreezeMode freezeMode = FreezeMode::Freeze;
    double holdFade = 0.0, muteFade = 0.0, freezeStep = 0.0; // linear courses, shaped by softStep()
    double holdGoal = 0.0, muteGoal = 0.0;
    SoftSmoother governor; // gain of the held loop in the Infinite mode
    double heldPower = 0.0, aGovernor = 0.0;
    alignas (32) double inputGain[kBlock] {};

    // Shimmer
    std::array<PitchVoice, kMaxLines / 4> shifters;
    std::array<SoftSmoother, kMaxLines / 4> shifterAmount;
    std::array<bool, kMaxLines / 4> shifterIdle {};
    bool shiftersTuned = false;

    int position = 0;
    alignas (32) double inBlock[2][kBlock] {}, outBlock[2][kBlock] {};
};

} // namespace zygote::reverb
