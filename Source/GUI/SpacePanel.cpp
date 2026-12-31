#include "GUI/SpacePanel.h"

#include "DSP/Engine/ParameterSpecs.h"

#include <cmath>

namespace zygote::ui
{
namespace
{
    namespace space = reverb::space;
    namespace params = reverb::params;

    const char* const kPartNames[] = { "SPACE", "TAIL", "TONE", "WIDTH", "LEVEL", "DELAY", "MODULATION" };
    const char* const kPartHelp[] = {
        "The room: its model, its size, the pre-delay and the first reflections. Convolution and Diffuser are switched off, and the first reflections and the tail too if there is no reverb on the recording.",
        "How long it rings, octave by octave.",
        "The colour of the reverb: how strong each octave of it is against the direct sound. The other cuts and EQs on its way are switched off.",
        "How wide the reverb is. A recording in mono says nothing about it.",
        "How loud the reverb, the delay and the chorus are against the direct sound: the Wet level, with Dry at 0 dB. A Dry that is all the way down, as on a send, stays there. What you keep of your own stays as loud as it was.",
        "Delay or ping-pong: times, feedback, filters and width. If there is none on the recording, yours are switched off.",
        "Chorus or flanger: rate, depth, delay time, feedback and phase. A flanger takes the direct sound with it: Dry is turned off. If there is none on the recording, yours are switched off.",
    };
    constexpr double kCentre[] = { 63.0, 125.0, 250.0, 500.0, 1000.0, 2000.0, 4000.0, 8000.0, 16000.0 };

    juce::String seconds (double s) { return s < 1.0 ? juce::String (juce::roundToInt (1000.0 * s)) + " ms" : juce::String (s, s < 10.0 ? 2 : 1) + " s"; }
    juce::String decibels (double db) { return (db > 0.0 ? "+" : "") + juce::String (db, 1) + " dB"; }
    juce::String hertz (double f) { return f < 1000.0 ? juce::String (juce::roundToInt (f)) + " Hz" : juce::String (f / 1000.0, 1) + " kHz"; }

