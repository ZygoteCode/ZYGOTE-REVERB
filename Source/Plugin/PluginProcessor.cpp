#include "Plugin/PluginProcessor.h"

#include "DSP/Analysis/TailEstimate.h"

#include "Plugin/PluginEditor.h"

#include <cmath>
#include <limits>

namespace zygote::reverb::plugin
{
namespace
{
    constexpr double kBypassFadeS = 0.020;
    constexpr int kOfflineIrWaitMs = 30000;
    constexpr const char* kStateVersionProperty = "stateVersion";
    constexpr const char* kIrFileProperty = "convIrFile";
    constexpr float kSilence = 1.0e-6f; // -120 dBFS (v0.5 pause on silence)
    constexpr double kNeverS = 1.0e9;   // rest time of a tail that does not end (freeze)
    constexpr int kSurroundChunk = 512; // samples of a surround block rendered at a time
    constexpr double kClapInfiniteTailS = 10000.0; // above 2^31 samples the CLAP wrapper would overflow
} // namespace

ZygoteReverbProcessor::ZygoteReverbProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                          .withInput ("Sidechain", juce::AudioChannelSet::stereo(), false)),
      state (*this, nullptr, "PARAMETERS", createParameterLayout()),
      reader (state),
      isClap (juce::File::getSpecialLocation (juce::File::currentExecutableFile).hasFileExtension ("clap"))
{
    bypassParameter = dynamic_cast<juce::AudioParameterBool*> (state.getParameter ("bypass"));
    (void) params::sendIndex (0, 0);          // initialise the static tables off the audio thread
    (void) params::defaultSend (0, 0);
    (void) params::modulationTargets();
    state.state.setProperty (kStateVersionProperty, kStateVersion, nullptr);
    morphControl = state.getRawParameterValue ("abMorph");

    engine->setSpectrumTap (spectrum.get()); // v0.5 live analyser
    // v0.5 undo / redo and A/B: bypass is never recorded; A/B leaves the session settings alone.
    history = std::make_unique<EditHistory> (
        *this, [] (const juce::String& id) { return id == "bypass"; },
        [] (const juce::String& id) { return isExcludedFromPresets (id) && id != "bypass"; });
    history->getContext = [this] { return describeContext(); };
    history->setContext = [this] (const juce::String& context) { restoreContext (context); };
    assistant = std::make_unique<AssistantSession> (state, *spectrum, *history, audition, [this] { return getCurrentSampleRate(); }, [this] { return getLastTempo(); });
    // A/B Morph: which parameters move continuously, which switch half way, which stay.
    const auto& table = params::specs();
    for (std::size_t i = 0; i < table.size() && i < (std::size_t) kMaxParameters; ++i)
    {
        auto* p = dynamic_cast<juce::RangedAudioParameter*> (state.getParameter (juce::String (table[i].id)));
        ranged.push_back (p);
        const bool fixed = p == nullptr || isExcludedFromPresets (juce::String (table[i].id));
        morphKind.push_back (fixed ? 0 : (table[i].kind == params::Kind::Float ? 1 : 2));
    }
    // Last: its thread starts at once and reads the settings through readForImpulse().
    convolution = std::make_unique<ConvolutionManager> ([this] (std::array<float, kMaxParameters>& v) { return readForImpulse (v); },
                                                        [this] (const PreparedConvolution* p) { return engine->isConvolutionInUse (p); });
}

ZygoteReverbProcessor::~ZygoteReverbProcessor()
{
    convolution.reset(); // stops its thread while everything it reads still exists
}

juce::String ZygoteReverbProcessor::describeContext() const
{
    auto* o = new juce::DynamicObject();
    const juce::var v (o);
    o->setProperty ("preset", presets::PresetManager::nameIn (state));
    o->setProperty ("ir", convolution != nullptr ? convolution->getUserIrFile() : juce::String());
    if (const auto taken = spaceTaker.describe(); taken.isNotEmpty())
        o->setProperty ("space", taken); // v0.7: what of a recording's space is in force
    return juce::JSON::toString (v, true);
}

void ZygoteReverbProcessor::restoreContext (const juce::String& context)
{
    const auto v = juce::JSON::parse (context);
    if (! v.isObject())
        return;
    presets::PresetManager::setNameIn (state, v.getProperty ("preset", {}).toString());
    spaceTaker.restore (v.getProperty ("space", {}).toString());
    if (const auto file = v.getProperty ("ir", {}).toString(); file != convolution->getUserIrFile())
        convolution->setUserIrFile (file);
}

const juce::String ZygoteReverbProcessor::getName() const { return "ZYGOTE REVERB"; }

