#pragma once

#include "GUI/Controls.h"
#include "GUI/IrDisplay.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <functional>

namespace zygote::ui
{
/** What the CONV panel needs from the plug-in (kept as callbacks so the GUI code does not depend
    on the processor). */
struct ConvolutionPanelHost
{
    std::function<IrInfo()> getInfo;
    std::function<std::uint64_t()> getInfoSerial;
    std::function<void (const juce::File&)> setUserFile;
    /** Starts a capture of the current reverb; calls `done (file)` on the message thread, with no file if
        it failed. */
    std::function<void (std::function<void (const juce::File&)> done)> capture;
};

/** CONVOLUTION panel: IR source (built-in synthetic IRs or the user's file), file loading,
    capture of the current algorithmic reverb into a true-stereo IR, mode (convolution / hybrid),
    the IR display with its analysis, and the node's controls. */
class ConvolutionPanel final : public juce::Component, private juce::Timer
{
public:
    ConvolutionPanel (juce::AudioProcessorValueTreeState& state, ConvolutionPanelHost host);
    ~ConvolutionPanel() override;

    void resized() override;
    void paint (juce::Graphics&) override;
    /** A file the convolution node can read (by its extension). */
    [[nodiscard]] static bool canLoad (const juce::String& path);
    /** Uses this file as the impulse response, as LOAD... does. */
    void loadFile (const juce::File& file);
    /** Pulls the IR information now (tools and tests). */
    void refresh();

private:
    void timerCallback() override { refresh(); }
    void chooseFile();
    void useSource (int sourceIndex);
    /** Switches the node on; if nothing feeds it or it feeds nothing, connects it to the input or the output. */
    void connectNode();
    void setParameter (const char* id, float plainValue);
    [[nodiscard]] bool usesSource (int sourceIndex) const;
    /** v0.5: 0 none, 1 spring, 2 plate, 3 room designer: the controls of the generated source in use. */
    [[nodiscard]] int generatedInUse() const;

    juce::AudioProcessorValueTreeState& state;
    ConvolutionPanelHost host;
    ChoiceBox source, sourceB, order;
    Knob morph;
    SegmentedSelector mode;
    Toggle reverse;
    juce::TextButton loadButton { "LOAD..." }, captureButton { "CAPTURE" }, browseButton { "BROWSE" }; // v0.5 browser
    juce::TextButton matchButton { "MATCH REVERB TO IR" };
    void showBrowser();
    void matchReverb();
    IrDisplay display;
    juce::OwnedArray<Knob> knobs, springKnobs, plateKnobs, roomKnobs;
    juce::OwnedArray<ChoiceBox> roomChoices;
    int generatedShown = 0;
    std::unique_ptr<juce::FileChooser> chooser;
    std::uint64_t shownSerial = ~std::uint64_t {};
    reverb::DecayMatch decay; // of the IR shown
};

} // namespace zygote::ui
