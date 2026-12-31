// Defects of the plug-in shell found by the reviews before v0.5, each with the check that would have
// caught it. No window is opened.
#include "GUI/ConvolutionPanel.h"
#include "Plugin/PluginProcessor.h"
#include "Presets/PresetManager.h"

#include "DSP/Engine/ParameterSpecs.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <cmath>
#include <limits>

using zygote::reverb::plugin::EditHistory;
using zygote::reverb::plugin::ZygoteReverbProcessor;
namespace params = zygote::reverb::params;

namespace
{
constexpr double kFs = 48000.0;
constexpr int kBlock = 480;

void setPlain (ZygoteReverbProcessor& p, const juce::String& id, float plain)
{
    auto* param = p.getValueTreeState().getParameter (id);
    INFO (id.toStdString());
    REQUIRE (param != nullptr);
    param->setValueNotifyingHost (param->convertTo0to1 (plain));
}

float getPlain (ZygoteReverbProcessor& p, const juce::String& id)
{
    auto* param = p.getValueTreeState().getParameter (id);
    return param->convertFrom0to1 (param->getValue());
}

void gesture (ZygoteReverbProcessor& p, const juce::String& id, float plain)
{
    auto* param = p.getValueTreeState().getParameter (id);
    param->beginChangeGesture();
    param->setValueNotifyingHost (param->convertTo0to1 (plain));
    param->endChangeGesture();
}

/** Runs blocks of a tone (or silence) and keeps the left output. */
struct Player
{
    explicit Player (ZygoteReverbProcessor& processor) : p (processor) {}

    std::vector<float> run (double seconds, float level, const juce::MidiBuffer& events = {}, bool hostBypass = false)
    {
        std::vector<float> out;
        for (int b = 0; b < (int) std::lround (seconds * kFs / kBlock); ++b)
        {
            for (int i = 0; i < kBlock; ++i, ++n)
                for (int c = 0; c < 2; ++c)
                    buffer.setSample (c, i, level * (float) std::sin (0.05 * n));
            auto midi = b == 0 ? events : juce::MidiBuffer();
            if (hostBypass)
                p.processBlockBypassed (buffer, midi);
            else
                p.processBlock (buffer, midi);
            for (int i = 0; i < kBlock; ++i)
                out.push_back (buffer.getSample (0, i));
        }
        return out;
    }

    ZygoteReverbProcessor& p;
    juce::AudioBuffer<float> buffer { 2, kBlock };
    int n = 0;
};

double energyOf (const std::vector<float>& x, double fromS = 0.0, double toS = 1.0e9)
{
    double e = 0.0;
    for (std::size_t i = (std::size_t) (fromS * kFs); i < x.size() && (double) i < toS * kFs; ++i)
        e += (double) x[i] * x[i];
    return e;
}

juce::MidiBuffer note (bool on, int number = 60)
{
    juce::MidiBuffer midi;
    midi.addEvent (on ? juce::MidiMessage::noteOn (1, number, 0.8f) : juce::MidiMessage::noteOff (1, number), 0);
    return midi;
}
} // namespace

TEST_CASE ("Surround: the first sample comes out of its own speaker only", "[plugin][review][multichannel]")
{
    // The front pair once started with the downmix of all the others, and the speakers faded in.
    juce::ScopedJuceInitialiser_GUI juce;
    const auto set = juce::AudioChannelSet::create7point1point4();
    juce::AudioProcessor::BusesLayout layout;
    layout.inputBuses.add (set);
    layout.inputBuses.add (juce::AudioChannelSet::disabled());
    layout.outputBuses.add (set);
    for (int c = 0; c < set.size(); ++c)
    {
        ZygoteReverbProcessor p;
        REQUIRE (p.setBusesLayout (layout));
        p.prepareToPlay (kFs, kBlock);
        juce::AudioBuffer<float> buffer (set.size(), kBlock);
        buffer.clear();
        buffer.setSample (c, 0, 0.5f);
        juce::MidiBuffer midi;
        p.processBlock (buffer, midi);
        for (int k = 0; k < set.size(); ++k)
        {
            INFO ("impulse in speaker " << c << ", heard in speaker " << k);
            CHECK (std::abs (buffer.getSample (k, 0) - (k == c ? 0.5f : 0.0f)) < 1.0e-4f);
        }
    }
}

