#pragma once

#include "DSP/Reverb/FDN/FeedbackDelayNetwork.h"
#include "DSP/Reverb/Ring/RingNetwork.h"

namespace zygote::reverb
{
/** The late network in use: the ring network of v0.6 or, for the Classic sounds, the mixing-matrix network
    of v0.3 to v0.5, which this class leaves exactly as it was. Settings reach only the network in use;
    use() chooses it and tells its owner when a newly chosen one has to be given every setting. While the
    owner processes, the two crossfade over 60 ms and the one that was left is cleared in slices. */
class LateNetwork
{
public:
    static constexpr int kMaxLines = FeedbackDelayNetwork::kMaxLines;
    static constexpr double kNearInfiniteS = FeedbackDelayNetwork::kNearInfiniteS;
    [[nodiscard]] static int supportedLines (int n) noexcept { return FeedbackDelayNetwork::supportedLines (n); }

    void prepare (double sampleRate, double maxDelaySeconds);
    /** Without signal memory: only the design and the queries work, not process(). */
    void prepareForDesign (double sampleRate, double maxDelaySeconds);
    void reset (bool clearMemory = true) noexcept;
    template <typename F>
    void forEachBuffer (F&& f) noexcept
    {
        if (ringOn || idleDirty || fadeLeft > 0)
            ring.forEachBuffer (f);
        if (! ringOn || idleDirty || fadeLeft > 0)
            matrix.forEachBuffer (f);
    }

    /** Chooses the network. True: it is another one from here on and needs every setting. False with
        waiting(): the change has to wait (a crossfade or the clearing is still running); ask again later and
        leave the settings alone until then. */
    bool use (bool ringNetwork) noexcept;
    [[nodiscard]] bool waiting() const noexcept { return wantRing != ringOn; }
    [[nodiscard]] bool ready() const noexcept { return fadeLeft == 0 && ! idleDirty; }
    [[nodiscard]] bool usesRing() const noexcept { return ringOn; }

    void setStructure (const FdnStructure& s) noexcept { now ([&] (auto& n) { n.setStructure (s); }); }
    void setDelayLengths (const double* samples, int count) noexcept { now ([&] (auto& n) { n.setDelayLengths (samples, count); }); }
    void setSeed (std::uint64_t seed) noexcept { now ([&] (auto& n) { n.setSeed (seed); }); }
    void setMatrixType (FeedbackMatrixType type) noexcept { matrix.setMatrixType (type); }
    void setDecay (const DecaySpec& spec) noexcept { now ([&] (auto& n) { n.setDecay (spec); }); }
    void setModulation (double depthSamples, double rateHz) noexcept { now ([&] (auto& n) { n.setModulation (depthSamples, rateHz); }); }
    void setMotion (double depth01, double rateHz) noexcept { now ([&] (auto& n) { n.setMotion (depth01, rateHz); }); }
    void setFreeze (bool on) noexcept { now ([&] (auto& n) { n.setFreeze (on); }); }
    void setFreezeMode (FreezeMode m) noexcept { now ([&] (auto& n) { n.setFreezeMode (m); }); }
    void setFreezeModulation (bool hold) noexcept { now ([&] (auto& n) { n.setFreezeModulation (hold); }); }
    void setShimmer (const ShimmerSettings& s) noexcept { now ([&] (auto& n) { n.setShimmer (s); }); }
    /** After a row of settings (the ring builds a configuration at rest only once). */
    void settle() noexcept
    {
        if (ringOn)
            ring.settle();
    }

    void process (const double* inL, const double* inR, double* outL, double* outR, int n) noexcept;
    void process (double inL, double inR, double& outL, double& outR) noexcept { process (&inL, &inR, &outL, &outR, 1); }

    [[nodiscard]] int getNumLines() const noexcept { return ringOn ? ring.getNumLines() : matrix.getNumLines(); }
    [[nodiscard]] double getDelayLength (int line) const noexcept { return ringOn ? ring.getDelayLength (line) : matrix.getDelayLength (line); }
    [[nodiscard]] double maxLoopGain() const noexcept { return ringOn ? ring.maxLoopGain() : matrix.maxLoopGain(); }
    /** Upper bound of the gain of the network; at least 1 - `least` is assumed of what a loop loses. */
    [[nodiscard]] double gainBound (double least) const noexcept { return ringOn ? ring.gainBound() : matrix.outputNorm() / std::max (1.0 - matrix.maxLoopGain(), least); }
    [[nodiscard]] double lineLoopGainDb (int line, double freqHz) const noexcept { return ringOn ? ring.lineLoopGainDb (line, freqHz) : matrix.lineLoopGainDb (line, freqHz); }
    [[nodiscard]] double reverberationTime (double freqHz, int slope = 0) const noexcept { return ringOn ? ring.reverberationTime (freqHz, slope) : matrix.reverberationTime (freqHz, slope); }
    [[nodiscard]] bool isDesigning() const noexcept { return ringOn ? ring.isDesigning() : matrix.isDesigning(); }

private:
    template <typename F>
    void now (F&& f) noexcept
    {
        if (ringOn)
            f (ring);
        else
            f (matrix);
    }

    FeedbackDelayNetwork matrix;
    RingNetwork ring;
    bool ringOn = true, wantRing = true, running = false;
    bool idleDirty = false;     // the network that is not in use still holds its last sound
    std::size_t idleCleared = 0;
    int fadeLeft = 0, fadeLength = 1; // samples of the crossfade to the other network
};

} // namespace zygote::reverb
