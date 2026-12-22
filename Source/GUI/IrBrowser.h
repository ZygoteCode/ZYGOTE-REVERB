#pragma once

#include "GUI/Theme.h"

#include <functional>
#include <mutex>
#include <vector>

namespace zygote::ui
{
/** One impulse response the browser can offer: a built-in source (index of the IR Source choice)
    or a file of the user's IR folder. */
struct IrEntry
{
    juce::String name;
    int source = 0;          // IR Source index (0: a user file)
    juce::File file;         // user files
    double lengthS = 0.0;    // 0: set by the controls of the source (spring, plate, room)
    double decayS = 0.0;     // mid-band T60 when known (built-in recipes), else 0
    int channels = 2;
    juce::StringArray tags;
};

/** v0.5 IR browser (Altiverb-style quick audition): search, tags, sort by name, length or decay;
    a click loads the IR at once (the convolution node crossfades while the new one is built).

    It lists the built-in IRs (from their recipes: length, decay, envelope family, colour) and the audio
    files of `folder` (recursively, at most 2000; length and channels from the file header), which a
    thread of its own reads, so a large or slow folder never holds up the window. Tags: words of the
    name and folder, short / medium / long, the envelope family. */
class IrBrowser final : public juce::Component, private juce::ListBoxModel, private juce::Thread, private juce::AsyncUpdater
{
public:
    IrBrowser (const juce::File& folder, std::function<void (const IrEntry&)> onPick);
    ~IrBrowser() override;

    void resized() override;
    void paint (juce::Graphics&) override;

private:
    int getNumRows() override { return (int) shown.size(); }
    void paintListBoxItem (int row, juce::Graphics&, int width, int height, bool selected) override;
    void listBoxItemClicked (int row, const juce::MouseEvent&) override;
    void returnKeyPressed (int row) override;
    void update();
    void rebuildTags();
    void run() override;               // reads the folder
    void handleAsyncUpdate() override; // takes what has been read

    const juce::File folder;
    std::vector<IrEntry> entries;
    std::mutex foundLock;
    std::vector<IrEntry> found; // read, not yet taken
    bool finished = false;
    std::function<void (const IrEntry&)> onPick;
    juce::TextEditor query;
    juce::ComboBox sortBox;
    juce::OwnedArray<juce::TextButton> tagButtons;
    juce::StringArray selectedTags;
    juce::ListBox list;
    std::vector<int> shown;
    juce::Label footer;
};

} // namespace zygote::ui
