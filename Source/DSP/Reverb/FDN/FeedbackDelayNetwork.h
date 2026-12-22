#pragma once

#include "DSP/Core/Smoothing.h"
#include "DSP/Eq/EqBand.h"
#include "DSP/Eq/GraphicEq.h"
#include "DSP/Filters/Biquad.h"
#include "DSP/Modulation/Lfo.h"
#include "DSP/Reverb/FDN/FdnKernel.h"
#include "DSP/Reverb/FDN/FeedbackMatrix.h"
#include "DSP/Reverb/FDN/PitchVoice.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace zygote::reverb
{
/** Decay specification of the late field: a three-band base (seconds of 60 dB decay below the low
    crossover, between the crossovers, above the high crossover), then the decay EQ (v0.3):
    T60 multipliers at the ten ISO octave centres (31.5 Hz .. 16 kHz) and two bell-shaped
    parametric decay bands. The decay EQ changes how long each frequency rings, never its level
    (docs/EQ.md section 5). */
struct DecaySpec
{
    static constexpr int kGraphicBands = 10;
    static constexpr int kParametricBands = 2;

    struct Band
    {
        bool on = false;
        double freqHz = 1000.0;
        double q = 1.0;
        double scale = 1.0; // T60 multiplier at the centre frequency

        [[nodiscard]] bool operator== (const Band&) const = default;
    };

    double t60Low = 2.0;
    double t60Mid = 2.0;
    double t60High = 1.2;
    double lowCrossoverHz = 250.0;
    double highCrossoverHz = 4000.0;
    std::array<double, kGraphicBands> graphicScale { 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0 };
    std::array<Band, kParametricBands> bands {};
    Band adaptive {};   // v0.5 Adaptive Decay: set by the engine from the smart damping, only shortens (scale <= 1)

    [[nodiscard]] bool operator== (const DecaySpec&) const = default;

    /** v0.5: decay time this spec asks for at f, without the parametric bands: the three-band
        shelves as decay rates with first-order transitions, times the graphic octave factor
        (log-interpolated between centres). The design reaches it within a few %. */
    [[nodiscard]] double baseTime (double f) const noexcept
    {
        const double rl = 1.0 / std::max (t60Low, 0.01), rm = 1.0 / std::max (t60Mid, 0.01), rh = 1.0 / std::max (t60High, 0.01);
        const double xl = f / std::max (lowCrossoverHz, 1.0), xh = f / std::max (highCrossoverHz, 1.0);
        double rate = rm + (rl - rm) / (1.0 + xl * xl) + (rh - rm) * xh * xh / (1.0 + xh * xh);
        const double place = std::clamp (std::log2 (std::max (f, 1.0) / kGraphicCentres[0]), 0.0, (double) kGraphicBands - 1.0);
        const int k = std::min (kGraphicBands - 2, (int) place);
        const double r = place - k;
        rate /= std::exp ((1.0 - r) * std::log (std::clamp (graphicScale[(std::size_t) k], 0.05, 20.0))
                          + r * std::log (std::clamp (graphicScale[(std::size_t) k + 1], 0.05, 20.0)));
        return 1.0 / std::max (rate, 1.0e-3);
    }
    /** baseTime with the parametric bands (bell weights in the decay-rate domain, as designed). */
    [[nodiscard]] double time (double f) const noexcept
    {
        double rate = 1.0 / baseTime (f);
        for (const auto& b : { bands[0], bands[1], adaptive })
            if (b.on && b.scale != 1.0)
            {
                const double c = std::max (b.freqHz, 1.0), y = (f / c - c / std::max (f, 1.0)) * std::clamp (b.q, 0.2, 20.0);
                rate *= 1.0 + (1.0 / std::clamp (b.scale, 0.05, 20.0) - 1.0) / (1.0 + y * y);
            }
        return 1.0 / std::max (rate, 1.0e-3);
    }

    [[nodiscard]] bool hasDecayEq() const noexcept
    {
        for (double s : graphicScale)
            if (s != 1.0)
                return true;
        for (const auto& b : bands)
            if (b.on && b.scale != 1.0)
                return true;
        return adaptive.on && adaptive.scale != 1.0;
    }
    /** ISO octave centres of the graphic decay bands. */
    static constexpr double kGraphicCentres[kGraphicBands] = { 31.5, 63.0, 125.0, 250.0, 500.0, 1000.0, 2000.0, 4000.0, 8000.0, 16000.0 };
};

/** What happens to the network while Freeze is engaged (docs/FDN_THEORY.md section 8). */
enum class FreezeMode : int
{
    Freeze = 0,   // the tail is held, new input is muted
    Infinite,     // the tail is held and new input keeps adding to it (energy governor)
    NearInfinite, // very long flat decay (90 s), input on
    KillInput,    // input muted, the tail decays normally
    Count
};

/** Structure of the network beyond the plain delay lines (v0.4). The defaults are exactly the v0.3
    network ("Classic" engine): Hermite reads, one Hadamard matrix, one decay slope. */
struct FdnStructure
{
    static constexpr int kMaxSlopes = 3;
    static constexpr int kMaxTaps = 4;

    bool polyphase = false;   // 12-tap passive interpolator instead of the 4-point Hermite one
    double scatterMs = 0.0;   // longest delay inside the mixing matrix (0: plain matrix)
    int outputTaps = 1;       // points of each line that feed the output, 1 (its end) .. 4
    bool levelled = false;    // output level independent of the number of lines (v0.3: -3 dB per doubling)
    int slopes = 1;           // number of decay slopes (groups of lines), 1 .. 3
    std::array<double, kMaxSlopes> slopeTime { 1.0, 1.0, 1.0 };        // T60 of each slope, times the main decay
    std::array<double, kMaxSlopes> slopeLevelDb { 0.0, -120.0, -120.0 }; // initial level of each slope
    double outputScale = 1.0; // v0.5: output level, against the longer passes of a larger scattering
    bool scatteredInput = false; // v0.5: the input enters before the mixing matrix (spread like every pass)
    double directInput = 0.0;    // v0.5: share of the input energy that still enters the lines directly
    bool lengthWeightedInput = false; // v0.5 hybrid tail: input energy of each line in proportion to its length
    bool seededStart = false; // v0.5: after every reset() the modulation starts where the seed says, whatever has
                              // sounded before (the earlier versions go on from where they are)

    [[nodiscard]] bool operator== (const FdnStructure&) const = default;
};

struct ShimmerSettings
{
    double amount = 0.0;      // 0 .. 1: share of the shimmer lines that carry the shifted signal
    double semitones = 12.0;
    double cutoffHz = 8000.0;

    [[nodiscard]] bool operator== (const ShimmerSettings&) const = default;
};

/** Feedback delay network (docs/FDN_THEORY.md):

        s[n] = A(z) y[n] + b_L x_L[n] + b_R x_R[n]     A orthogonal, or paraunitary (scattering)
        d_i[n] = s_i[n - m_i(n)]                         modulated fractional delays
        y_i[n] = H_i(d_i)[n]                             attenuation filter of line i
        out_L = c_L^T y,  out_R = c_R^T y                c_L, c_R orthogonal rows (Hadamard with fixed signs)

    Decay (Jot & Chaigne 1991): line i must lose 60 m_i / (fs T60(f)) dB per pass at every
    frequency, so that all recirculation paths decay alike. H_i = g_i * LowShelf_i * HighShelf_i with
        g_i         = 10^(-3 m_i / (fs T60_mid))
        lowShelf_i  : DC gain  -60 m_i / fs * (1/T60_low  - 1/T60_mid) dB at f_lo
        highShelf_i : HF gain  -60 m_i / fs * (1/T60_high - 1/T60_mid) dB at f_hi
    (second-order RBJ shelves, Q = 1/sqrt 2: monotone, so |H_i| lies between g_low and g_high).

    Decay EQ (v0.3, two-stage like Prawda, Schlecht & Valimaki 2019): after the shelves, line i gets
    a cascade of ten octave bells whose dB gains add the residual per-pass loss
        R_i(f_k) = A_base,i(f_k) (1 / scale_k - 1),  A_base,i = dB response of g_i * shelves,
    solved by least squares (GeqDesigner), plus one bell per parametric decay band with gain
    A_i(f_b) (1 / scale_b - 1) - so the attenuation stays proportional to m_i, as Jot requires, and
    T60(f) is multiplied by the scales. While the network runs, a new decay EQ is designed one line
    at a time (about 3000 lines per second) instead of all at once, so moving its controls never
    puts a burst of filter design in one audio block.

    Scattering (v0.4): A(z) = H P D(z) H with H Hadamard, P a signed permutation and D(z) short
    integer delays q_i. A product of orthogonal and pure-delay matrices is paraunitary, hence still
    lossless (Schlecht & Habets 2020), and every pass turns one echo into N instead of into one per
    line: density without modulation. P keeps the matrix mixing at low frequencies, where D(z) -> I
    and H H would be the identity. The mean of q is part of each line's length for its decay, the
    rest of q_i is compensated by a gain on that scattering line.

    Output taps (v0.4): with the output taken only at the end of the lines, nothing comes out before
    the shortest line has passed and the energy keeps growing until the longest one has, so the
    first decibels of the decay last too long in large spaces. With K taps spread along each line
    (the last one at its end), each at 1/sqrt K of the level and with the decay its position has
    already earned, the energy leaves at its full rate from the start and the echo density grows K
    times faster. Taps only read the lines: they are outside the loop.

    Slopes (v0.4): the lines split into groups (1/2, 1/4, 1/4 of them) that do not exchange energy
    (block-diagonal A), each with its own decay time and level: the energy decay is a sum of
    exponentials, as in coupled rooms.

    Stability: ||A||_2 = 1 and max_w |H_i(e^jw)| < 1 for every line imply that every pole lies
    inside the unit circle (the loop gain is a contraction). maxLoopGain() reports the measured
    maximum on a frequency grid; a line that a decay EQ would push to 1 is scaled down to 0.9995
    (strictly contractive). The reads and the shimmer voices are passive (norm <= 1). Freeze:
    filters crossfaded to a per-pass gain of 1 - 1e-6 (a 60 dB decay takes days, yet the network
    stays strictly contractive).

    Processing: the network output depends on its input only through the delay lines, so 16 samples
    are computed ahead at a time with the vector kernels (FdnKernel.h) while the input of those
    samples is collected: same result, no latency. */
class FeedbackDelayNetwork
{
public:
    static constexpr int kMaxLines = FdnBlock::kMaxLines;
    static constexpr int kBlock = FdnBlock::kSamples;
    static constexpr double kMinDelay = kBlock + FdnBlock::kTaps / 2 + 2; // samples
    static constexpr double kNearInfiniteS = 90.0;

    void prepare (double sampleRate, double maxDelaySeconds);
    /** Without signal memory: only the design and the queries work (decay displays), not process(). */
    void prepareForDesign (double sampleRate, double maxDelaySeconds);
    void reset (bool clearMemory = true) noexcept;
    /** f(pointer, bytes) for the memory a reset has to clear (the delay lines in use since the last
        one), so that it can be done in slices before reset (false). */
    template <typename F>
    void forEachBuffer (F&& f) noexcept
    {
        f ((void*) ring.data(), (std::size_t) linesUsed * (std::size_t) (ringSize + FdnBlock::kGuard) * sizeof (double));
        for (auto& m : mixers)
            f ((void*) m.ring.data(), m.ring.size() * sizeof (double));
    }

    /** 4, 8, 16 or 32 lines (a power of two, for the Hadamard matrix): the first one >= n. While
        running, the matrix and the gains crossfade, new lines start empty and dropped lines ring
        out unfed. Call setDecay() afterwards. */
    void setNumLines (int n) noexcept;
    [[nodiscard]] int getNumLines() const noexcept { return numLines; }
    [[nodiscard]] static int supportedLines (int n) noexcept;

    /** Nominal delay lengths in samples (>= kMinDelay), one per line, in ascending order; `count`
        also sets the number of lines. Call setDecay() afterwards for the attenuation filters. */
    void setDelayLengths (const double* samples, int count) noexcept;
    [[nodiscard]] double getDelayLength (int line) const noexcept { return lines[(std::size_t) line].length; }

    /** Matrix and slope changes crossfade (20 ms), as do the attenuation filters whenever they
        change. Call setDecay() afterwards. */
    void setStructure (const FdnStructure& s) noexcept;
    [[nodiscard]] const FdnStructure& getStructure() const noexcept { return structure; }

    /** While running, a small change crossfades the filters in about 20 ms. A large one (more than 2 dB
        per pass of any line) goes through a series of complete designs on the way, over up to 200 ms: the
        loss per pass moves on a straight line in dB, so the loop gain is never above the larger of
        its two ends (mixing the coefficients of two distant designs can exceed 1). */
    void setDecay (const DecaySpec& spec) noexcept;
    /** The depth glides to its new value while the network runs. */
    void setModulation (double depthSamples, double rateHz) noexcept;
    /** v0.5 tail motion without detuning: the line outputs of each pair (within a decay group) are
        turned by theta(t) = depth * pi/4 * sin(2 pi f_k t) before the mixing matrix, so the feedback
        matrix A(t) = M G(t) stays orthogonal (lossless) at every sample while it moves the modes
        (Schlecht & Habets 2015, time-varying feedback matrices). No delay changes: no Doppler.
        f_k: rateHz times a spread of factors 0.69 .. 1.43, one per pair. depth 0: off (v0.4). */
    void setMotion (double depth01, double rateHz) noexcept;
    void setMatrixType (FeedbackMatrixType type) noexcept { matrix = type; }
    void setFreeze (bool shouldFreeze) noexcept { freezeOn = shouldFreeze; }
    void setFreezeMode (FreezeMode m) noexcept;
    /** While fully frozen, hold the delay modulation still (v0.3 "Freeze Modulation"). */
    void setFreezeModulation (bool hold) noexcept { holdModulation = hold; }
    void setShimmer (const ShimmerSettings& s) noexcept;
    /** Restarts the modulators from `seed`: at once before the network runs, otherwise at the next
        reset() (a restart would make the modulated reads jump). */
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

    /** Largest gain of one pass: |H_i(e^jw)| over active lines and frequency (a log-spaced grid from
        20 Hz to Nyquist, refined at the parametric decay bands), times the largest compensation gain
        of the scattering. < 1 means the recirculation is contractive. Kept per line and updated when
        a line is designed. */
    [[nodiscard]] double maxLoopGain() const noexcept;
    /** Norm of the output stage (1 with one tap per line and one slope; tap signs and slope levels
        can only add up to this), for the gain bound of the node. */
    [[nodiscard]] double outputNorm() const noexcept;
    /** Per-pass gain of line `line` at `freqHz` in dB (gain, shelves and decay EQ). */
    [[nodiscard]] double lineLoopGainDb (int line, double freqHz) const noexcept;
    /** Reverberation time of slope `slope` at `freqHz` as the network realises it: attenuation
        filters, scattering delays and, with modulation, the loss of the fractional reads. */
    [[nodiscard]] double reverberationTime (double freqHz, int slope = 0) const noexcept;
    /** True while lines still wait for a new decay EQ design. */
    [[nodiscard]] bool isDesigning() const noexcept { return designRemaining > 0; }

private:
    struct Line
    {
        double length = 1000.0, previousLength = 1000.0; // the reads crossfade from the previous one
        int age = 1 << 30; // samples written since the line was switched on (older content is stale)
        int slope = 0;
        double maxGain = 0.0;
        int stages = 0;          // decay-EQ stages of the newest design ...
        int stagesRunning = 0;   // ... and those still processed while they fade out
        double filterFade = 1.0; // 0 .. 1 from the previous filters to the newest design
        double fadeStep = 0.0;   // its step per sample (0: 20 ms)
    };
    struct Filters // attenuation filters of all lines as designed (the filter states are unused)
    {
        double gain[kMaxLines] {};
        FdnBlock::Shelf low {}, high {};
        FdnBlock::Stage stage[FdnBlock::kMaxStages] {};
    };
    /** One mixing matrix; two of them during a structure crossfade. */
    struct Mixer
    {
        int lines = 0;
        int groups = 1;
        std::array<int, FdnStructure::kMaxSlopes> first {}, size {};
        int longest = 0; // longest scattering delay in samples (0: plain matrix)
        std::array<int, kMaxLines> delay {}, target {};
        std::array<double, kMaxLines> gain {}, wantedGain {}, sign {};
        bool fresh = true;      // not used yet: its gains may still jump
        bool gliding = false;   // gain[] on the way to wantedGain[]
        std::array<double, FdnStructure::kMaxSlopes> peakGain { 1.0, 1.0, 1.0 }; // largest wantedGain of each group
        std::vector<double> ring; // kMaxLines rings of scatterSize samples (+ one mirrored block)
        int write = 0;
        int age = 0;        // samples written since configured: older ring content is never read
        bool gated = false; // v0.5: branches fade in once their delay has filled
    };
    struct GridPoint // squared-magnitude terms of a biquad at one frequency
    {
        double p0 = 0.0, p1 = 0.0, p2 = 0.0;
    };

    void configure (double sampleRate, double maxDelaySeconds, bool withSignal);
    void beginBlock() noexcept;
    void endBlock() noexcept;
    void mix (Mixer& m, double (*x)[kBlock], const double (*input)[kBlock] = nullptr) noexcept;
    void feedBack (Mixer& m, double (*x)[kBlock], const double (*input)[kBlock] = nullptr) noexcept;
    void configureMixer (Mixer& m) noexcept;
    void changeMixer() noexcept;
    void assignLengths() noexcept;
    void updateGainVectors() noexcept;
    void updateHoldGains() noexcept;
    void restartModulators() noexcept;
    void updateTaps() noexcept;
    void addTaps (double freezeBefore) noexcept;
    void designLine (int line) noexcept;
    [[nodiscard]] double lossChangeDb() const noexcept;
    void advanceDesign() noexcept;
    void settleDesign() noexcept;
    /** Delay per pass of a line over the decay ratio of its slope: its loss at f is 60 / (fs T60(f)) times this. */
    [[nodiscard]] double passLength (int line) const noexcept { return effectiveLength (line) / slopeRatio (lines[(std::size_t) line].slope); }
    template <typename BaseDb> void solveOctaves (const double* logScale, double* gains, const BaseDb& baseDb) const noexcept;
    void designAll() noexcept;
    void updateStageCount() noexcept;
    void setStage (int stage, int line, const SvfCoefficients& c) noexcept;
    void clearStage (int stage, int line) noexcept;
    void snapFilters (int line) noexcept;
    void fadeFilters() noexcept;
    [[nodiscard]] bool isSilent (const Line& l) const noexcept;
    void fadeOutputGains() noexcept;
    void applyMotion (double (*y)[FdnBlock::kSamples]) noexcept;
    [[nodiscard]] double effectiveLength (int line) const noexcept; // delay per pass, all paths included
    [[nodiscard]] double shimmerShare (int line) const noexcept;
    [[nodiscard]] double slopeRatio (int slope) const noexcept;

    double fs = 48000.0;
    int numLines = 16;
    int maxDelaySamples = 0;
    std::array<Line, kMaxLines> lines {};
    std::array<double, kMaxLines> nominal {};
    int activeLines = 16; // lines being processed: numLines, plus those still draining after a reduction
    int drain = 0;        // samples until they are empty
    std::array<double, kMaxLines> outGain[2] {}, outBefore[2] {}, outTarget[2] {}, inGain[2] {}, inTarget[2] {};
    std::array<double, kMaxLines> inputSpread[2] {}, spreadTarget[2] {}, spreadStep[2] {}; // v0.5: input of every matrix branch
    double directNow = 1.0, spreadNow = 0.0; // v0.5: shares of the input into the lines and into the matrix
    double gainFade = 1.0; // 0 .. 1 from the old gains to the targets (outBefore: at the start of the block)
    struct Tap
    {
        double place = 0.0, sign[2] { 1.0, 1.0 }; // position along the line (0 .. 1)
        int delay = 0, previousDelay = 0;
        double gain = 0.0, previousGain = 0.0;    // decay already due at that position
    };
    std::array<std::array<Tap, FdnStructure::kMaxTaps - 1>, kMaxLines> taps {};
    int tapsNow = 0, tapsBefore = 0; // extra taps per line, now and before the running crossfade
    double tapFade = 1.0;
    bool tapsPending = false;
    FdnBlock block;
    Filters designed;            // block.gain, .low, .high and .stage follow it within 20 ms
    bool filtersFading = false;
    std::vector<double> ring; // delay-line buffers, kMaxLines x (size + guard)
    int ringSize = 0, linesUsed = kMaxLines; // lines written since the last reset
    const FdnKernels* kernels = nullptr;

    FdnStructure structure;
    FeedbackMatrixType matrix = FeedbackMatrixType::Hadamard;
    std::array<Mixer, 2> mixers;
    int activeMixer = 0;
    int scatterSize = 0;
    double mixerFade = 1.0, mixerFadeStep = 0.0;
    bool mixerPending = false;

    // Modulation: one control-rate LFO per line, evaluated together (as ControlRateLfo).
    std::array<Lfo, kMaxLines> lfos;
    std::array<double, kMaxLines> modCurrent {}, modStep {};
    int modCounter = 0;
    double modDepth = 0.0, modDepthNow = 0.0;
    // v0.5 motion (setMotion): pair rotations, cos/sin at the end of the last block.
    double motionTarget = 0.0, motionNow = 0.0;
    std::array<double, kMaxLines / 2> motionPhase {}, motionStep {}, motionCos {}, motionSin {};
    std::uint64_t modSeed = 0;
    bool reseed = false, holdModulation = false;

    // Freeze
    bool freezeOn = false;
    FreezeMode freezeMode = FreezeMode::Freeze;
    double freezeMix = 0.0, muteMix = 0.0, freezeStep = 0.0;
    double governor = 1.0, heldPower = 0.0, aGovernor = 0.0;

    // Decay design
    DecaySpec decay;
    DecaySpec designSpec;                        // what the lines are designed for now: `decay`, or a point on the way to it
    std::array<double, kMaxLines> designPass {}; // passLength() they are designed for now
    double glide = 1.0, glideStep = 0.0;         // 0 .. 1 along the way
    double glideLeft = 1.0;                      // part of the distance that remains, since designSpec moved last
    double designFadeStep = 0.0;                 // crossfade of the filters to a new design, per sample (0: 20 ms)
    std::array<double, FdnStructure::kMaxSlopes> spreadLevel { 1.0, 1.0, 1.0 }; // v0.5: input level of the branches of each group
    GeqDesigner decayDesigner;     // ten octave bands (prepared in prepare())
    std::vector<GridPoint> grid;   // loop-gain grid, 20 Hz .. Nyquist
    std::vector<double> gridTan;   // tan(w/2) of the same points
    std::vector<double> gridPower; // scratch of designLine()
    std::array<GridPoint, 2 * DecaySpec::kGraphicBands - 1> designPoint {};
    std::array<double, 2 * DecaySpec::kGraphicBands - 1> designFrequency {};
    int designCursor = 0, designRemaining = 0, designCountdown = 0, designInterval = 2;
    bool running = false;

    ShimmerSettings shimmer;
    std::array<PitchVoice, kMaxLines / 4> voices;
    bool voicesTuned = false;
    std::array<double, kMaxLines / 4> voiceAmount {};
    std::array<bool, kMaxLines / 4> voiceIdle {}; // not even listening: must restart before it is heard
    double shimmerStep = 0.0;

    double lengthFade = 1.0, lengthFadeStep = 0.0;
    bool lengthsPending = false;

    int position = 0, writeIndex = 0;
    alignas (32) double inBlock[2][kBlock] {}, outBlock[2][kBlock] {}, inputGain[kBlock] {};
};

} // namespace zygote::reverb
