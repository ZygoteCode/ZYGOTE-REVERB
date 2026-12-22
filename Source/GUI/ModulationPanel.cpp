#include "GUI/ModulationPanel.h"

#include "GUI/Panels.h"

#include <map>

namespace zygote::ui
{
namespace
{
    const char* const kLfoShape[2] = { "lfo1Shape", "lfo2Shape" };
    const char* const kLfoRate[2] = { "lfo1Rate", "lfo2Rate" };
    const char* const kLfoSync[2] = { "lfo1Sync", "lfo2Sync" };
    const char* const kLfoDiv[2] = { "lfo1Div", "lfo2Div" };
    const char* const kSourceNames[3] = { "LFO 1", "LFO 2", "ENV" };
} // namespace

ModulationPanel::ModulationPanel (juce::AudioProcessorValueTreeState& s, std::function<float (int)> slotFn, std::function<float (int)> sourceFn)
    : state (s), slotValue (std::move (slotFn)), sourceValue (std::move (sourceFn))
{
    for (int k = 0; k < 2; ++k)
    {
        shape[k] = std::make_unique<ChoiceBox> (state, kLfoShape[k], "Shape", parameterTooltip (kLfoShape[k], "LFO Shape"));
        rate[k] = std::make_unique<Knob> (state, kLfoRate[k], "Rate", colours::chorus, parameterTooltip (kLfoRate[k], "LFO Rate"));
        sync[k] = std::make_unique<Toggle> (state, kLfoSync[k], "SYNC", parameterTooltip (kLfoSync[k], "LFO Sync"));
        note[k] = std::make_unique<ChoiceBox> (state, kLfoDiv[k], "Note", parameterTooltip (kLfoDiv[k], "LFO Note"));
        for (juce::Component* c : std::initializer_list<juce::Component*> { shape[k].get(), rate[k].get(), sync[k].get(), note[k].get() })
            addAndMakeVisible (c);
    }
    attack = std::make_unique<Knob> (state, "envAttack", "Attack", colours::chorus, parameterTooltip ("envAttack", "Envelope Attack"));
    release = std::make_unique<Knob> (state, "envRelease", "Release", colours::chorus, parameterTooltip ("envRelease", "Envelope Release"));
    addAndMakeVisible (*attack);
    addAndMakeVisible (*release);

    for (int i = 0; i < reverb::params::kModSlots; ++i)
    {
        auto& sl = slots[(std::size_t) i];
        const auto& table = reverb::params::specs();
        const auto& srcSpec = table[(std::size_t) reverb::params::modSourceIndex (i)];
        for (std::size_t c = 0; c < srcSpec.choices.size(); ++c)
            sl.source.addItem (juce::String (srcSpec.choices[c]), (int) c + 1);
        sl.source.setTooltip ("Source of slot " + juce::String (i + 1) + ": an LFO (bipolar) or the input envelope (0 at -60 dBFS, 1 at 0 dBFS).");
        sl.sourceAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (state, juce::String (srcSpec.id), sl.source);
        sl.source.setParameterMenu (state, juce::String (srcSpec.id));
        sl.amount.setParameterMenu (state, juce::String (table[(std::size_t) reverb::params::modAmountIndex (i)].id));
        sl.target.setTooltip ("Control this slot moves: any continuous control, by panel, and the sends. Not those an impulse response is built from.");
        sl.target.onClick = [this, i] { chooseTarget (i); };
        sl.amount.setSliderStyle (juce::Slider::LinearHorizontal);
        sl.amount.setTextBoxStyle (juce::Slider::TextBoxRight, false, 52, 18);
        sl.amount.setTooltip ("How far the source moves the target along its range (100 % = the whole range).");
        sl.amount.setDoubleClickReturnValue (true, 0.0);
        sl.amountAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            state, juce::String (table[(std::size_t) reverb::params::modAmountIndex (i)].id), sl.amount);
        addAndMakeVisible (sl.source);
        addAndMakeVisible (sl.target);
        addAndMakeVisible (sl.amount);
    }
    timerCallback(); // names at once (the timer only refreshes them)
    startTimerHz (30);
}