TEST_CASE ("The engine does not rest between the laps of a loop of effects", "[plugin][review][silence]")
{
    // Delay > diffuser > delay: silence for 1.5 s between the repeats, which come from the loop alone.
    juce::ScopedJuceInitialiser_GUI juce;
    ZygoteReverbProcessor p;
    for (const char* id : { "onEarly", "onLate", "dlySync", "dlyFeedback" })
        setPlain (p, id, 0.0f);
    for (const char* id : { "onDelay", "onDiffusion" })
        setPlain (p, id, 1.0f);
    setPlain (p, "dry", -60.0f);
    setPlain (p, "wet", 0.0f);
    setPlain (p, "dlyTimeL", 1500.0f);
    setPlain (p, "dlyTimeR", 1500.0f);
    setPlain (p, "snd_in_dly", 100.0f);
    setPlain (p, "snd_dly_dif", 100.0f);
    setPlain (p, "snd_dif_dly", 80.0f);
    setPlain (p, "snd_dif_out", 100.0f);
    p.prepareToPlay (kFs, kBlock);
    Player player (p);
    (void) player.run (0.1, 0.5f);
    const auto out = player.run (11.0, 0.0f); // t = 0.1 s on
    const double first = energyOf (out, 1.3, 1.9);
    REQUIRE (first > 1.0e-3);
    for (int lap = 2; lap <= 7; ++lap)
    {
        const double e = energyOf (out, 1.5 * lap - 0.2, 1.5 * lap + 0.4);
        INFO ("repeat " << lap << ": " << 10.0 * std::log10 (e / first + 1.0e-30) << " dB");
        CHECK (e > 1.0e-3 * first * std::pow (0.8, 2.0 * lap));
    }
    CHECK (p.getTailLengthSeconds() > 9.0);
}

TEST_CASE ("Undo brings back the preset's name and the impulse-response file", "[plugin][review][undo]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    ZygoteReverbProcessor p;
    auto& history = p.getEditHistory();
    auto& manager = p.getPresetManager();
    auto& convolution = p.getConvolutionManager();
    REQUIRE (manager.load (3));
    convolution.setUserIrFile ("C:/somewhere/a.wav");
    const auto name = manager.getCurrentName();
    CHECK_FALSE (manager.isModified());
    history.clear();
    {
        const EditHistory::ScopedAction action (&history);
        REQUIRE (manager.load (7));
        convolution.setUserIrFile ("C:/somewhere/b.wav");
    }
    REQUIRE (manager.getCurrentName() != name);
    REQUIRE (history.getNumUndoSteps() == 1);
    REQUIRE (history.undo());
    CHECK (manager.getCurrentName() == name);
    CHECK (convolution.getUserIrFile() == "C:/somewhere/a.wav");
    CHECK_FALSE (manager.isModified());
    REQUIRE (history.redo());
    CHECK (manager.getCurrentName() != name);
    CHECK (convolution.getUserIrFile() == "C:/somewhere/b.wav");
    CHECK_FALSE (manager.isModified());
    gesture (p, "decay", 9.0f);
    CHECK (manager.isModified());
    REQUIRE (history.undo());
    CHECK_FALSE (manager.isModified());
}

TEST_CASE ("The notches of a mouse wheel are one undo step", "[plugin][review][undo]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    ZygoteReverbProcessor p;
    auto& history = p.getEditHistory();
    history.clear();
    const float before = getPlain (p, "decay");
    for (float v : { 3.0f, 3.2f, 3.4f, 3.6f })
        gesture (p, "decay", v);
    CHECK (history.getNumUndoSteps() == 1);
    gesture (p, "size", 80.0f); // another control: another step
    CHECK (history.getNumUndoSteps() == 2);
    gesture (p, "decay", 5.0f);
    CHECK (history.getNumUndoSteps() == 3);
    REQUIRE (history.undo());
    CHECK (getPlain (p, "decay") == Catch::Approx (3.6f).epsilon (1.0e-3));
    REQUIRE (history.undo());
    REQUIRE (history.undo());
    CHECK (getPlain (p, "decay") == Catch::Approx (before).epsilon (1.0e-3));
}

