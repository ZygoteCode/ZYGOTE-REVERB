#pragma once

#include "GUI/Theme.h"

#include <functional>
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

/** The built-in IRs (from their recipes: length, decay, envelope family, colour) and the audio files
    found in `folder` (recursively, at most 2000; length and channels from the file header). Tags:
    words of the name and folder, short / medium / long, the envelope family. */
std::vector<IrEntry> collectImpulseResponses (const juce::File& folder);

/** v0.5 IR browser (Altiverb-style quick audition): search, tags, sort by name, length or decay;
    a click loads the IR at once (the convolution node crossfades while the new one is built). */
class IrBrowser final : public juce::Component, private juce::ListBoxModel
{
public:
    IrBrowser (std::vector<IrEntry> entries, std::function<void (const IrEntry&)> onPick, const juce::String& folderText);

    void resized() override;
    void paint (juce::Graphics&) override;

private:
    int getNumRows() override { return (int) shown.size(); }
    void paintListBoxItem (int row, juce::Graphics&, int width, int height, bool selected) override;
    void listBoxItemClicked (int row, const juce::MouseEvent&) override;
    void returnKeyPressed (int row) override;
    void update();

    std::vector<IrEntry> entries;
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
