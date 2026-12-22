#include "GUI/IrBrowser.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include "DSP/Convolution/IrRecipe.h"
#include "DSP/Convolution/SyntheticIr.h"

#include <algorithm>
#include <iterator>
#include <map>

namespace zygote::ui
{
namespace
{
    juce::String lengthClass (double s) { return s < 1.0 ? "short" : (s <= 3.0 ? "medium" : "long"); }

    void addNameWords (juce::StringArray& tags, const juce::String& text)
    {
        static const char* const kWords[] = { "room", "hall", "chamber", "cathedral", "church", "plate", "spring", "studio", "booth",
                                              "stage", "arena", "tunnel", "stairwell", "car", "cabinet", "space", "ambience", "gated",
                                              "reverse", "vintage", "drum", "vocal", "small", "large", "dark", "bright" };
        const auto lower = text.toLowerCase();
        for (const char* w : kWords)
            if (lower.contains (w))
                tags.addIfNotAlreadyThere (w);
    }

    std::vector<IrEntry> builtInResponses()
    {
        std::vector<IrEntry> out;
        const auto names = reverb::irSourceNames();
        const auto& recipes = reverb::builtInSyntheticIrs();
        static const char* const kShapes[] = { "natural", "gated", "reverse", "nonlinear", "bloom" };
        for (int i = 1; i < (int) names.size(); ++i)
        {
            IrEntry e;
            e.name = juce::String (names[(std::size_t) i]);
            e.source = i;
            if (i - 1 < (int) recipes.size())
            {
                const auto& r = recipes[(std::size_t) i - 1];
                const double longest = std::max ({ r.t60Low, r.t60Mid, r.t60High });
                e.lengthS = r.lengthS > 0.0 ? r.lengthS : std::min (1.5 * longest, 10.0);
                e.decayS = r.t60Mid;
                e.channels = r.trueStereo ? 4 : 2;
                e.tags.add ("built-in");
                e.tags.add (kShapes[juce::jlimit (0, 4, (int) r.shape)]);
                if (r.t60High < 0.5 * r.t60Mid)
                    e.tags.add ("dark");
                else if (r.t60High >= 0.85 * r.t60Mid)
                    e.tags.add ("bright");
                if (r.trueStereo)
                    e.tags.add ("true stereo");
            }
            else // computed from physics (spring, plate, room): the length follows their own controls
            {
                e.tags.addArray ({ "built-in", "modelled" });
                if (i == reverb::springSource() || i == reverb::plateSource())
                    e.tags.add ("vintage");
            }
            addNameWords (e.tags, e.name);
            if (e.lengthS > 0.0)
                e.tags.addIfNotAlreadyThere (lengthClass (e.lengthS));
            out.push_back (std::move (e));
        }
        return out;
    }
} // namespace

IrBrowser::IrBrowser (const juce::File& f, std::function<void (const IrEntry&)> pick)
    : juce::Thread ("ZYGOTE REVERB IR folder"), folder (f), entries (builtInResponses()), onPick (std::move (pick))
{
    query.setTextToShowWhenEmpty ("Search IRs: name, folder, tags", colours::textMuted);
    query.setFont (font (13.0f));
    query.onTextChange = [this] { update(); };
    addAndMakeVisible (query);
    sortBox.addItemList ({ "Sort: name", "Sort: length", "Sort: decay" }, 1);
    sortBox.setSelectedId (1, juce::dontSendNotification);
    sortBox.onChange = [this] { update(); };
    addAndMakeVisible (sortBox);
    list.setModel (this);
    list.setRowHeight (32);
    list.setColour (juce::ListBox::backgroundColourId, colours::panel);
    addAndMakeVisible (list);
    footer.setFont (font (10.5f));
    footer.setColour (juce::Label::textColourId, colours::textMuted);
    footer.setText ("Reading " + folder.getFullPathName() + " ...", juce::dontSendNotification);
    addAndMakeVisible (footer);
    rebuildTags();
    setSize (560, 460);
    update();
    startThread();
}

IrBrowser::~IrBrowser()
{
    stopThread (-1); // (ends after the file it is reading)
    cancelPendingUpdate();
}

void IrBrowser::run()
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::vector<IrEntry> batch;
    auto hand = [&] (bool last) {
        {
            const std::lock_guard<std::mutex> lock (foundLock);
            std::move (batch.begin(), batch.end(), std::back_inserter (found));
            finished = last;
        }
        batch.clear();
        triggerAsyncUpdate();
    };
    int count = 0;
    if (folder.isDirectory())
        for (const auto& item : juce::RangedDirectoryIterator (folder, true, "*.wav;*.aif;*.aiff;*.flac", juce::File::findFiles))
        {
            if (threadShouldExit())
                return;
            if (++count > 2000)
                break;
            IrEntry e;
            e.file = item.getFile();
            e.name = e.file.getFileNameWithoutExtension();
            if (std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (e.file)); reader != nullptr && reader->sampleRate > 0.0)
            {
                e.lengthS = (double) reader->lengthInSamples / reader->sampleRate;
                e.channels = (int) reader->numChannels;
            }
            e.tags.add ("file");
            addNameWords (e.tags, e.name + " " + e.file.getParentDirectory().getFileName());
            if (e.channels >= 4)
                e.tags.add ("true stereo");
            e.tags.addIfNotAlreadyThere (lengthClass (e.lengthS));
            batch.push_back (std::move (e));
            if (batch.size() >= 100)
                hand (false);
        }
    hand (true);
}

