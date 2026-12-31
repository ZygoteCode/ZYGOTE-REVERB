#pragma once

#include "GUI/Controls.h"
#include "Plugin/ParameterLayout.h"
#include "Plugin/SpaceTaker.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <memory>

namespace zygote::ui
{
/** TAKE THE SPACE (v0.7, docs/SPACE.md): a recording is dropped, the plug-in finds the space on it and says what it found, the user
    chooses what to take. After APPLY the switches work at once; every change is one undo step. */
class SpacePanel final : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    SpacePanel (juce::AudioProcessorValueTreeState& state, reverb::plugin::SpaceTaker& taker, std::function<double()> tempo);
    ~SpacePanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    /** A file it can read (by its extension). */
    [[nodiscard]] static bool canLoad (const juce::String& path);
    void loadFile (const juce::File& file);
    bool isInterestedInFileDrag (const juce::StringArray& files) override { return files.size() == 1 && canLoad (files[0]); }
    void fileDragEnter (const juce::StringArray&, int, int) override { setDropping (true); }
    void fileDragExit (const juce::StringArray&) override { setDropping (false); }
    void filesDropped (const juce::StringArray& files, int, int) override;

    /** Pulls the state of the analysis now (tools and tests). */
    void refresh();
    void apply();

private:
    /** Space, tail, tone, width, level, delay, modulation. */
    static constexpr int kParts = 7;
    struct Row
    {
        juce::ToggleButton button;
        juce::String detail, unticked; // what it says, and what it says switched off (empty: the same)
        juce::Colour colour;
        juce::Rectangle<int> area;
        bool there = false;
    };

    void timerCallback() override { refresh(); }
    void setDropping (bool now);
    void chooseFile();
    void describe();
    void drawCurves (juce::Graphics& g, juce::Rectangle<float> area) const;
    [[nodiscard]] bool& chosen (int part) const;
    [[nodiscard]] std::vector<float> valuesNow() const;

    juce::AudioProcessorValueTreeState& state;
    reverb::plugin::SpaceTaker& taker;
    reverb::plugin::ParameterReader reader;
    std::function<double()> tempo;
    juce::TextButton browseButton { "BROWSE..." }, stopButton { "STOP" }, applyButton { "APPLY" };
    juce::ToggleButton neuralButton { "NEURAL" };
    std::array<Row, (std::size_t) kParts> rows;
    std::shared_ptr<const reverb::plugin::TakenSpace> taken;
    std::uint64_t seen = ~std::uint64_t {};
    bool dropping = false, busy = false, inForce = false;
    juce::Rectangle<int> dropArea, listArea, resultArea;
    std::unique_ptr<juce::FileChooser> chooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SpacePanel)
};
} // namespace zygote::ui
