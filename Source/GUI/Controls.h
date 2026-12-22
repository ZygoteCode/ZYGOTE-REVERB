#pragma once

#include "GUI/Theme.h"
#include "Plugin/EditHistory.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <functional>
#include <utility>

namespace zygote::ui
{
/** While it exists, everything the user's action changes is one undo step (a routing preset, a drawn decay...). */
class OneUndoStep
{
public:
    explicit OneUndoStep (juce::AudioProcessorValueTreeState& state) : action (historyOf (state)) {}

private:
    static reverb::plugin::EditHistory* historyOf (juce::AudioProcessorValueTreeState& state)
    {
        auto* owner = dynamic_cast<reverb::plugin::HasEditHistory*> (&state.processor);
        return owner != nullptr ? &owner->getEditHistory() : nullptr;
    }
    reverb::plugin::EditHistory::ScopedAction action;
};

/** The right-click menu of a control: back to its default, modulation (a free slot of the matrix takes the
    control as its target, the slots that already move it can be switched off) and whatever the host offers
    for the parameter (automation, MIDI learn...). */
void showParameterMenu (juce::AudioProcessorValueTreeState& state, const juce::String& parameterId, juce::Component& anchor);

/** A slider, toggle or combo box whose right button opens that menu instead of moving the control. */
template <typename Base>
class WithParameterMenu : public Base
{
public:
    using Base::Base;

    void setParameterMenu (juce::AudioProcessorValueTreeState& s, const juce::String& parameterId)
    {
        state = &s;
        id = parameterId;
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if ((ignoring = state != nullptr && e.mods.isPopupMenu()))
            showParameterMenu (*state, id, *this);
        else
            Base::mouseDown (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! ignoring)
            Base::mouseDrag (e);
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! std::exchange (ignoring, false))
            Base::mouseUp (e);
    }

private:
    juce::AudioProcessorValueTreeState* state = nullptr;
    juce::String id;
    bool ignoring = false;
};
using ParameterSlider = WithParameterMenu<juce::Slider>;
using ParameterToggle = WithParameterMenu<juce::ToggleButton>;
using ParameterCombo = WithParameterMenu<juce::ComboBox>;
using ParameterButton = WithParameterMenu<juce::TextButton>;

/** Rotary control bound to a parameter: name label, value read-out, tooltip, keyboard focus,
    double-click to reset to the parameter's default, right-click for its menu. */
class Knob final : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState& state, const char* parameterId, const juce::String& name,
          juce::Colour accent, const juce::String& tooltip);

    void resized() override;

    ParameterSlider slider;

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

    ParameterToggle button;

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
    juce::OwnedArray<ParameterButton> buttons;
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

    ParameterCombo box;

private:
    juce::Label label;
    int labelWidth = 0;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
};

/** Shows `content` in a call-out pointing at `anchor`, inside the editor: it takes the editor's look and
    scale and goes away with it (as a window of its own it could outlive the editor its callbacks use). */
void showCallOut (std::unique_ptr<juce::Component> content, juce::Component& anchor);

} // namespace zygote::ui
