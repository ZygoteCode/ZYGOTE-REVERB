#pragma once

#include "GUI/Controls.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace zygote::ui
{
/** Intelligent controls (docs/SMART.md): reverb ducking, transient guard, vocal clarity and
    adaptive damping, each with its controls and a live meter of what it is doing right now
    (gain reduction in dB), plus the state of the sidechain key. Every stage is off at zero amount. */
class SmartPanel final : public juce::Component
{
public:
    explicit SmartPanel (juce::AudioProcessorValueTreeState& state);

    struct Activity
    {
        float duckDb = 0.0f, guardDb = 0.0f, deEssDb = 0.0f, lowMidDb = 0.0f, dampingDb = 0.0f;
        bool sidechainConnected = false, sidechainMissing = false;
        float sidechainPeak = 0.0f; // linear, since the last call
    };
    /** GUI thread, at the meter rate: dt seconds since the last call. */
    void setActivity (const Activity& a, float dt);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Section
    {
        juce::String title, note;
        juce::Colour colour;
        juce::OwnedArray<juce::Component> controls;
        juce::StringArray meterNames;
        std::vector<float> shown;
        juce::Rectangle<int> area, meterArea;
        int columns = 2;
    };
    void addSection (const juce::String& title, const juce::String& note, juce::Colour colour, const juce::StringArray& ids,
                     const juce::StringArray& labels, const juce::StringArray& meterNames, int columns);

    juce::AudioProcessorValueTreeState& state;
    std::vector<std::unique_ptr<Section>> sections;
    juce::String keyStatus;
    juce::Colour keyColour;
    float sidechainSilentS = 0.0f; // how long a connected sidechain has carried no signal
};

} // namespace zygote::ui
