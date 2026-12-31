#pragma once

#include "DSP/Core/Smoothing.h"
#include "DSP/Core/ZeroedBuffer.h"
#include "DSP/Reverb/FDN/DecaySpec.h"
#include "DSP/Reverb/Weave/WeaveMotion.h"
#include "DSP/Reverb/Weave/WeaveTables.h"

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace zygote::reverb
{
struct VectorKernels;

/** Late field of v0.7: a spectral memory that fades by itself, read through designed noise (docs/WEAVE_THEORY.md).

    One complex signal. The two inputs are x = L + i R, the tail is one complex sequence c, and the output is their
    product under convolution, y = x * c, left its real and right its imaginary part. Whatever the direction a sound
    comes from, its reverberation has the energy |c|^2 at every moment: no source is favoured.

    The sequence c is not drawn at random, it is designed (Research/Python/design_weave.py): in every band of the ear
    the level of both channels and of any mix of them stays level, and within 100 ms nothing comes back. Decaying
    noise fluctuates like any noise; this tail does so by a third to a quarter of it.

    The memory. Blocks of input, faded into each other, are kept as spectra. Every hop B (37 ms) each stored spectrum
    is multiplied by the loss of one hop,
        X[k] <- a[k] X[k] ,    a[k] = 10^(-3 B / (fs T60(f_k))) ,
    and the output is the sum of X_n-p C_p over 72 partitions of c (a little of a second spectrum of each gives the
    slope inside the partition). So any decay curve is exact, and it can change at any moment like that of a room:
    what is stored goes on from where it is. Freeze is a = 1.

    The beginning of the tail (85 ms) comes from the same sequence by ordinary partitioned convolution in blocks of 1,
    64 and 256 samples, without latency; its decay is built into the kernel, and a new kernel fades in over 30 ms.

    The end. After 2.8 s the memory is full: what falls out enters again at the beginning, with the stereo picture
    turned by a quarter. Nothing is lost on the way but the decay, so the tail goes on for any time.

    Movement. Modulation and Motion act on the finished tail with a chain that keeps the energy of both channels
    together at every moment and frequency (WeaveMotion.h): a held note wanders between the ears, its level stays.

    Real time: no allocation after prepare(); the work of a hop is spread over the hop in ticks of 64 samples; the
    output does not depend on the sizes of the host's blocks. */
class WeaveNetwork
{
public:
    static constexpr int kTick = 64;

    void prepare (double sampleRate);
    /** Without signal memory: only the design and the queries work, not process(). */
    void prepareForDesign (double sampleRate);
    void reset (bool clearMemory = true) noexcept;
    template <typename F>
    void forEachBuffer (F&& f) noexcept // (the spectra need no clearing: blocks before the reset do not count)
    {
        for (auto* b : { &input, &loopRing, &lateRing })
            f ((void*) b->data(), b->size() * sizeof (weave::Complex));
    }

    /** Level, first grains and stereo turn of the tail (FdnStructure::weave and what follows it). */
    void setStructure (const FdnStructure& s) noexcept;
    /** 8, 16 or 32 "lines": 3, 5 or 7 stages of movement. */
    void setLines (int lines) noexcept;
    void setSeed (std::uint64_t seed) noexcept { layoutSeed = seed; }
    void setDecay (const DecaySpec& spec) noexcept;
    void setModulation (double depthSamples, double rateHz) noexcept;
    void setMotion (double depth01, double rateHz) noexcept;
    void setFreeze (bool shouldFreeze) noexcept { freezeOn = shouldFreeze; }
    void setFreezeMode (FreezeMode m) noexcept { freezeMode = m; }
    void setFreezeModulation (bool hold) noexcept { holdModulation = hold; }
    /** After a row of settings, while nothing is running. */
    void settle() noexcept;

    /** (in and out may be the same arrays.) */
    void process (const double* inL, const double* inR, double* outL, double* outR, int n) noexcept;

    [[nodiscard]] double reverberationTime (double freqHz) const noexcept { return std::min (timeAt (freqHz), 1000.0); }
    [[nodiscard]] int getNumStages() const noexcept { return stages; }
    /** Loss of one hop at `freqHz`, dB (<= 0). */
    [[nodiscard]] double hopLossDb (double freqHz) const noexcept { return -60.0 * layout.hop / (fs * timeAt (freqHz)); }
    /** Largest gain of one turn through the memory: < 1, the loop contracts. */
    [[nodiscard]] double maxLoopGain() const noexcept;
    /** Upper bound of the gain of the whole network, input to output, at any frequency. */
    [[nodiscard]] double gainBound() const noexcept;
    /** True while a change of settings is still on its way. */
    [[nodiscard]] bool isDesigning() const noexcept { return ((weightsDirty || step == Step::Design) && ! held) || head.isBusy(); }
    /** Nothing is stored that could still sound. */
    [[nodiscard]] bool isSilent() const noexcept;

private:
    using Complex = weave::Complex;
    static constexpr int kPartitions = weave::Layout::kPartitions;
    static constexpr int kLiftStep = 32, kNearLiftStep = 16; // samples between two points of the lift, which runs straight in between
    using UnitLift = std::array<double, 1024 / kLiftStep + 1>;
    using TickLift = std::array<double, 64 / kNearLiftStep + 1>;

    /** The first 85 ms: 64 taps directly, partitions of 64, partitions of one unit. */
    class Head
    {
    public:
        void prepare (const weave::Tables& t, double sampleRate);
        void reset() noexcept;
        /** Decay per band in nepers per sample (0: held), how much of the beginning is missing. */
        struct Shape
        {
            std::array<double, weave::Tables::kHeadBands> loss {};
            double grain = 0.0;
            [[nodiscard]] bool operator== (const Shape&) const = default;
        };
        void setShape (const Shape& s) noexcept { wanted = s; }
        void buildNow() noexcept;
        [[nodiscard]] bool isBusy() const noexcept { return empty || ! (wanted == built) || building >= 0 || fadeEnd > 0; }

        /** Adds the direct part of n samples from sample `first` of the tick on: x points at them inside at least 63 older ones. */
        void near (const Complex* x, Complex* y, int first, int n, std::int64_t now) noexcept;
        /** After a tick that ended at `now`: the partitions of 64 for the next one, those of one unit into `ring`. */
        void tick (const Complex* input, int mask, std::int64_t now, Complex* ring, int ringMask, const UnitLift& lift) noexcept;

    private:
        struct Kernel
        {
            std::array<Complex, 64> reversed {};
            std::vector<Complex> first, second; // spectra of the partitions
        };
        void build (int step) noexcept;
        [[nodiscard]] int buildSteps() const noexcept { return weave::Tables::kHeadBands + 1 + (firstCount + 1) / 4 + secondCount; }
        [[nodiscard]] double weight (std::int64_t at) const noexcept;

        const weave::Tables* tables = nullptr;
        const VectorKernels* kernels = nullptr;
        ComplexFft<float> firstFft, secondFft;
        int unit = 256, length = 4096, firstCount = 7, secondCount = 14;
        std::array<Kernel, 2> kernel;
        int active = 0;
        Shape wanted, built;
        bool empty = true;                      // nothing built yet
        int building = -1;                      // step of the kernel being made
        std::int64_t fadeStart = 0, fadeEnd = 0; // samples; the end is 0 while nothing fades
        int fadeLength = 1;
        std::vector<Complex> time;              // the response being made
        std::vector<float> threshold;           // 0 .. 1 per sample: when a grain comes in
        std::vector<Complex> firstMemory, secondMemory; // spectra of past blocks
        int firstAt = 0, secondAt = 0, firstValid = 0, secondValid = 0;
        std::vector<Complex> frame, sum;
        std::array<Complex, 64> ready {};       // partitions of 64: output of the coming tick
    };

    /** Work of one hop, done a little per tick. */
    enum class Step { Idle, Design, Forward, Entry, Partitions, Loop, Inverse };
    enum class Phase { Decay, FirstHeld, Held }; // what the stored blocks go through in this hop

    void configure (double sampleRate, bool withSignal);
    void updateShape() noexcept;
    void turnPicture() noexcept;
    void endTick() noexcept;
    void startHop() noexcept;
    void runHop (int ticksLeft) noexcept;
    void designBins (int begin, int end) noexcept;
    void startLoop (const Complex* leaving, bool lossless) noexcept;
    void enterHold() noexcept;
    void start() noexcept;
    [[nodiscard]] double liftAt (std::int64_t at) const noexcept;
    /** The lift at `at`, `at` + every, ... */
    template <std::size_t N>
    void fillLift (std::array<double, N>& g, std::int64_t at, int every, int points) const noexcept
    {
        for (int k = 0; k < points; ++k)
            g[(std::size_t) k] = liftAt (at + (std::int64_t) k * every);
    }
    [[nodiscard]] double liftCourse (double samples) const noexcept;
    void readLate (double* l, double* r, int first, int n) noexcept;
    [[nodiscard]] int blockAt (int partition) const noexcept { return (newest - partition + 2 * (kPartitions + 1)) % (kPartitions + 1); }
    [[nodiscard]] Complex* slot (int block) noexcept { return memory.data() + (std::ptrdiff_t) block * layout.size; }
    [[nodiscard]] bool wantsHold() const noexcept { return freezeOn && freezeMode != FreezeMode::KillInput; }
    [[nodiscard]] double longestTime() const noexcept;
    [[nodiscard]] double lossToGiveBack() const noexcept; // nepers per sample, when a hold begins
    [[nodiscard]] double timeAt (double hz) const noexcept { return decay.time (hz, true); }
    [[nodiscard]] double computeBound() const noexcept;

    double fs = 48000.0;
    weave::Layout layout;
    std::shared_ptr<const weave::Tables> tables;
    const VectorKernels* kernels = nullptr;

    // Settings
    FdnStructure structure;
    int stages = 5;
    std::uint64_t layoutSeed = 1;
    DecaySpec decay, designed;                       // as set; what the hop that is being designed goes by
    bool freezeOn = false, holdModulation = false;
    FreezeMode freezeMode = FreezeMode::Freeze;

    // The memory
    ZeroedBuffer<Complex> memory;                    // kPartitions + 1 blocks of `size` bins
    std::array<bool, kPartitions + 1> alive {};      // holds sound
    std::array<double, kPartitions + 1> faded {};    // so far, in nepers, where it fades slowest
    std::array<std::int64_t, kPartitions + 1> enteredWith {}; // the design (version) whose decay was taken ahead of time, -1: none
    int newest = 0;                                  // block of the latest hop
    ZeroedBuffer<Complex> woven;                     // partition spectra with the slope of the present decay
    std::array<std::int64_t, kPartitions> wovenVersion {}; // the design it was made for
    std::int64_t version = 0;
    std::vector<float> loss, entry, evenShare, slopeShare; // weights per bin, each twice
    bool weightsDirty = true, shapeDirty = true;
    double slowest = 1.0;                            // smallest loss of a hop over frequency, nepers
    double heldLoss = 1.0;                           // uniform loss of a hop while held

    // Work of the present hop
    Step step = Step::Idle;
    Phase phase = Phase::Decay;
    int stepAt = 0;
    double workLeft = 0.0;
    std::int64_t hopAt = 0, hopStart = 0;            // when it began; where its output begins
    bool sounding = false;                           // some partition had something to say
    SlicedComplexFft transform;
    std::vector<Complex> sum, scratch, loopBins;
    std::vector<float> edge;                         // the ends of a frame fade: what steep weights spread beyond the guard
    /** From the start of a freeze on the beginning of the tail gives back its decay; after its end that fades out. Short freezes in a row
        overlap: their gains multiply. */
    struct Lift
    {
        std::int64_t from = -1, until = -1;          // -1: not at work; not ended yet
        double perSample = 0.0;                      // nepers
    };
    std::array<Lift, 6> lifts;
    int lift = 0;                                    // the latest
    TickLift liftNow {};                             // of this tick
    UnitLift liftAhead {};                           // of the next partition of one unit
    std::int64_t heldFrom = 0;                       // from here on what is in the beginning of the tail has lost nothing
    std::array<double, 4> recentLoss {};             // lossToGiveBack() of the last hops, 0 while held

    // Signals around it
    std::int64_t now = 0;                            // samples since the reset, at the start of the tick
    int tickPosition = 0;
    ZeroedBuffer<Complex> input, loopRing, lateRing;
    int inputMask = 0, ringMask = 0;
    std::int64_t loopUntil = 0;                      // the way back holds sound until then
    std::int64_t lastSound = 0;                      // entered the network
    double outputPower = 0.0;                        // of this hop, summed
    alignas (32) std::array<Complex, 2 * kTick> nearLine {}; // the last tick and this one
    Head head;
    SoftSmoother level, picture;                     // gain; turn of the stereo picture
    double pictureCos = 1.0, pictureSin = 0.0;
    SoftSwitch mute;                                 // of the input, while frozen
    bool held = false;
    double governor = 1.0;

    mutable double bound = 0.0;                      // gainBound() for a level of 1
    mutable std::int64_t boundHop = -1;              // the hop it was worked out in
    mutable bool boundDirty = true;

    weave::Motion movement;
    bool running = false;
};

} // namespace zygote::reverb
