#pragma once

#include "GUI/Theme.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <functional>

namespace zygote::ui
{
/** Rotary control bound to a parameter: name label, value read-out, tooltip, keyboard focus,
    double-click to reset to the parameter's default. */
class Knob final : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState& state, const char* parameterId, const juce::String& name,
          juce::Colour accent, const juce::String& tooltip);

    void resized() override;

    juce::Slider slider;

private:
    juce::Label label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

/** Toggle bound to a boolean parameter. */
class Toggle final : public juce::Component
{
public:
    Toggle (juce::AudioProcessorValueTreeState& state, const char* parameterId, const juce::String& text,
            const juce::String& tooltip);
    void resized() override { button.setBounds (getLocalBounds()); }

    juce::ToggleButton button;

private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
};

/** Segmented selector bound to a choice parameter (one button per choice). */
class SegmentedSelector final : public juce::Component
{
public:
    SegmentedSelector (juce::AudioProcessorValueTreeState& state, const char* parameterId, const juce::String& title,
                       std::function<juce::String (int, const juce::String&)> tooltipFor = {});
    void resized() override;

private:
    void refresh (int index);

    juce::RangedAudioParameter* parameter = nullptr;
    std::unique_ptr<juce::ParameterAttachment> attachment;
    juce::OwnedArray<juce::TextButton> buttons;
};

/** Combo box bound to a choice parameter. */
class ChoiceBox final : public juce::Component
{
public:
    ChoiceBox (juce::AudioProcessorValueTreeState& state, const char* parameterId, const juce::String& name,
               const juce::String& tooltip);
    void resized() override;

    /** The label on the left, this many pixels wide, instead of above the box (0). */
    void setLabelWidth (int width);

    juce::ComboBox box;

private:
    juce::Label label;
    int labelWidth = 0;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
};

/** Shows `content` in a call-out pointing at `anchor`, inside the editor: it takes the editor's look and
    scale and goes away with it (as a window of its own it could outlive the editor its callbacks use). */
void showCallOut (std::unique_ptr<juce::Component> content, juce::Component& anchor);

} // namespace zygote::ui