bool ZygoteReverbProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    if (out.size() > 2)
    {
        // v0.5: surround and immersive layouts up to 9.1.6 (16 channels), the same set in and out,
        // with a left and a right channel (the engine's stereo wet goes there).
        if (in != out || out.size() > 16 || out.getChannelIndexForType (juce::AudioChannelSet::left) < 0
            || out.getChannelIndexForType (juce::AudioChannelSet::right) < 0)
            return false;
    }
    else if (out != juce::AudioChannelSet::stereo())
        return false;
    else if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo())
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
    maxBlock = std::max (maximumExpectedSamplesPerBlock, 1);
    engine->prepare (sampleRate, maximumExpectedSamplesPerBlock); // drops IR data built for another rate
    engine->setSpectrumTap (spectrum.get(), getMainBusNumOutputChannels() <= 2);
    convolution->setSampleRate (sampleRate); // ... and the builder makes new data
    for (auto* s : { &multiDry, &wetLevel[0], &wetLevel[1], &wetLevel[2] })
        s->reset (sampleRate, 0.020);
    configureChannels();
    applyCurrentSettings();
    // Rendering offline can wait for the IR of this rate; playing starts without it if need be.
    if (isNonRealtime())
        convolution->waitUntilIdle (kOfflineIrWaitMs);
    convolution->installLatest (sampleRate, [this] (const PreparedConvolution* p) { engine->setConvolution (p); });
    updateRestTime();
    engine->reset();
    bypassStep = 1.0 / (kBypassFadeS * sampleRate);
    bypassMix = (bypassParameter != nullptr && bypassParameter->get()) ? 1.0 : 0.0;
    engineIdle = bypassMix >= 1.0;
    tailRecorder.prepare (sampleRate);
    dryCopy.setSize (std::max (2, getMainBusNumOutputChannels()), maxBlock, false, true, false);
    sidechainCopy.setSize (2, maxBlock, false, true, false);
    downmix.setSize (2, kSurroundChunk, false, true, false);
    soundedSinceReset = false;
    prepared = true;
    setLatencySamples (engine->getLatencySamples());
}

void ZygoteReverbProcessor::applyCurrentSettings() noexcept
{
    // Playing starts here: no note is held, no controller has moved, the LFOs are at their start. The engine
    // begins with the setting that is heard (morph and modulation included), without a glide.
    heldNotes.reset();
    midiToggle = false;
    midiMorphValue = -1.0f;
    midiFreezeOn.store (false, std::memory_order_relaxed);
    midiMorph.store (-1.0f, std::memory_order_relaxed);
    sidechainHeard = false;
    silentInput = silentOutput = 0.0;
    hostPpq = -1.0;
    modSources.prepare (currentSampleRate.load (std::memory_order_relaxed));
    readForAudio();
    settledValues = snapshot;
    lastMorphControl = snapshot[(std::size_t) params::abMorph];
    for (auto& s : sourceShown)
        s.store (0.0f, std::memory_order_relaxed);
    applyMorph (snapshot);
    applyModulation (snapshot, 0, 0.0f);
    mapSettings (lastTempo.load (std::memory_order_relaxed));
    engine->setSettings (getMainBusNumOutputChannels() > 2 ? surroundSettings() : mappedSettings);
    for (auto* s : { &multiDry, &wetLevel[0], &wetLevel[1], &wetLevel[2] })
        s->setCurrentAndTargetValue (s->getTargetValue());
}

void ZygoteReverbProcessor::readForAudio() noexcept
{
    reader.read (snapshot);
    if (! isNonRealtime()) // (a render is made with what the controls say, whatever is being compared)
        audition.apply (snapshot.data());
}

void ZygoteReverbProcessor::reset()
{
    // VST3 calls it between two runs of the audio thread, CLAP on it; the lock is for hosts that do not
    // keep to that. Nothing is cleared when nothing has sounded.
    const juce::ScopedLock lock (getCallbackLock());
    if (! prepared)
        return;
    applyCurrentSettings();
    tailRecorder.endOfTail();
    bypassMix = (bypassParameter != nullptr && bypassParameter->get()) ? 1.0 : 0.0;
    if (! soundedSinceReset)
        return;
    engine->reset();
    for (auto& d : decorrelators)
        d->reset();
    cleanDecorrelators = (int) decorrelators.size();
    engineIdle = bypassMix >= 1.0;
    soundedSinceReset = false;
}

void ZygoteReverbProcessor::releaseResources() {}

