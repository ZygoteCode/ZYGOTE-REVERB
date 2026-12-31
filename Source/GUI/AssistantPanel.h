#pragma once

#include "GUI/Controls.h"
#include "Plugin/AssistantSession.h"

#include <array>

namespace zygote::ui
{
/** ASSISTANT (v0.5, new in v0.7, docs/ASSISTANT.md): listens to the source, works out settings for it and finds the user's taste from a
    few comparisons of two. A click on a card is heard at once. */
class AssistantPanel final : public juce::Component, private juce::Timer
{
public:
    explicit AssistantPanel (reverb::plugin::AssistantSession& session);
    ~AssistantPanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void visibilityChanged() override { session.setAudible (isVisible()); }
    void mouseDown (const juce::MouseEvent& e) override;
    /** Pulls the state of the session now (tools and tests). */
    void refresh();

private:
    using Slot = reverb::plugin::AssistantSession::Slot;
    using Stage = reverb::plugin::AssistantSession::Stage;

    void timerCallback() override { refresh(); }
    void drawCard (juce::Graphics& g, juce::Rectangle<int> area, Slot slot, const juce::String& title) const;
    void drawTaste (juce::Graphics& g, juce::Rectangle<int> area) const;

    reverb::plugin::AssistantSession& session;
    juce::TextButton listenButton { "LISTEN" }, forgetButton { "FORGET" }, finishButton { "FINISH" }, keepButton { "KEEP" }, backButton { "BACK" }, beforeButton { "HEAR BEFORE" };
    std::array<juce::TextButton, reverb::TasteFinder::kAnswers> answers;
    juce::ComboBox kindBox;
    std::uint64_t seen = ~std::uint64_t {};
    juce::Rectangle<int> sourceArea, compareArea, tasteArea, cardA, cardB;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AssistantPanel)
};
} // namespace zygote::ui
