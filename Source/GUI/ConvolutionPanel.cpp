#include "GUI/ConvolutionPanel.h"

#include "DSP/Engine/ParameterSpecs.h"
#include "GUI/Panels.h"
#include "GUI/Theme.h"

namespace zygote::ui
{
namespace
{
    const char* const kKnobIds[] = { "convLevel", "convPreDelay", "convStart",   "convLength",    "convWidth",
                                     "convLowCut", "convHighCut", "convSplit",   "convTailDecay", "convTailLevel" };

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
      order (s, "convOrder", "4-Channel Order", parameterTooltip ("convOrder", "4-Channel Order")),
      mode (s, "convMode", "Convolution Mode", modeTooltip),
      reverse (s, "convReverse", "REVERSE", parameterTooltip ("convReverse", "Reverse"))
{
    for (auto* c : std::initializer_list<juce::Component*> { &source, &order, &mode, &reverse, &loadButton, &captureButton, &display })
        addAndMakeVisible (c);
    for (const char* id : kKnobIds)
        addAndMakeVisible (knobs.add (new Knob (s, id, specName (id), colours::convolution, parameterTooltip (id, specName (id)))));

    loadButton.setTooltip ("Loads a WAV / AIFF / FLAC impulse response (1 channel: mono, 2: stereo, 4: true stereo; up to 10 s). "
                           "Switches the convolution node on and, if it has no routes, connects input > CONV > output.");
    captureButton.setTooltip ("Renders the current algorithmic reverb (every node except CONV, wet only) into a 4-channel true-stereo "
                              "IR file in Documents/ZYGOTE REVERB/IR Captures and loads it as the user IR.");
    loadButton.onClick = [this] { chooseFile(); };
    captureButton.onClick = [this] {
        if (! host.capture)
            return;
        captureButton.setEnabled (false);
        host.capture ([safe = juce::Component::SafePointer<ConvolutionPanel> (this)] (bool ok, const juce::String&) {
            if (safe == nullptr)
                return;
            safe->captureButton.setEnabled (true);
            if (ok)
            {
                safe->setParameter ("convOrder", 0.0f); // captures are written LL, LR, RL, RR
                safe->useUserFile();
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

void ConvolutionPanel::refresh()
{
    if (! host.getInfoSerial || ! host.getInfo)
        return;
    const auto serial = host.getInfoSerial();
    if (serial == shownSerial)
        return;
    shownSerial = serial;
    display.setInfo (host.getInfo());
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

void ConvolutionPanel::useUserFile()
{
    setParameter ("convSource", 0.0f);
    if (auto* on = state.getRawParameterValue ("onConv"); on != nullptr && on->load() < 0.5f)
    {
        setParameter ("onConv", 1.0f);
        const auto* in = state.getRawParameterValue ("snd_in_conv");
        const auto* out = state.getRawParameterValue ("snd_conv_out");
        if (in != nullptr && out != nullptr && in->load() <= 0.0f && out->load() <= 0.0f)
        {
            setParameter ("snd_in_conv", 100.0f);
            setParameter ("snd_conv_out", 100.0f);
        }
    }
}

void ConvolutionPanel::chooseFile()
{
    chooser = std::make_unique<juce::FileChooser> ("Load an impulse response", juce::File(), "*.wav;*.aif;*.aiff;*.flac");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [safe = juce::Component::SafePointer<ConvolutionPanel> (this)] (const juce::FileChooser& fc) {
                              if (safe == nullptr)
                                  return;
                              const auto file = fc.getResult();
                              if (file == juce::File())
                                  return;
                              if (safe->host.setUserFile)
                                  safe->host.setUserFile (file);
                              safe->useUserFile();
                          });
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
    source.setBounds (left.removeFromTop (46));
    left.removeFromTop (6);
    auto buttons = left.removeFromTop (28);
    loadButton.setBounds (buttons.removeFromLeft (buttons.getWidth() / 2 - 3));
    buttons.removeFromLeft (6);
    captureButton.setBounds (buttons);
    left.removeFromTop (10);
    mode.setBounds (left.removeFromTop (28));
    left.removeFromTop (8);
    order.setBounds (left.removeFromTop (46));
    left.removeFromTop (6);
    reverse.setBounds (left.removeFromTop (24));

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
    display.setBounds (r);
}

} // namespace zygote::ui
