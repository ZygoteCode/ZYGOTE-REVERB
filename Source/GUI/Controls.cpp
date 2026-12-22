#include "GUI/Controls.h"

namespace zygote::ui
{
Knob::Knob (juce::AudioProcessorValueTreeState& state, const char* parameterId, const juce::String& name,
            juce::Colour accent, const juce::String& tooltip)
{
    label.setText (name.toUpperCase(), juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (label);

    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 18);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
    slider.setTooltip (tooltip);
    slider.setTitle (name);
    slider.setDescription (tooltip);
    slider.setWantsKeyboardFocus (true);
    slider.setMouseDragSensitivity (220);
    slider.setVelocityModeParameters (0.8, 1, 0.05, true, juce::ModifierKeys::shiftModifier);
    addAndMakeVisible (slider);

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, parameterId, slider);
    if (auto* p = state.getParameter (parameterId))
        slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
}

void Knob::resized()
{
    auto r = getLocalBounds();
    label.setBounds (r.removeFromTop (juce::jlimit (14, 20, r.getHeight() / 7)));
    slider.setBounds (r);
}

//==================================================================================================
Toggle::Toggle (juce::AudioProcessorValueTreeState& state, const char* parameterId, const juce::String& text,
                const juce::String& tooltip)
{
    button.setButtonText (text);
    button.setTooltip (tooltip);
    button.setTitle (text);
    button.setDescription (tooltip);
    addAndMakeVisible (button);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, parameterId, button);
}

//==================================================================================================
SegmentedSelector::SegmentedSelector (juce::AudioProcessorValueTreeState& state, const char* parameterId,
                                      const juce::String& title, std::function<juce::String (int, const juce::String&)> tooltipFor)
{
    parameter = state.getParameter (parameterId);
    jassert (parameter != nullptr);
    setTitle (title);

    const auto names = dynamic_cast<juce::AudioParameterChoice*> (parameter)->choices;
    for (int i = 0; i < names.size(); ++i)
    {
        auto* b = buttons.add (new juce::TextButton (names[i].toUpperCase()));
        b->setClickingTogglesState (false);
        b->setTooltip (tooltipFor ? tooltipFor (i, names[i]) : names[i]);
        b->setTitle (names[i]);
        b->setWantsKeyboardFocus (true);
        b->onClick = [this, i] { attachment->setValueAsCompleteGesture ((float) i); };
        addAndMakeVisible (b);
    }

    attachment = std::make_unique<juce::ParameterAttachment> (*parameter, [this] (float v) { refresh (juce::roundToInt (v)); });
    attachment->sendInitialUpdate();
}

void SegmentedSelector::refresh (int index)
{
    for (int i = 0; i < buttons.size(); ++i)
        buttons[i]->setToggleState (i == index, juce::dontSendNotification);
}

void SegmentedSelector::resized()
{
    auto r = getLocalBounds();
    const int n = buttons.size();
    const int gap = 6;
    const int w = (r.getWidth() - gap * (n - 1)) / juce::jmax (1, n);
    for (int i = 0; i < n; ++i)
        buttons[i]->setBounds (r.getX() + i * (w + gap), r.getY(), i == n - 1 ? r.getRight() - (r.getX() + i * (w + gap)) : w, r.getHeight());
}

//==================================================================================================
ChoiceBox::ChoiceBox (juce::AudioProcessorValueTreeState& state, const char* parameterId, const juce::String& name,
                      const juce::String& tooltip)
{
    label.setText (name.toUpperCase(), juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (label);
    if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter (parameterId)))
        box.addItemList (p->choices, 1);
    box.setTooltip (tooltip);
    box.setTitle (name);
    addAndMakeVisible (box);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (state, parameterId, box);
}

void ChoiceBox::setLabelWidth (int width)
{
    labelWidth = width;
    label.setJustificationType (width > 0 ? juce::Justification::centredRight : juce::Justification::centred);
    resized();
}

void ChoiceBox::resized()
{
    auto r = getLocalBounds();
    if (labelWidth > 0)
    {
        label.setBounds (r.removeFromLeft (labelWidth));
        box.setBounds (r.withSizeKeepingCentre (r.getWidth(), juce::jmin (r.getHeight(), 26)));
        return;
    }
    label.setBounds (r.removeFromTop (juce::jlimit (14, 20, r.getHeight() / 3)));
    box.setBounds (r.withSizeKeepingCentre (r.getWidth(), juce::jmin (r.getHeight(), 26)));
}

//==================================================================================================
void showCallOut (std::unique_ptr<juce::Component> content, juce::Component& anchor)
{
    auto* editor = anchor.findParentComponentOfClass<juce::AudioProcessorEditor>();
    if (editor == nullptr)
        return;
    auto* child = &anchor;
    while (child->getParentComponent() != editor)
        child = child->getParentComponent();
    // The editor's children are laid out at its base size and scaled by one transform; so is the call-out.
    const auto scaling = child->getTransform();
    const auto area = child->getLocalArea (&anchor, anchor.getLocalBounds()) + child->getPosition();
    auto& box = juce::CallOutBox::launchAsynchronously (std::move (content), area, editor);
    box.setTransform (scaling);
    box.updatePosition (area, editor->getLocalBounds().toFloat().transformedBy (scaling.inverted()).toNearestInt());
}

} // namespace zygote::ui
