// Plug-in integration: parameters, state, bypass, bus layouts and the factory preset library,
// all through the real ZygoteReverbProcessor and PresetManager (JUCE side).
#include "Plugin/PluginProcessor.h"
#include "Presets/PresetManager.h"

#include "DSP/Core/Random.h"
#include "DSP/Engine/ParameterMapping.h"
#include "DSP/Engine/ParameterSpecs.h"

#include <catch2/catch_test_macros.hpp>

#include <functional>
#include <set>

using zygote::reverb::plugin::kMaxParameters;
using zygote::reverb::plugin::TailAnalyzer;
using zygote::reverb::plugin::ZygoteReverbProcessor;

namespace
{
struct TempPresetRoot
{
    juce::File dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("zygote_reverb_test_presets").getNonexistentSibling();
    TempPresetRoot() { zygote::presets::PresetManager::setRootDirectoryOverride (dir); }
    ~TempPresetRoot()
    {
        zygote::presets::PresetManager::setRootDirectoryOverride ({});
        dir.deleteRecursively();
    }
};

void setPlain (ZygoteReverbProcessor& p, const juce::String& id, float plain)
{
    auto* param = p.getValueTreeState().getParameter (id);
    REQUIRE (param != nullptr);
    param->setValueNotifyingHost (param->convertTo0to1 (plain));
}

float getPlain (ZygoteReverbProcessor& p, const juce::String& id)
{
    auto* param = p.getValueTreeState().getParameter (id);
    return param->convertFrom0to1 (param->getValue());
}

/** Renders `seconds` of a noise burst followed by silence; returns the output peak. */
float renderBurst (ZygoteReverbProcessor& p, double seconds, bool& finite)
{
    const double fs = 48000.0;
    const int block = 480;
    juce::AudioBuffer<float> buffer (2, block);
    juce::MidiBuffer midi;
    juce::Random rng (11);
    float peak = 0.0f;
    finite = true;
    for (int b = 0; b < (int) (seconds * fs / block); ++b)
    {
        for (int i = 0; i < block; ++i)
        {
            const bool burst = b < 20; // 0.2 s at -12 dBFS
            buffer.setSample (0, i, burst ? 0.25f * (rng.nextFloat() * 2.0f - 1.0f) : 0.0f);
            buffer.setSample (1, i, burst ? 0.25f * (rng.nextFloat() * 2.0f - 1.0f) : 0.0f);
        }
        p.processBlock (buffer, midi);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < block; ++i)
            {
                const float v = buffer.getSample (c, i);
                finite = finite && std::isfinite (v);
                peak = std::max (peak, std::abs (v));
            }
    }
    return peak;
}
} // namespace

TEST_CASE ("Plug-in exposes every parameter of the specification with stable IDs", "[plugin]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    ZygoteReverbProcessor p;
    const auto& specs = zygote::reverb::params::specs();
    REQUIRE ((int) p.getParameters().size() == (int) specs.size());
    for (const auto& s : specs)
        REQUIRE (p.getValueTreeState().getParameter (juce::String (s.id)) != nullptr);
    REQUIRE (p.getBypassParameter() != nullptr);
    REQUIRE (p.getLatencySamples() == 0);
}

TEST_CASE ("Plug-in state survives a save/restore round trip", "[plugin][state]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    ZygoteReverbProcessor a;
    setPlain (a, "decay", 4.2f);
    setPlain (a, "algorithm", 3.0f);
    setPlain (a, "snd_late_dly", 37.0f);
    setPlain (a, "onDelay", 1.0f);
    juce::MemoryBlock state;
    a.getStateInformation (state);

    ZygoteReverbProcessor b;
    b.setStateInformation (state.getData(), (int) state.getSize());
    REQUIRE (std::abs (getPlain (b, "decay") - 4.2f) < 0.01f);
    REQUIRE ((int) std::lround (getPlain (b, "algorithm")) == 3);
    REQUIRE (std::abs (getPlain (b, "snd_late_dly") - 37.0f) < 0.05f);
    REQUIRE (getPlain (b, "onDelay") > 0.5f);
}

TEST_CASE ("Sessions and presets made before v0.4 load with the classic engine", "[plugin][state][presets]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    TempPresetRoot root;
    ZygoteReverbProcessor a;
    setPlain (a, "decay", 3.0f);
    juce::MemoryBlock state;
    a.getStateInformation (state);

    // A version 1 state: no "engine" (nor any other v0.4 parameter).
    auto xml = juce::AudioProcessor::getXmlFromBinary (state.getData(), (int) state.getSize());
    REQUIRE (xml != nullptr);
    auto tree = juce::ValueTree::fromXml (*xml);
    tree.setProperty ("stateVersion", 1, nullptr);
    for (const char* id : { "engine", "shimAmount", "slopes", "erScatter" })
        tree.removeChild (tree.getChildWithProperty ("id", juce::String (id)), nullptr);
    juce::MemoryBlock old;
    juce::AudioProcessor::copyXmlToBinary (*tree.createXml(), old);

    ZygoteReverbProcessor b;
    setPlain (b, "shimAmount", 80.0f); // left over from what this instance did before
    b.setStateInformation (old.getData(), (int) old.getSize());
    REQUIRE (std::lround (getPlain (b, "engine")) == 1);
    REQUIRE (getPlain (b, "shimAmount") == 0.0f);
    REQUIRE (getPlain (b, "erScatter") == 0.0f); // its walls were mirrors: today's default is not what it sounded like
    REQUIRE (std::abs (getPlain (b, "decay") - 3.0f) < 0.01f);
    b.setStateInformation (state.getData(), (int) state.getSize()); // a state of this version keeps its engine
    REQUIRE (std::lround (getPlain (b, "engine")) == 0);

    auto& manager = b.getPresetManager();
    const juce::String body = R"("schema": "zygote-reverb-preset", "category": "User", "parameters": {"decay": 2.5}})";
    REQUIRE (manager.applyJson (R"({"schemaVersion": 1, "name": "Old", )" + body, {}).wasOk());
    REQUIRE (std::lround (getPlain (b, "engine")) == 1);
    for (const int version : { 2, 3 }) // the "Current" engine of v0.4 and v0.5, and the defaults of that time
    {
        REQUIRE (manager.applyJson ("{\"schemaVersion\": " + juce::String (version) + ", \"name\": \"Newer\", " + body, {}).wasOk());
        REQUIRE (std::lround (getPlain (b, "engine")) == version);
        REQUIRE (getPlain (b, "erScatter") == 0.0f);
        REQUIRE (std::abs (getPlain (b, "snd_er_late") - 30.0f) < 0.01f);
    }
    REQUIRE (manager.applyJson (R"({"schemaVersion": 4, "name": "Newest but one", )" + body, {}).wasOk()); // v0.6: its engine, today's defaults
    REQUIRE (std::lround (getPlain (b, "engine")) == 4);
    REQUIRE (getPlain (b, "erScatter") == 100.0f);
    REQUIRE (manager.applyJson (R"({"schemaVersion": 5, "name": "New", )" + body, {}).wasOk());
    REQUIRE (std::lround (getPlain (b, "engine")) == 0);
    REQUIRE (getPlain (b, "erScatter") == 100.0f);

    // Values that cannot be read, or an engine written as a number: what the version of the file would have played.
    const auto apply = [&manager] (int version, const juce::String& values) {
        return manager.applyJson ("{\"schema\": \"zygote-reverb-preset\", \"schemaVersion\": " + juce::String (version)
                                      + ", \"name\": \"By hand\", \"category\": \"User\", \"parameters\": {" + values + "}}", {}).wasOk();
    };
    for (const int version : { 1, 2, 3, 4, 5 })
    {
        const int engine = version < 5 ? version : 0;
        INFO ("schema " << version);
        REQUIRE (apply (version, R"("engine": "An engine nobody knows", "erScatter": "nan")"));
        CHECK (std::lround (getPlain (b, "engine")) == engine);
        CHECK (getPlain (b, "erScatter") == (version < 4 ? 0.0f : 100.0f));
        REQUIRE (apply (version, R"("engine": 0)"));
        CHECK (std::lround (getPlain (b, "engine")) == engine);
        REQUIRE (apply (version, R"("engine": 1, "erScatter": 40)")); // what can be read is taken as it is
        CHECK (std::lround (getPlain (b, "engine")) == 1);
        CHECK (std::abs (getPlain (b, "erScatter") - 40.0f) < 0.01f);
    }
}