void ZygoteReverbProcessor::handleMidi (const juce::MidiBuffer& midi) noexcept
{
    // MIDI Freeze: Hold keeps the tail frozen while any note is down; Toggle flips it at each note-on.
    // MIDI Morph CC: the chosen controller drives the A/B Morph (0 .. 127 -> 0 .. 100 %) until the
    // Morph control itself moves, by hand or by automation.
    const int freezeMode = (int) std::lround (snapshot[(std::size_t) params::midiFreeze]);
    constexpr int kCc[6] = { -1, 1, 2, 4, 11, 64 };
    const int cc = kCc[std::clamp ((int) std::lround (snapshot[(std::size_t) params::midiMorphCc]), 0, 5)];
    if (freezeMode != lastFreezeMode)
    {
        heldNotes.reset(); // a new mode starts unfrozen
        midiToggle = false;
        lastFreezeMode = freezeMode;
    }
    if (const float control = snapshot[(std::size_t) params::abMorph]; control != lastMorphControl)
    {
        lastMorphControl = control;
        midiMorphValue = -1.0f;
    }
    for (const auto event : midi)
    {
        if (event.numBytes != 3)
            continue; // (a note or a controller; a copy of a long SysEx message would allocate)
        const int kind = event.data[0] & 0xf0, channel = event.data[0] & 0x0f, number = event.data[1] & 0x7f, value = event.data[2] & 0x7f;
        const auto note = (std::size_t) (channel * 128 + number);
        if (kind == 0x90 && value > 0)
        {
            heldNotes.set (note);
            if (freezeMode == 2)
                midiToggle = ! midiToggle;
        }
        else if (kind == 0x90 || kind == 0x80)
            heldNotes.reset (note);
        else if (kind == 0xb0 && (number == 120 || number == 123)) // all sound off, all notes off
            for (int k = 0; k < 128; ++k)
                heldNotes.reset ((std::size_t) (channel * 128 + k));
        else if (kind == 0xb0 && number == cc)
            midiMorphValue = (float) value / 127.0f;
    }
    if (freezeMode == 0)
    {
        heldNotes.reset();
        midiToggle = false;
    }
    if (cc < 0)
        midiMorphValue = -1.0f;
    const bool freezing = freezeMode == 1 ? heldNotes.any() : (freezeMode == 2 && midiToggle);
    midiFreezeOn.store (freezing, std::memory_order_relaxed);
    midiMorph.store (midiMorphValue, std::memory_order_relaxed);
    if (freezing)
        snapshot[(std::size_t) params::freeze] = 1.0f;
    if (midiMorphValue >= 0.0f)
        snapshot[(std::size_t) params::abMorph] = 100.0f * midiMorphValue;
}

void ZygoteReverbProcessor::applyMorph (std::array<float, kMaxParameters>& values) noexcept
{
    {
        const juce::SpinLock::ScopedTryLockType lock (morphLock);
        if (lock.isLocked())
        {
            morphTarget = morphTargetShared;
            morphTargetValid = morphTargetValidShared;
        }
    }
    // Slots of the modulation matrix that move the morph itself act here, with the sources as they
    // were at the end of the last block (the others follow the morphed settings).
    float m = values[(std::size_t) params::abMorph] * 0.01f;
    const auto& targets = params::modulationTargets();
    for (int s = 0; s < params::kModSlots; ++s)
    {
        const auto target = (std::size_t) std::max (0L, std::lround (values[(std::size_t) params::modTargetIndex (s)]));
        const int src = juce::jlimit (0, 3, (int) std::lround (values[(std::size_t) params::modSourceIndex (s)]));
        if (src > 0 && target < targets.size() && targets[target] == params::abMorph)
            m += 0.01f * values[(std::size_t) params::modAmountIndex (s)] * sourceShown[(std::size_t) (src - 1)].load (std::memory_order_relaxed);
    }
    if (morphTargetValid)
        morphValues (values, morphTarget, std::clamp (m, 0.0f, 1.0f));
}

void ZygoteReverbProcessor::morphValues (std::array<float, kMaxParameters>& values, const std::array<float, kMaxParameters>& target, float m) const noexcept
{
    if (m <= 0.0f)
        return;
    // Continuous parameters move along their own (skewed) range; choices, switches and integers
    // take the other slot's value from half way on.
    for (std::size_t i = 0; i < morphKind.size(); ++i)
    {
        if (morphKind[i] == 0)
            continue;
        const float a = values[i], b = target[i];
        if (a == b)
            continue;
        if (morphKind[i] == 2)
            values[i] = m >= 0.5f ? b : a;
        else
        {
            const float na = ranged[i]->convertTo0to1 (a), nb = ranged[i]->convertTo0to1 (b);
            values[i] = ranged[i]->convertFrom0to1 (na + m * (nb - na));
        }
    }
}

float ZygoteReverbProcessor::getMorph() const noexcept
{
    const float byMidi = midiMorph.load (std::memory_order_relaxed);
    return std::clamp (byMidi >= 0.0f ? byMidi : 0.01f * morphControl->load (std::memory_order_relaxed), 0.0f, 1.0f);
}

void ZygoteReverbProcessor::readHeard (std::array<float, kMaxParameters>& out) const
{
    readOnTrial (out);
    const float m = getMorph();
    if (m <= 0.0f)
        return;
    std::array<float, kMaxParameters> target;
    {
        const juce::SpinLock::ScopedLockType lock (morphLock);
        if (! morphTargetValidShared)
            return;
        target = morphTargetShared;
    }
    morphValues (out, target, m);
}

juce::String ZygoteReverbProcessor::readForImpulse (std::array<float, kMaxParameters>& out) const
{
    // An impulse response takes a moment to build: it changes once, half way, not with every step.
    reader.read (out);
    if (getMorph() < 0.5f)
        return {};
    const juce::SpinLock::ScopedLockType lock (morphLock);
    if (! morphTargetValidShared)
        return {};
    for (std::size_t i = 0; i < morphKind.size(); ++i)
        if (morphKind[i] != 0)
            out[i] = morphTargetShared[i];
    return morphFileShared;
}

