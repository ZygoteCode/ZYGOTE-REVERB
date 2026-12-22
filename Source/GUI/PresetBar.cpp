#include "GUI/PresetBar.h"
#include "GUI/Controls.h"
#include "GUI/PresetBrowser.h"

#include "Plugin/ParameterLayout.h"

namespace zygote::ui
{
PresetBar::PresetBar (presets::PresetManager& m, juce::AudioProcessorValueTreeState& s) : manager (m), state (s)
{
    setTitle ("Preset browser");
    for (auto* b : { &prevButton, &nextButton, &nameButton, &favButton, &saveButton, &moreButton, &searchButton, &lockButton })
    {
        b->setWantsKeyboardFocus (true);
        addAndMakeVisible (b);
    }
    searchButton.setTooltip ("Search presets by name, use and tags");
    lockButton.setTooltip ("Wet Lock: loading a preset keeps your Dry and Wet levels (kept with the session)");
    lockButton.setClickingTogglesState (true);
    lockButton.setToggleState (wetLocked(), juce::dontSendNotification);
    lockButton.onClick = [this] { state.state.setProperty ("wetLock", lockButton.getToggleState(), nullptr); };
    searchButton.onClick = [this] { showSearch(); };
    prevButton.setTooltip ("Previous preset");
    nextButton.setTooltip ("Next preset");
    nameButton.setTooltip ("Browse presets by category");
    favButton.setTooltip ("Add or remove the current preset from favourites");
    saveButton.setTooltip ("Save the current settings as a user preset");
    moreButton.setTooltip ("Rename, duplicate, delete, show the preset folder");
    prevButton.setTitle ("Previous preset");
    nextButton.setTitle ("Next preset");
    favButton.setTitle ("Favourite");

    prevButton.onClick = [this] { loadWith ([this] { return manager.loadNext (-1); }); };
    nextButton.onClick = [this] { loadWith ([this] { return manager.loadNext (+1); }); };
    nameButton.onClick = [this] { showPresetMenu(); };
    favButton.onClick = [this] {
        manager.toggleFavourite (manager.getCurrentIndex());
        update();
    };
    saveButton.onClick = [this] {
        askForName ("Save preset", manager.getCurrentName(), [] (PresetBar& bar, juce::String name) { bar.saveAs (name); });
    };
    moreButton.onClick = [this] { showActionsMenu(); };
    update();
}

PresetBar::~PresetBar()
{
    nameDialog.deleteAndZero(); // (its callback finds this bar gone)
}

void PresetBar::update()
{
    manager.setKept (wetLocked() ? juce::StringArray { "dry", "wet" } : juce::StringArray());
    const auto name = manager.getCurrentName();
    const bool modified = manager.isModified();
    nameButton.setButtonText ((name.isNotEmpty() ? name : juce::String ("Init (no preset)")) + (modified ? "  *" : ""));
    nameButton.setTitle ("Current preset: " + (name.isNotEmpty() ? name : juce::String ("none")) + (modified ? ", modified" : ""));
    lockButton.setToggleState (wetLocked(), juce::dontSendNotification);
    const int index = manager.getCurrentIndex();
    favButton.setButtonText (juce::String (juce::CharPointer_UTF8 (manager.isFavourite (index) ? "\xe2\x98\x85" : "\xe2\x98\x86")));
    favButton.setEnabled (index >= 0);
}

bool PresetBar::wetLocked() const
{
    return (bool) state.state.getProperty ("wetLock", false);
}

void PresetBar::loadWith (const std::function<bool()>& doLoad)
{
    // With Wet Lock the preset does not touch the dry and wet levels at all: nothing of the dry leaks
    // through while it loads.
    manager.setKept (wetLocked() ? juce::StringArray { "dry", "wet" } : juce::StringArray());
    {
        const reverb::plugin::EditHistory::ScopedAction step (history); // one undo step (v0.5)
        doLoad();
    }
    update();
}

void PresetBar::loadIndex (int index)
{
    loadWith ([this, index] { return manager.load (index); });
}

void PresetBar::showSearch()
{
    showCallOut (std::make_unique<PresetBrowser> (manager,
                                                  [safe = juce::Component::SafePointer<PresetBar> (this)] (int index) {
                                                      if (safe != nullptr)
                                                          safe->loadIndex (index);
                                                  }),
                 searchButton);
}

void PresetBar::showPresetMenu()
{
    manager.refresh();
    juce::PopupMenu menu, favourites;
    std::map<juce::String, juce::PopupMenu> categories;
    juce::StringArray order;
    const auto& list = manager.getPresets();
    const int current = manager.getCurrentIndex();
    for (int i = 0; i < (int) list.size(); ++i)
    {
        const auto& p = list[(size_t) i];
        const auto category = p.factory ? p.category : "User: " + p.category;
        if (! categories.count (category))
            order.add (category);
        juce::PopupMenu::Item item (p.name);
        item.setID (i + 1).setTicked (i == current);
        categories[category].addItem (item);
        if (manager.isFavourite (i))
            favourites.addItem (juce::PopupMenu::Item (p.name).setID (i + 1).setTicked (i == current));
    }
    if (favourites.getNumItems() > 0)
    {
        menu.addSubMenu (juce::String (juce::CharPointer_UTF8 ("\xe2\x98\x85 Favourites")), favourites);
        menu.addSeparator();
    }
    for (const auto& c : order)
        menu.addSubMenu (c, categories[c]);
    if (list.empty())
        menu.addItem (-1, "No presets found", false);

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&nameButton),
                        [safe = juce::Component::SafePointer<PresetBar> (this)] (int result) {
                            if (safe != nullptr && result > 0)
                                safe->loadIndex (result - 1);
                        });
}