void IrBrowser::handleAsyncUpdate()
{
    bool complete = false;
    {
        const std::lock_guard<std::mutex> lock (foundLock);
        std::move (found.begin(), found.end(), std::back_inserter (entries));
        found.clear();
        complete = finished;
    }
    if (complete)
    {
        footer.setText ("IR folder: " + folder.getFullPathName() + "   (a click loads the IR: quick audition)", juce::dontSendNotification);
        rebuildTags();
        resized();
    }
    update();
}

void IrBrowser::rebuildTags()
{
    std::map<juce::String, int> count;
    for (const auto& e : entries)
        for (const auto& t : e.tags)
            ++count[t];
    std::vector<std::pair<juce::String, int>> sorted (count.begin(), count.end());
    std::stable_sort (sorted.begin(), sorted.end(), [] (const auto& a, const auto& b) { return a.second > b.second; });
    tagButtons.clear();
    for (const auto& [tag, uses] : sorted)
    {
        if (tagButtons.size() >= 12 && ! selectedTags.contains (tag))
            continue;
        auto* b = tagButtons.add (new juce::TextButton (tag));
        b->setClickingTogglesState (true);
        b->setToggleState (selectedTags.contains (tag), juce::dontSendNotification);
        b->onClick = [this, b] {
            if (b->getToggleState())
                selectedTags.addIfNotAlreadyThere (b->getButtonText());
            else
                selectedTags.removeString (b->getButtonText());
            update();
        };
        addAndMakeVisible (b);
    }
}

void IrBrowser::update()
{
    juce::StringArray words;
    words.addTokens (query.getText().toLowerCase(), " ,;", "\"");
    words.removeEmptyStrings();
    shown.clear();
    for (int i = 0; i < (int) entries.size(); ++i)
    {
        const auto& e = entries[(std::size_t) i];
        bool ok = true;
        for (const auto& t : selectedTags)
            ok = ok && e.tags.contains (t);
        const auto text = (e.name + " " + e.file.getParentDirectory().getFileName() + " " + e.tags.joinIntoString (" ")).toLowerCase();
        for (const auto& w : words)
            ok = ok && text.contains (w);
        if (ok)
            shown.push_back (i);
    }
    const int sort = sortBox.getSelectedId();
    std::stable_sort (shown.begin(), shown.end(), [this, sort] (int a, int b) {
        const auto& x = entries[(std::size_t) a];
        const auto& y = entries[(std::size_t) b];
        if (sort == 2)
            return x.lengthS < y.lengthS;
        if (sort == 3)
            return x.decayS < y.decayS;
        return x.name.compareNatural (y.name) < 0;
    });
    list.updateContent();
    list.repaint();
}

void IrBrowser::resized()
{
    auto r = getLocalBounds().reduced (10);
    auto top = r.removeFromTop (28);
    sortBox.setBounds (top.removeFromRight (130));
    top.removeFromRight (6);
    query.setBounds (top);
    r.removeFromTop (8);
    const int perRow = 6, rows = (tagButtons.size() + perRow - 1) / perRow;
    auto tagArea = r.removeFromTop (rows * 26);
    const int w = tagArea.getWidth() / perRow;
    for (int i = 0; i < tagButtons.size(); ++i)
        tagButtons[i]->setBounds (tagArea.getX() + (i % perRow) * w, tagArea.getY() + (i / perRow) * 26, w - 4, 22);
    r.removeFromTop (6);
    footer.setBounds (r.removeFromBottom (18));
    list.setBounds (r);
}

void IrBrowser::paint (juce::Graphics& g)
{
    g.fillAll (colours::panelRaised);
}

void IrBrowser::paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected)
{
    if (row < 0 || row >= (int) shown.size())
        return;
    const auto& e = entries[(std::size_t) shown[(std::size_t) row]];
    if (selected)
        g.fillAll (colours::convolution.withAlpha (0.25f));
    g.setColour (colours::textPrimary);
    g.setFont (font (13.0f, true));
    g.drawText (e.name, 8, 2, width - 16, 15, juce::Justification::centredLeft);
    juce::String info;
    info << (e.lengthS > 0.0 ? juce::String (e.lengthS, 2) + " s" : juce::String ("length set by its controls"));
    if (e.decayS > 0.0)
        info << "  -  T60 " << juce::String (e.decayS, 2) << " s";
    info << "  -  " << (e.channels >= 4 ? juce::String ("true stereo") : juce::String (e.channels) + " ch") << "  -  " << e.tags.joinIntoString (", ");
    g.setColour (colours::textMuted);
    g.setFont (font (10.5f));
    g.drawText (info, 8, 17, width - 16, 13, juce::Justification::centredLeft);
    g.setColour (colours::panelEdge);
    g.drawHorizontalLine (height - 1, 0.0f, (float) width);
}

void IrBrowser::listBoxItemClicked (int row, const juce::MouseEvent&)
{
    returnKeyPressed (row);
}

void IrBrowser::returnKeyPressed (int row)
{
    if (row >= 0 && row < (int) shown.size() && onPick)
        onPick (entries[(std::size_t) shown[(std::size_t) row]]);
}

} // namespace zygote::ui
