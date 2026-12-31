#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "DSP/Engine/ParameterSpecs.h"

#include <array>

namespace zygote::reverb::plugin
{
/** Version of the saved state layout (stored as an attribute to migrate old sessions).
      1  v0.1 - v0.3
      2  v0.4: "engine" parameter; version 1 states load with the Classic 0.3 engine
      3  v0.5: version 2 states made with the "Current" engine load with Classic 0.4
      4  v0.6: version 3 states made with the "Current" engine load with Classic 0.5
      5  v0.7: version 4 states made with the "Current" engine load with Classic 0.6 */
inline constexpr int kStateVersion = 5;

/** What a parameter that is missing from a state or preset of an earlier version stands for, where that is not
    today's default: the sound engine it was made with, and defaults that v0.6 has changed. False: today's default. */
bool earlierDefault (const juce::String& parameterId, int version, float& plainValue) noexcept;

/** Upper bound of the parameter count (fixed table, sends, EQ parameters), for allocation-free
    snapshots. A test checks numParameters() stays below it. */
inline constexpr int kMaxParameters = 1024;

/** Session-level settings that presets neither store nor apply: bypass and the two safety
    stages (a preset must never switch the Cycle Guard or the output protection off). */
bool isExcludedFromPresets (const juce::String& parameterId);

/** JUCE parameters built from the JUCE-free specification table (Source/DSP/Engine/ParameterSpecs). */
juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

/** Cached raw-value pointers; read() copies every plain value into a fixed array (RT-safe). */
class ParameterReader
{
public:
    explicit ParameterReader (juce::AudioProcessorValueTreeState& state);
    void read (std::array<float, kMaxParameters>& out) const noexcept;
    [[nodiscard]] int size() const noexcept { return count; }

private:
    std::array<std::atomic<float>*, kMaxParameters> raw {};
    int count = 0;
};

} // namespace zygote::reverb::plugin