TEST_CASE ("Plug-in processes mono and stereo inputs and bypasses exactly", "[plugin]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    ZygoteReverbProcessor p;
    juce::AudioProcessor::BusesLayout mono;
    mono.inputBuses.add (juce::AudioChannelSet::mono());
    mono.inputBuses.add (juce::AudioChannelSet::disabled()); // sidechain off
    mono.outputBuses.add (juce::AudioChannelSet::stereo());
    REQUIRE (p.checkBusesLayoutSupported (mono));
    juce::AudioProcessor::BusesLayout surround;
    surround.inputBuses.add (juce::AudioChannelSet::create5point1());
    surround.inputBuses.add (juce::AudioChannelSet::disabled());
    surround.outputBuses.add (juce::AudioChannelSet::create5point1());
    REQUIRE (p.checkBusesLayoutSupported (surround)); // v0.5: surround and immersive layouts, the same in and out
    surround.outputBuses.getReference (0) = juce::AudioChannelSet::stereo();
    REQUIRE_FALSE (p.checkBusesLayoutSupported (surround));
    // Sidechain: mono or stereo, with a mono or stereo main input.
    for (const auto& main : { juce::AudioChannelSet::mono(), juce::AudioChannelSet::stereo() })
        for (const auto& key : { juce::AudioChannelSet::mono(), juce::AudioChannelSet::stereo() })
        {
            juce::AudioProcessor::BusesLayout l;
            l.inputBuses.add (main);
            l.inputBuses.add (key);
            l.outputBuses.add (juce::AudioChannelSet::stereo());
            REQUIRE (p.checkBusesLayoutSupported (l));
        }
    juce::AudioProcessor::BusesLayout wideKey;
    wideKey.inputBuses.add (juce::AudioChannelSet::stereo());
    wideKey.inputBuses.add (juce::AudioChannelSet::create5point1());
    wideKey.outputBuses.add (juce::AudioChannelSet::stereo());
    REQUIRE_FALSE (p.checkBusesLayoutSupported (wideKey));

    p.setPlayConfigDetails (2, 2, 48000.0, 480);
    p.prepareToPlay (48000.0, 480);
    setPlain (p, "bypass", 1.0f);
    juce::AudioBuffer<float> buffer (2, 480);
    juce::MidiBuffer midi;
    juce::Random rng (2);
    for (int b = 0; b < 10; ++b) // past the 20 ms crossfade
    {
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 480; ++i)
                buffer.setSample (c, i, rng.nextFloat() - 0.5f);
        p.processBlock (buffer, midi);
    }
    juce::AudioBuffer<float> reference (buffer);
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < 480; ++i)
            buffer.setSample (c, i, reference.getSample (c, i));
    p.processBlock (buffer, midi);
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < 480; ++i)
            REQUIRE (buffer.getSample (c, i) == reference.getSample (c, i));
}

TEST_CASE ("Factory library: valid, uniquely named presets in every category", "[presets]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    TempPresetRoot root;
    ZygoteReverbProcessor p;
    auto& manager = p.getPresetManager();
    const auto& presets = manager.getPresets();
    int factory = 0;
    std::set<juce::String> keys, categories;
    for (const auto& info : presets)
        if (info.factory)
        {
            ++factory;
            REQUIRE (keys.insert (info.category + "/" + info.name).second);
            categories.insert (info.category);
            REQUIRE (info.description.isNotEmpty());
            REQUIRE (info.intendedSource.isNotEmpty());
            REQUIRE (info.intendedResult.isNotEmpty());
            REQUIRE (info.limitations.isNotEmpty());
        }
    REQUIRE (factory >= 335);
    REQUIRE (categories.size() == 17);
}

TEST_CASE ("v0.5 preset tags follow what a preset uses; the search needs every word and every tag", "[presets]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    TempPresetRoot root;
    ZygoteReverbProcessor p;
    auto& manager = p.getPresetManager();
    const auto& presets = manager.getPresets();
    auto tagsOf = [&presets] (const char* name) { // (none: every check on them fails)
        const auto it = std::find_if (presets.begin(), presets.end(), [name] (const auto& i) { return i.name == name; });
        return it != presets.end() ? it->tags : juce::StringArray();
    };
    for (const auto& i : presets)
    {
        INFO (i.name);
        CHECK (i.tags.size() > 0);
    }
    const auto springs = tagsOf ("Spring Tank Classic"), steel = tagsOf ("Studio Steel Plate"), early = tagsOf ("Early Digital Hall");
    const auto reverse = tagsOf ("Reverse Eighths"), pulse = tagsOf ("Eighth-Note Pulse"), gated = tagsOf ("Gated Arena Snare");
    CHECK ((springs.contains ("spring") && springs.contains ("convolution") && springs.contains ("guitar") && ! springs.contains ("hall")));
    CHECK ((steel.contains ("plate") && steel.contains ("convolution") && steel.contains ("medium")));
    CHECK ((early.contains ("hall") && early.contains ("vintage")));
    CHECK ((reverse.contains ("delay") && reverse.contains ("reverse") && ! reverse.contains ("hall") && ! reverse.contains ("medium")));
    CHECK (pulse.contains ("modulated"));
    CHECK ((gated.contains ("gated") && gated.contains ("drums")));
    // Every word of the query (name, category, texts or tags) and every tag asked for.
    const auto found = manager.search ("steel PLATE", {});
    REQUIRE (found.size() >= 5);
    REQUIRE (found.size() < presets.size() / 4);
    for (int i : manager.search ("vocal", { "vintage" }))
        CHECK (presets[(std::size_t) i].tags.contains ("vintage"));
    CHECK_FALSE (manager.search ("vocal", { "vintage" }).empty());
    CHECK (manager.search ("xyzzy", {}).empty());
    CHECK (manager.search ("", {}).size() == presets.size());
    CHECK (manager.allTags().contains ("vintage"));
}

