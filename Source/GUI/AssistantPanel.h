#pragma once

#include "DSP/Analysis/Assistant.h"
#include "DSP/Analysis/SpectrumTap.h"
#include "GUI/Theme.h"

#include <functional>
#include <vector>

namespace zygote::ui
{
/** v0.5 assistant: LISTEN records 8 s of the input (from the analyser feed), describes the source
    and proposes a setting with its reasons; APPLY sets it in one undoable step. */
class AssistantPanel final : public juce::Component, private juce::Timer
{
public:
    AssistantPanel (const reverb::SpectrumTap& tap, std::function<double()> sampleRate, std::function<double()> tempo,
                    std::function<void (const reverb::Suggestion&)> apply);
    ~AssistantPanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    /** What LISTEN does once it has heard enough: the profile and the suggestion for this recording. */
    void analyse (const std::vector<float>& mono);

private:
    void timerCallback() override;
    void finish();

    const reverb::SpectrumTap& tap;
    std::function<double()> sampleRate, tempo;
    std::function<void (const reverb::Suggestion&)> apply;
    juce::TextButton listenButton { "LISTEN (8 s)" }, applyButton { "APPLY" };
    std::vector<float> recording;
    std::int64_t readPosition = -1;
    bool listening = false;
    reverb::SourceProfile profile;
    reverb::Suggestion suggestion;
    juce::String status { "Play the source (a vocal, a drum loop, a pad...) and press LISTEN." };
};

} // namespace zygote::ui
