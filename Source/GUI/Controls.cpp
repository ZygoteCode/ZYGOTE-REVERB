#include "GUI/Controls.h"

#include "DSP/Engine/ParameterSpecs.h"

namespace zygote::ui
{
namespace
{
    void set (juce::RangedAudioParameter* p, float plain)
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (plain));
        p->endChangeGesture();
    }

    constexpr float kNewModulationPercent = 25.0f;
} // namespace

void showParameterMenu (juce::AudioProcessorValueTreeState& state, const juce::String& id, juce::Component& anchor)
{
    namespace params = reverb::params;
    auto* parameter = state.getParameter (id);
    if (parameter == nullptr)
        return;
    const auto& table = params::specs();
    const auto& targets = params::modulationTargets();
    const auto found = std::find_if (targets.begin(), targets.end(), [&] (int t) { return juce::String (table[(std::size_t) t].id) == id; });

    juce::PopupMenu menu;
    menu.addSectionHeader (parameter->getName (64));
    const float standard = parameter->getDefaultValue();
    menu.addItem ("Reset to " + parameter->getText (standard, 32) + (parameter->getLabel().isNotEmpty() ? " " + parameter->getLabel() : juce::String()),
                  parameter->getValue() != standard, false, [parameter, standard] { set (parameter, parameter->convertFrom0to1 (standard)); });

    if (found != targets.end())
    {
        const auto target = (float) (found - targets.begin());
        auto slotParameter = [&] (int index) { return state.getParameter (juce::String (table[(std::size_t) index].id)); };
        auto plain = [] (const juce::RangedAudioParameter* p) { return p->convertFrom0to1 (p->getValue()); };
        const auto& sources = table[(std::size_t) params::modSourceIndex (0)].choices; // Off, LFO 1, LFO 2, Envelope
        int free = -1;
        std::vector<int> used;
        for (int slot = params::kModSlots; --slot >= 0;)
        {
            const int source = juce::roundToInt (plain (slotParameter (params::modSourceIndex (slot))));
            if (source == 0)
                free = slot;
            else if (juce::roundToInt (plain (slotParameter (params::modTargetIndex (slot)))) == (int) target)
                used.insert (used.begin(), slot);
        }
        menu.addSeparator();
        for (int slot : used)
        {
            auto* source = slotParameter (params::modSourceIndex (slot));
            menu.addItem ("Stop " + juce::String (sources[(std::size_t) juce::roundToInt (plain (source))]) + " ("
                              + juce::String (juce::roundToInt (plain (slotParameter (params::modAmountIndex (slot))))) + " %, slot " + juce::String (slot + 1) + ")",
                          [source] { set (source, 0.0f); });
        }
        juce::PopupMenu modulate;
        for (int s = 1; s < (int) sources.size() && free >= 0; ++s)
            modulate.addItem (juce::String (sources[(std::size_t) s]),
                              [&state, s, target, source = slotParameter (params::modSourceIndex (free)), destination = slotParameter (params::modTargetIndex (free)),
                               amount = slotParameter (params::modAmountIndex (free))] {
                                  const OneUndoStep step (state);
                                  set (destination, target);
                                  set (amount, kNewModulationPercent);
                                  set (source, (float) s);
                              });
        menu.addSubMenu (free >= 0 ? "Modulate with" : "Modulate (all slots of the MOD panel are in use)", modulate, free >= 0);
    }

    if (auto* editor = anchor.findParentComponentOfClass<juce::AudioProcessorEditor>())
        if (const auto* context = editor->getHostContext())
            if (const auto host = context->getContextMenuForParameter (parameter))
                if (const auto entries = host->getEquivalentPopupMenu(); entries.getNumItems() > 0)
                {
                    menu.addSeparator();
                    menu.addSubMenu ("Host", entries);
                }
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (anchor).withMousePosition());
}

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
    slider.setParameterMenu (state, parameterId);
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
    button.setParameterMenu (state, parameterId);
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
    box.setParameterMenu (state, parameterId);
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