TEST_CASE ("Sessions of v0.4 keep its engine; damaged values fall back to their defaults", "[plugin][review][state]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    ZygoteReverbProcessor a;
    setPlain (a, "decay", 3.0f);
    juce::MemoryBlock state;
    a.getStateInformation (state);
    const auto xml = juce::AudioProcessor::getXmlFromBinary (state.getData(), (int) state.getSize());
    REQUIRE (xml != nullptr);
    auto tree = juce::ValueTree::fromXml (*xml);
    tree.setProperty ("stateVersion", 2, nullptr);
    tree.getChildWithProperty ("id", "size").setProperty ("value", std::numeric_limits<double>::quiet_NaN(), nullptr);
    tree.getChildWithProperty ("id", "wet").setProperty ("value", std::numeric_limits<double>::infinity(), nullptr);
    juce::MemoryBlock old;
    juce::AudioProcessor::copyXmlToBinary (*tree.createXml(), old);

    ZygoteReverbProcessor b;
    setPlain (b, "size", 90.0f);
    b.setStateInformation (old.getData(), (int) old.getSize());
    CHECK (std::lround (getPlain (b, "engine")) == 2); // what v0.4 called "Current"
    CHECK (getPlain (b, "decay") == Catch::Approx (3.0f).epsilon (1.0e-3));
    CHECK (getPlain (b, "size") == Catch::Approx (50.0f).epsilon (1.0e-3));
    CHECK (getPlain (b, "wet") == Catch::Approx (-6.0f).epsilon (1.0e-3));
}

TEST_CASE ("Sessions of v0.5 and v0.6 keep their engine in both A/B slots", "[plugin][review][state]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    const int version = GENERATE (3, 4);
    ZygoteReverbProcessor a;
    setPlain (a, "decay", 3.0f);
    a.getEditHistory().copyToOtherSlot();
    a.getEditHistory().selectSlot (1);
    setPlain (a, "decay", 5.0f);
    juce::MemoryBlock state;
    a.getStateInformation (state);
    const auto xml = juce::AudioProcessor::getXmlFromBinary (state.getData(), (int) state.getSize());
    REQUIRE (xml != nullptr);
    auto tree = juce::ValueTree::fromXml (*xml);
    tree.setProperty ("stateVersion", version, nullptr);
    juce::MemoryBlock old;
    juce::AudioProcessor::copyXmlToBinary (*tree.createXml(), old);

    ZygoteReverbProcessor b;
    b.setStateInformation (old.getData(), (int) old.getSize());
    CHECK (std::lround (getPlain (b, "engine")) == version); // what that version called "Current"
    b.getEditHistory().selectSlot (0);
    CHECK (getPlain (b, "decay") == Catch::Approx (3.0f).epsilon (1.0e-3));
    CHECK (std::lround (getPlain (b, "engine")) == version);
    // A state of this version is left alone.
    ZygoteReverbProcessor c;
    c.setStateInformation (state.getData(), (int) state.getSize());
    CHECK (std::lround (getPlain (c, "engine")) == 0);
}

TEST_CASE ("reset() leaves no tail, no held note and no controller behind", "[plugin][review][midi]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    ZygoteReverbProcessor p;
    setPlain (p, "dry", -60.0f);
    setPlain (p, "midiFreeze", 2.0f);  // toggle
    setPlain (p, "midiMorphCc", 1.0f); // mod wheel
    p.prepareToPlay (kFs, kBlock);
    Player player (p);
    (void) player.run (0.5, 0.5f);
    (void) player.run (0.1, 0.0f, note (true));
    REQUIRE (p.isMidiFreezing());
    juce::MidiBuffer wheel;
    wheel.addEvent (juce::MidiMessage::controllerEvent (1, 1, 100), 0);
    REQUIRE (energyOf (player.run (0.5, 0.0f, wheel)) > 1.0e-3);
    REQUIRE (p.getMidiMorph() > 0.5f);
    p.reset();
    CHECK_FALSE (p.isMidiFreezing());
    CHECK (p.getMidiMorph() < 0.0f);
    CHECK (energyOf (player.run (0.5, 0.0f)) == 0.0);
    CHECK_FALSE (p.isMidiFreezing());
}