    /** " = 1/8 dotted" if the time is a note value at this tempo (within 0.8 %). */
    juce::String noteFor (double ms, double bpm)
    {
        if (! (bpm > 20.0))
            return {};
        const double quarter = 60000.0 / bpm;
        const std::pair<double, const char*> notes[] = { { 4.0, "1/1" },  { 2.0, "1/2" },         { 1.0, "1/4" },         { 0.5, "1/8" },          { 0.25, "1/16" },       { 0.125, "1/32" },
                                                         { 3.0, "1/2 dotted" }, { 1.5, "1/4 dotted" }, { 0.75, "1/8 dotted" }, { 0.375, "1/16 dotted" }, { 2.0 / 3.0, "1/4 triplet" }, { 1.0 / 3.0, "1/8 triplet" } };
        for (const auto& [length, name] : notes)
            if (std::abs (ms / (length * quarter) - 1.0) < 0.008)
                return juce::String (" (") + name + ")";
        return {};
    }
} // namespace

SpacePanel::SpacePanel (juce::AudioProcessorValueTreeState& s, reverb::plugin::SpaceTaker& t, std::function<double()> bpm) : state (s), taker (t), reader (s), tempo (std::move (bpm))
{
    const juce::Colour c[] = { colours::early, colours::late, colours::eqCurve, colours::late, colours::input, colours::delay, colours::chorus };
    for (int i = 0; i < kParts; ++i)
    {
        auto& row = rows[(std::size_t) i];
        row.colour = c[i];
        row.button.setButtonText (kPartNames[i]);
        row.button.setTooltip (kPartHelp[i]);
        row.button.setToggleState (chosen (i), juce::dontSendNotification);
        row.button.onClick = [this, i] {
            const bool now = inForce;
            chosen (i) = rows[(std::size_t) i].button.getToggleState();
            if (now)
                apply();
            repaint();
        };
        addAndMakeVisible (row.button);
    }
    browseButton.setTooltip ("A recording of up to 20 minutes; the 30 seconds that say most about its space are listened to.");
    browseButton.onClick = [this] { chooseFile(); };
    stopButton.onClick = [this] {
        taker.cancel();
        refresh();
    };
    applyButton.setTooltip ("Sets the controls of the plug-in (one undo step). After it the switches on the left work at once, and what you turn yourself stays.");
    applyButton.onClick = [this] { apply(); };
    applyButton.setColour (juce::TextButton::buttonOnColourId, colours::accent);
    neuralButton.setTooltip ("On: a small neural network inside the plug-in tells the direct sound from the space. Off: signal processing alone; "
                             "good with a voice, rougher with music. Nothing leaves the computer either way.");
    neuralButton.setToggleState (taker.neuralWanted, juce::dontSendNotification);
    neuralButton.onClick = [this] {
        taker.neuralWanted = neuralButton.getToggleState();
        if (taker.lastFile != juce::File())
            loadFile (taker.lastFile); // again, the other way
    };
    for (auto* b : std::initializer_list<juce::Component*> { &browseButton, &stopButton, &applyButton, &neuralButton })
        addAndMakeVisible (b);
    refresh();
    startTimerHz (15);
}

SpacePanel::~SpacePanel()
{
    stopTimer();
}

bool& SpacePanel::chosen (int part) const
{
    auto& c = taker.choice;
    bool* const parts[] = { &c.space, &c.tail, &c.tone, &c.width, &c.level, &c.echo, &c.sweep };
    return *parts[juce::jlimit (0, kParts - 1, part)];
}

bool SpacePanel::canLoad (const juce::String& path)
{
    return juce::File::createFileWithoutCheckingPath (path).hasFileExtension ("wav;aif;aiff;flac;ogg;mp3;wma");
}

void SpacePanel::setDropping (bool now)
{
    dropping = now;
    repaint();
}

void SpacePanel::filesDropped (const juce::StringArray& files, int, int)
{
    setDropping (false);
    if (! files.isEmpty())
        loadFile (juce::File (files[0]));
}

void SpacePanel::loadFile (const juce::File& file)
{
    taker.lastFile = file;
    taker.start (file, taker.neuralWanted);
    refresh();
}

void SpacePanel::chooseFile()
{
    chooser = std::make_unique<juce::FileChooser> ("Choose a recording with the space you want", taker.lastFile.getParentDirectory(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3;*.wma");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe = juce::Component::SafePointer<SpacePanel> (this)] (const juce::FileChooser& c) {
        if (safe != nullptr && c.getResult() != juce::File())
            safe->loadFile (c.getResult());
    });
}

void SpacePanel::refresh()
{
    const bool now = taker.isBusy(), force = taker.isApplied (valuesNow()); // (an undo, a preset or another slot may have taken it away)
    if (now)
        repaint (dropArea);
    if (taker.getSerial() == seen && now == busy && force == inForce)
        return;
    seen = taker.getSerial();
    busy = now;
    inForce = force;
    taken = taker.getResult();
    for (int i = 0; i < kParts; ++i) // (an undo step takes the switches back too)
        rows[(std::size_t) i].button.setToggleState (chosen (i), juce::dontSendNotification);
    describe();
    stopButton.setVisible (busy);
    browseButton.setVisible (! busy);
    applyButton.setEnabled (! busy && taken != nullptr && taken->plan.valid);
    repaint();
}

void SpacePanel::describe()
{
    const bool valid = taken != nullptr && taken->plan.valid;
    for (int i = 0; i < kParts; ++i)
    {
        auto& row = rows[(std::size_t) i];
        row.there = false;
        row.detail = row.unticked = {};
        row.button.setButtonText (kPartNames[i]);
    }
    if (valid)
    {
        const auto& f = taken->findings;
        const auto& p = taken->plan;
        auto say = [this] (int part, const juce::String& text, bool there = true, const juce::String& unticked = {}) {
            auto& row = rows[(std::size_t) part];
            row.detail = text;
            row.unticked = unticked;
            row.there = there;
        };
        const auto models = params::specs()[(std::size_t) params::algorithm].choices;
        if (f.reverberant)
        {
            say (0, juce::String (models[(std::size_t) juce::jlimit (0, (int) models.size() - 1, p.algorithm)]) + ", size " + juce::String (juce::roundToInt (p.size)) + " %, pre-delay "
                        + juce::String (juce::roundToInt (p.preDelayMs)) + " ms");
            say (1, seconds (f.room.t60[4]) + " at 1 kHz, lows " + seconds (f.room.t60[1]) + ", highs " + seconds (f.room.t60[7]));
            const double low = 0.5 * (p.toneDb[p.ownWidth ? 0 : 1] + p.toneDb[2]), high = 0.5 * (p.toneDb[5] + p.toneDb[6]);
            say (2, "lows " + decibels (low) + ", highs " + decibels (high) + " against the model");
            say (3, f.stereo ? juce::String (juce::roundToInt (p.width)) + " %" : juce::String ("a recording in mono: left as it is"), f.stereo);
            say (4, "the reverb " + juce::String (std::abs (f.room.wetDb), 1) + " dB " + (f.room.wetDb < 0.0 ? "below" : "above") + " the direct sound");
        }
        else // (what is chosen becomes as it is on the recording: without)
        {
            say (0, "no reverb was heard: switched off", true, "no reverb was heard: yours stays");
            say (1, "no reverb was heard", false);
            say (2, "nothing but the effect: cuts and EQs switched off", true, "your cuts and EQs stay");
            say (3, f.stereo ? "100 %: the effect as it is" : "a recording in mono: left as it is", f.stereo);
            say (4, "the wet level of what was found");
        }
        if (const auto& e = p.echo; e.found())
        {
            const bool ping = e.kind == space::Echo::Kind::PingPong;
            const double bpm = tempo ? tempo() : 0.0;
            rows[5].button.setButtonText (ping ? "PING-PONG" : "DELAY");
            juce::String times = juce::String (e.timeMs[0], 1) + " ms" + noteFor (e.timeMs[0], bpm);
            if (! ping && std::abs (e.timeMs[0] - e.timeMs[1]) > 0.05)
                times << " / " << juce::String (e.timeMs[1], 1) << " ms" << noteFor (e.timeMs[1], bpm);
            say (5, times + ", feedback " + juce::String (juce::roundToInt (100.0 * e.feedback)) + " %, " + decibels (20.0 * std::log10 (std::max (e.level, 1.0e-4)))
                        + (e.highCutHz < 18000.0 ? ", up to " + hertz (e.highCutHz) : juce::String()) + (e.throughRoom && f.reverberant ? ", through the room" : ""));
        }
        else
            say (5, "none heard: switched off", true, "none heard: yours stays");
        if (const auto& s = p.sweep; s.found())
        {
            rows[6].button.setButtonText (s.isFlanger() ? "FLANGER" : "CHORUS");
            say (6, juce::String (s.rateHz, 2) + " Hz, " + juce::String (s.centreMs, 1) + " +- " + juce::String (s.depthMs, 1) + " ms"
                        + (std::abs (s.feedback) >= 0.03 ? ", feedback " + juce::String (juce::roundToInt (100.0 * s.feedback)) + " %" : juce::String())
                        + ", " + (s.isFlanger() ? "mix " + juce::String (juce::roundToInt (100.0 * s.mix)) + " %" : decibels (20.0 * std::log10 (std::max (std::abs (s.mix), 1.0e-4))))
                        + ", sides " + juce::String (juce::roundToInt (360.0 * std::abs (s.stereoPhase))) + " deg apart");
        }
        else
            say (6, "none heard: switched off", true, "none heard: yours stays");
    }
    for (int i = 0; i < kParts; ++i)
    {
        auto& row = rows[(std::size_t) i];
        row.button.setEnabled (row.there);
        row.button.setAlpha (row.there ? 1.0f : 0.45f);
    }
}

std::vector<float> SpacePanel::valuesNow() const
{
    std::array<float, reverb::plugin::kMaxParameters> all {};
    reader.read (all);
    return { all.begin(), all.begin() + reader.size() };
}

void SpacePanel::apply()
{
    if (taken == nullptr || ! taken->plan.valid)
        return;
    {
        const OneUndoStep step (state); // (it also remembers what of the recording was in force)
        for (const auto& [index, value] : taker.apply (valuesNow()))
            if (auto* p = state.getParameter (juce::String (params::specs()[(std::size_t) index].id)))
            {
                p->beginChangeGesture();
                p->setValueNotifyingHost (p->convertTo0to1 (value));
                p->endChangeGesture();
            }
    }
    inForce = true;
    repaint();
}

void SpacePanel::drawCurves (juce::Graphics& g, juce::Rectangle<float> area) const
{
    // Decay time by octave: dots, what was heard on the recording; line, what the same ears hear on the plug-in.
    const auto& f = taken->findings;
    const auto& p = taken->plan;
    auto plot = area.withTrimmedLeft (34.0f).withTrimmedBottom (14.0f);
    g.setColour (colours::background.withAlpha (0.6f));
    g.fillRoundedRectangle (plot, 4.0f);
    double lo = 1.0e9, hi = 0.0;
    for (std::size_t o = 0; o < 9; ++o)
    {
        lo = std::min ({ lo, f.room.t60[o], p.playedT60[o] });
        hi = std::max ({ hi, f.room.t60[o], p.playedT60[o] });
    }
    lo = std::max (0.05, lo / 1.3);
    hi = std::max (hi * 1.3, 2.5 * lo);
    auto x = [&] (std::size_t o) { return plot.getX() + plot.getWidth() * ((float) o + 0.5f) / 9.0f; };
    auto y = [&] (double t) { return plot.getBottom() - plot.getHeight() * (float) (std::log (std::max (t, lo) / lo) / std::log (hi / lo)); };
    g.setFont (font (9.5f));
    for (const double t : { 0.1, 0.2, 0.5, 1.0, 2.0, 5.0, 10.0, 20.0 })
        if (t > lo && t < hi)
        {
            g.setColour (colours::panelEdge.withAlpha (0.6f));
            g.drawHorizontalLine ((int) y (t), plot.getX(), plot.getRight());
            g.setColour (colours::textMuted);
            g.drawText (juce::String (t, t < 1.0 ? 1 : 0) + " s", (int) area.getX(), (int) y (t) - 6, 30, 12, juce::Justification::right);
        }
    juce::Path line;
    for (std::size_t o = 0; o < 9; ++o)
        o == 0 ? line.startNewSubPath (x (o), y (p.playedT60[o])) : line.lineTo (x (o), y (p.playedT60[o]));
    g.setColour (colours::late);
    g.strokePath (line, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved));
    for (std::size_t o = 0; o < 9; ++o)
    {
        const float clear = (float) juce::jlimit (0.0, 1.0, f.room.heard[o]);
        g.setColour (colours::early.withAlpha (0.2f + 0.8f * clear));
        g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ x (o), y (f.room.t60[o]) }));
        g.setColour (colours::textMuted);
        g.drawText (o == 0 ? "63" : o == 1 ? "125" : o == 2 ? "250" : o == 3 ? "500" : juce::String (juce::roundToInt (kCentre[o] / 1000.0)) + "k", (int) x (o) - 16, (int) plot.getBottom() + 1, 32, 12, juce::Justification::centred);
    }
}

