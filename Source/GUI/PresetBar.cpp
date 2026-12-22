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
        askForName ("Save preset", manager.getCurrentName(), [this] (juce::String name) {
            const auto r = manager.saveUser (name, "User", {});
            if (r.failed())
                showError (r);
            snapshotValues();
            update();
        });
    };
    moreButton.onClick = [this] { showActionsMenu(); };
    snapshotValues();
    update();
}

void PresetBar::snapshotValues()
{
    loadedValues.clear();
    for (auto* p : state.processor.getParameters())
        loadedValues.push_back (p->getValue());
}

bool PresetBar::valuesChanged() const
{
    const auto& params = state.processor.getParameters();
    if ((int) loadedValues.size() != params.size())
        return true;
    for (int i = 0; i < params.size(); ++i)
    {
        auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (params[i]);
        if (ranged != nullptr && ranged->getParameterID() == "bypass")
            continue;
        if (std::abs (params[i]->getValue() - loadedValues[(size_t) i]) > 1.0e-4f)
            return true;
    }
    return false;
}

void PresetBar::update()
{
    const auto name = manager.getCurrentName();
    if (name != shownName)
    {
        shownName = name;
        snapshotValues(); // the preset changed elsewhere (host session restore, another instance)
    }
    modified = name.isNotEmpty() && valuesChanged();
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
    {
        const reverb::plugin::EditHistory::ScopedAction step (history); // one undo step (v0.5)
        const char* const kLocked[] = { "dry", "wet" };
        float kept[2] {};
        const bool locked = wetLocked();
        for (int i = 0; i < 2; ++i)
            if (auto* p = state.getParameter (kLocked[i]))
                kept[i] = p->getValue();
        if (doLoad())
        {
            if (locked)
                for (int i = 0; i < 2; ++i)
                    if (auto* p = state.getParameter (kLocked[i]); p != nullptr && p->getValue() != kept[i])
                    {
                        p->beginChangeGesture();
                        p->setValueNotifyingHost (kept[i]);
                        p->endChangeGesture();
                    }
            snapshotValues();
        }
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

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&nameButton), [this] (int result) {
        if (result > 0)
            loadIndex (result - 1);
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

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&moreButton), [this, index] (int result) {
        switch (result)
        {
            case 1:
                askForName ("Save as new preset", manager.getCurrentName(), [this] (juce::String name) {
                    const auto r = manager.saveUser (name, "User", {});
                    if (r.failed()) showError (r);
                    snapshotValues();
                    update();
                });
                break;
            case 2:
                askForName ("Rename preset", manager.getCurrentName(), [this, index] (juce::String name) {
                    const auto r = manager.renameUser (index, name);
                    if (r.failed()) showError (r);
                    update();
                });
                break;
            case 3:
                if (const auto r = manager.duplicate (index); r.failed()) showError (r);
                update();
                break;
            case 4:
            {
                const auto name = manager.getPresets()[(size_t) index].name;
                const auto options = juce::MessageBoxOptions()
                                         .withIconType (juce::MessageBoxIconType::WarningIcon)
                                         .withTitle ("Delete preset")
                                         .withMessage ("Move the user preset \"" + name + "\" to the recycle bin?")
                                         .withButton ("Delete", 1)
                                         .withButton ("Cancel", 0)
                                         .withAssociatedComponent (this);
                juce::AlertWindow::showAsync (options, [this, index] (int choice) {
                    if (choice == 1)
                        if (const auto r = manager.deleteUser (index); r.failed()) showError (r);
                    update();
                });
                break;
            }
            case 6:
                juce::URL ("https://github.com/ZygoteCode/ZYGOTE-REVERB/blob/main/docs/USER_MANUAL.md").launchInDefaultBrowser();
                break;
            case 5:
            {
                const auto dir = presets::PresetManager::getUserPresetDirectory();
                dir.createDirectory();
                dir.revealToUser();
                break;
            }
            default:
                break;
        }
    });
}

void PresetBar::askForName (const juce::String& title, const juce::String& initial, std::function<void (juce::String)> onOk)
{
    auto* w = new juce::AlertWindow (title, "Preset name:", juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor ("name", initial);
    w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([w, onOk] (int result) {
        if (result == 1 && onOk)
            onOk (w->getTextEditorContents ("name"));
    }), true);
}

void PresetBar::showError (const juce::Result& r)
{
    juce::AlertWindow::showAsync (juce::MessageBoxOptions()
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