namespace
{
constexpr int kPresetSlices = 8; // one test case each: ctest runs them side by side

/** Every kPresetSlices-th factory preset, starting with preset `slice`. */
void renderFactoryPresets (int slice)
{
    juce::ScopedJuceInitialiser_GUI juce;
    TempPresetRoot root;
    ZygoteReverbProcessor p;
    p.setPlayConfigDetails (2, 2, 48000.0, 480);
    p.prepareToPlay (48000.0, 480);
    auto& manager = p.getPresetManager();
    const auto& presets = manager.getPresets();
    // The only factory preset allowed to rely on the Cycle Guard (it says so in its limitations).
    const std::set<juce::String> declaredUnstable { "Chaotic Feedback" };
    int checked = 0;
    for (int i = slice; i < (int) presets.size(); i += kPresetSlices)
    {
        if (! presets[(std::size_t) i].factory)
            continue;
        const auto name = presets[(std::size_t) i].name;
        INFO ("preset: " << name);
        REQUIRE (manager.load (i));
        if (getPlain (p, "onConv") >= 0.5f)
            REQUIRE (p.getConvolutionManager().waitUntilIdle (30000)); // IR built before rendering
        p.reset();
        bool finite = true;
        const float peak = renderBurst (p, 2.0, finite);
        REQUIRE (finite);
        REQUIRE (peak < 3.99f); // the output protection ceiling is never reached
        const int status = p.getMeters().stabilityStatus.load();
        if (declaredUnstable.count (name) == 0)
            CHECK (status != 2); // acyclic or guaranteed stable by the small-gain bound (CHECK: names every one that is not)
        ++checked;
    }
    REQUIRE (checked >= 40);
}
} // namespace

TEST_CASE ("Every factory preset renders finite, bounded audio with a stable routing (1/8)", "[presets][regression]") { renderFactoryPresets (0); }
TEST_CASE ("Every factory preset renders finite, bounded audio with a stable routing (2/8)", "[presets][regression]") { renderFactoryPresets (1); }
TEST_CASE ("Every factory preset renders finite, bounded audio with a stable routing (3/8)", "[presets][regression]") { renderFactoryPresets (2); }
TEST_CASE ("Every factory preset renders finite, bounded audio with a stable routing (4/8)", "[presets][regression]") { renderFactoryPresets (3); }
TEST_CASE ("Every factory preset renders finite, bounded audio with a stable routing (5/8)", "[presets][regression]") { renderFactoryPresets (4); }
TEST_CASE ("Every factory preset renders finite, bounded audio with a stable routing (6/8)", "[presets][regression]") { renderFactoryPresets (5); }
TEST_CASE ("Every factory preset renders finite, bounded audio with a stable routing (7/8)", "[presets][regression]") { renderFactoryPresets (6); }
TEST_CASE ("Every factory preset renders finite, bounded audio with a stable routing (8/8)", "[presets][regression]") { renderFactoryPresets (7); }

TEST_CASE ("v0.5 undo: an action that changes many controls is one step", "[plugin][undo]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    ZygoteReverbProcessor p;
    p.prepareToPlay (48000.0, 480);
    std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditorAndMakeActive());
    REQUIRE (editor != nullptr);
    std::function<juce::ComboBox*(juce::Component&)> presetBox = [&] (juce::Component& parent) -> juce::ComboBox* {
        for (auto* child : parent.getChildren())
        {
            if (auto* box = dynamic_cast<juce::ComboBox*> (child); box != nullptr && box->getTextWhenNothingSelected() == "Routing presets...")
                return box;
            if (auto* found = presetBox (*child))
                return found;
        }
        return nullptr;
    };
    auto* box = presetBox (*editor);
    REQUIRE (box != nullptr);
    auto& history = p.getEditHistory();
    history.clear();
    box->setSelectedId (3, juce::sendNotificationSync); // Reverb Into Delay: sends and switches
    REQUIRE (getPlain (p, "onDelay") >= 0.5f);
    CHECK (history.getNumUndoSteps() == 1);
    history.undo();
    CHECK (getPlain (p, "onDelay") < 0.5f);
    CHECK_FALSE (history.canUndo());
}

TEST_CASE ("Convolution node: built-in IR built off the audio thread and convolved", "[plugin][convolution]")
{
    ZygoteReverbProcessor p;
    p.setPlayConfigDetails (2, 2, 48000.0, 480);
    p.prepareToPlay (48000.0, 480);
    setPlain (p, "onEarly", 0.0f);
    setPlain (p, "onLate", 0.0f);
    setPlain (p, "onConv", 1.0f);
    setPlain (p, "snd_in_conv", 100.0f);
    setPlain (p, "snd_conv_out", 100.0f);
    setPlain (p, "dry", -60.0f);
    setPlain (p, "wet", 0.0f);
    setPlain (p, "convSource", 1.0f); // Velvet Room
    REQUIRE (p.getConvolutionManager().waitUntilIdle (30000));
    const auto info = p.getConvolutionManager().getInfo();
    REQUIRE (info.hasIr);
    REQUIRE (info.channels == 2);
    REQUIRE (info.analysis.t30 > 0.3);

    juce::AudioBuffer<float> buffer (2, 480);
    juce::MidiBuffer midi;
    double energy = 0.0;
    bool finite = true;
    for (int b = 0; b < 200; ++b)
    {
        buffer.clear();
        if (b == 0)
            buffer.setSample (0, 0, 0.5f), buffer.setSample (1, 0, 0.5f);
        p.processBlock (buffer, midi);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 480; ++i)
            {
                const float v = buffer.getSample (c, i);
                finite = finite && std::isfinite (v);
                energy += (double) v * v;
            }
    }
    REQUIRE (finite);
    REQUIRE (energy > 1.0e-3);
    REQUIRE (p.getTailLengthSeconds() >= info.lengthS);
}