void ZygoteReverbProcessor::applyModulation (std::array<float, kMaxParameters>& v, int samples, float inputPeak) noexcept
{
    // Sources move every block (their phase stays continuous whether a slot uses them or not).
    ModSources::LfoSettings lfo[2];
    constexpr int kShape[2] = { params::lfo1Shape, params::lfo2Shape }, kRate[2] = { params::lfo1Rate, params::lfo2Rate };
    constexpr int kSync[2] = { params::lfo1Sync, params::lfo2Sync }, kDiv[2] = { params::lfo1Div, params::lfo2Div };
    for (int k = 0; k < 2; ++k)
    {
        lfo[k].shape = (int) std::lround (v[(std::size_t) kShape[k]]);
        lfo[k].rateHz = v[(std::size_t) kRate[k]];
        lfo[k].sync = v[(std::size_t) kSync[k]] >= 0.5f;
        lfo[k].beats = params::noteDivisionBeats ((int) std::lround (v[(std::size_t) kDiv[k]]));
    }
    modSources.advance (lfo, v[(std::size_t) params::envAttack] * 1.0e-3, v[(std::size_t) params::envRelease] * 1.0e-3, inputPeak, samples,
                        lastTempo.load (std::memory_order_relaxed), hostPpq);
    const double source[4] = { 0.0, modSources.lfo (0), modSources.lfo (1), modSources.env() };
    for (int k = 0; k < 3; ++k)
        sourceShown[(std::size_t) k].store ((float) source[k + 1], std::memory_order_relaxed);
    // Each slot moves its target along the target's own (skewed) range by amount x source.
    const auto& targets = params::modulationTargets();
    for (int s = 0; s < params::kModSlots; ++s)
    {
        const int src = juce::jlimit (0, 3, (int) std::lround (v[(std::size_t) params::modSourceIndex (s)]));
        const float amount = v[(std::size_t) params::modAmountIndex (s)] * 0.01f;
        const int target = (int) std::lround (v[(std::size_t) params::modTargetIndex (s)]);
        float shown = 0.0f;
        if (src > 0 && amount != 0.0f && target >= 0 && target < (int) targets.size())
        {
            const auto p = (std::size_t) targets[(std::size_t) target];
            if (p < ranged.size() && ranged[p] != nullptr)
            {
                shown = (float) (amount * source[src]);
                const float n = juce::jlimit (0.0f, 1.0f, ranged[p]->convertTo0to1 (v[p]) + shown);
                v[p] = ranged[p]->convertFrom0to1 (n);
            }
        }
        modShown[(std::size_t) s].store (shown, std::memory_order_relaxed);
    }
}

void ZygoteReverbProcessor::refreshMorphTarget()
{
    const auto other = history->getOtherSlotValues(); // normalised, parameter order (= specs order)
    const auto file = juce::JSON::parse (history->getOtherSlotContext()).getProperty ("ir", {}).toString();
    std::array<float, kMaxParameters> plain {};
    const bool valid = ! other.empty();
    for (std::size_t i = 0; valid && i < ranged.size() && i < other.size(); ++i)
        if (ranged[i] != nullptr)
            plain[i] = ranged[i]->convertFrom0to1 (other[i]);
    const juce::SpinLock::ScopedLockType lock (morphLock);
    morphTargetShared = plain;
    morphTargetValidShared = valid;
    morphFileShared = file;
}

void ZygoteReverbProcessor::mapSettings (double tempo) noexcept
{
    mappedSettings = params::mapToEngine (snapshot.data(), tempo, currentSampleRate.load (std::memory_order_relaxed));
    mappedValues = snapshot;
    mappedTempo = tempo;
}

void ZygoteReverbProcessor::updateRestTime() noexcept
{
    // The output must have fallen below -120 dBFS, i.e. about 1.85 times the -60 dB tail estimate
    // (infinite while frozen), plus a margin. While the input is silent the longest estimate so far
    // counts: a decay or a feedback that is being modulated may just be at its shortest.
    // Effects that feed each other can be silent for as long as a sound takes once round the loop:
    // the output must be silent for longer than everything that may still be under way.
    const double convolutionTail = engine->convolutionTailSeconds (mappedValues[(std::size_t) params::convTailDecay]);
    const double tail = estimateTailSeconds (mappedValues.data(), mappedTempo, convolutionTail, { engine->delayLoopGain(), engine->pingPongLoopGain() });
    const bool loops = engine->getTelemetry().stability.status != StabilityReport::Status::Acyclic;
    const double quiet = 0.1 + (loops ? longestTransitSeconds (mappedValues.data(), mappedTempo, convolutionTail) : 0.0);
    tailRunning.store (tail, std::memory_order_relaxed);
    silenceNeededS = silentInput > 0.0 ? std::max (silenceNeededS, quiet) : quiet;
    tailNowS = std::isfinite (tail) ? 1.85 * tail + 0.25 : kNeverS;
    if (tailNowS < kNeverS && restAfterS >= kNeverS)
        silentInput = 0.0; // a freeze has ended: what it held starts to decay now
    restAfterS = silentInput > 0.0 ? std::max (restAfterS, tailNowS) : tailNowS;
}

