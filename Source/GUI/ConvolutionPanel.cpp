#include "GUI/ConvolutionPanel.h"
#include "GUI/IrBrowser.h"
#include "Presets/PresetManager.h"

#include "DSP/Convolution/IrRecipe.h"
#include "DSP/Engine/ParameterSpecs.h"
#include "GUI/Panels.h"
#include "GUI/Theme.h"

namespace zygote::ui
{
namespace
{
    const char* const kKnobIds[] = { "convLevel", "convPreDelay", "convStart",   "convLength",    "convWidth",
                                     "convLowCut", "convHighCut", "convSplit",   "convTailDecay", "convTailLevel" };
    const char* const kSpringIds[] = { "sprDecay", "sprEcho", "sprTone", "sprCount", "sprWash" };
    const char* const kPlateIds[] = { "plSize", "plDecay", "plDamping", "plWidth" };
    const char* const kRoomKnobIds[] = { "rdWidth", "rdLength", "rdHeight", "rdDistance" };
    const char* const kRoomChoiceIds[] = { "rdWalls", "rdFloor", "rdCeiling" };

    juce::String specName (const char* id)
    {
        for (const auto& s : reverb::params::specs())
            if (s.id == id)
                return juce::String (s.name);
        return id;
    }

    juce::String modeTooltip (int index, const juce::String&)
    {
        return index == 0 ? "Convolution: the whole impulse response is convolved (zero latency)."
                          : "Hybrid: the IR up to the split time, then an algorithmic tail matched to the IR's decay and level "
                            "(decay and tail level stay adjustable in real time).";
    }
} // namespace

ConvolutionPanel::ConvolutionPanel (juce::AudioProcessorValueTreeState& s, ConvolutionPanelHost h)
    : state (s),
      host (std::move (h)),
      source (s, "convSource", "IR Source", parameterTooltip ("convSource", "IR Source")),
      sourceB (s, "convSourceB", "Morph To", parameterTooltip ("convSourceB", "IR Source B")),
      order (s, "convOrder", "4-Channel Order", parameterTooltip ("convOrder", "4-Channel Order")),
      morph (s, "convMorph", "Morph", colours::convolution, parameterTooltip ("convMorph", "IR Morph")),
      mode (s, "convMode", "Convolution Mode", modeTooltip),
      reverse (s, "convReverse", "REVERSE", parameterTooltip ("convReverse", "Reverse"))
{
    for (auto* c : std::initializer_list<juce::Component*> { &source, &sourceB, &morph, &order, &mode, &reverse, &loadButton, &captureButton, &display })
        addAndMakeVisible (c);
    for (const char* id : kKnobIds)
        addAndMakeVisible (knobs.add (new Knob (s, id, specName (id), colours::convolution, parameterTooltip (id, specName (id)))));
    for (const char* id : kSpringIds)
        addChildComponent (springKnobs.add (new Knob (s, id, specName (id).replace ("Spring ", ""), colours::diffusion, parameterTooltip (id, specName (id)))));
    for (const char* id : kPlateIds)
        addChildComponent (plateKnobs.add (new Knob (s, id, specName (id).replace ("Plate ", ""), colours::diffusion, parameterTooltip (id, specName (id)))));
    for (const char* id : kRoomKnobIds)
        addChildComponent (roomKnobs.add (new Knob (s, id, specName (id).replace ("Room ", ""), colours::diffusion, parameterTooltip (id, specName (id)))));
    for (const char* id : kRoomChoiceIds)
    {
        auto* box = roomChoices.add (new ChoiceBox (s, id, specName (id).replace ("Room ", ""), parameterTooltip (id, specName (id))));
        box->setLabelWidth (58);
        addChildComponent (box);
    }

    loadButton.setTooltip ("Loads a WAV / AIFF / FLAC impulse response (1 channel: mono, 2: stereo, 4: true stereo; up to 10 s). "
                           "Switches the convolution node on and, if it has no routes, connects input > CONV > output.");
    captureButton.setTooltip ("Renders the current algorithmic reverb (every node except CONV, wet only) into a 4-channel true-stereo "
                              "IR file in Documents/ZYGOTE REVERB/IR Captures and loads it as the user IR.");
    loadButton.onClick = [this] { chooseFile(); };
    browseButton.onClick = [this] { showBrowser(); };
    browseButton.setTooltip ("Browse the built-in IRs and the IR folder (Documents/ZYGOTE REVERB/IRs): search, tags, sort by length "
                             "or decay; a click loads the IR at once.");
    addAndMakeVisible (browseButton);
    matchButton.setTooltip ("Sets Decay (REVERB panel) and the ten octaves of the decay EQ (EQ panel, DECAY page) so that the "
                            "algorithmic tail rings like this impulse response. One undo step; the IR keeps playing.");
    matchButton.onClick = [this] { matchReverb(); };
    addAndMakeVisible (matchButton);
    captureButton.onClick = [this] {
        if (! host.capture)
            return;
        captureButton.setEnabled (false);
        host.capture ([safe = juce::Component::SafePointer<ConvolutionPanel> (this)] (const juce::File& file) {
            if (safe == nullptr)
                return;
            safe->captureButton.setEnabled (true);
            if (file != juce::File())
            {
                const OneUndoStep step (safe->state);
                safe->setParameter ("convOrder", 0.0f); // captures are written LL, LR, RL, RR
                safe->loadFile (file);
            }
            safe->refresh();
        });
    };
    refresh();
    startTimerHz (10);
}

ConvolutionPanel::~ConvolutionPanel()
{
    stopTimer();
}

bool ConvolutionPanel::usesSource (int sourceIndex) const
{
    std::array<float, 3> v {};
    const char* const ids[3] = { "convSource", "convSourceB", "convMorph" };
    for (std::size_t i = 0; i < 3; ++i)
        if (const auto* p = state.getRawParameterValue (ids[i]))
            v[i] = p->load();
    return (v[2] < 100.0f && (int) std::lround (v[0]) == sourceIndex) || (v[2] > 0.0f && (int) std::lround (v[1]) == sourceIndex);
}

int ConvolutionPanel::generatedInUse() const
{
    if (usesSource (reverb::springSource()))
        return 1;
    if (usesSource (reverb::plateSource()))
        return 2;
    if (usesSource (reverb::roomSource()))
        return 3;
    return 0;
}

void ConvolutionPanel::refresh()
{
    if (const int shown = generatedInUse(); shown != generatedShown)
    {
        generatedShown = shown;
        for (auto* k : springKnobs)
            k->setVisible (shown == 1);
        for (auto* k : plateKnobs)
            k->setVisible (shown == 2);
        for (auto* k : roomKnobs)
            k->setVisible (shown == 3);
        for (auto* c : roomChoices)
            c->setVisible (shown == 3);
        resized();
    }
    if (! host.getInfoSerial || ! host.getInfo)
        return;
    const auto serial = host.getInfoSerial();
    if (serial == shownSerial)
        return;
    shownSerial = serial;
    const auto info = host.getInfo();
    decay = info.hasIr ? reverb::matchDecay (info.analysis) : reverb::DecayMatch {};
    matchButton.setEnabled (decay.valid());
    display.setInfo (info);
}

void ConvolutionPanel::matchReverb()
{
    if (! decay.valid())
        return;
    const OneUndoStep step (state);
    setParameter ("decay", (float) decay.decayS);
    for (const char* id : { "lowDecay", "highDecay" }) // the octaves hold the whole shape
        setParameter (id, 1.0f);
    for (int k = 0; k < (int) decay.scale.size(); ++k)
        setParameter (("decEq" + juce::String (k + 1).paddedLeft ('0', 2)).toRawUTF8(), (float) decay.scale[(std::size_t) k]);
    for (const char* id : { "decB1On", "decB2On", "slopes" }) // no band on top, one slope
        setParameter (id, 0.0f);
}

void ConvolutionPanel::setParameter (const char* id, float plainValue)
{
    if (auto* p = state.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (plainValue));
        p->endChangeGesture();
    }
}

