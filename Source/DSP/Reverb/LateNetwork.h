#pragma once

#include "DSP/Reverb/FDN/FeedbackDelayNetwork.h"
#include "DSP/Reverb/Ring/RingNetwork.h"
#include "DSP/Reverb/Weave/WeaveNetwork.h"

namespace zygote::reverb
{
/** The late network in use: the woven tail of v0.7, the ring network of v0.6 (Classic 0.6, and what the woven tail leaves
    to it: shimmer and several decay slopes) or, for the older Classic sounds, the mixing-matrix network of v0.3 to v0.5.
    Every network is left exactly as it was made. Settings reach only the network in use; use() chooses it and tells its
    owner when a newly chosen one has to be given every setting.

    A change while the owner processes: between the ring and the woven tail the new sound goes to the new network and the
    old one rings out by itself, however long that takes. With the matrix network, as before, the two crossfade over
    60 ms. The network that was left is cleared in slices. A ring network with a decay EQ takes some ms of work: with
    `inSlices` it is worked out a little at a time, and the change begins when it is ready. */
class LateNetwork
{
public:
    enum class Kind { Matrix, Ring, Weave };

    static constexpr int kMaxLines = FeedbackDelayNetwork::kMaxLines;
    static constexpr double kNearInfiniteS = FeedbackDelayNetwork::kNearInfiniteS;
    [[nodiscard]] static int supportedLines (int n) noexcept { return FeedbackDelayNetwork::supportedLines (n); }
    [[nodiscard]] static Kind kindFor (const FdnStructure& s) noexcept { return s.weave ? Kind::Weave : (s.ring ? Kind::Ring : Kind::Matrix); }

    /** `withWeave`: without it the woven tail (some 12 MB at 48 kHz) must not be chosen. */
    void prepare (double sampleRate, double maxDelaySeconds, bool withWeave = false);
    /** Without signal memory: only the design and the queries work, not process(). */
    void prepareForDesign (double sampleRate, double maxDelaySeconds);
    void reset (bool clearMemory = true) noexcept;
    template <typename F>
    void forEachBuffer (F&& f) noexcept
    {
        // (Always in the same order: whoever clears in slices goes by the place in this list.)
        for (const Kind k : { Kind::Matrix, Kind::Ring, Kind::Weave })
            if (sounds (k))
                with (k, [&] (auto& n) { n.forEachBuffer (f); });
    }

    /** Chooses the network. True: it is another one from here on and needs every setting. False with
        waiting(): the change has to wait (another one is still under way, or the clearing after it); ask again later and
        leave the settings alone until then. */
    bool use (Kind kind, bool inSlices = false) noexcept;
    bool use (bool ringNetwork) noexcept { return use (ringNetwork ? Kind::Ring : Kind::Matrix); }
    [[nodiscard]] bool waiting() const noexcept { return wanted != on; }
    [[nodiscard]] bool ready() const noexcept { return change == Change::None; }
    [[nodiscard]] bool usesRing() const noexcept { return on == Kind::Ring; }
    [[nodiscard]] Kind kind() const noexcept { return on; }

    void setStructure (const FdnStructure& s) noexcept { with (on, [&] (auto& n) { n.setStructure (s); }); }
    void setDelayLengths (const double* samples, int count) noexcept
    {
        if (on == Kind::Weave)
            weave.setLines (count);
        else if (on == Kind::Ring)
            ring.setDelayLengths (samples, count);
        else
            matrix.setDelayLengths (samples, count);
    }
    void setSeed (std::uint64_t seed) noexcept { with (on, [&] (auto& n) { n.setSeed (seed); }); }
    void setMatrixType (FeedbackMatrixType type) noexcept { matrix.setMatrixType (type); }
    // (What a tail that is ringing out has to follow too.)
    void setDecay (const DecaySpec& spec) noexcept { sounding ([&] (auto& n) { n.setDecay (spec); }); }
    void setModulation (double depthSamples, double rateHz) noexcept { with (on, [&] (auto& n) { n.setModulation (depthSamples, rateHz); }); }
    void setMotion (double depth01, double rateHz) noexcept { with (on, [&] (auto& n) { n.setMotion (depth01, rateHz); }); }
    void setFreeze (bool frozen) noexcept { sounding ([&] (auto& n) { n.setFreeze (frozen); }); }
    void setFreezeMode (FreezeMode m) noexcept { sounding ([&] (auto& n) { n.setFreezeMode (m); }); }
    void setFreezeModulation (bool hold) noexcept { sounding ([&] (auto& n) { n.setFreezeModulation (hold); }); }
    void setShimmer (const ShimmerSettings& s) noexcept
    {
        if (on == Kind::Ring)
            ring.setShimmer (s);
        else if (on == Kind::Matrix)
            matrix.setShimmer (s);
    }
    /** After a row of settings (a network at rest is built only once). */
    void settle() noexcept
    {
        if (on == Kind::Ring)
            ring.settle();
        else if (on == Kind::Weave)
            weave.settle();
    }