TEST_CASE ("The Morph control takes over from the MIDI controller when it moves", "[plugin][review][midi]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    ZygoteReverbProcessor p;
    setPlain (p, "midiMorphCc", 1.0f);
    p.prepareToPlay (kFs, kBlock);
    Player player (p);
    juce::MidiBuffer wheel;
    wheel.addEvent (juce::MidiMessage::controllerEvent (1, 1, 127), 0);
    (void) player.run (0.02, 0.1f, wheel);
    CHECK (p.getMorph() == Catch::Approx (1.0f));
    setPlain (p, "abMorph", 25.0f);
    (void) player.run (0.02, 0.1f);
    CHECK (p.getMorph() == Catch::Approx (0.25f).epsilon (1.0e-3));
    (void) player.run (0.02, 0.1f, wheel); // and the other way round
    CHECK (p.getMorph() == Catch::Approx (1.0f));
}

TEST_CASE ("The host learns about a tail held by MIDI", "[plugin][review][midi]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    ZygoteReverbProcessor p;
    setPlain (p, "midiFreeze", 1.0f); // hold
    p.prepareToPlay (kFs, kBlock);
    Player player (p);
    (void) player.run (0.1, 0.2f);
    CHECK (std::isfinite (p.getTailLengthSeconds()));
    (void) player.run (0.1, 0.2f, note (true));
    CHECK (std::isinf (p.getTailLengthSeconds()));
    (void) player.run (0.1, 0.2f, note (false));
    CHECK (std::isfinite (p.getTailLengthSeconds()));
}

TEST_CASE ("The Morph at 100 % plays the impulse response of the other slot", "[plugin][review][convolution]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    ZygoteReverbProcessor p;
    setPlain (p, "onConv", 1.0f);
    setPlain (p, "snd_in_conv", 100.0f);
    setPlain (p, "snd_conv_out", 100.0f);
    setPlain (p, "convSource", 1.0f);
    auto& history = p.getEditHistory();
    history.copyToOtherSlot();
    history.selectSlot (1);
    setPlain (p, "convSource", 3.0f);
    history.selectSlot (0);
    p.refreshMorphTarget();
    p.prepareToPlay (kFs, kBlock);
    auto& convolution = p.getConvolutionManager();
    REQUIRE (convolution.waitUntilIdle (30000));
    const auto a = convolution.getInfo().sourceName;
    setPlain (p, "abMorph", 40.0f);
    REQUIRE (convolution.waitUntilIdle (30000));
    CHECK (convolution.getInfo().sourceName == a);
    setPlain (p, "abMorph", 100.0f);
    REQUIRE (convolution.waitUntilIdle (30000));
    CHECK (convolution.getInfo().sourceName != a);
    CHECK (std::lround (getPlain (p, "convSource")) == 1); // the control itself stays
}

TEST_CASE ("Wet Lock keeps dry and wet through every preset", "[plugin][review][presets]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    ZygoteReverbProcessor p;
    auto& manager = p.getPresetManager();
    setPlain (p, "dry", -3.5f);
    setPlain (p, "wet", -11.0f);
    manager.setKept ({ "dry", "wet" });
    for (int index : { 2, 40, 120, 300 })
    {
        REQUIRE (manager.load (index));
        CHECK (getPlain (p, "dry") == Catch::Approx (-3.5f).epsilon (1.0e-3));
        CHECK (getPlain (p, "wet") == Catch::Approx (-11.0f).epsilon (1.0e-3));
        CHECK_FALSE (manager.isModified());
    }
    manager.setKept ({});
    REQUIRE (manager.load (40));
    CHECK (getPlain (p, "wet") != Catch::Approx (-11.0f).epsilon (1.0e-3));
}

