#include "GUI/AssistantPanel.h"

#include "DSP/Engine/ParameterSpecs.h"

#include <cmath>

namespace zygote::ui
{
namespace
{
    using reverb::Taste;
    const char* const kAnswerNames[] = { "A, BY FAR", "A", "SAME", "B", "B, BY FAR" };
    const std::pair<const char*, const char*> kKinds[] = { { "vocal", "A voice" }, { "drums", "Drums" }, { "plucked", "Plucked or struck" }, { "sustained", "Held notes" }, { "full mix", "A whole mix" } };
    const char* const kAxisNames[] = { "HOW MUCH", "HOW LONG", "HOW NEAR", "HOW BRIGHT" };
    const char* const kAxisEnds[][2] = { { "less", "more" }, { "shorter", "longer" }, { "blended", "in front" }, { "darker", "brighter" } };
    const char* const kAxisWords[] = { "how loud the reverb is", "how long it rings", "how far in front of it the source stands", "how bright it is" };

    juce::String modelName (int algorithm)
    {
        const auto& names = reverb::params::specs()[(std::size_t) reverb::params::algorithm].choices;
        return juce::String (names[(std::size_t) juce::jlimit (0, (int) names.size() - 1, algorithm)]);
    }
} // namespace

AssistantPanel::AssistantPanel (reverb::plugin::AssistantSession& s) : session (s)
{
    listenButton.setTooltip ("Play the source, without other reverb, and press this: ten seconds of the input are listened to. Then thousands of settings are weighed on it.");
    listenButton.onClick = [this] {
        if (const auto stage = session.getStage(); stage == Stage::Listening || stage == Stage::Working)
            session.back(); // (STOP)
        else
            session.listen();
        refresh();
    };
    forgetButton.setTooltip ("Forgets what earlier sessions taught about your taste, for every kind of source. The questions start over.");
    forgetButton.onClick = [this] { session.forgetTaste(); refresh(); };
    finishButton.setTooltip ("Enough questions: hear the setting for your taste as far as it is known.");
    finishButton.onClick = [this] { session.finish(); refresh(); };
    keepButton.setTooltip ("The controls take the setting you hear now, as one undo step. What you have moved yourself in the meantime stays yours.");
    keepButton.onClick = [this] { session.keep(); refresh(); };
    backButton.setTooltip ("Ends the comparison. The controls have never moved: you hear your own setting again.");
    backButton.onClick = [this] { session.back(); refresh(); };
    beforeButton.setTooltip ("The setting from before, at the same loudness.");
    beforeButton.onClick = [this] { session.hear (Slot::Before); refresh(); };
    for (auto* b : { &listenButton, &forgetButton, &finishButton, &keepButton, &backButton, &beforeButton })
        addAndMakeVisible (b);
    for (int i = 0; i < (int) std::size (kKinds); ++i)
        kindBox.addItem (kKinds[i].second, i + 1);
    kindBox.setTooltip ("What was heard. If that is wrong, choose what it is: the questions start over.");
    kindBox.onChange = [this] {
        if (const int i = kindBox.getSelectedId() - 1; i >= 0 && session.getProfile().kind != kKinds[i].first)
        {
            session.setKind (kKinds[i].first);
            refresh();
        }
    };
    addAndMakeVisible (kindBox);
    for (int i = 0; i < (int) answers.size(); ++i)
    {
        auto& b = answers[(std::size_t) i];
        b.setButtonText (kAnswerNames[i]);
        b.setTooltip ("Your answer. The next pair is the one that tells most about your taste.");
        b.onClick = [this, i] { session.answer (i); refresh(); };
        addAndMakeVisible (b);
    }
    refresh();
    startTimerHz (30);
}

AssistantPanel::~AssistantPanel()
{
    stopTimer();
    session.setAudible (false); // (the window closes: the plug-in sounds as its controls say)
}

void AssistantPanel::refresh()
{
    session.update();
    const auto stage = session.getStage();
    if (stage == Stage::Listening || stage == Stage::Working)
        repaint (sourceArea.getUnion (compareArea));
    if (session.getSerial() == seen)
        return;
    seen = session.getSerial();
    const bool comparing = stage == Stage::Comparing, found = stage == Stage::Found;
    listenButton.setButtonText (stage == Stage::Idle ? "LISTEN" : stage == Stage::Listening || stage == Stage::Working ? "STOP" : "LISTEN AGAIN");
    for (auto& b : answers)
        b.setVisible (comparing);
    finishButton.setVisible (comparing && session.getQuestion() > 1);
    beforeButton.setVisible (comparing);
    beforeButton.setToggleState (session.getHeard() == Slot::Before, juce::dontSendNotification);
    keepButton.setVisible (comparing || found);
    backButton.setVisible (comparing || found);
    forgetButton.setVisible (session.getSessionsKnown() > 0 && (comparing || found));
    kindBox.setVisible (comparing || found);
    for (int i = 0; i < (int) std::size (kKinds); ++i)
        if (session.getProfile().kind == kKinds[i].first)
            kindBox.setSelectedId (i + 1, juce::dontSendNotification);
    repaint();
}

void AssistantPanel::mouseDown (const juce::MouseEvent& e)
{
    const auto stage = session.getStage();
    if (stage != Stage::Comparing && stage != Stage::Found)
        return;
    if (cardA.contains (e.getPosition()))
        session.hear (stage == Stage::Found ? Slot::Before : Slot::A);
    else if (cardB.contains (e.getPosition()))
        session.hear (stage == Stage::Found ? Slot::A : Slot::B);
    refresh();
}

void AssistantPanel::drawCard (juce::Graphics& g, juce::Rectangle<int> area, Slot slot, const juce::String& title) const
{
    const bool lit = session.getHeard() == slot;
    const auto r = area.toFloat();
    g.setColour (lit ? colours::accent.withAlpha (0.16f) : colours::background.withAlpha (0.5f));
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (lit ? colours::accent : colours::panelEdge);
    g.drawRoundedRectangle (r.reduced (0.75f), 8.0f, lit ? 2.0f : 1.0f);
    const auto& p = session.getProposal (slot);
    auto text = area.reduced (14, 8);
    auto head = text.removeFromTop (30);
    g.setFont (displayFont (title.length() > 1 ? 17.0f : 24.0f));
    g.setColour (lit ? colours::accent : colours::textPrimary);
    g.drawText (title, head, juce::Justification::centredLeft);
    g.setFont (font (10.0f, true));
    g.setColour (lit ? colours::accent : colours::textMuted);
    g.drawText (lit ? "HEARD NOW" : "CLICK TO HEAR", head, juce::Justification::centredRight);
    g.setFont (font (14.0f, true));
    g.setColour (colours::textPrimary);
    g.drawText (modelName (p.algorithm) + ", " + juce::String (p.decayS, 2) + " s", text.removeFromTop (20), juce::Justification::centredLeft, true);
    g.setFont (font (11.5f));
    g.setColour (colours::textSecondary);
    const auto below = juce::String (std::abs (p.amountLu), 1) + (p.amountLu <= 0.0 ? " LU below the source" : " LU above the source");
    g.drawText (p.amountLu < -60.0 ? juce::String ("no reverb") : below, text.removeFromTop (17), juce::Justification::centredLeft, true);
    g.drawText ("pre-delay " + juce::String (juce::roundToInt (p.preDelayMs)) + " ms, high decay " + juce::String (p.highDecay, 2) + "x", text.removeFromTop (17), juce::Justification::centredLeft, true);

    // Its tail at a glance after a sound has ended: how high it starts, how long it takes to go, and, thinner, the highs.
    const auto plot = text.withTrimmedTop (8).withTrimmedBottom (12).toFloat();
    if (plot.getHeight() < 30.0f || p.amountLu < -60.0)
        return;
    constexpr double kSpan = 4.0, kDeep = 60.0;
    auto at = [&plot] (double s, double dB) { return juce::Point<float> (plot.getX() + plot.getWidth() * (float) (s / kSpan), plot.getY() + plot.getHeight() * (float) juce::jlimit (0.0, 1.0, -dB / kDeep)); };
    g.setColour (colours::panelEdge.withAlpha (0.7f));
    for (int s = 0; s <= (int) kSpan; ++s)
        g.drawVerticalLine ((int) at (s, 0.0).x, plot.getY(), plot.getBottom());
    g.setFont (font (9.0f));
    g.setColour (colours::textMuted);
    for (int s = 0; s <= (int) kSpan; s += 2)
        g.drawText (juce::String (s) + " s", (int) at (s, 0.0).x - (s == 0 ? 0 : s == (int) kSpan ? 24 : 12), (int) plot.getBottom() + 1, 24, 11, s == 0 ? juce::Justification::left : s == (int) kSpan ? juce::Justification::right : juce::Justification::centred);
    const double start = 0.001 * p.preDelayMs;
    auto tail = [&] (double decay) {
        const double fall = 60.0 / std::max (0.05, decay), end = std::min (kSpan, start + (kDeep + p.amountLu) / fall);
        juce::Path line;
        line.startNewSubPath (at (start, p.amountLu));
        line.lineTo (at (end, p.amountLu - fall * (end - start)));
        return line;
    };
    auto body = tail (p.decayS);
    const auto last = body.getCurrentPosition();
    g.setColour ((lit ? colours::accent : colours::textSecondary).withAlpha (0.9f));
    g.strokePath (body, juce::PathStrokeType (2.0f));
    body.lineTo (last.x, plot.getBottom());
    body.lineTo (at (start, p.amountLu).x, plot.getBottom());
    body.closeSubPath();
    g.setColour ((lit ? colours::accent : colours::textSecondary).withAlpha (0.12f));
    g.fillPath (body);
    g.setColour (colours::early.withAlpha (0.8f));
    g.strokePath (tail (p.decayS * p.highDecay), juce::PathStrokeType (1.2f));
}

void AssistantPanel::drawTaste (juce::Graphics& g, juce::Rectangle<int> area) const
{
    const auto taste = session.getTaste();
    const auto spread = session.getSpread();
    const int h = area.getHeight() / Taste::kAxes;
    for (int i = 0; i < Taste::kAxes; ++i)
    {
        auto row = area.removeFromTop (h);
        g.setFont (font (10.5f, true));
        g.setColour (i == session.getAxis() ? colours::accent : colours::textSecondary);
        g.drawText (kAxisNames[i], row.removeFromLeft (84), juce::Justification::centredLeft);
        g.setFont (font (9.5f));
        g.setColour (colours::textMuted);
        g.drawText (kAxisEnds[i][0], row.removeFromLeft (44), juce::Justification::centredRight);
        g.drawText (kAxisEnds[i][1], row.removeFromRight (44), juce::Justification::centredLeft);
        const auto bar = row.toFloat().reduced (8.0f, 0.0f).withSizeKeepingCentre ((float) row.getWidth() - 16.0f, 6.0f);
        g.setColour (colours::background.withAlpha (0.7f));
        g.fillRoundedRectangle (bar, 3.0f);
        auto x = [&bar] (double v) { return bar.getX() + bar.getWidth() * (float) juce::jlimit (0.0, 1.0, 0.5 + 0.5 * v / 1.6); };
        const auto a = (std::size_t) i;
        const float from = x (taste.at[a] - spread[a]), to = x (taste.at[a] + spread[a]);
        g.setColour (colours::accent.withAlpha (0.35f));
        g.fillRoundedRectangle (from, bar.getY(), std::max (6.0f, to - from), bar.getHeight(), 3.0f);
        g.setColour (colours::panelEdge);
        g.drawVerticalLine ((int) bar.getCentreX(), bar.getY() - 3.0f, bar.getBottom() + 3.0f);
        g.setColour (colours::textPrimary);
        g.fillEllipse (juce::Rectangle<float> (9.0f, 9.0f).withCentre ({ x (taste.at[a]), bar.getCentreY() }));
    }
}

void AssistantPanel::paint (juce::Graphics& g)
{
    drawPanel (g, getLocalBounds().toFloat());
    g.setColour (colours::accent.withAlpha (0.8f));
    g.fillRect (getLocalBounds().toFloat().removeFromTop (2.0f).reduced (8.0f, 0.0f));
    const auto stage = session.getStage();
    const bool comparing = stage == Stage::Comparing, found = stage == Stage::Found, working = stage == Stage::Working;
    auto title = [&g] (juce::Rectangle<int> r, const juce::String& text, const juce::String& note) {
        g.setFont (font (12.0f, true));
        g.setColour (colours::accent);
        g.drawText (text, r.removeFromTop (16), juce::Justification::centredLeft);
        g.setFont (font (10.0f));
        g.setColour (colours::textMuted);
        g.drawText (note, r.removeFromTop (14), juce::Justification::centredLeft, true);
    };
    title (sourceArea.withY (sourceArea.getY() - 32), "ASSISTANT", "Hears your source, weighs thousands of settings, then asks you.");
    title (compareArea.withY (compareArea.getY() - 32), found ? "FOR YOUR TASTE" : comparing || working ? "WHICH SUITS THE SOURCE BETTER?" : "COMPARE",
           comparing ? (session.getAxis() < 0 ? juce::String ("First the kind of space. ") : juce::String ("This pair: ") + kAxisWords[juce::jlimit (0, 3, session.getAxis())] + ". ") + "Both at the same loudness; let the source play."
                     : found ? juce::String ("Before and after, at the same loudness.") : juce::String ("Two settings at a time. Your controls stay as they are until KEEP."));
    title (tasteArea.withY (tasteArea.getY() - 32), "YOUR TASTE",
           session.getSessionsKnown() > 0 ? "Learnt from " + juce::String (session.getSessionsKnown()) + (session.getSessionsKnown() == 1 ? " session" : " sessions") + " with this kind of source."
                                          : juce::String ("Against the first proposal. Kept on this computer only."));
    g.setColour (colours::panelEdge);
    for (const auto& r : { compareArea, tasteArea })
        g.drawVerticalLine (r.getX() - 11, (float) r.getY() - 30.0f, (float) getHeight() - 10.0f);

    // The source.
    auto r = sourceArea.withTrimmedTop (38);
    g.setFont (font (11.5f));
    g.setColour (colours::textSecondary);
    if (stage == Stage::Listening)
    {
        auto bar = r.removeFromTop (8).toFloat();
        g.setColour (colours::background.withAlpha (0.6f));
        g.fillRoundedRectangle (bar, 4.0f);
        g.setColour (colours::accent);
        g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * (float) session.getListened()), 4.0f);
        g.setColour (colours::textSecondary);
        g.drawText ("Listening...", r.removeFromTop (22), juce::Justification::centredLeft);
    }
    else if (session.getProblem().isNotEmpty())
    {
        g.setColour (colours::warning);
        g.drawFittedText (session.getProblem(), r.removeFromTop (54), juce::Justification::topLeft, 3);
    }
    else if (comparing || found)
    {
        // Why this setting: the one heard now, or else the first.
        const auto& p = session.getProposal (session.getHeard() == Slot::B ? Slot::B : Slot::A);
        for (const auto& reason : p.reasons)
        {
            const auto line = r.removeFromTop (38);
            g.setColour (colours::accent.withAlpha (0.7f));
            g.fillEllipse (juce::Rectangle<float> (4.0f, 4.0f).withCentre ({ (float) line.getX() + 4.0f, (float) line.getY() + 9.0f }));
            g.setColour (colours::textSecondary);
            g.drawFittedText (juce::String (reason), line.withTrimmedLeft (14), juce::Justification::topLeft, 3, 0.85f);
        }
    }
    else if (! working)
        g.drawFittedText ("Put the plug-in on a track without other reverb, play it and press LISTEN. Your own setting stays among the choices: you never end with less than you had.",
                          r.removeFromTop (72), juce::Justification::topLeft, 4);

    // The two.
    if (comparing || found)
    {
        drawCard (g, cardA, found ? Slot::Before : Slot::A, found ? "BEFORE" : "A");
        drawCard (g, cardB, found ? Slot::A : Slot::B, found ? "FOUND" : "B");
    }
    else
    {
        g.setColour (colours::background.withAlpha (0.35f));
        g.fillRoundedRectangle (cardA.getUnion (cardB).toFloat(), 8.0f);
        g.setFont (font (13.0f));
        g.setColour (colours::textMuted);
        g.drawText (working ? "Weighing settings on your recording..." : "A and B appear here.", cardA.getUnion (cardB), juce::Justification::centred);
    }

    // The taste.
    drawTaste (g, tasteArea.withTrimmedBottom (72));
    if (session.getSettingsWeighed() > 0 && stage != Stage::Listening)
    {
        g.setFont (font (10.0f));
        g.setColour (colours::textMuted);
        juce::String text = juce::String (session.getSettingsWeighed()) + " settings weighed";
        if (comparing)
            text = "Question " + juce::String (session.getQuestion()) + ", " + juce::String (juce::roundToInt (100.0 * session.getSettled())) + " % settled.  " + text;
        g.drawText (text, tasteArea.withTop (tasteArea.getBottom() - 68).withHeight (16), juce::Justification::centredLeft, true);
    }
}