void SpacePanel::paint (juce::Graphics& g)
{
    drawPanel (g, getLocalBounds().toFloat());
    g.setColour (colours::accent.withAlpha (0.8f));
    g.fillRect (getLocalBounds().toFloat().removeFromTop (2.0f).reduced (8.0f, 0.0f));
    auto title = [&g] (juce::Rectangle<int> r, const char* text, const juce::String& note) {
        g.setFont (font (12.0f, true));
        g.setColour (colours::accent);
        g.drawText (text, r.removeFromTop (16), juce::Justification::centredLeft);
        g.setFont (font (10.0f));
        g.setColour (colours::textMuted);
        g.drawText (note, r.removeFromTop (14), juce::Justification::centredLeft, true);
    };
    title (dropArea.withY (dropArea.getY() - 32), "TAKE THE SPACE", "Drop a recording whose space you like: a voice, an instrument, a mix.");
    title (listArea.withY (listArea.getY() - 32), "WHAT TO TAKE", taken != nullptr && taken->plan.valid ? "Heard on " + taken->name : juce::String ("What the recording holds appears here."));
    title (resultArea.withY (resultArea.getY() - 32), "THE COPY", "Decay by octave. Dots: heard on the recording. Line: heard on the plug-in.");
    g.setColour (colours::panelEdge);
    for (const auto& r : { listArea, resultArea })
        g.drawVerticalLine (r.getX() - 11, (float) r.getY() - 30.0f, (float) getHeight() - 10.0f);

    // The recording.
    const auto drop = dropArea.toFloat();
    g.setColour (dropping ? colours::accent.withAlpha (0.18f) : colours::background.withAlpha (0.55f));
    g.fillRoundedRectangle (drop, 6.0f);
    g.setColour (dropping ? colours::accent : colours::panelEdge);
    juce::Path outline;
    outline.addRoundedRectangle (drop.reduced (0.5f), 6.0f);
    const float dashes[] = { 5.0f, 4.0f };
    juce::Path dashed;
    juce::PathStrokeType (dropping ? 2.0f : 1.2f).createDashedStroke (dashed, outline, dashes, 2);
    g.fillPath (dashed);
    if (! busy && taken != nullptr && ! taken->overview.empty())
    {
        const auto wave = drop.reduced (10.0f, 26.0f);
        g.setColour (colours::accent.withAlpha (0.55f));
        const int columns = (int) wave.getWidth();
        for (int i = 0; i < columns; ++i)
        {
            const float v = taken->overview[(std::size_t) (i * (int) taken->overview.size() / columns)] * 0.5f * wave.getHeight();
            g.fillRect (wave.getX() + (float) i, wave.getCentreY() - v, 1.0f, std::max (1.0f, 2.0f * v));
        }
        g.setFont (font (11.0f, true));
        g.setColour (colours::textPrimary);
        g.drawText (taken->name, drop.reduced (10.0f, 6.0f).removeFromTop (16.0f), juce::Justification::centredLeft, true);
        g.setFont (font (10.0f));
        g.setColour (taken->problem.isNotEmpty() ? colours::warning : colours::textSecondary);
        const int from = juce::roundToInt (taken->from);
        g.drawText (taken->problem.isNotEmpty() ? taken->problem
                                                : juce::String (juce::roundToInt (taken->findings.seconds)) + " s listened to, from " + juce::String (from / 60) + ":" + juce::String (from % 60).paddedLeft ('0', 2)
                                                      + (taken->neural ? ", with the network" : ", without the network"),
                    drop.reduced (10.0f, 6.0f).removeFromBottom (16.0f), juce::Justification::centredLeft, true);
    }
    else if (busy)
    {
        const auto now = taker.getProgress();
        auto r = drop.reduced (16.0f, 0.0f).withSizeKeepingCentre (drop.getWidth() - 32.0f, 40.0f);
        g.setFont (font (12.0f));
        g.setColour (colours::textPrimary);
        g.drawText (now.words, r.removeFromTop (20.0f), juce::Justification::centred, true);
        auto bar = r.removeFromBottom (8.0f);
        g.setColour (colours::panel);
        g.fillRoundedRectangle (bar, 4.0f);
        g.setColour (colours::accent);
        g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * (float) juce::jlimit (0.02, 1.0, now.done)), 4.0f);
    }
    else
    {
        g.setFont (font (13.0f));
        g.setColour (taken != nullptr ? colours::warning : colours::textSecondary);
        g.drawFittedText (taken != nullptr ? taken->problem : juce::String ("Drop an audio file here"), dropArea.reduced (12), juce::Justification::centred, 3);
    }

    // What was found.
    for (const auto& row : rows)
    {
        g.setColour (row.colour.withAlpha (row.there ? 0.9f : 0.25f));
        g.fillRoundedRectangle (row.area.toFloat().removeFromLeft (3.0f).reduced (0.0f, 4.0f), 1.5f);
        g.setFont (font (12.0f));
        const bool ticked = row.button.getToggleState();
        g.setColour (row.there && ticked ? colours::textPrimary : colours::textMuted);
        g.drawFittedText (ticked || row.unticked.isEmpty() ? row.detail : row.unticked, row.area.withTrimmedLeft (148), juce::Justification::centredLeft, 1, 0.8f);
    }

    // The copy.
    if (taken != nullptr && taken->plan.valid)
    {
        auto r = resultArea;
        auto bottom = r.removeFromBottom (44);
        if (taken->findings.reverberant)
            drawCurves (g, r.withTrimmedBottom (4).toFloat());
        const bool rough = taken->plan.match < 0.6; // (several spaces at once, or a sound that never lets the room speak)
        g.setColour (rough ? colours::early : colours::textPrimary);
        g.setFont (displayFont (24.0f));
        g.drawText (juce::String (juce::roundToInt (100.0 * taken->plan.match)) + " %", bottom.removeFromLeft (70), juce::Justification::centredLeft);
        g.setFont (font (11.0f));
        g.setColour (colours::textSecondary);
        g.drawFittedText (inForce ? "alike, applied:\nturn what you like"
                          : rough                ? "alike, roughly: several\nspaces, or no pauses"
                                                 : "alike when both\nare listened to", bottom.withTrimmedRight (108), juce::Justification::centredLeft, 2, 1.0f);
    }
}

void SpacePanel::resized()
{
    auto r = getLocalBounds().reduced (14, 10);
    dropArea = r.removeFromLeft (330);
    r.removeFromLeft (22);
    resultArea = r.removeFromRight (320);
    r.removeFromRight (22);
    listArea = r;
    for (auto* a : { &dropArea, &listArea, &resultArea })
        a->removeFromTop (34);
    auto buttons = dropArea.removeFromBottom (28);
    dropArea.removeFromBottom (8);
    browseButton.setBounds (buttons.removeFromLeft (110));
    stopButton.setBounds (browseButton.getBounds());
    buttons.removeFromLeft (12);
    neuralButton.setBounds (buttons.removeFromLeft (120));
    const int h = listArea.getHeight() / kParts;
    for (int i = 0; i < kParts; ++i)
    {
        auto& row = rows[(std::size_t) i];
        row.area = listArea.withHeight (h).translated (0, i * h);
        row.button.setBounds (row.area.withTrimmedLeft (8).withWidth (136).reduced (0, 3));
    }
    applyButton.setBounds (resultArea.withTop (resultArea.getBottom() - 36).withLeft (resultArea.getRight() - 100).withHeight (28));
}
} // namespace zygote::ui
