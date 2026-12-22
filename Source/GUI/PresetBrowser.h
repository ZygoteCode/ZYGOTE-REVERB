#pragma once

#include "Presets/PresetManager.h"
#include "GUI/Theme.h"

#include <functional>
#include <vector>

namespace zygote::ui
{
/** v0.5 preset search: a text field (every word must match name, category, description, intended
    use or tags), clickable tags (all selected tags must be present) and the list of matches; a
    click loads a preset. Shown in a call-out from the preset bar. */
class PresetBrowser final : public juce::Component, private juce::ListBoxModel
{
public:
    PresetBrowser (presets::PresetManager& manager, std::function<void (int)> onLoad);

    void resized() override;
    void paint (juce::Graphics&) override;

private:
    int getNumRows() override { return (int) matches.size(); }
    void paintListBoxItem (int row, juce::Graphics&, int width, int height, bool selected) override;
    void listBoxItemClicked (int row, const juce::MouseEvent&) override;
    void returnKeyPressed (int row) override;
    void update();

    presets::PresetManager& manager;
    std::function<void (int)> onLoad;
    juce::TextEditor query;
    juce::OwnedArray<juce::TextButton> tagButtons;
    juce::StringArray selectedTags;
    juce::ListBox list;
    std::vector<int> matches;
    juce::Label count;
};

} // namespace zygote::ui
