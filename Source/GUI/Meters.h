#pragma once

#include "GUI/Theme.h"

#include <array>

namespace zygote::ui
{
/** Vertical level meter (one or two channels, dBFS, peak with hold) or gain-reduction meter
    (bar growing downwards). Ballistics: instantaneous rise, 24 dB/s fall, 1.5 s peak hold. */
class LevelMeter final : public juce::Component
{
public:
    enum class Kind
    {
        Level,
        GainReduction
    };

    LevelMeter (const juce::String& title, Kind kind);

    /** Level: linear peaks per channel. Gain reduction: dB (>= 0) in left, right ignored. */
    void push (float left, float right, int numChannels, float dtSeconds);
    void paint (juce::Graphics&) override;

private:
    float dbToY (float db, juce::Rectangle<float> r) const;

    juce::String title;
    Kind kind;
    int channels = 2;
    std::array<float, 2> display { -120.0f, -120.0f }, hold { -120.0f, -120.0f }, holdTimer { 0.0f, 0.0f };
};

/** v0.5 phase correlation meters of the wet bus and the output: r = sum LR / sqrt(sum L^2 sum R^2)
    over about 300 ms (energy sums integrated with that time constant), shown from -1 (opposite
    phase) through 0 (unrelated, wide) to +1 (mono). Below 0 the bar turns red: mono sums cancel. */
class CorrelationMeter final : public juce::Component
{
public:
    /** Energy sums (L^2, R^2, LR) gathered since the last call, per signal (0 wet, 1 output). */
    void push (const double (&wet)[3], const double (&output)[3], float dtSeconds);
    void paint (juce::Graphics&) override;

private:
    std::array<std::array<double, 3>, 2> sums {};
    std::array<float, 2> shown { 1.0f, 1.0f };
};

} // namespace zygote::ui