bool ZygoteReverbProcessor::restOnSilence (juce::AudioBuffer<float>& buffer, int channels, bool sounding, bool changed) noexcept
{
    // The engine rests (0 % CPU) once the input has been silent for longer than the whole tail can
    // last and the output has stayed below -120 dBFS for 100 ms, in a graph with loops for longer than
    // anything can still be on its way through it; the first input sample above -120 dBFS wakes it in the same block, so
    // nothing is late or lost. A held freeze never rests,
    // and after a change of a control the engine runs on until the control has settled.
    const int n = buffer.getNumSamples();
    const double fs = currentSampleRate.load (std::memory_order_relaxed);
    bool rests = false;
    if (sounding)
    {
        silentInput = 0.0;
        restAfterS = tailNowS;
    }
    else
    {
        silentInput += n;
        if (changed)
            silentOutput = 0.0;
        rests = silentInput >= restAfterS * fs && silentOutput >= silenceNeededS * fs;
    }
    meters.paused.store (rests ? 1 : 0, std::memory_order_relaxed);
    if (rests)
    {
        tailRecorder.endOfTail();
        spectrum->pushSilence (SpectrumTap::Input, n); // (the assistant may be waiting for a sound: it hears that there is none)
        for (int c = 0; c < channels; ++c)
            buffer.clear (c, 0, n);
    }
    return rests;
}

void ZygoteReverbProcessor::configureChannels()
{
    // Roles from the channel types of the output layout; one decorrelator (6 allpass stages, prime
    // delays from 2 to 23 ms, different for every channel) for each speaker that is not front L/R.
    const auto set = getChannelLayoutOfBus (false, 0);
    roles.assign ((std::size_t) set.size(), {});
    decorrelators.clear();
    const double fs = currentSampleRate.load (std::memory_order_relaxed);
    juce::Random rng (0x5EC7u);
    for (int c = 0; c < set.size(); ++c)
    {
        using T = juce::AudioChannelSet;
        const auto type = set.getTypeOfChannel (c);
        auto& r = roles[(std::size_t) c];
        switch (type)
        {
            case T::left:              r = { 0, -1, 1.0f }; front[0] = c; break;
            case T::right:             r = { 0, 1, 1.0f }; front[1] = c; break;
            case T::centre:            r = { 1, 0, 0.7071f }; break;
            case T::LFE:
            case T::LFE2:              r = { 2, 0, 0.0f }; break;
            case T::leftSurround:
            case T::leftSurroundSide:
            case T::leftSurroundRear:
            case T::wideLeft:
            case T::leftCentre:        r = { 3, -1, 0.7071f }; break;
            case T::rightSurround:
            case T::rightSurroundSide:
            case T::rightSurroundRear:
            case T::wideRight:
            case T::rightCentre:       r = { 3, 1, 0.7071f }; break;
            case T::centreSurround:    r = { 3, 0, 0.5f }; break;
            case T::topFrontLeft:
            case T::topRearLeft:
            case T::topSideLeft:       r = { 4, -1, 0.5f }; break;
            case T::topFrontRight:
            case T::topRearRight:
            case T::topSideRight:      r = { 4, 1, 0.5f }; break;
            default:                   r = { 4, 0, 0.5f }; break; // top centres and anything else
        }
        auto d = std::make_unique<AllpassDiffuser>();
        d->prepare (fs, 0.03);
        int delays[6];
        for (int k = 0; k < 6; ++k)
        {
            int v = (int) std::lround ((0.002 + 0.021 * (k + rng.nextDouble()) / 6.0) * fs);
            auto isPrime = [] (int x) {
                if (x < 2)
                    return false;
                for (int q = 2; q * q <= x; ++q)
                    if (x % q == 0)
                        return false;
                return true;
            };
            while (! isPrime (v))
                ++v;
            delays[k] = v;
        }
        d->configure (delays, 6, 0.5);
        decorrelators.push_back (std::move (d));
    }
    cleanDecorrelators = (int) decorrelators.size();
}

reverb::EngineSettings ZygoteReverbProcessor::surroundSettings() noexcept
{
    auto settings = mappedSettings;
    const double dryDb = settings.dryDb, outDb = settings.outputGainDb;
    settings.dryDb = -120.0;
    multiDry.setTargetValue (dryDb <= -96.0 ? 0.0f : (float) juce::Decibels::decibelsToGain (dryDb + outDb));
    const float levels[3] = { snapshot[(std::size_t) params::centerWet], snapshot[(std::size_t) params::surroundWet],
                              snapshot[(std::size_t) params::heightWet] };
    for (int k = 0; k < 3; ++k)
        wetLevel[k].setTargetValue (levels[k] <= -59.9f ? 0.0f : juce::Decibels::decibelsToGain (levels[k]));
    return settings;
}

