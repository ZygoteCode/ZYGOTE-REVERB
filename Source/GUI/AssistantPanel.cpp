#include "GUI/AssistantPanel.h"

namespace zygote::ui
{
namespace
{
    constexpr double kListenS = 8.0;
}

AssistantPanel::AssistantPanel (const reverb::SpectrumTap& t, std::function<double()> fs, std::function<double()> bpm,
                                std::function<void (const reverb::Suggestion&)> applyFn)
    : tap (t), sampleRate (std::move (fs)), tempo (std::move (bpm)), apply (std::move (applyFn))
{
    listenButton.onClick = [this] {
        recording.clear();
        readPosition = -1;
        tap.appendSince (reverb::SpectrumTap::Input, readPosition, recording); // (sets the start)
        recording.clear();
        listening = true;
        applyButton.setEnabled (false);
        status = "Listening...";
        startTimerHz (30);
        repaint();
    };
    applyButton.onClick = [this] {
        if (apply && ! suggestion.values.empty())
        {
            apply (suggestion);
            status = "Applied (one undo step). Adjust to taste, or LISTEN again.";
            repaint();
        }
    };
    applyButton.setEnabled (false);
    addAndMakeVisible (listenButton);
    addAndMakeVisible (applyButton);
    setSize (460, 330);
}

AssistantPanel::~AssistantPanel()
{
    stopTimer();
}

void AssistantPanel::timerCallback()
{
    if (! isShowing())
        stopTimer(); // the editor has gone: so may have the analyser feed
    if (! listening || ! isShowing())
        return;
    tap.appendSince (reverb::SpectrumTap::Input, readPosition, recording);
    const double fs = sampleRate ? sampleRate() : 48000.0;
    if ((double) recording.size() >= kListenS * fs)
        finish();
    repaint();
}

void AssistantPanel::finish()
{
    stopTimer();
    listening = false;
    analyse (recording);
}

void AssistantPanel::analyse (const std::vector<float>& mono)
{
    const double fs = sampleRate ? sampleRate() : 48000.0;
    profile = reverb::analyseSource (mono, fs);
    if (! profile.valid)
    {
        status = "Not enough signal (at least 1 s above -60 dBFS). Play the source and try again.";
        return;
    }
    suggestion = reverb::suggestSettings (profile, tempo ? tempo() : 120.0);
    status = "Heard: " + juce::String (profile.kind) + "  (crest " + juce::String (profile.crestDb, 1) + " dB, "
             + juce::String (profile.onsetsPerSecond, 1) + " onsets/s, centroid " + juce::String (juce::roundToInt (profile.centroidHz)) + " Hz)";
    applyButton.setEnabled (true);
}

void AssistantPanel::paint (juce::Graphics& g)
{
    g.fillAll (colours::panelRaised);
    auto r = getLocalBounds().reduced (12);
    g.setFont (font (14.0f, true));
    g.setColour (colours::textPrimary);
    g.drawText ("ASSISTANT", r.removeFromTop (20), juce::Justification::centredLeft);
    r.removeFromTop (36); // buttons
    g.setFont (font (12.0f));
    g.setColour (colours::textSecondary);
    g.drawFittedText (status, r.removeFromTop (36), juce::Justification::topLeft, 2);
    if (listening)
    {
        const double fs = sampleRate ? sampleRate() : 48000.0;
        const float done = (float) juce::jlimit (0.0, 1.0, recording.size() / (kListenS * fs));
        auto bar = r.removeFromTop (8).toFloat();
        g.setColour (colours::panel);
        g.fillRoundedRectangle (bar, 3.0f);
        g.setColour (colours::accent);
        g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * done), 3.0f);
        return;
    }
    g.setFont (font (11.5f));
    for (const auto& reason : suggestion.reasons)
    {
        g.setColour (colours::textPrimary);
        g.drawFittedText (juce::String::fromUTF8 ("\xe2\x80\xa2 ") + juce::String (reason), r.removeFromTop (34), juce::Justification::topLeft, 2);
    }
    g.setColour (colours::textMuted);
    g.setFont (font (10.0f));
    g.drawFittedText ("Rule-based suggestions from the source's level dynamics and spectrum (see the manual); nothing is learned "
                      "or sent anywhere.",
                      getLocalBounds().reduced (12).removeFromBottom (28), juce::Justification::bottomLeft, 2);
}

void AssistantPanel::resized()
{
    auto r = getLocalBounds().reduced (12);
    r.removeFromTop (24);
    auto row = r.removeFromTop (28);
    listenButton.setBounds (row.removeFromLeft (140));
    row.removeFromLeft (8);
    applyButton.setBounds (row.removeFromLeft (100));
}

} // namespace zygote::ui