TEST_CASE ("The IR survives a new prepareToPlay; offline rendering has it from the first block", "[plugin][convolution]")
{
    ZygoteReverbProcessor p;
    p.setPlayConfigDetails (2, 2, 48000.0, 480);
    p.prepareToPlay (48000.0, 480);
    for (const char* id : { "onEarly", "onLate" })
        setPlain (p, id, 0.0f);
    for (const char* id : { "snd_in_conv", "snd_conv_out" })
        setPlain (p, id, 100.0f);
    setPlain (p, "onConv", 1.0f);
    setPlain (p, "convSource", 1.0f);
    setPlain (p, "dry", -60.0f);
    setPlain (p, "wet", 0.0f);
    REQUIRE (p.getConvolutionManager().waitUntilIdle (30000));
    juce::AudioBuffer<float> buffer (2, 480);
    juce::MidiBuffer midi;
    auto response = [&] { // energy of the first 0.2 s after an impulse
        double e = 0.0;
        for (int b = 0; b < 20; ++b)
        {
            buffer.clear();
            if (b == 0)
                buffer.setSample (0, 0, 0.5f), buffer.setSample (1, 0, 0.5f);
            p.processBlock (buffer, midi);
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < 480; ++i)
                    e += (double) buffer.getSample (c, i) * buffer.getSample (c, i);
        }
        return e;
    };
    const double first = response();
    REQUIRE (first > 1.0e-3);
    // Hosts prepare again on every activation (buffer size, export): same rate, the IR must play on.
    for (int again = 0; again < 3; ++again)
    {
        p.prepareToPlay (48000.0, 480);
        const double e = response();
        REQUIRE (std::abs (e - first) < 0.05 * first);
        if (again == 1) // a new IR while the engine holds the re-installed one: the old one is freed later
        {
            setPlain (p, "convSource", 2.0f);
            REQUIRE (p.getConvolutionManager().waitUntilIdle (30000));
            setPlain (p, "convSource", 1.0f);
            REQUIRE (p.getConvolutionManager().waitUntilIdle (30000));
        }
    }
    p.setNonRealtime (true);
    p.setPlayConfigDetails (2, 2, 96000.0, 480);
    p.prepareToPlay (96000.0, 480);
    REQUIRE (response() > 0.2 * first);
}

TEST_CASE ("A user preset keeps the IR file of either source", "[plugin][convolution][presets]")
{
    ZygoteReverbProcessor p;
    p.getConvolutionManager().setUserIrFile ("C:/somewhere/my room.wav");
    auto& presets = p.getPresetManager();
    auto saved = [&] { return presets.captureCurrent ("x", "User", "").contains ("my room.wav"); };
    setPlain (p, "convSource", 2.0f);
    REQUIRE_FALSE (saved());
    setPlain (p, "convSourceB", 0.0f);
    REQUIRE_FALSE (saved()); // source B without morph is not heard
    setPlain (p, "convMorph", 40.0f);
    REQUIRE (saved());
    setPlain (p, "convSourceB", 3.0f);
    setPlain (p, "convSource", 0.0f);
    REQUIRE (saved());
}

TEST_CASE ("IR files: WAV round trip, user IR in the state, resampling, capture", "[plugin][convolution]")
{
    using zygote::reverb::plugin::ConvolutionManager;
    TempPresetRoot root;
    REQUIRE (root.dir.createDirectory().wasOk());
    zygote::reverb::IrData ir;
    ir.sampleRate = 44100.0;
    zygote::reverb::Random rng (5u);
    ir.channels.assign (4, std::vector<float> (3000));
    for (auto& c : ir.channels)
        for (std::size_t i = 0; i < c.size(); ++i)
            c[i] = (float) (rng.nextBipolar() * std::exp (-3.0 * (double) i / 3000.0));
    const auto file = root.dir.getChildFile ("test ir.wav");
    REQUIRE (ConvolutionManager::writeIrFile (file, ir).wasOk());
    zygote::reverb::IrData back;
    REQUIRE (ConvolutionManager::loadIrFile (file, back).wasOk());
    REQUIRE (back.sampleRate == 44100.0);
    REQUIRE (back.channels == ir.channels); // 32-bit float: exact
    REQUIRE (ConvolutionManager::loadIrFile (root.dir.getChildFile ("missing.wav"), back).failed());

    ZygoteReverbProcessor a;
    a.getConvolutionManager().setUserIrFile (file.getFullPathName());
    juce::MemoryBlock state;
    a.getStateInformation (state);
    ZygoteReverbProcessor b;
    b.setStateInformation (state.getData(), (int) state.getSize());
    REQUIRE (b.getConvolutionManager().getUserIrFile() == file.getFullPathName());

    b.setPlayConfigDetails (2, 2, 48000.0, 512);
    b.prepareToPlay (48000.0, 512);
    setPlain (b, "onConv", 1.0f);
    setPlain (b, "convSource", 0.0f); // user IR file
    REQUIRE (b.getConvolutionManager().waitUntilIdle (30000));
    const auto info = b.getConvolutionManager().getInfo();
    REQUIRE (info.hasIr);
    REQUIRE (info.channels == 4);
    REQUIRE (info.fileSampleRate == 44100.0);
    REQUIRE (info.sampleRate == 48000.0);

    // Capture: the algorithmic part of the default setting as a true-stereo IR.
    std::array<float, zygote::reverb::plugin::kMaxParameters> values {};
    const auto defaults = zygote::reverb::params::defaultValues();
    std::copy (defaults.begin(), defaults.end(), values.begin());
    const auto cap = ConvolutionManager::renderCapture (values, 120.0, 48000.0);
    REQUIRE (cap.channels.size() == 4);
    REQUIRE (cap.length() > 24000);
    REQUIRE (cap.length() <= 480000);
    double e[4] {};
    for (int c = 0; c < 4; ++c)
        for (float v : cap.channels[(std::size_t) c])
        {
            REQUIRE (std::isfinite (v));
            e[c] += (double) v * v;
        }
    REQUIRE (e[0] > 0.0);
    REQUIRE (e[3] > 0.0);
    REQUIRE (e[1] > 0.0); // the late tail mixes both sides
}

