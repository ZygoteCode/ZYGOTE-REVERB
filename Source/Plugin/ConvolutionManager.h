#pragma once

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_events/juce_events.h>

#include "DSP/Convolution/ConvolutionNode.h"
#include "DSP/Convolution/IrRecipe.h"
#include "GUI/IrDisplay.h"
#include "Plugin/ParameterLayout.h"

#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <vector>

namespace zygote::reverb::plugin
{
/** Builds the convolution node's data off the audio thread and hands it over without locks
    (docs/CONVOLUTION_ENGINE.md section 10).

    A worker thread watches the kernel-affecting parameters (IR sources, morph, spring, start,
    length, reverse, mode, split, 4-channel order), the user's IR file and the sample rate. When they settle
    (120 ms), it loads or generates the IR, runs prepareConvolution() and publishes the result
    through one atomic pointer. The audio thread takes it with takePending(), installs it in the
    engine and acknowledges its serial number. An object is freed by the worker only when a newer
    one has been acknowledged and the engine reports it no longer in use (its kernel may still be
    fading out), so the audio thread never touches freed memory and never allocates or frees.
    Other threads (tail analysis) share the newest object through getLatest().

    Builds happen only while the convolution node is switched on (or once it has been used). */
class ConvolutionManager final : private juce::Thread
{
public:
    using InUseQuery = std::function<bool (const PreparedConvolution*)>;
    /** Fills the parameter values to build from; returns the IR file that goes with them, or an empty string
        for the one set with setUserIrFile(). Called from the worker thread. */
    using Settings = std::function<juce::String (std::array<float, kMaxParameters>&)>;

    ConvolutionManager (Settings readSettings, InUseQuery inUse);
    ~ConvolutionManager() override;

    // ---- audio thread ----------------------------------------------------------------------
    [[nodiscard]] const PreparedConvolution* takePending() noexcept { return pending.exchange (nullptr, std::memory_order_acq_rel); }
    void acknowledge (const PreparedConvolution* installed) noexcept;
    /** While the audio thread is stopped (prepareToPlay): calls install (newest object) if it was built
        for `fs`. A re-prepared engine has dropped its IR and nothing new would be built for it. */
    template <typename Install>
    void installLatest (double fs, Install&& install)
    {
        const std::lock_guard<std::mutex> lock (ownedMutex); // the worker frees nothing meanwhile
        const auto p = getLatest();
        if (p == nullptr || std::abs (p->sampleRate - fs) > 0.5)
            return;
        install (p.get());
        acknowledge (p.get());
    }

    // ---- any thread ------------------------------------------------------------------------
    void setSampleRate (double sampleRate);
    void setUserIrFile (const juce::String& path);
    [[nodiscard]] juce::String getUserIrFile() const;
    /** Renders an algorithmic setting into a true-stereo IR file in the capture folder (worker thread).
        `onDone` runs on the message thread; it is up to it to use the file. */
    void requestCapture (const std::array<float, kMaxParameters>& values, double tempoBpm,
                         std::function<void (const juce::Result&, const juce::File&)> onDone);
    [[nodiscard]] ui::IrInfo getInfo() const;
    [[nodiscard]] std::uint64_t getInfoSerial() const noexcept { return infoSerial.load (std::memory_order_acquire); }
    /** Seconds of tail the node adds (IR length, or hybrid split + tail), for the host's tail length. */
    [[nodiscard]] double getTailSeconds (double hybridDecayScale) const;
    /** Tests and tools: waits until the IR for the current parameters is published (or timeout). */
    bool waitUntilIdle (int timeoutMs);

    static juce::File getCaptureDirectory();
    /** Reads up to 12 s of a WAV / AIFF / FLAC file: 1 channel (mono), 2 (stereo), 4 (true
        stereo); 3 channels use the first 2, more than 4 the first 4. */
    static juce::Result loadIrFile (const juce::File& file, IrData& out);
    /** Writes a 32-bit float WAV file. */
    static juce::Result writeIrFile (const juce::File& file, const IrData& ir);
    /** The algorithmic part of a setting (convolution node off, wet bus only, no output
        protection, intelligent controls, ducking and freezes off) as a 4-channel true-stereo IR
        (LL, LR, RL, RR), trimmed at -100 dB, <= 10 s. With `convolution` the convolution node
        plays its part too (tail analysis). Empty soon after `cancelled` returns true. */
    static IrData renderCapture (const std::array<float, kMaxParameters>& values, double tempoBpm, double sampleRate,
                                 const PreparedConvolution* convolution = nullptr, const std::function<bool()>& cancelled = {});
    /** The node data built last (any thread); null before the first build. Stays valid while held. */
    [[nodiscard]] std::shared_ptr<const PreparedConvolution> getLatest() const;

private:
    struct Key
    {
        IrRecipe recipe { -1, -1, 0.0, {} };
        juce::String file;
        juce::int64 fileTime = 0;
        ConvolutionBuildSpec spec;
        double sampleRate = 0.0;

        [[nodiscard]] bool operator== (const Key& o) const noexcept
        {
            return recipe == o.recipe && file == o.file && fileTime == o.fileTime && spec == o.spec && sampleRate == o.sampleRate;
        }
    };
    struct CaptureRequest
    {
        std::array<float, kMaxParameters> values {};
        double tempo = 120.0;
        std::function<void (const juce::Result&, const juce::File&)> onDone;
    };

    void run() override;
    Key desiredKey (const std::array<float, kMaxParameters>& v, const juce::String& otherFile) const;
    void build (const Key& key);
    void publish (std::unique_ptr<PreparedConvolution> p);
    void collectGarbage();
    void handleCapture();
    void setInfo (ui::IrInfo info);
    void setStatus (bool busy, bool error, const juce::String& message);

    Settings readSettings;
    InUseQuery inUse;

    std::atomic<const PreparedConvolution*> pending { nullptr };
    std::atomic<std::uint64_t> installedSerial { 0 };
    std::atomic<double> sampleRate { 0.0 };
    // waitUntilIdle(): every request gets a number, the worker answers with the newest one it had seen
    // before it found nothing to do. (A flag could be set by a pass that read the old parameters.)
    std::atomic<std::uint32_t> requests { 0 }, answered { 0 };

    // Worker thread only (and the destructor, after the thread has stopped).
    std::mutex ownedMutex; // publishing and freeing against installLatest()
    std::vector<std::shared_ptr<const PreparedConvolution>> owned;
    std::uint64_t serialCounter = 0;
    Key builtKey, wantedKey;
    bool haveBuilt = false, everEnabled = false;
    juce::uint32 wantedSince = 0;
    Key cachedFileKey;
    IrData cachedFile;
    struct Generated
    {
        int source = -1;
        double sampleRate = 0.0;
        IrRecipe settings; // v0.5: what this source was generated from (spring, plate or room part)
        IrData ir;
        std::uint64_t used = 0;
    };
    std::array<Generated, 2> generated;
    std::uint64_t generatedCounter = 0;

    mutable std::mutex fileMutex;
    juce::String userFile;
    mutable std::mutex infoMutex;
    ui::IrInfo info;
    std::shared_ptr<const PreparedConvolution> latest;
    std::atomic<std::uint64_t> infoSerial { 0 };
    std::mutex captureMutex;
    std::unique_ptr<CaptureRequest> captureRequest;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ConvolutionManager)
};

} // namespace zygote::reverb::plugin
