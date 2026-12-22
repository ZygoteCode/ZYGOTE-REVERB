#include "Plugin/PluginProcessor.h"

#include "DSP/Analysis/TailEstimate.h"

#include "Plugin/PluginEditor.h"

#include <limits>

namespace zygote::reverb::plugin
{
namespace
{
    constexpr double kBypassFadeS = 0.020;
    constexpr int kOfflineIrWaitMs = 30000;
    constexpr const char* kStateVersionProperty = "stateVersion";
    constexpr const char* kIrFileProperty = "convIrFile";
} // namespace

ZygoteReverbProcessor::ZygoteReverbProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                          .withInput ("Sidechain", juce::AudioChannelSet::stereo(), false)),
      state (*this, nullptr, "PARAMETERS", createParameterLayout()),
      reader (state)
{
    bypassParameter = dynamic_cast<juce::AudioParameterBool*> (state.getParameter ("bypass"));
    (void) params::sendIndex (0, 0);          // initialise the static tables off the audio thread
    (void) params::defaultSend (0, 0);
    state.state.setProperty (kStateVersionProperty, kStateVersion, nullptr);
    convolution = std::make_unique<ConvolutionManager> (reader, [this] (const PreparedConvolution* p) { return engine.isConvolutionInUse (p); });
}

ZygoteReverbProcessor::~ZygoteReverbProcessor() = default;

const juce::String ZygoteReverbProcessor::getName() const { return "ZYGOTE REVERB"; }

bool ZygoteReverbProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo())
        return false;
    if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo())
        return false;
    if (layouts.inputBuses.size() > 1)
    {
        const auto sidechain = layouts.getChannelSet (true, 1);
        return sidechain.isDisabled() || sidechain == juce::AudioChannelSet::mono() || sidechain == juce::AudioChannelSet::stereo();
    }
    return true;
}

void ZygoteReverbProcessor::prepareToPlay (double sampleRate, int maximumExpectedSamplesPerBlock)
{
    currentSampleRate.store (sampleRate, std::memory_order_relaxed);
    engine.prepare (sampleRate, maximumExpectedSamplesPerBlock); // drops IR data built for another rate
    convolution->setSampleRate (sampleRate);                    // ... and the builder makes new data
    reader.read (snapshot);
    mappedValues = snapshot;
    mappedTempo = lastTempo.load();
    mappedSettings = params::mapToEngine (snapshot.data(), mappedTempo, sampleRate);
    engine.setSettings (mappedSettings);
    // Rendering offline can wait for the IR of this rate; playing starts without it if need be.
    if (isNonRealtime())
        convolution->waitUntilIdle (kOfflineIrWaitMs);
    convolution->installLatest (sampleRate, [this] (const PreparedConvolution* p) { engine.setConvolution (p); });
    engine.reset();
    dryCopy.setSize (2, std::max (maximumExpectedSamplesPerBlock, 1), false, true, false);
    sidechainCopy.setSize (2, std::max (maximumExpectedSamplesPerBlock, 1), false, true, false);
    bypassStep = 1.0 / (kBypassFadeS * sampleRate);
    bypassMix = (bypassParameter != nullptr && bypassParameter->get()) ? 1.0 : 0.0;
    engineIdle = bypassMix >= 1.0;
    tailRecorder.prepare (sampleRate);
    setLatencySamples (engine.getLatencySamples());
}

void ZygoteReverbProcessor::releaseResources() {}

void ZygoteReverbProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int inChannels = getMainBusNumInputChannels();
    meters.numInputChannels.store (inChannels, std::memory_order_relaxed);
    if (n <= 0 || buffer.getNumChannels() < 2)
        return;

    // Sidechain first: with a mono main input its first channel shares a buffer slot with the
    // right output, which the mono copy below overwrites.
    const float* sidechainL = nullptr;
    const float* sidechainR = nullptr;
    if (auto* bus = getBus (true, 1); bus != nullptr && bus->isEnabled() && n <= sidechainCopy.getNumSamples())
    {
        const auto sidechain = getBusBuffer (buffer, true, 1);
        if (const int sc = sidechain.getNumChannels(); sc > 0)
        {
            sidechainCopy.copyFrom (0, 0, sidechain, 0, 0, n);
            sidechainCopy.copyFrom (1, 0, sidechain, std::min (1, sc - 1), 0, n);
            sidechainL = sidechainCopy.getReadPointer (0);
            sidechainR = sidechainCopy.getReadPointer (1);
            MeterState::raise (meters.sidechainPeak, std::max (sidechainCopy.getMagnitude (0, 0, n), sidechainCopy.getMagnitude (1, 0, n)));
        }
    }
    meters.sidechainConnected.store (sidechainL != nullptr ? 1 : 0, std::memory_order_relaxed);
    if (inChannels == 1)
        buffer.copyFrom (1, 0, buffer, 0, 0, n); // mono in: both engine inputs get the signal

    if (auto* head = getPlayHead())
        if (auto pos = head->getPosition())
            if (auto bpm = pos->getBpm(); bpm.hasValue() && *bpm > 0.0)
                lastTempo.store (*bpm, std::memory_order_relaxed);

    float loudestInput = 0.0f;
    for (int c = 0; c < 2; ++c)
    {
        const float peak = buffer.getMagnitude (c, 0, n);
        MeterState::raise (meters.inputPeak[c], peak);
        loudestInput = std::max (loudestInput, peak);
    }

    const double bypassTarget = (bypassParameter != nullptr && bypassParameter->get()) ? 1.0 : 0.0;
    if (bypassTarget >= 1.0 && bypassMix >= 1.0)
    {
        if (! engineIdle)
        {
            engine.beginReset(); // a later un-bypass starts from silence, not from a stale tail
            engineIdle = true;
        }
        engine.continueReset (n);
        for (int c = 0; c < 2; ++c)
            MeterState::raise (meters.outputPeak[c], buffer.getMagnitude (c, 0, n));
        return;
    }
    engineIdle = false;

    const bool fading = bypassTarget > 0.0 || bypassMix > 0.0;
    if (fading && n <= dryCopy.getNumSamples())
        for (int c = 0; c < 2; ++c)
            dryCopy.copyFrom (c, 0, buffer, c, 0, n);

    if (! engine.isConvolutionCrossfading())
        if (const auto* prepared = convolution->takePending())
        {
            engine.setConvolution (prepared); // lock-free hand-off; the builder frees old data later
            convolution->acknowledge (prepared);
        }
    reader.read (snapshot);
    if (const double tempo = lastTempo.load (std::memory_order_relaxed); tempo != mappedTempo || snapshot != mappedValues)
    {
        mappedSettings = params::mapToEngine (snapshot.data(), tempo, getSampleRate());
        mappedValues = snapshot;
        mappedTempo = tempo;
    }
    engine.setSettings (mappedSettings);
    engine.process (buffer.getWritePointer (0), buffer.getWritePointer (1), n, sidechainL, sidechainR);

    if (fading && n <= dryCopy.getNumSamples())
    {
        float* l = buffer.getWritePointer (0);
        float* r = buffer.getWritePointer (1);
        const float* dl = dryCopy.getReadPointer (0);
        const float* dr = dryCopy.getReadPointer (1);
        for (int i = 0; i < n; ++i)
        {
            bypassMix = (bypassMix < bypassTarget) ? std::min (bypassTarget, bypassMix + bypassStep)
                                                   : std::max (bypassTarget, bypassMix - bypassStep);
            l[i] += (float) bypassMix * (dl[i] - l[i]);
            r[i] += (float) bypassMix * (dr[i] - r[i]);
        }
    }
    publishMeters();
    tailRecorder.process (loudestInput, buffer.getReadPointer (0), buffer.getReadPointer (1), n);
    for (int c = 0; c < 2; ++c)
        MeterState::raise (meters.outputPeak[c], buffer.getMagnitude (c, 0, n));
}

void ZygoteReverbProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    // Zero latency: passing the input through unchanged is the exact bypass.
    if (getMainBusNumInputChannels() == 1 && buffer.getNumChannels() >= 2)
        buffer.copyFrom (1, 0, buffer, 0, 0, buffer.getNumSamples());
}