void ZygoteReverbProcessor::renderSurround (juce::AudioBuffer<float>& buffer, const float* sidechainL, const float* sidechainR, float loudestInput) noexcept
{
    // The engine runs on a stereo downmix with no dry; the dry stays in every channel, the wet goes
    // to front left / right as it is and to every other speaker through its own decorrelator.
    engine->setSettings (surroundSettings());
    for (; cleanDecorrelators < (int) decorrelators.size(); ++cleanDecorrelators) // (a bypass that ended early)
        decorrelators[(std::size_t) cleanDecorrelators]->reset();

    const int channels = (int) roles.size(), n = buffer.getNumSamples();
    float dry[kSurroundChunk], wetGain[3][kSurroundChunk];
    for (int start = 0; start < n; start += kSurroundChunk)
    {
        const int m = std::min (kSurroundChunk, n - start);
        downmix.clear (0, m);
        for (int c = 0; c < channels; ++c)
        {
            const auto& r = roles[(std::size_t) c];
            if (r.inWeight > 0.0f && r.side <= 0)
                downmix.addFrom (0, 0, buffer, c, start, m, r.inWeight);
            if (r.inWeight > 0.0f && r.side >= 0)
                downmix.addFrom (1, 0, buffer, c, start, m, r.inWeight);
        }
        float* wl = downmix.getWritePointer (0);
        float* wr = downmix.getWritePointer (1);
        engine->process (wl, wr, m, sidechainL != nullptr ? sidechainL + start : nullptr, sidechainR != nullptr ? sidechainR + start : nullptr);
        tailRecorder.process (loudestInput, wl, wr, m);

        for (int i = 0; i < m; ++i)
        {
            dry[i] = multiDry.getNextValue();
            for (int k = 0; k < 3; ++k)
                wetGain[k][i] = wetLevel[k].getNextValue();
        }
        for (int c = 0; c < channels; ++c)
        {
            const auto& r = roles[(std::size_t) c];
            float* out = buffer.getWritePointer (c, start);
            auto* d = decorrelators[(std::size_t) c].get();
            for (int i = 0; i < m; ++i)
            {
                float wet = 0.0f;
                if (r.kind == 0)
                    wet = r.side < 0 ? wl[i] : wr[i];
                else if (r.kind != 2)
                {
                    const float src = r.side < 0 ? wl[i] : (r.side > 0 ? wr[i] : 0.7071f * (wl[i] + wr[i]));
                    wet = (float) d->process ((double) src) * wetGain[r.kind == 1 ? 0 : (r.kind == 3 ? 1 : 2)][i];
                }
                out[i] = dry[i] * out[i] + wet;
            }
        }
    }
    // The analyser and the correlation meter show what the front pair plays.
    const float* l = buffer.getReadPointer (front[0]);
    const float* r = buffer.getReadPointer (front[1]);
    spectrum->push (SpectrumTap::Output, l, r, n);
    surroundSums[0] = surroundSums[1] = surroundSums[2] = 0.0;
    for (int i = 0; i < n; ++i)
    {
        surroundSums[0] += (double) l[i] * l[i];
        surroundSums[1] += (double) r[i] * r[i];
        surroundSums[2] += (double) l[i] * r[i];
    }
}

void ZygoteReverbProcessor::raisePeaks (std::atomic<float>* meter, const juce::AudioBuffer<float>& buffer, int channels) noexcept
{
    // Left and right meters; in surround each shows the loudest speaker of its side (the centre counts for both).
    float peak[2] = { 0.0f, 0.0f };
    for (int c = 0; c < channels; ++c)
    {
        const int side = channels == 2 ? 2 * c - 1 : roles[(std::size_t) c].side;
        const float p = buffer.getMagnitude (c, 0, buffer.getNumSamples());
        for (int k = 0; k < 2; ++k)
            if (side == 0 || side == 2 * k - 1)
                peak[k] = std::max (peak[k], p);
    }
    for (int k = 0; k < 2; ++k)
        MeterState::raise (meter[k], peak[k]);
}

void ZygoteReverbProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) { process (buffer, midi, false); }

// Zero latency: passing the input through unchanged is the exact bypass (after a crossfade).
void ZygoteReverbProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) { process (buffer, midi, true); }