void PresetBar::showActionsMenu()
{
    const int index = manager.getCurrentIndex();
    const bool isUser = index >= 0 && ! manager.getPresets()[(size_t) index].factory;
    juce::PopupMenu menu;
    menu.addItem (1, "Save as new preset...");
    menu.addItem (2, "Rename...", isUser);
    menu.addItem (3, "Duplicate", index >= 0);
    menu.addItem (4, "Delete...", isUser);
    menu.addSeparator();
    menu.addItem (5, "Show preset folder");
    menu.addItem (6, "User manual (web page)");
    if (index >= 0)
    {
        const auto& p = manager.getPresets()[(size_t) index];
        menu.addSeparator();
        menu.addSectionHeader ("About this preset");
        juce::String info;
        info << p.description;
        if (p.intendedSource.isNotEmpty()) info << "\nSource: " << p.intendedSource;
        if (p.intendedResult.isNotEmpty()) info << "\nResult: " << p.intendedResult;
        if (p.limitations.isNotEmpty()) info << "\nLimitations: " << p.limitations;
        for (const auto& line : juce::StringArray::fromLines (info))
            if (line.isNotEmpty())
                menu.addItem (-1, line, false);
    }

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&moreButton),
                        [safe = juce::Component::SafePointer<PresetBar> (this), index] (int result) {
                            if (safe != nullptr)
                                safe->runAction (result, index);
                        });
}