void ConvolutionPanel::useSource (int sourceIndex)
{
    setParameter ("convSource", (float) sourceIndex);
    setParameter ("convMorph", 0.0f); // hear this one, not a morph that may hide it
    connectNode();
}

void ConvolutionPanel::connectNode()
{
    namespace params = reverb::params;
    constexpr int node = (int) reverb::Node::Convolution;
    if (auto* on = state.getRawParameterValue ("onConv"); on != nullptr && on->load() < 0.5f)
        setParameter ("onConv", 1.0f);
    auto used = [this] (int from, int to) {
        const int index = params::sendIndex (from, to);
        const auto* send = index >= 0 ? state.getRawParameterValue (juce::String (params::specs()[(std::size_t) index].id)) : nullptr;
        return send != nullptr && send->load() > 0.0f;
    };
    bool fed = used (reverb::kInputSource, node), heard = used (node, reverb::kWetOutput);
    for (int n = 0; n < reverb::kNumNodes; ++n)
    {
        fed = fed || (n != node && used (n, node));
        heard = heard || (n != node && used (node, n));
    }
    if (! fed)
        setParameter ("snd_in_conv", 100.0f);
    if (! heard)
        setParameter ("snd_conv_out", 100.0f);
}

void ConvolutionPanel::showBrowser()
{
    const auto folder = presets::PresetManager::getRootDirectory().getChildFile ("IRs");
    folder.createDirectory();
    auto browser = std::make_unique<IrBrowser> (
        folder,
        [safe = juce::Component::SafePointer<ConvolutionPanel> (this)] (const IrEntry& e) {
            if (safe == nullptr)
                return;
            const OneUndoStep step (safe->state);
            if (e.source > 0)
                safe->useSource (e.source);
            else
                safe->loadFile (e.file);
        });
    showCallOut (std::move (browser), browseButton);
}