ModulationPanel::~ModulationPanel()
{
    stopTimer();
}

juce::String ModulationPanel::targetName (int slot) const
{
    const auto& table = reverb::params::specs();
    const auto* raw = state.getRawParameterValue (juce::String (table[(std::size_t) reverb::params::modTargetIndex (slot)].id));
    const int index = raw != nullptr ? juce::roundToInt (raw->load()) : 0;
    const auto& targets = reverb::params::modulationTargets();
    if (index < 0 || index >= (int) targets.size())
        return "(none)";
    const auto& s = table[(std::size_t) targets[(std::size_t) index]];
    return juce::String (s.group) + ": " + juce::String (s.name);
}

void ModulationPanel::chooseTarget (int slot)
{
    // One submenu per panel, in the order of the parameter table.
    const auto& table = reverb::params::specs();
    const auto& targets = reverb::params::modulationTargets();
    juce::StringArray order;
    std::map<juce::String, juce::PopupMenu> groups;
    for (int t = 0; t < (int) targets.size(); ++t)
    {
        const auto& s = table[(std::size_t) targets[(std::size_t) t]];
        juce::String group (s.group), name (s.name);
        if (group == "EQ" || group == "GEQ")
        {
            // "Output EQ B1 Gain" -> menu "Output EQ", item "B1 Gain"
            const auto marker = group == "EQ" ? juce::String (" EQ ") : juce::String (" GEQ ");
            group = name.upToFirstOccurrenceOf (marker, true, false).trim();
            name = name.fromFirstOccurrenceOf (marker, false, false);
        }
        else if (group == "Routing")
        {
            // "Send Input > Tail" -> menu "Sends from Input", item "to Tail"
            group = "Sends from " + name.fromFirstOccurrenceOf ("Send ", false, false).upToFirstOccurrenceOf (" > ", false, false);
            name = "to " + name.fromFirstOccurrenceOf (" > ", false, false);
        }
        if (! groups.count (group))
            order.add (group);
        groups[group].addItem (t + 1, name);
    }
    juce::PopupMenu menu;
    for (const auto& g : order)
        menu.addSubMenu (g, groups[g]);
    auto* button = &slots[(std::size_t) slot].target;
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (button), [safe = juce::Component::SafePointer<ModulationPanel> (this), slot] (int chosen) {
        if (safe == nullptr || chosen <= 0)
            return;
        if (auto* p = safe->state.getParameter (juce::String (reverb::params::specs()[(std::size_t) reverb::params::modTargetIndex (slot)].id)))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 ((float) (chosen - 1)));
            p->endChangeGesture();
        }
    });
}

void ModulationPanel::timerCallback()
{
    for (int i = 0; i < reverb::params::kModSlots; ++i)
    {
        auto& sl = slots[(std::size_t) i];
        const auto name = targetName (i);
        if (sl.target.getButtonText() != name)
            sl.target.setButtonText (name);
        sl.shown = slotValue ? slotValue (i) : 0.0f;
        const float alpha = sl.source.getSelectedItemIndex() > 0 ? 1.0f : 0.4f; // a slot without a source does nothing
        sl.target.setAlpha (alpha);
        sl.amount.setAlpha (alpha);
    }
    for (int k = 0; k < 3; ++k)
        sources[(std::size_t) k] = sourceValue ? sourceValue (k) : 0.0f;
    repaint();
}