TEST_CASE ("The host's bypass fades like the button", "[plugin][review]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    ZygoteReverbProcessor p;
    setPlain (p, "dry", -60.0f); // the wet alone: the jump to the input would be large
    setPlain (p, "wet", 0.0f);
    p.prepareToPlay (kFs, kBlock);
    Player player (p);
    auto on = player.run (1.0, 0.5f);
    const auto off = player.run (0.1, 0.5f, {}, true);
    CHECK (std::abs (off.front() - on.back()) < 0.05f);
    float worst = 0.0f;
    for (std::size_t i = 1; i < off.size(); ++i)
        worst = std::max (worst, std::abs (off[i] - off[i - 1]));
    CHECK (worst < 0.1f); // (the tone alone moves by up to 0.025 per sample, the wet by as much)
    // After the fade: the input itself.
    const int start = player.n - (int) off.size();
    for (std::size_t i = off.size() / 2; i < off.size(); ++i)
        REQUIRE (off[i] == 0.5f * (float) std::sin (0.05 * (start + (int) i)));
}

TEST_CASE ("Loading an impulse response connects the node, in one undo step with the file", "[plugin][review][convolution][undo]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    ZygoteReverbProcessor p;
    auto& state = p.getValueTreeState();
    zygote::ui::ConvolutionPanelHost host;
    host.setUserFile = [&p] (const juce::File& f) { p.getConvolutionManager().setUserIrFile (f.getFullPathName()); };
    zygote::ui::ConvolutionPanel panel (state, host);
    auto& history = p.getEditHistory();
    history.clear();
    REQUIRE (getPlain (p, "onConv") < 0.5f);
    const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("not there.wav");
    panel.loadFile (file);
    CHECK (getPlain (p, "onConv") > 0.5f);
    CHECK (getPlain (p, "snd_in_conv") > 0.0f);
    CHECK (getPlain (p, "snd_conv_out") > 0.0f);
    CHECK (std::lround (getPlain (p, "convSource")) == 0);
    CHECK (history.getNumUndoSteps() == 1);
    REQUIRE (history.undo());
    CHECK (getPlain (p, "onConv") < 0.5f);
    CHECK (p.getConvolutionManager().getUserIrFile().isEmpty());
    // A node that is fed by another one and heard through another one keeps its routes.
    setPlain (p, "snd_late_conv", 50.0f);
    setPlain (p, "snd_conv_dly", 50.0f);
    panel.loadFile (file);
    CHECK (getPlain (p, "snd_in_conv") == 0.0f);
    CHECK (getPlain (p, "snd_conv_out") == 0.0f);
}

TEST_CASE ("Modulation targets: sends are in, what an impulse response is built from is out", "[plugin][review][modulation]")
{
    const auto& targets = params::modulationTargets();
    auto has = [&] (int index) { return std::find (targets.begin(), targets.end(), index) != targets.end(); };
    int sends = 0;
    for (int s = 0; s < params::kNumSendSources; ++s)
        for (int d = 0; d < params::kNumSendDestinations; ++d)
            if (const int i = params::sendIndex (s, d); i >= 0)
            {
                CHECK (has (i));
                ++sends;
            }
    CHECK (sends > 60);
    for (int i : { (int) params::convStart, (int) params::convSplit, (int) params::sprDecay, (int) params::plSize, (int) params::rdDistance })
        CHECK_FALSE (has (i));
    CHECK (has (params::convTailDecay)); // (set in real time)
    CHECK (targets.size() <= 1024);      // the range of "Mod n Target"

    // An LFO on a send is heard.
    juce::ScopedJuceInitialiser_GUI juce;
    ZygoteReverbProcessor p;
    const int target = (int) (std::find (targets.begin(), targets.end(), params::sendIndex ((int) zygote::reverb::Node::LateTail, zygote::reverb::kWetOutput)) - targets.begin());
    setPlain (p, "dry", -60.0f);
    setPlain (p, "onEarly", 0.0f);
    setPlain (p, "snd_in_late", 100.0f);
    setPlain (p, "lfo1Shape", 4.0f); // square
    setPlain (p, "lfo1Rate", 1.0f);
    setPlain (p, "mod1Src", 1.0f);
    setPlain (p, "mod1Dst", (float) target);
    setPlain (p, "mod1Amt", -100.0f);
    p.prepareToPlay (kFs, kBlock);
    Player player (p);
    (void) player.run (1.0, 0.3f);
    double loudest = 0.0, softest = 1.0e9;
    for (int k = 0; k < 40; ++k)
    {
        const double e = energyOf (player.run (0.05, 0.3f));
        loudest = std::max (loudest, e);
        softest = std::min (softest, e);
    }
    CHECK (softest < 0.01 * loudest);
}