void ZygoteReverbProcessor::publishMeters() noexcept
{
    const auto& t = engine.getTelemetry();
    for (int c = 0; c < 2; ++c)
        MeterState::raise (meters.wetPeak[c], t.wetPeak[c]);
    MeterState::raise (meters.guardReductionDb, t.guardReductionDb);
    MeterState::raise (meters.protectionReductionDb, t.protectionReductionDb);
    MeterState::raise (meters.duckDb, t.duckDb);
    MeterState::raise (meters.transientGuardDb, t.transientGuardDb);
    MeterState::raise (meters.deEssDb, t.deEssDb);
    MeterState::raise (meters.lowMidDb, t.lowMidDb);
    MeterState::raise (meters.dampingDb, t.dampingDb);
    meters.sidechainMissing.store (t.sidechainMissing ? 1 : 0, std::memory_order_relaxed);
    meters.wetCorrelation.store (t.wetCorrelation, std::memory_order_relaxed);
    meters.stabilityStatus.store ((int) t.stability.status, std::memory_order_relaxed);
    meters.gainBound.store ((float) t.stability.gainBound, std::memory_order_relaxed);
    meters.marginDb.store ((float) t.stability.marginDb, std::memory_order_relaxed);
    int mask = 0;
    for (int i = 0; i < kNumNodes; ++i)
        if (t.stability.inCycle[(std::size_t) i])
            mask |= 1 << i;
    meters.cycleMask.store (mask, std::memory_order_relaxed);
}

double ZygoteReverbProcessor::getTailLengthSeconds() const
{
    std::array<float, kMaxParameters> v {};
    reader.read (v);
    return estimateTailSeconds (v.data(), lastTempo.load (std::memory_order_relaxed), convolution->getTailSeconds (v[(std::size_t) params::convTailDecay]));
}

juce::AudioProcessorParameter* ZygoteReverbProcessor::getBypassParameter() const { return bypassParameter; }

void ZygoteReverbProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto copy = state.copyState();
    copy.setProperty (kStateVersionProperty, kStateVersion, nullptr);
    copy.setProperty (kIrFileProperty, convolution->getUserIrFile(), nullptr);
    if (auto xml = copy.createXml())
        copyXmlToBinary (*xml, destData);
}

void ZygoteReverbProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            // Parameters an older state does not know get their defaults, whatever this instance
            // was set to before; sessions saved before v0.4 keep the sound engine they were made with,
            // and so do sessions of v0.4 made with its "Current" engine (now Classic 0.4).
            const int version = (int) tree.getProperty (kStateVersionProperty, 1);
            const bool beforeEngines = version < 2;
            if (version == 2)
                if (auto engineParam = tree.getChildWithProperty ("id", "engine"); engineParam.isValid())
                    if ((int) std::lround ((double) engineParam.getProperty ("value", 0.0)) == 0)
                        engineParam.setProperty ("value", 2.0f, nullptr);
            for (auto* p : getParameters())
                if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p))
                    if (const auto id = ranged->getParameterID(); ! tree.getChildWithProperty ("id", id).isValid())
                    {
                        juce::ValueTree missing ("PARAM");
                        missing.setProperty ("id", id, nullptr);
                        const bool classic = beforeEngines && id == "engine";
                        missing.setProperty ("value", classic ? 1.0f : ranged->convertFrom0to1 (ranged->getDefaultValue()), nullptr);
                        tree.appendChild (missing, nullptr);
                    }
            state.replaceState (tree);
            state.state.setProperty (kStateVersionProperty, kStateVersion, nullptr);
            convolution->setUserIrFile (tree.getProperty (kIrFileProperty).toString());
        }
}

presets::PresetManager& ZygoteReverbProcessor::getPresetManager()
{
    if (presetManager == nullptr)
    {
        presetManager = std::make_unique<presets::PresetManager> (state);
        presetManager->getIrFile = [this] { return convolution->getUserIrFile(); };
        presetManager->setIrFile = [this] (const juce::String& f) { convolution->setUserIrFile (f); };
    }
    return *presetManager;
}

juce::AudioProcessorEditor* ZygoteReverbProcessor::createEditor() { return new ZygoteReverbEditor (*this); }

} // namespace zygote::reverb::plugin

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new zygote::reverb::plugin::ZygoteReverbProcessor(); }