TEST_CASE ("Plug-in sidechain bus keys the reverb ducking", "[plugin][smart]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    // Output energy of the last second with a loud or a silent key, for a mono or stereo main input.
    auto run = [] (bool monoMain, bool loudKey, bool connectKey) {
        ZygoteReverbProcessor p;
        juce::AudioProcessor::BusesLayout l;
        l.inputBuses.add (monoMain ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo());
        l.inputBuses.add (connectKey ? juce::AudioChannelSet::stereo() : juce::AudioChannelSet::disabled());
        l.outputBuses.add (juce::AudioChannelSet::stereo());
        REQUIRE (p.setBusesLayout (l));
        const int mainCh = monoMain ? 1 : 2, keyCh = connectKey ? 2 : 0;
        REQUIRE (p.getTotalNumInputChannels() == mainCh + keyCh);
        setPlain (p, "dry", -60.0f);
        setPlain (p, "duckRange", 24.0f);
        setPlain (p, "duckThresh", -40.0f);
        setPlain (p, "duckSource", 1.0f); // sidechain
        setPlain (p, "duckTarget", 0.0f); // whole wet bus
        p.setRateAndBufferSizeDetails (48000.0, 480);
        p.prepareToPlay (48000.0, 480);
        juce::AudioBuffer<float> buffer (std::max (mainCh + keyCh, 2), 480);
        juce::MidiBuffer midi;
        zygote::reverb::Random rng (11u);
        double energy = 0.0;
        for (int b = 0; b < 300; ++b)
        {
            buffer.clear();
            for (int i = 0; i < 480; ++i)
            {
                const float x = 0.2f * (float) rng.nextBipolar();
                for (int c = 0; c < mainCh; ++c)
                    buffer.setSample (c, i, x);
                for (int c = 0; c < keyCh; ++c)
                    buffer.setSample (mainCh + c, i, loudKey ? 0.5f * (float) rng.nextBipolar() : 0.0f);
            }
            p.processBlock (buffer, midi);
            if (b >= 200)
                for (int c = 0; c < 2; ++c)
                    for (int i = 0; i < 480; ++i)
                        energy += (double) buffer.getSample (c, i) * buffer.getSample (c, i);
        }
        CHECK (p.getMeters().sidechainConnected.load() == (connectKey ? 1 : 0));
        CHECK (p.getMeters().sidechainMissing.load() == (connectKey ? 0 : 1));
        return 10.0 * std::log10 (energy + 1.0e-30);
    };
    for (const bool monoMain : { false, true })
    {
        const double quietKey = run (monoMain, false, true), loudKey = run (monoMain, true, true);
        INFO ("mono main " << monoMain << ": silent key " << quietKey << " dB, loud key " << loudKey << " dB");
        CHECK (loudKey < quietKey - 12.0); // the key ducks the wet signal
        CHECK (quietKey > -40.0);          // a silent key leaves the reverb alone
    }
    // No sidechain connected: the input keys the ducking instead (and the meter says so).
    const double fallback = run (false, false, false), quiet = run (false, false, true);
    CHECK (fallback < quiet - 6.0);
}

TEST_CASE ("Capture renders the space, not the intelligent controls, freezes or ducking", "[plugin][convolution][capture]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    ZygoteReverbProcessor p;
    std::array<float, kMaxParameters> plain {};
    p.readParameters (plain);
    auto level = [] (const std::array<float, kMaxParameters>& v) {
        const auto ir = zygote::reverb::plugin::ConvolutionManager::renderCapture (v, 120.0, 48000.0);
        double e = 0.0;
        for (float x : ir.channels[0])
            e += (double) x * x;
        return std::pair { 10.0 * std::log10 (e), ir.length() / 48000.0 };
    };
    const auto [db, seconds] = level (plain);
    namespace P = zygote::reverb::params;
    auto smart = plain;
    smart[P::tgAmount] = 12.0f; // v0.3: a 12 dB quieter impulse response
    smart[P::duckRange] = 24.0f;
    smart[P::clrDeEss] = 12.0f;
    smart[P::freeze] = 1.0f; // v0.3: a silent one
    const auto [db2, seconds2] = level (smart);
    REQUIRE (std::abs (db2 - db) < 0.01);
    REQUIRE (std::abs (seconds2 - seconds) < 0.01);
    auto longer = plain; // v0.3: cut after the plain decay time
    for (int k = 0; k < 10; ++k)
        longer[(std::size_t) (P::decEq01 + k)] = 2.5f;
    REQUIRE (level (longer).second > 1.9 * seconds);
}

TEST_CASE ("Spring, morph and the tail analysis with the convolution node", "[plugin][convolution][analysis]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    ZygoteReverbProcessor p;
    p.setPlayConfigDetails (2, 2, 48000.0, 512);
    p.prepareToPlay (48000.0, 512);
    auto& manager = p.getConvolutionManager();
    setPlain (p, "onConv", 1.0f);
    setPlain (p, "onLate", 0.0f);
    setPlain (p, "onEarly", 0.0f);
    setPlain (p, "snd_in_conv", 100.0f);
    setPlain (p, "snd_conv_out", 100.0f);
    setPlain (p, "convSource", 13.0f); // Spring Tank
    REQUIRE (manager.waitUntilIdle (30000));
    auto info = manager.getInfo();
    REQUIRE (info.hasIr);
    REQUIRE (info.sourceName.contains ("Spring"));
    const auto spring = manager.getLatest();
    REQUIRE (spring != nullptr);

    setPlain (p, "convMorph", 50.0f); // towards IR source B
    REQUIRE (manager.waitUntilIdle (30000));
    info = manager.getInfo();
    REQUIRE (info.hasIr);
    REQUIRE (info.sourceName.contains ("50 %"));
    REQUIRE (manager.getLatest() != spring);
    REQUIRE (manager.getLatest()->serial > spring->serial); // (and the old data stays valid while held)

    // The analysis hears the convolution node, and its hash follows the IR.
    std::array<float, kMaxParameters> v {};
    p.readParameters (v);
    const auto conv = manager.getLatest();
    REQUIRE (TailAnalyzer::analyse (v, 120.0, 48000.0).tooShort);             // nothing else sounds
    REQUIRE_FALSE (TailAnalyzer::analyse (v, 120.0, 48000.0, conv.get()).tooShort);
    REQUIRE (TailAnalyzer::hashValues (v, conv) != TailAnalyzer::hashValues (v, spring));

    // A tail recorded from the audio is analysed too.
    auto& recorder = p.getTailRecorder();
    recorder.setEnabled (true);
    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midi;
    juce::Random rng (3);
    for (int block = 0; block < 300; ++block)
    {
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 512; ++i)
                buffer.setSample (c, i, block < 40 || block > 280 ? 0.3f * (rng.nextFloat() * 2.0f - 1.0f) : 0.0f);
        p.processBlock (buffer, midi);
    }
    auto& analyzer = p.getTailAnalyzer();
    REQUIRE (analyzer.requestRecorded (recorder, 42u));
    for (int i = 0; i < 600 && analyzer.isBusy(); ++i)
        juce::Thread::sleep (20);
    REQUIRE (analyzer.isFromAudio());
    REQUIRE (analyzer.getAnalysedHash() == 42u);
    REQUIRE_FALSE (analyzer.getResult().tooShort);
}

