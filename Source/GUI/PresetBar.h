#pragma once

#include "Presets/PresetManager.h"
#include "GUI/Theme.h"
#include "Plugin/EditHistory.h"

namespace zygote::ui
{
/** Preset browser strip: previous / next, categorised menu with favourites, favourite toggle,
    save, and a menu with rename, duplicate, delete and "show folder". All file operations run
    on the message thread; dialogs are asynchronous (no modal loops) and close with the bar: their
    windows are their own and would otherwise outlive the editor. */
class PresetBar final : public juce::Component
{
public:
    PresetBar (presets::PresetManager& manager, juce::AudioProcessorValueTreeState& state);
    ~PresetBar() override;

    void resized() override;
    void paint (juce::Graphics&) override;

    /** Called periodically by the editor: refreshes the name and the "modified" marker. */
    void update();
    /** v0.5: preset changes become one undo step each (null: none). */
    void setEditHistory (reverb::plugin::EditHistory* h) noexcept { history = h; }

private:
    void showPresetMenu();
    void showActionsMenu();
    void runAction (int action, int presetIndex);
    void showSearch();
    void loadIndex (int index);
    /** Runs a preset load as one undo step; with WET LOCK the dry and wet levels stay as they were. */
    void loadWith (const std::function<bool()>& doLoad);
    [[nodiscard]] bool wetLocked() const;
    void askForName (const juce::String& title, const juce::String& initial, std::function<void (PresetBar&, juce::String)> onOk);
    /** Asks before a user preset of the same name is replaced. */
    void saveAs (const juce::String& name);
    void saveNow (const juce::String& name);
    void showError (const juce::Result& r);

    presets::PresetManager& manager;
    juce::AudioProcessorValueTreeState& state;

    juce::TextButton prevButton { "<" }, nextButton { ">" }, nameButton, favButton, saveButton { "SAVE" }, moreButton { "..." };
    juce::TextButton searchButton { "FIND" }, lockButton { "LOCK" }; // v0.5 search and wet lock
    reverb::plugin::EditHistory* history = nullptr;
    juce::Component::SafePointer<juce::AlertWindow> nameDialog;
    juce::ScopedMessageBox messageBox;
};

} // namespace zygote::ui