void PresetBar::runAction (int action, int index)
{
    if (action >= 2 && action <= 4 && index >= (int) manager.getPresets().size())
        return;
    switch (action)
    {
        case 1:
            askForName ("Save as new preset", manager.getCurrentName(), [] (PresetBar& bar, juce::String name) { bar.saveAs (name); });
            break;
        case 2:
            askForName ("Rename preset", manager.getCurrentName(), [index] (PresetBar& bar, juce::String name) {
                if (const auto r = bar.manager.renameUser (index, name); r.failed())
                    bar.showError (r);
                bar.update();
            });
            break;
        case 3:
            if (const auto r = manager.duplicate (index); r.failed())
                showError (r);
            update();
            break;
        case 4:
        {
            const auto options = juce::MessageBoxOptions()
                                     .withIconType (juce::MessageBoxIconType::WarningIcon)
                                     .withTitle ("Delete preset")
                                     .withMessage ("Move the user preset \"" + manager.getPresets()[(size_t) index].name + "\" to the recycle bin?")
                                     .withButton ("Delete", 1)
                                     .withButton ("Cancel", 0)
                                     .withAssociatedComponent (this);
            messageBox = juce::AlertWindow::showScopedAsync (options, [safe = juce::Component::SafePointer<PresetBar> (this), index] (int choice) {
                if (safe == nullptr || choice != 1)
                    return;
                if (const auto r = safe->manager.deleteUser (index); r.failed())
                    safe->showError (r);
                safe->update();
            });
            break;
        }
        case 5:
        {
            const auto dir = presets::PresetManager::getUserPresetDirectory();
            dir.createDirectory();
            dir.revealToUser();
            break;
        }
        case 6:
            juce::URL ("https://github.com/ZygoteCode/ZYGOTE-REVERB/blob/main/docs/USER_MANUAL.md").launchInDefaultBrowser();
            break;
        default:
            break;
    }
}

void PresetBar::askForName (const juce::String& title, const juce::String& initial, std::function<void (PresetBar&, juce::String)> onOk)
{
    auto* w = new juce::AlertWindow (title, "Preset name:", juce::MessageBoxIconType::NoIcon, this);
    nameDialog = w;
    w->addTextEditor ("name", initial);
    w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<PresetBar> (this), w, ok = std::move (onOk)] (int result) {
        if (result == 1 && safe != nullptr && ok)
            ok (*safe, w->getTextEditorContents ("name"));
    }), true);
}

void PresetBar::saveAs (const juce::String& name)
{
    if (! manager.userPresetExists (name))
    {
        saveNow (name);
        return;
    }
    const auto options = juce::MessageBoxOptions()
                             .withIconType (juce::MessageBoxIconType::QuestionIcon)
                             .withTitle ("Save preset")
                             .withMessage ("Replace your preset \"" + name.trim() + "\" with the current setting?")
                             .withButton ("Replace", 1)
                             .withButton ("Cancel", 0)
                             .withAssociatedComponent (this);
    messageBox = juce::AlertWindow::showScopedAsync (options, [safe = juce::Component::SafePointer<PresetBar> (this), name] (int choice) {
        if (safe != nullptr && choice == 1)
            safe->saveNow (name);
    });
}

void PresetBar::saveNow (const juce::String& name)
{
    if (const auto r = manager.saveUser (name, "User", {}); r.failed())
        showError (r);
    update();
}

void PresetBar::showError (const juce::Result& r)
{
    messageBox = juce::AlertWindow::showScopedAsync (juce::MessageBoxOptions()
                                                         .withIconType (juce::MessageBoxIconType::WarningIcon)
                                                         .withTitle ("Preset")
                                                         .withMessage (r.getErrorMessage())
                                                         .withButton ("OK", 1)
                                                         .withAssociatedComponent (this),
                                                     nullptr);
}

void PresetBar::resized()
{
    auto r = getLocalBounds();
    const int h = r.getHeight();
    prevButton.setBounds (r.removeFromLeft (h));
    r.removeFromLeft (4);
    moreButton.setBounds (r.removeFromRight (h + 6));
    r.removeFromRight (4);
    saveButton.setBounds (r.removeFromRight (64));
    r.removeFromRight (4);
    lockButton.setBounds (r.removeFromRight (50));
    r.removeFromRight (4);
    searchButton.setBounds (r.removeFromRight (50));
    r.removeFromRight (4);
    nextButton.setBounds (r.removeFromRight (h));
    r.removeFromRight (4);
    favButton.setBounds (r.removeFromRight (h));
    r.removeFromRight (4);
    nameButton.setBounds (r);
}

void PresetBar::paint (juce::Graphics&) {}

} // namespace zygote::ui
