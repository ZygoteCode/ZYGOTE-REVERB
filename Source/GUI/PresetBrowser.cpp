#include "GUI/PresetBrowser.h"

namespace zygote::ui
{
namespace
{
    constexpr int kShownTags = 18;
}

PresetBrowser::PresetBrowser (presets::PresetManager& m, std::function<void (int)> load) : manager (m), onLoad (std::move (load))
{
    manager.refresh();
    query.setTextToShowWhenEmpty ("Search presets: name, use, tags (e.g. vocal plate short)", colours::textMuted);
    query.setFont (font (13.0f));
    query.onTextChange = [this] { update(); };
    query.onReturnKey = [this] {
        if (! matches.empty())
            returnKeyPressed (0);
    };
    addAndMakeVisible (query);
    const auto tags = manager.allTags();
    for (int i = 0; i < juce::jmin (kShownTags, tags.size()); ++i)
    {
        auto* b = tagButtons.add (new juce::TextButton (tags[i]));
        b->setClickingTogglesState (true);
        b->setTooltip ("Show only presets tagged \"" + tags[i] + "\" (click again to remove)");
        b->onClick = [this, b] {
            if (b->getToggleState())
                selectedTags.addIfNotAlreadyThere (b->getButtonText());
            else
                selectedTags.removeString (b->getButtonText());
            update();
        };
        addAndMakeVisible (b);
    }
    list.setModel (this);
    list.setRowHeight (34);
    list.setColour (juce::ListBox::backgroundColourId, colours::panel);
    addAndMakeVisible (list);
    count.setFont (font (11.0f));
    count.setColour (juce::Label::textColourId, colours::textMuted);
    addAndMakeVisible (count);
    setSize (560, 460);
    update();
}

void PresetBrowser::update()
{
    matches = manager.search (query.getText(), selectedTags);
    list.updateContent();
    list.repaint();
    count.setText (juce::String ((int) matches.size()) + " of " + juce::String ((int) manager.getPresets().size()) + " presets",
                   juce::dontSendNotification);
}

void PresetBrowser::resized()
{
    auto r = getLocalBounds().reduced (10);
    query.setBounds (r.removeFromTop (28));
    r.removeFromTop (8);
    // Tags in rows of six.
    const int perRow = 6, rows = (tagButtons.size() + perRow - 1) / perRow;
    auto tagArea = r.removeFromTop (rows * 26);
    const int w = tagArea.getWidth() / perRow;
    for (int i = 0; i < tagButtons.size(); ++i)
        tagButtons[i]->setBounds (tagArea.getX() + (i % perRow) * w, tagArea.getY() + (i / perRow) * 26, w - 4, 22);
    r.removeFromTop (6);
    count.setBounds (r.removeFromBottom (18));
    list.setBounds (r);
}

void PresetBrowser::paint (juce::Graphics& g)
{
    g.fillAll (colours::panelRaised);
}

void PresetBrowser::paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected)
{
    if (row < 0 || row >= (int) matches.size())
        return;
    const auto& p = manager.getPresets()[(std::size_t) matches[(std::size_t) row]];
    if (selected)
        g.fillAll (colours::accent.withAlpha (0.25f));
    g.setColour (colours::textPrimary);
    g.setFont (font (13.0f, true));
    g.drawText (p.name, 8, 2, width - 16, 16, juce::Justification::centredLeft);
    g.setColour (colours::textMuted);
    g.setFont (font (10.5f));
    g.drawText ((p.factory ? p.category : "User: " + p.category) + "  -  " + p.tags.joinIntoString (", "), 8, 18, width - 16, 14,
                juce::Justification::centredLeft);
    g.setColour (colours::panelEdge);
    g.drawHorizontalLine (height - 1, 0.0f, (float) width);
}

void PresetBrowser::listBoxItemClicked (int row, const juce::MouseEvent&)
{
    returnKeyPressed (row);
}

void PresetBrowser::returnKeyPressed (int row)
{
    if (row >= 0 && row < (int) matches.size() && onLoad)
        onLoad (matches[(std::size_t) row]);
}

} // namespace zygote::ui