TEST_CASE ("Tail analysis of a rendered setting runs off the audio thread and reports sane values", "[plugin][analysis]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    ZygoteReverbProcessor p;
    std::array<float, kMaxParameters> values {};
    p.readParameters (values);
    const auto direct = TailAnalyzer::analyse (values, 120.0, 48000.0);
    REQUIRE_FALSE (direct.tooShort);
    CHECK (direct.toS > 1.0);
    CHECK (direct.resonances.size() <= (std::size_t) zygote::reverb::TailAnalysis::kMaxResonances);
    for (const auto& r : direct.resonances)
    {
        CHECK (std::isfinite (r.freqHz));
        CHECK (r.freqHz > 20.0);
        CHECK (r.confidence >= 0.0);
        CHECK (r.confidence <= 1.0);
        CHECK (r.t60s > 0.0);
    }

    // Through the worker: same result, published with the hash of the analysed values.
    auto& analyzer = p.getTailAnalyzer();
    REQUIRE (analyzer.request (values, 120.0, 48000.0));
    CHECK_FALSE (analyzer.request (values, 120.0, 48000.0)); // busy: refused
    for (int i = 0; i < 600 && analyzer.isBusy(); ++i)
        juce::Thread::sleep (50);
    REQUIRE_FALSE (analyzer.isBusy());
    CHECK (analyzer.getSerial() == 1u);
    CHECK (analyzer.getAnalysedHash() == TailAnalyzer::hashValues (values));
    const auto viaWorker = analyzer.getResult();
    REQUIRE (viaWorker.resonances.size() == direct.resonances.size());
    for (std::size_t i = 0; i < direct.resonances.size(); ++i)
        CHECK (viaWorker.resonances[i].freqHz == direct.resonances[i].freqHz);
    auto changed = values;
    changed[0] += 1.0f;
    CHECK (TailAnalyzer::hashValues (changed) != TailAnalyzer::hashValues (values));
}

TEST_CASE ("v0.5 undo / redo of gestures, A/B compare kept with the session, A/B Morph", "[plugin][state][undo]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    ZygoteReverbProcessor a;
    auto& history = a.getEditHistory();
    auto* decay = a.getValueTreeState().getParameter ("decay");
    auto gesture = [] (juce::RangedAudioParameter* param, float plain) {
        param->beginChangeGesture();
        param->setValueNotifyingHost (param->convertTo0to1 (plain));
        param->endChangeGesture();
    };
    const float before = getPlain (a, "decay");
    gesture (decay, 6.0f);
    REQUIRE (history.canUndo());
    REQUIRE (history.undo());
    REQUIRE (std::abs (getPlain (a, "decay") - before) < 0.01f);
    REQUIRE (history.redo());
    REQUIRE (std::abs (getPlain (a, "decay") - 6.0f) < 0.01f);

    // A holds decay 6 s; B gets 1 s. Switching swaps them; the session keeps the other slot.
    history.copyToOtherSlot();
    history.selectSlot (1);
    gesture (decay, 1.0f);
    REQUIRE (history.getActiveSlot() == 1);
    history.selectSlot (0);
    REQUIRE (std::abs (getPlain (a, "decay") - 6.0f) < 0.01f);
    juce::MemoryBlock state;
    a.getStateInformation (state);

    ZygoteReverbProcessor b;
    b.setStateInformation (state.getData(), (int) state.getSize());
    REQUIRE (std::abs (getPlain (b, "decay") - 6.0f) < 0.01f);
    b.getEditHistory().selectSlot (1);
    REQUIRE (std::abs (getPlain (b, "decay") - 1.0f) < 0.01f);
    b.getEditHistory().selectSlot (0);

    // Morph half way: the engine runs a decay between the two (on the skewed range), the parameter
    // itself stays at slot A.
    b.prepareToPlay (48000.0, 480);
    b.refreshMorphTarget();
    setPlain (b, "abMorph", 50.0f);
    bool finite = true;
    (void) renderBurst (b, 0.05, finite);
    REQUIRE (finite);
    REQUIRE (std::abs (getPlain (b, "decay") - 6.0f) < 0.01f);
}

TEST_CASE ("v0.5 MIDI notes freeze the tail (hold and toggle)", "[plugin][midi]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    ZygoteReverbProcessor p;
    p.prepareToPlay (48000.0, 480);
    setPlain (p, "midiFreeze", 1.0f); // hold
    juce::AudioBuffer<float> buffer (2, 480);
    buffer.clear();
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
    p.processBlock (buffer, midi);
    REQUIRE (p.isMidiFreezing());
    midi.clear();
    midi.addEvent (juce::MidiMessage::noteOff (1, 60), 10);
    p.processBlock (buffer, midi);
    REQUIRE_FALSE (p.isMidiFreezing());
    setPlain (p, "midiFreeze", 2.0f); // toggle
    midi.clear();
    midi.addEvent (juce::MidiMessage::noteOn (1, 62, (juce::uint8) 100), 0);
    p.processBlock (buffer, midi);
    REQUIRE (p.isMidiFreezing());
    midi.clear();
    midi.addEvent (juce::MidiMessage::noteOff (1, 62), 0);
    p.processBlock (buffer, midi);
    REQUIRE (p.isMidiFreezing()); // still on until the next note
    setPlain (p, "midiMorphCc", 1.0f); // mod wheel
    midi.clear();
    midi.addEvent (juce::MidiMessage::controllerEvent (1, 1, 64), 0);
    p.processBlock (buffer, midi);
    REQUIRE (std::abs (p.getMidiMorph() - 64.0f / 127.0f) < 1.0e-6f);
}

TEST_CASE ("v0.5 the engine rests on silence once the tail has died away and wakes at once", "[plugin][silence]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    ZygoteReverbProcessor p;
    p.prepareToPlay (48000.0, 480);
    setPlain (p, "decay", 1.0f);
    bool finite = true;
    (void) renderBurst (p, 0.5, finite); // a hit, then silence
    REQUIRE (finite);
    juce::AudioBuffer<float> buffer (2, 480);
    juce::MidiBuffer midi;
    bool rested = false;
    for (int b = 0; b < 100 * 12 && ! rested; ++b) // up to 12 s of silence
    {
        buffer.clear();
        p.processBlock (buffer, midi);
        rested = p.getMeters().paused.load() != 0;
    }
    REQUIRE (rested);
    // The first block with input is processed in full: the dry signal is there at once.
    for (int i = 0; i < 480; ++i)
    {
        buffer.setSample (0, i, 0.5f * std::sin (0.05f * (float) i));
        buffer.setSample (1, i, 0.5f * std::sin (0.05f * (float) i));
    }
    p.processBlock (buffer, midi);
    REQUIRE (p.getMeters().paused.load() == 0);
    REQUIRE (buffer.getMagnitude (0, 0, 480) > 0.1f);
    // A held freeze never rests.
    setPlain (p, "freeze", 1.0f);
    for (int b = 0; b < 100 * 12; ++b)
    {
        buffer.clear();
        p.processBlock (buffer, midi);
    }
    REQUIRE (p.getMeters().paused.load() == 0);
}