void ModulationPanel::paint (juce::Graphics& g)
{
    drawPanel (g, getLocalBounds().toFloat());
    g.setColour (colours::chorus.withAlpha (0.8f));
    g.fillRect (getLocalBounds().toFloat().removeFromTop (2.0f).reduced (8.0f, 0.0f));
    g.setFont (font (12.0f, true));
    g.setColour (colours::chorus);
    const int w = sourceArea.getWidth() / 3;
    for (int k = 0; k < 3; ++k)
        g.drawText (k < 2 ? juce::String ("LFO ") + juce::String (k + 1) : juce::String ("INPUT ENVELOPE"),
                    juce::Rectangle<int> (sourceArea.getX() + k * w, sourceArea.getY(), w, 16), juce::Justification::centredLeft);
    g.drawText ("MODULATION SLOTS:  SOURCE  /  TARGET  /  AMOUNT", slotArea.withHeight (16), juce::Justification::centredLeft);
    g.setColour (colours::panelEdge);
    g.drawVerticalLine (slotArea.getX() - 10, (float) slotArea.getY(), (float) slotArea.getBottom());
    // Live values: the sources and what each slot adds now.
    auto drawBar = [&g] (juce::Rectangle<int> r, float v, bool bipolar) {
        auto b = r.toFloat();
        g.setColour (colours::panel);
        g.fillRoundedRectangle (b, 2.0f);
        const float zero = bipolar ? b.getCentreX() : b.getX(), x = bipolar ? b.getCentreX() + 0.5f * b.getWidth() * v : b.getX() + b.getWidth() * v;
        g.setColour (colours::chorus);
        g.fillRect (juce::Rectangle<float>::leftTopRightBottom (std::min (zero, x), b.getY(), std::max (zero, x), b.getBottom()));
    };
    for (int k = 0; k < 3; ++k)
    {
        g.setFont (font (9.5f, true));
        g.setColour (colours::textMuted);
        g.drawText (kSourceNames[k], sourceBars[k].withWidth (40), juce::Justification::centredLeft);
        drawBar (sourceBars[k].withTrimmedLeft (44), sources[(std::size_t) k], k < 2);
    }
    for (const auto& sl : slots)
        drawBar (sl.bar, sl.shown, true);
}

void ModulationPanel::resized()
{
    auto r = getLocalBounds().reduced (10, 8);
    sourceArea = r.removeFromLeft (r.getWidth() * 9 / 20);
    r.removeFromLeft (20);
    slotArea = r;

    auto src = sourceArea.withTrimmedTop (18);
    auto barsRow = src.removeFromBottom (16);
    const int w = src.getWidth() / 3;
    for (int k = 0; k < 3; ++k)
        sourceBars[k] = juce::Rectangle<int> (barsRow.getX() + k * w, barsRow.getY(), w - 12, 12);
    for (int k = 0; k < 2; ++k)
    {
        auto col = juce::Rectangle<int> (src.getX() + k * w, src.getY(), w - 8, src.getHeight());
        auto top = col.removeFromTop (col.getHeight() / 2);
        const int half = top.getWidth() / 2;
        shape[k]->setBounds (top.removeFromLeft (half).withSizeKeepingCentre (half - 4, 48));
        rate[k]->setBounds (top);
        sync[k]->setBounds (col.removeFromLeft (col.getWidth() / 2).withSizeKeepingCentre (70, 26));
        note[k]->setBounds (col.withSizeKeepingCentre (col.getWidth() - 4, 48));
    }
    auto env = juce::Rectangle<int> (src.getX() + 2 * w, src.getY(), w - 8, src.getHeight() / 2);
    attack->setBounds (env.removeFromLeft (env.getWidth() / 2));
    release->setBounds (env);

    auto rows = slotArea.withTrimmedTop (22);
    const int rowH = rows.getHeight() / reverb::params::kModSlots;
    for (auto& sl : slots)
    {
        auto row = rows.removeFromTop (rowH).reduced (0, 4);
        sl.source.setBounds (row.removeFromLeft (110));
        row.removeFromLeft (6);
        sl.target.setBounds (row.removeFromLeft (220));
        row.removeFromLeft (6);
        sl.bar = row.removeFromRight (60).withSizeKeepingCentre (60, 10);
        row.removeFromRight (6);
        sl.amount.setBounds (row);
    }
}

} // namespace zygote::ui