void ZygoteReverbProcessor::process (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi, bool bypassedByHost)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int inChannels = getMainBusNumInputChannels();
    const bool surround = getMainBusNumOutputChannels() > 2; // v0.5 surround and immersive layouts
    const int channels = surround ? (int) roles.size() : 2;
    meters.numInputChannels.store (inChannels, std::memory_order_relaxed);
    if (n <= 0 || channels < 2 || buffer.getNumChannels() < channels || ! prepared)
        return;
    if (n > maxBlock) // a longer block than the host announced: in pieces
    {
        juce::MidiBuffer none;
        for (int start = 0; start < n; start += maxBlock)
        {
            juce::AudioBuffer<float> piece (buffer.getArrayOfWritePointers(), buffer.getNumChannels(), start, std::min (maxBlock, n - start));
            process (piece, start == 0 ? midi : none, bypassedByHost);
        }
        return;
    }

    // Sidechain first: with a mono main input its first channel shares a buffer slot with the
    // right output, which the mono copy below overwrites.
    const float* sidechainL = nullptr;
    const float* sidechainR = nullptr;
    float loudestSidechain = 0.0f;
    if (auto* bus = getBus (true, 1); bus != nullptr && bus->isEnabled())
    {
        const auto sidechain = getBusBuffer (buffer, true, 1);
        if (const int sc = sidechain.getNumChannels(); sc > 0)
        {
            sidechainCopy.copyFrom (0, 0, sidechain, 0, 0, n);
            sidechainCopy.copyFrom (1, 0, sidechain, std::min (1, sc - 1), 0, n);
            loudestSidechain = std::max (sidechainCopy.getMagnitude (0, 0, n), sidechainCopy.getMagnitude (1, 0, n));
            MeterState::raise (meters.sidechainPeak, loudestSidechain);
            // A CLAP or LV2 host always passes a sidechain, connected or not: until something arrives
            // on it, it counts as not connected.
            sidechainHeard = sidechainHeard || loudestSidechain > 0.0f || ! (isClap || wrapperType == wrapperType_LV2);
            if (sidechainHeard)
            {
                sidechainL = sidechainCopy.getReadPointer (0);
                sidechainR = sidechainCopy.getReadPointer (1);
            }
        }
    }
    meters.sidechainConnected.store (sidechainL != nullptr ? 1 : 0, std::memory_order_relaxed);
    if (inChannels == 1)
        buffer.copyFrom (1, 0, buffer, 0, 0, n); // mono in: both engine inputs get the signal

    hostPpq = -1.0;
    if (auto* head = getPlayHead())
        if (auto pos = head->getPosition())
        {
            if (auto bpm = pos->getBpm(); bpm.hasValue() && *bpm > 0.0)
                lastTempo.store (*bpm, std::memory_order_relaxed);
            if (auto ppq = pos->getPpqPosition(); ppq.hasValue() && pos->getIsPlaying())
                hostPpq = *ppq; // (v0.5: synchronised LFOs follow the beat)
        }

    float loudestInput = 0.0f;
    for (int c = 0; c < channels; ++c)
        loudestInput = std::max (loudestInput, buffer.getMagnitude (c, 0, n));
    raisePeaks (meters.inputPeak, buffer, channels);

    // The controls, also while bypassed or resting: a note that ends then must not hold the freeze.
    readForAudio();
    handleMidi (midi); // v0.5: MIDI freeze and morph override the values read

    const double bypassTarget = bypassedByHost || (bypassParameter != nullptr && bypassParameter->get()) ? 1.0 : 0.0;
    if (bypassTarget >= 1.0 && bypassMix >= 1.0)
    {
        if (! engineIdle)
        {
            engine->beginReset(); // a later un-bypass starts from silence, not from a stale tail
            cleanDecorrelators = 0;
            engineIdle = true;
        }
        engine->continueReset (n);
        if (cleanDecorrelators < (int) decorrelators.size())
            decorrelators[(std::size_t) cleanDecorrelators++]->reset();
        meters.paused.store (0, std::memory_order_relaxed);
        raisePeaks (meters.outputPeak, buffer, channels);
        const float* l = buffer.getReadPointer (surround ? front[0] : 0);
        const float* r = buffer.getReadPointer (surround ? front[1] : 1);
        spectrum->push (SpectrumTap::Input, l, r, n);
        spectrum->pushSilence (SpectrumTap::Wet, n);
        spectrum->push (SpectrumTap::Output, l, r, n);
        return;
    }
    engineIdle = false;
    soundedSinceReset = true;

    bool changed = snapshot != settledValues; // (as set, before the morph and the modulation move them)
    if (changed)
        settledValues = snapshot;
    applyMorph (snapshot);                       // v0.5: A/B Morph towards the other compare slot
    applyModulation (snapshot, n, loudestInput); // v0.5 modulation matrix
    if (! engine->isConvolutionCrossfading())
        if (const auto* fresh = convolution->takePending())
        {
            engine->setConvolution (fresh); // lock-free hand-off; the builder frees old data later
            convolution->acknowledge (fresh);
            updateRestTime(); // (another IR, another tail)
            changed = true;
        }

    const bool fading = bypassTarget > 0.0 || bypassMix > 0.0;
    const bool keyed = mappedSettings.smart.duckFromSidechain && loudestSidechain > kSilence; // (the ducking follows the key)
    if (! fading && restOnSilence (buffer, channels, loudestInput > kSilence || keyed, changed))
        return; // v0.5: the tail has died away and no input came: nothing to compute
    if (fading)
        for (int c = 0; c < channels; ++c)
            dryCopy.copyFrom (c, 0, buffer, c, 0, n);

    const double tempo = lastTempo.load (std::memory_order_relaxed);
    const bool remapped = tempo != mappedTempo || snapshot != mappedValues;
    if (remapped)
        mapSettings (tempo);
    if (surround)
        renderSurround (buffer, sidechainL, sidechainR, loudestInput);
    else
    {
        engine->setSettings (mappedSettings);
        engine->process (buffer.getWritePointer (0), buffer.getWritePointer (1), n, sidechainL, sidechainR);
    }
    if (remapped)
        updateRestTime(); // (the engine knows its loop gains now)

    if (fading)
    {
        const double from = bypassMix;
        for (int c = 0; c < channels; ++c)
        {
            float* out = buffer.getWritePointer (c);
            const float* dry = dryCopy.getReadPointer (c);
            bypassMix = from;
            for (int i = 0; i < n; ++i)
            {
                bypassMix = (bypassMix < bypassTarget) ? std::min (bypassTarget, bypassMix + bypassStep)
                                                       : std::max (bypassTarget, bypassMix - bypassStep);
                out[i] += (float) bypassMix * (dry[i] - out[i]);
            }
        }
    }
    publishMeters (surround);
    float loudestOutput = 0.0f;
    for (int c = 0; c < channels; ++c)
        loudestOutput = std::max (loudestOutput, buffer.getMagnitude (c, 0, n));
    silentOutput = loudestOutput < kSilence ? silentOutput + n : 0.0;
    if (! surround)
        tailRecorder.process (loudestInput, buffer.getReadPointer (0), buffer.getReadPointer (1), n);
    raisePeaks (meters.outputPeak, buffer, channels);
}