TEST_CASE ("v0.5 rest with untouched controls; MIDI and new settings count while the engine rests", "[plugin][silence][midi]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    ZygoteReverbProcessor p;
    setPlain (p, "decay", 0.5f);
    setPlain (p, "midiFreeze", 1.0f); // hold
    p.prepareToPlay (48000.0, 480);   // nothing is touched from here on
    bool finite = true;
    (void) renderBurst (p, 0.5, finite);
    juce::AudioBuffer<float> buffer (2, 480);
    auto silence = [&] (int blocks, const juce::MidiBuffer& events) {
        for (int b = 0; b < blocks; ++b)
        {
            buffer.clear();
            auto midi = b == 0 ? events : juce::MidiBuffer();
            p.processBlock (buffer, midi);
        }
        return p.getMeters().paused.load() != 0;
    };
    REQUIRE (silence (500, {}));
    // A changed control wakes the engine until it has settled; then it rests again.
    setPlain (p, "width", 60.0f);
    REQUIRE_FALSE (silence (1, {}));
    REQUIRE (silence (30, {}));
    // Notes that arrive while it rests count: one that is held freezes (no rest), its end releases.
    juce::MidiBuffer on, off;
    on.addEvent (juce::MidiMessage::noteOn (1, 60, 0.8f), 0);
    off.addEvent (juce::MidiMessage::noteOff (1, 60), 0);
    REQUIRE_FALSE (silence (300, on));
    REQUIRE (p.isMidiFreezing());
    REQUIRE (silence (500, off));
    REQUIRE_FALSE (p.isMidiFreezing());
    // The same while bypassed.
    (void) silence (1, on);
    setPlain (p, "bypass", 1.0f);
    (void) silence (20, {});
    (void) silence (1, off);
    REQUIRE_FALSE (p.isMidiFreezing());
    setPlain (p, "bypass", 0.0f);
    REQUIRE (silence (500, {}));
}

TEST_CASE ("v0.5 a block longer than the host announced is processed in pieces", "[plugin][realtime]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    ZygoteReverbProcessor a, b;
    a.prepareToPlay (48000.0, 480);
    b.prepareToPlay (48000.0, 100);
    juce::Random rng (3);
    juce::MidiBuffer midi;
    for (int k = 0; k < 40; ++k)
    {
        juce::AudioBuffer<float> x (2, 480);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 480; ++i)
                x.setSample (c, i, k < 10 ? 0.4f * (rng.nextFloat() - 0.5f) : 0.0f);
        juce::AudioBuffer<float> y (x);
        a.processBlock (x, midi);
        b.processBlock (y, midi);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 480; ++i)
                if (x.getSample (c, i) != y.getSample (c, i))
                    FAIL ("block " << k << " channel " << c << " sample " << i);
    }
}

TEST_CASE ("v0.5 surround: sidechain, tail recorder, bypass and rest work as in stereo", "[plugin][multichannel][silence]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    ZygoteReverbProcessor p;
    juce::AudioProcessor::BusesLayout layout;
    layout.inputBuses.add (juce::AudioChannelSet::create5point1());
    layout.inputBuses.add (juce::AudioChannelSet::stereo());
    layout.outputBuses.add (juce::AudioChannelSet::create5point1());
    REQUIRE (p.setBusesLayout (layout));
    setPlain (p, "decay", 0.6f);
    setPlain (p, "dry", -60.0f); // the wet alone
    setPlain (p, "duckRange", 24.0f);
    setPlain (p, "duckThresh", -40.0f);
    setPlain (p, "duckSource", 1.0f); // sidechain
    setPlain (p, "duckTarget", 0.0f); // whole wet bus
    p.getTailRecorder().setEnabled (true);
    p.prepareToPlay (48000.0, 480);
    const int channels = std::max (p.getTotalNumInputChannels(), p.getTotalNumOutputChannels());
    REQUIRE (channels == 8);
    juce::AudioBuffer<float> buffer (channels, 480);
    juce::MidiBuffer midi;
    juce::Random rng (8);
    auto run = [&] (int blocks, float input, float key) {
        double energy = 0.0;
        for (int b = 0; b < blocks; ++b)
        {
            for (int c = 0; c < channels; ++c)
                for (int i = 0; i < 480; ++i)
                    buffer.setSample (c, i, (c < 6 ? input : key) * (rng.nextFloat() - 0.5f));
            p.processBlock (buffer, midi);
            for (int c = 0; c < 6; ++c)
                energy += std::pow ((double) buffer.getRMSLevel (c, 0, 480), 2.0);
        }
        return 10.0 * std::log10 (energy / blocks + 1.0e-30);
    };
    (void) run (60, 0.2f, 0.0f);
    const double open = run (60, 0.2f, 0.0f);
    (void) run (60, 0.2f, 0.8f);
    const double ducked = run (60, 0.2f, 0.8f);
    INFO ("wet " << open << " dB, with the key " << ducked << " dB");
    REQUIRE (p.getMeters().sidechainConnected.load() == 1);
    REQUIRE (ducked < open - 10.0);
    // A key that sounds keeps the engine running; without it the engine rests, every speaker silent.
    (void) run (400, 0.0f, 0.8f);
    REQUIRE (p.getMeters().paused.load() == 0);
    (void) run (400, 0.0f, 0.0f);
    REQUIRE (p.getMeters().paused.load() == 1);
    for (int c = 0; c < 6; ++c)
        REQUIRE (buffer.getMagnitude (c, 0, 480) == 0.0f);
    // The tail that rings out is recorded, and complete when the rest begins.
    (void) run (60, 0.5f, 0.0f);
    (void) run (400, 0.0f, 0.0f);
    REQUIRE (p.getMeters().paused.load() == 1);
    std::vector<std::vector<float>> recorded;
    double rate = 0.0;
    REQUIRE (p.getTailRecorder().take (recorded, rate));
    REQUIRE (recorded[0].size() > 28000);
    // Bypassed while a tail rings: afterwards nothing of it is left.
    (void) run (20, 0.5f, 0.0f);
    setPlain (p, "bypass", 1.0f);
    (void) run (30, 0.0f, 0.0f);
    setPlain (p, "bypass", 0.0f);
    REQUIRE (run (20, 0.0f, 0.0f) < -200.0);
}

