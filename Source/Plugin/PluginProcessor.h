#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "DSP/Engine/ModSources.h"
#include "DSP/Reverb/Diffusion/AllpassDiffuser.h"
#include "DSP/Engine/ParameterMapping.h"
#include "DSP/Engine/ZusteEngine.h"
#include "Plugin/ConvolutionManager.h"
#include "Plugin/ParameterLayout.h"
#include "Plugin/TailAnalyzer.h"
#include "Presets/PresetManager.h"
#include "Plugin/EditHistory.h"

namespace zygote::reverb::plugin
{
/** Lock-free values published by the audio thread once per block and read by the GUI.
    Peaks are maxima since the last GUI read (raise with compare-exchange, take with exchange),
    so no short event is lost whatever the host block size. Other fields hold the latest value. */
struct MeterState
{
    std::atomic<float> inputPeak[2] {}, outputPeak[2] {}, wetPeak[2] {};
    std::atomic<float> guardReductionDb {}, protectionReductionDb {};
    std::atomic<float> wetCorrelation { 1.0f };
    // v0.5 correlation meters: energy sums since the last read (L^2, R^2, LR) of the wet and the output
    std::atomic<double> wetSums[3] {}, outputSums[3] {};
    std::atomic<int> paused { 0 };            // v0.5: 1 while the engine rests on silence
    std::atomic<int> stabilityStatus { 0 };   // StabilityReport::Status
    std::atomic<float> gainBound {}, marginDb {};
    std::atomic<int> cycleMask { 0 };         // bit n: node n lies on a feedback cycle
    std::atomic<int> numInputChannels { 2 };
    // Intelligent controls (maxima of the gain reductions since the last GUI read, dB).
    std::atomic<float> duckDb {}, transientGuardDb {}, deEssDb {}, lowMidDb {}, dampingDb {};
    std::atomic<int> sidechainConnected { 0 }, sidechainMissing { 0 };
    std::atomic<float> sidechainPeak {}; // maximum since the last GUI read

    static void raise (std::atomic<float>& a, float v) noexcept
    {
        float current = a.load (std::memory_order_relaxed);
        while (v > current && ! a.compare_exchange_weak (current, v, std::memory_order_relaxed)) {}
    }
    static float take (std::atomic<float>& a) noexcept { return a.exchange (0.0f, std::memory_order_relaxed); }
};

/** ZYGOTE REVERB audio processor (JUCE side). All signal processing lives in the JUCE-independent
    zygote_reverb_dsp library; this class adapts host callbacks, parameters, tempo, state and
    meters to it. Buses: main input (mono or stereo), stereo output, optional sidechain input
    (mono or stereo, off by default) that can key the reverb ducking. Latency: 0 samples. */
class ZygoteReverbProcessor final : public juce::AudioProcessor, public HasEditHistory
{
public:
    ZygoteReverbProcessor();
    ~ZygoteReverbProcessor() override;

    void prepareToPlay (double sampleRate, int maximumExpectedSamplesPerBlock) override;
    void releaseResources() override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    using AudioProcessor::processBlockBypassed;

    bool hasEditor() const override { return true; }
    const juce::String getName() const override;
    bool acceptsMidi() const override { return true; } // v0.5: MIDI freeze and morph
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override;

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorParameter* getBypassParameter() const override;

    juce::AudioProcessorValueTreeState& getValueTreeState() noexcept { return state; }
    MeterState& getMeters() noexcept { return meters; }

    /** Message thread: current plain parameter values in specs() order. */
    void readParameters (std::array<float, kMaxParameters>& out) const noexcept { reader.read (out); }
    /** Message thread: tempo used for synchronised times (last value seen by the audio thread). */
    double getLastTempo() const noexcept { return lastTempo.load (std::memory_order_relaxed); }
    double getCurrentSampleRate() const noexcept { return currentSampleRate.load (std::memory_order_relaxed); }

    /** Created on first use, on the message thread (it reads preset files). */
    presets::PresetManager& getPresetManager();

    /** v0.5 undo / redo and A/B compare of the user's edits (message thread). */
    EditHistory& getEditHistory() noexcept override { return *history; }
    /** v0.5 live analyser feed (input, wet bus, output). */
    const SpectrumTap& getSpectrumTap() const noexcept { return *spectrum; }
    /** Message thread: hands the inactive A/B slot to the audio thread for the A/B Morph control
        (called after every A/B change and when a session is restored). */
    void refreshMorphTarget();
    /** Message thread: whether MIDI currently holds the freeze, and the morph MIDI asks for (-1: none). */
    bool isMidiFreezing() const noexcept { return midiFreezeOn.load (std::memory_order_relaxed); }
    /** v0.5 modulation matrix: what slot `s` adds to its target now (normalised, -1 .. 1), and the
        current values of the LFOs (-1 .. 1) and of the envelope (0 .. 1). Message thread. */
    float getModulation (int slot) const noexcept { return modShown[(std::size_t) juce::jlimit (0, params::kModSlots - 1, slot)].load (std::memory_order_relaxed); }
    float getModSource (int source) const noexcept { return sourceShown[(std::size_t) juce::jlimit (0, 2, source)].load (std::memory_order_relaxed); }
    /** v0.5: size of the editor relative to its base size (kept with the session). */
    float getUiScale() const noexcept { return uiScale.load (std::memory_order_relaxed); }
    void setUiScale (float s) noexcept { uiScale.store (s, std::memory_order_relaxed); }
    float getMidiMorph() const noexcept { return midiMorph.load (std::memory_order_relaxed); }