void ZygoteReverbProcessor::publishMeters (bool surround) noexcept
{
    const auto& t = engine->getTelemetry();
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
    for (int k = 0; k < 3; ++k)
    {
        meters.wetSums[k].fetch_add (t.wetEnergy[k], std::memory_order_relaxed);
        meters.outputSums[k].fetch_add (surround ? surroundSums[k] : t.outputEnergy[k], std::memory_order_relaxed);
    }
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
    readHeard (v);
    const double tempo = lastTempo.load (std::memory_order_relaxed), ir = convolution->getTailSeconds (v[(std::size_t) params::convTailDecay]);
    double tail = estimateTailSeconds (v.data(), tempo, ir);
    if (meters.cycleMask.load (std::memory_order_relaxed) != 0) // effects that feed each other
    {
        constexpr int reverb = (1 << (int) Node::LateTail) | (1 << (int) Node::Convolution);
        tail = loopTailSeconds (tail, longestTransitSeconds (v.data(), tempo, ir), meters.gainBound.load (std::memory_order_relaxed),
                                (meters.cycleMask.load (std::memory_order_relaxed) & reverb) != 0);
    }
    tail = std::max (tail, tailRunning.load (std::memory_order_relaxed)); // MIDI and the modulation matrix count as well
    return isClap ? std::min (tail, kClapInfiniteTailS) : tail;
}

juce::AudioProcessorParameter* ZygoteReverbProcessor::getBypassParameter() const { return wrapperType == wrapperType_LV2 ? nullptr : bypassParameter; }

void ZygoteReverbProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto copy = state.copyState();
    copy.setProperty (kStateVersionProperty, kStateVersion, nullptr);
    copy.setProperty (kIrFileProperty, convolution->getUserIrFile(), nullptr);
    copy.appendChild (history->saveCompareState(), nullptr); // v0.5: the other A/B slot
    copy.setProperty ("uiScale", (double) uiScale.load (std::memory_order_relaxed), nullptr);
    if (auto xml = copy.createXml())
        copyXmlToBinary (*xml, destData);
}

void ZygoteReverbProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            auto compare = tree.getChildWithName (EditHistory::kCompareType).createCopy();
            tree.removeChild (tree.getChildWithName (EditHistory::kCompareType), nullptr);
            // Parameters an older state does not know get their defaults, whatever this instance
            // was set to before; sessions keep the sound engine they were made with: Classic 0.3 before v0.4,
            // Classic 0.4, 0.5 and 0.6 for the "Current" engine of those versions.
            const int version = (int) tree.getProperty (kStateVersionProperty, 1);
            for (int i = tree.getNumChildren(); --i >= 0;) // (a damaged value counts as missing)
                if (! std::isfinite ((double) tree.getChild (i).getProperty ("value", 0.0)))
                    tree.removeChild (i, nullptr);
            if (version == 3 || version == 4) // the other A/B slot too
                for (auto slot : compare)
                    if (slot.hasProperty ("engine") && (int) std::lround ((double) slot.getProperty ("engine")) == 0)
                        slot.setProperty ("engine", (float) version, nullptr);
            if (version >= 2 && version <= 4)
                if (auto engineParam = tree.getChildWithProperty ("id", "engine"); engineParam.isValid())
                    if ((int) std::lround ((double) engineParam.getProperty ("value", 0.0)) == 0)
                        engineParam.setProperty ("value", (float) version, nullptr); // (2: Classic 0.4, 3: Classic 0.5, 4: Classic 0.6)
            for (auto* p : getParameters())
                if (auto* param = dynamic_cast<juce::RangedAudioParameter*> (p))
                    if (const auto id = param->getParameterID(); ! tree.getChildWithProperty ("id", id).isValid())
                    {
                        juce::ValueTree missing ("PARAM");
                        missing.setProperty ("id", id, nullptr);
                        float value = 0.0f;
                        if (! earlierDefault (id, version, value))
                            value = param->convertFrom0to1 (param->getDefaultValue());
                        missing.setProperty ("value", value, nullptr);
                        tree.appendChild (missing, nullptr);
                    }
            state.replaceState (tree);
            state.state.setProperty (kStateVersionProperty, kStateVersion, nullptr);
            convolution->setUserIrFile (tree.getProperty (kIrFileProperty).toString());
            history->restoreCompareState (compare); // clears the undo steps too
            refreshMorphTarget();
            uiScale.store ((float) juce::jlimit (0.7, 2.0, (double) tree.getProperty ("uiScale", 1.0)), std::memory_order_relaxed);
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
