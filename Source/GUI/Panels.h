#pragma once

#include "GUI/Controls.h"
#include "GUI/RoutingGraphEditor.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace zygote::ui
{
/** Module panel generated from the parameter table: every parameter of one UI group becomes a
    knob (float/int), a toggle (bool) or a combo box (choice), laid out in up to two rows.
    Parameters shown elsewhere (header, output column) are excluded by ID. */
class ModulePanel final : public juce::Component
{
public:
    ModulePanel (juce::AudioProcessorValueTreeState& state, const juce::String& group, juce::Colour accent,
                 const juce::StringArray& excludedIds = {});
    void resized() override;
    void paint (juce::Graphics&) override;

private:
    juce::OwnedArray<juce::Component> controls;
    juce::Colour accent;
};

/** ZUEIM routing editor: a send matrix (rows = sources, columns = destinations), node switches,
    routing presets and the Cycle Guard switch. */
class RoutingPanel final : public juce::Component
{
public:
    explicit RoutingPanel (juce::AudioProcessorValueTreeState& state);
    void resized() override;
    void paint (juce::Graphics&) override;

private:
    void applyPreset (int index);
    void showGraph (bool graph);

    juce::AudioProcessorValueTreeState& state;
    std::unique_ptr<RoutingGraphEditor> graphEditor; // v0.5
    juce::TextButton matrixView { "MATRIX" }, graphView { "GRAPH" };
    bool graphShown = false;
    struct Cell
    {
        int source, destination;
        std::unique_ptr<ParameterSlider> slider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };
    std::vector<Cell> cells;
    juce::OwnedArray<Toggle> switches;
    std::unique_ptr<Toggle> guard;
    juce::ComboBox presetBox;
    juce::Rectangle<int> matrixArea;
};

/** Short help texts for tooltips (parameter ID -> description). */
juce::String parameterTooltip (const juce::String& id, const juce::String& fallbackName);

} // namespace zygote::ui