    void process (const double* inL, const double* inR, double* outL, double* outR, int n) noexcept;
    void process (double inL, double inR, double& outL, double& outR) noexcept { process (&inL, &inR, &outL, &outR, 1); }

    [[nodiscard]] int getNumLines() const noexcept { return on == Kind::Ring ? ring.getNumLines() : (on == Kind::Weave ? weave.getNumStages() : matrix.getNumLines()); }
    [[nodiscard]] double getDelayLength (int line) const noexcept { return on == Kind::Ring ? ring.getDelayLength (line) : (on == Kind::Weave ? 0.0 : matrix.getDelayLength (line)); }
    [[nodiscard]] double maxLoopGain() const noexcept { return on == Kind::Ring ? ring.maxLoopGain() : (on == Kind::Weave ? weave.maxLoopGain() : matrix.maxLoopGain()); }
    /** Upper bound of the gain of the network; at least 1 - `least` is assumed of what a loop loses. */
    [[nodiscard]] double gainBound (double least) const noexcept
    {
        const Kind k = change == Change::Preparing ? old : on; // (that is heard)
        return k == Kind::Ring ? ring.gainBound() : (k == Kind::Weave ? weave.gainBound() : matrix.outputNorm() / std::max (1.0 - matrix.maxLoopGain(), least));
    }
    [[nodiscard]] double lineLoopGainDb (int line, double freqHz) const noexcept
    {
        return on == Kind::Ring ? ring.lineLoopGainDb (line, freqHz) : (on == Kind::Weave ? weave.hopLossDb (freqHz) : matrix.lineLoopGainDb (line, freqHz));
    }
    [[nodiscard]] double reverberationTime (double freqHz, int slope = 0) const noexcept
    {
        return on == Kind::Ring ? ring.reverberationTime (freqHz, slope) : (on == Kind::Weave ? weave.reverberationTime (freqHz) : matrix.reverberationTime (freqHz, slope));
    }
    [[nodiscard]] bool isDesigning() const noexcept { return on == Kind::Ring ? ring.isDesigning() : (on == Kind::Weave ? weave.isDesigning() : matrix.isDesigning()); }

private:
    enum class Change
    {
        None,
        Preparing, // the ring network chosen is being worked out, `old` is still the only one that is heard
        Crossfade, // from the network `old` to the one in use
        RingOut,   // `old` gets no new sound and is heard until it is silent
        Clearing   // the memory of `old`
    };

    template <typename F>
    void with (Kind k, F&& f) noexcept
    {
        if (k == Kind::Weave)
            f (weave);
        else if (k == Kind::Ring)
            f (ring);
        else
            f (matrix);
    }
    template <typename F>
    void sounding (F&& f) noexcept
    {
        with (on, f);
        if (change == Change::RingOut || change == Change::Preparing)
            with (old, f);
    }
    [[nodiscard]] bool sounds (Kind k) const noexcept // or holds what has to be cleared
    {
        return (k == on && change != Change::Preparing) || (k == old && change != Change::None);
    }
    void begin (bool inSlices) noexcept;
    void startSound() noexcept;
    void crossfade (const double* inL, const double* inR, double* outL, double* outR, int n) noexcept;
    void ringOut (const double* inL, const double* inR, double* outL, double* outR, int n) noexcept;
    void clear (int n) noexcept;

    FeedbackDelayNetwork matrix;
    RingNetwork ring;
    WeaveNetwork weave;
    Kind on = Kind::Ring, wanted = Kind::Ring, old = Kind::Matrix;
    Change change = Change::None;
    bool running = false, cut = false; // cut: a third network waits, what rings out is faded
    int fadeLeft = 0, fadeLength = 1;  // samples of the crossfade
    int feedDone = 0, cutLeft = 0;     // samples of the new network's share of the input; of the fade of what rings out
    int quiet = 0, quietNeeded = 1;    // samples since the old network was last heard, looked at every 64
    int gridAt = 0;
    double loudest = 0.0;
    std::size_t cleared = 0;
};

} // namespace zygote::reverb