void ConvolutionPanel::chooseFile()
{
    chooser = std::make_unique<juce::FileChooser> ("Load an impulse response", juce::File(), "*.wav;*.aif;*.aiff;*.flac");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [safe = juce::Component::SafePointer<ConvolutionPanel> (this)] (const juce::FileChooser& fc) {
                              if (safe == nullptr)
                                  return;
                              if (const auto file = fc.getResult(); file != juce::File())
                                  safe->loadFile (file);
                          });
}

bool ConvolutionPanel::canLoad (const juce::String& path)
{
    return juce::File::createFileWithoutCheckingPath (path).hasFileExtension ("wav;aif;aiff;flac");
}

void ConvolutionPanel::loadFile (const juce::File& file)
{
    const OneUndoStep step (state); // (the file is part of it)
    if (host.setUserFile)
        host.setUserFile (file);
    useSource (0);
}

void ConvolutionPanel::paint (juce::Graphics& g)
{
    drawPanel (g, getLocalBounds().toFloat());
    g.setColour (colours::convolution.withAlpha (0.8f));
    g.fillRect (getLocalBounds().toFloat().removeFromTop (2.0f).reduced (8.0f, 0.0f));
}

void ConvolutionPanel::resized()
{
    auto r = getLocalBounds().reduced (10, 8);
    auto left = r.removeFromLeft (230);
    source.setBounds (left.removeFromTop (44));
    left.removeFromTop (4);
    auto morphRow = left.removeFromTop (78);
    morph.setBounds (morphRow.removeFromRight (84));
    sourceB.setBounds (morphRow.withSizeKeepingCentre (morphRow.getWidth(), 44));
    left.removeFromTop (4);
    auto buttons = left.removeFromTop (26);
    const int third = (buttons.getWidth() - 8) / 3;
    loadButton.setBounds (buttons.removeFromLeft (third));
    buttons.removeFromLeft (4);
    browseButton.setBounds (buttons.removeFromLeft (third));
    buttons.removeFromLeft (4);
    captureButton.setBounds (buttons);
    left.removeFromTop (6);
    mode.setBounds (left.removeFromTop (26));
    left.removeFromTop (6);
    auto last = left.removeFromTop (44);
    reverse.setBounds (last.removeFromRight (92).withSizeKeepingCentre (92, 24));
    order.setBounds (last);
    left.removeFromTop (6);
    matchButton.setBounds (left.removeFromTop (24));

    r.removeFromLeft (10);
    auto right = r.removeFromRight (470);
    const int perRow = 5, rows = 2;
    const int cw = right.getWidth() / perRow, ch = right.getHeight() / rows;
    for (int i = 0; i < knobs.size(); ++i)
    {
        auto cell = juce::Rectangle<int> (right.getX() + (i % perRow) * cw, right.getY() + (i / perRow) * ch, cw, ch).reduced (3, 2);
        knobs[i]->setBounds (cell.withSizeKeepingCentre (juce::jmin (cell.getWidth(), 92), cell.getHeight()));
    }
    r.removeFromRight (8);
    if (generatedShown > 0)
    {
        // The controls of the generated source in use (spring, plate or room) under the IR display.
        auto row = r.removeFromBottom (juce::jmin (96, r.getHeight() / 2));
        if (generatedShown == 3)
        {
            auto materials = row.removeFromRight (190).withSizeKeepingCentre (190, juce::jmin (row.getHeight(), 90));
            const int h = materials.getHeight() / juce::jmax (1, roomChoices.size());
            for (auto* c : roomChoices)
                c->setBounds (materials.removeFromTop (h).reduced (0, 2));
        }
        const auto& items = generatedShown == 1 ? springKnobs : (generatedShown == 2 ? plateKnobs : roomKnobs);
        const int w = row.getWidth() / juce::jmax (1, items.size());
        for (auto* k : items)
            k->setBounds (row.removeFromLeft (w).withSizeKeepingCentre (juce::jmin (w - 4, 92), row.getHeight()));
    }
    display.setBounds (r);
}

} // namespace zygote::ui