void AssistantPanel::resized()
{
    auto r = getLocalBounds().reduced (14, 10);
    sourceArea = r.removeFromLeft (330);
    r.removeFromLeft (22);
    tasteArea = r.removeFromRight (300);
    r.removeFromRight (22);
    compareArea = r;
    for (auto* a : { &sourceArea, &compareArea, &tasteArea })
        a->removeFromTop (34);
    auto top = sourceArea.withHeight (28);
    listenButton.setBounds (top.removeFromLeft (130));
    top.removeFromLeft (8);
    kindBox.setBounds (top.removeFromLeft (150).reduced (0, 1));
    forgetButton.setBounds (tasteArea.withY (tasteArea.getY() - 34).withHeight (20).removeFromRight (64));

    auto c = compareArea;
    auto row = c.removeFromBottom (30);
    c.removeFromBottom (10);
    cardA = c.removeFromLeft ((c.getWidth() - 12) / 2);
    c.removeFromLeft (12);
    cardB = c;
    const int w = (row.getWidth() - 4 * 6) / 5;
    for (int i = 0; i < (int) answers.size(); ++i)
        answers[(std::size_t) i].setBounds (row.getX() + i * (w + 6), row.getY(), w, row.getHeight());

    auto t = tasteArea.withTop (tasteArea.getBottom() - 46).withHeight (28);
    keepButton.setBounds (t.removeFromRight (64));
    t.removeFromRight (6);
    backButton.setBounds (t.removeFromRight (56));
    t.removeFromRight (6);
    finishButton.setBounds (t.removeFromRight (68));
    t.removeFromRight (6);
    beforeButton.setBounds (t);
}
} // namespace zygote::ui