    /** Background builder of the convolution node's IR data. */
    ConvolutionManager& getConvolutionManager() noexcept { return *convolution; }
    /** Background analysis of the tail of the current setting (EQ panel, TAIL page). */
    TailAnalyzer& getTailAnalyzer() noexcept { return tailAnalyzer; }
    /** Records tails from the audio for it (switched on by the TAIL page). */
    TailRecorder& getTailRecorder() noexcept { return tailRecorder; }

protected:
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

private:
    juce::AudioProcessorEditor* createEditor() override;
    void publishMeters() noexcept;
    void handleMidi (const juce::MidiBuffer& midi) noexcept;
    void mapSettings (double tempo) noexcept;
    void updateRestTime() noexcept;
    bool restOnSilence (juce::AudioBuffer<float>& buffer, int channels, bool sounding, bool changed) noexcept;
    void raisePeaks (std::atomic<float>* meter, const juce::AudioBuffer<float>& buffer, int channels) noexcept;
    // v0.5 surround and immersive layouts (up to 9.1.6)
    void configureChannels();
    void renderSurround (juce::AudioBuffer<float>& buffer, const float* sidechainL, const float* sidechainR, float loudestInput) noexcept;
    void applyMorph (std::array<float, kMaxParameters>& values) noexcept;
    void applyModulation (std::array<float, kMaxParameters>& values, int samples, float inputPeak) noexcept;

    juce::AudioProcessorValueTreeState state;
    ParameterReader reader;
    std::unique_ptr<ZusteEngine> engine = std::make_unique<ZusteEngine>(); // (large: on the heap)
    std::unique_ptr<SpectrumTap> spectrum = std::make_unique<SpectrumTap>(); // v0.5 analyser feed (96 kB: on the heap)
    MeterState meters;
    std::array<float, kMaxParameters> snapshot {};
    // Audio thread: the settings mapped last and what they were mapped from (mapped only on change).
    std::array<float, kMaxParameters> mappedValues {};
    double mappedTempo = 0.0;
    reverb::EngineSettings mappedSettings;
    juce::AudioParameterBool* bypassParameter = nullptr;
    std::unique_ptr<presets::PresetManager> presetManager;
    std::unique_ptr<ConvolutionManager> convolution; // after the engine: destroyed first
    TailRecorder tailRecorder;
    TailAnalyzer tailAnalyzer;                       // worker joined on destruction

    // Soft bypass (20 ms crossfade) with a pre-allocated dry copy.
    int maxBlock = 1; // longest block the buffers hold
    juce::AudioBuffer<float> dryCopy;       // every channel of the main bus
    juce::AudioBuffer<float> sidechainCopy; // read before the mono-input copy can overwrite it
    double bypassMix = 0.0, bypassStep = 0.0;
    bool engineIdle = false;

    std::atomic<double> lastTempo { 120.0 }, currentSampleRate { 48000.0 };

    // v0.5 undo / A/B and the A/B Morph: the inactive slot as plain values (specs order), handed to
    // the audio thread under a spin lock it only ever tries (a busy lock keeps the last copy).
    std::unique_ptr<EditHistory> history;
    std::vector<juce::RangedAudioParameter*> ranged;  // specs order
    std::vector<unsigned char> morphKind;            // 0 not morphed, 1 continuous, 2 switched at half way
    juce::SpinLock morphLock;
    std::array<float, kMaxParameters> morphTargetShared {}, morphTarget {};
    bool morphTargetValidShared = false, morphTargetValid = false;
    // MIDI (audio thread state; atomics for the editor)
    int heldNotes = 0, lastFreezeMode = 0;
    bool midiToggle = false;
    float midiMorphValue = -1.0f;                    // 0 .. 1 once a CC arrived
    std::atomic<bool> midiFreezeOn { false };
    std::atomic<float> uiScale { 1.0f };
    // v0.5 multichannel: role of every output channel, its decorrelator, the stereo downmix
    struct ChannelRole
    {
        int kind = 0;       // 0 front left/right (the engine's wet itself), 1 centre, 2 LFE, 3 surround, 4 height
        int side = 0;       // -1 left, 0 centre, +1 right
        float inWeight = 0.0f; // weight in the downmix fed to the engine
    };
    std::vector<ChannelRole> roles;
    std::vector<std::unique_ptr<AllpassDiffuser>> decorrelators;
    int cleanDecorrelators = 0; // how many are clear since the bypass (one per block)
    juce::AudioBuffer<float> downmix;
    juce::SmoothedValue<float> multiDry, wetLevel[3]; // dry x output gain; centre / surround / height wet
    // v0.5 modulation matrix
    ModSources modSources;
    double hostPpq = -1.0; // beat position while the host plays (-1: unknown or stopped)
    std::array<std::atomic<float>, params::kModSlots> modShown {};
    std::array<std::atomic<float>, 3> sourceShown {};
    // v0.5 pause on silence: samples of silent input and of silent output so far, the time after
    // which the engine may rest, the same for the settings mapped last, and the controls (before
    // modulation) of the last block.
    double silentInput = 0.0, silentOutput = 0.0, restAfterS = 1.0e9, tailNowS = 1.0e9;
    std::array<float, kMaxParameters> settledValues {};
    std::atomic<float> midiMorph { -1.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ZygoteReverbProcessor)
};

} // namespace zygote::reverb::plugin