TEST_CASE ("v0.5 modulation matrix: a slot moves its target in the engine, the control stays", "[plugin][modulation]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    ZygoteReverbProcessor p;
    p.prepareToPlay (48000.0, 480);
    const auto& targets = zygote::reverb::params::modulationTargets();
    int wetTarget = -1;
    for (int t = 0; t < (int) targets.size(); ++t)
        if (zygote::reverb::params::specs()[(std::size_t) targets[(std::size_t) t]].id == "wet")
            wetTarget = t;
    REQUIRE (wetTarget >= 0);
    setPlain (p, "lfo1Rate", 5.0f);
    setPlain (p, "mod1Src", 1.0f);
    setPlain (p, "mod1Dst", (float) wetTarget);
    setPlain (p, "mod1Amt", 50.0f);
    bool finite = true;
    float lo = 1.0f, hi = -1.0f;
    juce::AudioBuffer<float> buffer (2, 480);
    juce::MidiBuffer midi;
    for (int b = 0; b < 40; ++b)
    {
        buffer.clear();
        p.processBlock (buffer, midi);
        lo = std::min (lo, p.getModulation (0));
        hi = std::max (hi, p.getModulation (0));
    }
    (void) renderBurst (p, 0.2, finite);
    REQUIRE (finite);
    REQUIRE (hi > 0.3f);  // the LFO swings the slot through most of +-50 %
    REQUIRE (lo < -0.3f);
    REQUIRE (std::abs (getPlain (p, "wet") - (-6.0f)) < 0.01f); // the control itself is untouched
}

TEST_CASE ("v0.5 modulation matrix: an LFO drives the A/B morph", "[plugin][modulation][undo]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    ZygoteReverbProcessor p;
    const auto& targets = zygote::reverb::params::modulationTargets();
    const int morph = (int) (std::find (targets.begin(), targets.end(), (int) zygote::reverb::params::abMorph) - targets.begin());
    REQUIRE (morph < (int) targets.size());
    setPlain (p, "dry", -60.0f);
    setPlain (p, "wet", 0.0f);
    setPlain (p, "lfo1Shape", 4.0f); // square: half the time all the way to B
    setPlain (p, "lfo1Rate", 1.0f);
    setPlain (p, "mod1Src", 1.0f);
    setPlain (p, "mod1Dst", (float) morph);
    setPlain (p, "mod1Amt", 100.0f);
    auto& history = p.getEditHistory();
    history.copyToOtherSlot();
    history.selectSlot (1);
    setPlain (p, "wet", -60.0f); // B is silent
    history.selectSlot (0);
    p.refreshMorphTarget();
    p.prepareToPlay (48000.0, 480);
    juce::AudioBuffer<float> buffer (2, 480);
    juce::MidiBuffer midi;
    juce::Random rng (4);
    float loudest = 0.0f, softest = 1.0f;
    for (int b = 0; b < 400; ++b)
    {
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 480; ++i)
                buffer.setSample (c, i, 0.4f * (rng.nextFloat() - 0.5f));
        p.processBlock (buffer, midi);
        if (b >= 100)
        {
            loudest = std::max (loudest, buffer.getRMSLevel (0, 0, 480));
            softest = std::min (softest, buffer.getRMSLevel (0, 0, 480));
        }
    }
    INFO ("loudest " << loudest << ", softest " << softest);
    REQUIRE (loudest > 0.01f);
    REQUIRE (softest < 0.001f * loudest);
}

TEST_CASE ("v0.5 immersive layout 7.1.4: dry stays per speaker, the tail reaches every speaker decorrelated", "[plugin][multichannel]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    ZygoteReverbProcessor p;
    juce::AudioProcessor::BusesLayout layout;
    layout.inputBuses.add (juce::AudioChannelSet::create7point1point4());
    layout.inputBuses.add (juce::AudioChannelSet::disabled());
    layout.outputBuses.add (juce::AudioChannelSet::create7point1point4());
    REQUIRE (p.checkBusesLayoutSupported (layout));
    {
        auto big = layout; // the largest supported: 9.1.6 (16 speakers)
        big.inputBuses.getReference (0) = juce::AudioChannelSet::create9point1point6();
        big.outputBuses.getReference (0) = juce::AudioChannelSet::create9point1point6();
        REQUIRE (p.checkBusesLayoutSupported (big));
        big.inputBuses.getReference (0) = juce::AudioChannelSet::stereo(); // different sets in and out: no
        REQUIRE_FALSE (p.checkBusesLayoutSupported (big));
    }
    REQUIRE (p.setBusesLayout (layout));
    p.prepareToPlay (48000.0, 480);
    const auto set = juce::AudioChannelSet::create7point1point4();
    const int channels = set.size(), left = set.getChannelIndexForType (juce::AudioChannelSet::left);
    const int lfe = set.getChannelIndexForType (juce::AudioChannelSet::LFE);
    const int sideLeft = set.getChannelIndexForType (juce::AudioChannelSet::leftSurroundSide);
    juce::AudioBuffer<float> buffer (channels, 480);
    juce::MidiBuffer midi;
    std::vector<std::vector<float>> out ((std::size_t) channels);
    for (int b = 0; b < 300; ++b) // 3 s
    {
        buffer.clear();
        if (b == 0)
            buffer.setSample (left, 0, 1.0f);
        p.processBlock (buffer, midi);
        for (int c = 0; c < channels; ++c)
            for (int i = 0; i < 480; ++i)
                out[(std::size_t) c].push_back (buffer.getSample (c, i));
    }
    auto energy = [&out] (int c, int from) {
        double e = 0.0;
        for (std::size_t i = (std::size_t) from; i < out[(std::size_t) c].size(); ++i)
            e += (double) out[(std::size_t) c][i] * out[(std::size_t) c][i];
        return e;
    };
    bool finite = true;
    for (auto& v : out)
        for (float x : v)
            finite = finite && std::isfinite (x);
    REQUIRE (finite);
    REQUIRE (std::abs (out[(std::size_t) left][0]) > 0.5f); // the dry impulse is in its own speaker only
    for (int c = 0; c < channels; ++c)
        if (c != left)
            REQUIRE (std::abs (out[(std::size_t) c][0]) < 1.0e-3f);
    REQUIRE (energy (lfe, 0) < 1.0e-12);                     // no reverb in the LFE
    for (int c = 0; c < channels; ++c)
        if (c != lfe)
            REQUIRE (energy (c, 2400) > 1.0e-6);              // the tail reaches every other speaker
    // The side surround is a decorrelated version of the front left tail.
    double lr = 0.0, ll = 0.0, ss = 0.0;
    for (std::size_t i = 4800; i < out[0].size(); ++i)
    {
        const double a = out[(std::size_t) left][i], s = out[(std::size_t) sideLeft][i];
        lr += a * s;
        ll += a * a;
        ss += s * s;
    }
    REQUIRE (std::abs (lr / std::sqrt (ll * ss)) < 0.3);
}
