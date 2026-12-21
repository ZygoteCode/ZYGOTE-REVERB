#pragma once

#include "GUI/Theme.h"

#include "DSP/Engine/ZusteEngine.h"
#include "DSP/Reverb/EarlyReflections/ImageSourceModel.h"

namespace zygote::ui
{
/** Everything the analysis displays show, derived on the message thread from the parameters
    (the same mapping the audio thread uses) plus the stability state published by the DSP.
    These are views of the model, not measurements of a room. */
struct DisplayModel
{
    reverb::EngineSettings settings;
    reverb::ReflectionPattern pattern;
    double sampleRate = 48000.0;
    double mixingTimeS = 0.0;
    int stabilityStatus = 0;
    double gainBound = 0.0, marginDb = 0.0;
    int cycleMask = 0;
    float guardReductionDb = 0.0f;
};

/** Decay time against frequency of the late network (top) and the wet-bus EQ (bottom), kept in
    separate panes with their own units so a decay curve is never read as a frequency response.
    The decay curve is the one the network realises: the same design code as the audio thread, with
    the decay EQ, the decay slopes (dimmer curves) and the losses of the modulated reads. */
class DecayDisplay final : public juce::Component
{
public:
    void setModel (const DisplayModel& m);
    void paint (juce::Graphics&) override;

private:
    reverb::FeedbackDelayNetwork network; // design only, no signal memory
    double networkRate = 0.0;
    std::array<std::vector<float>, reverb::FdnStructure::kMaxSlopes> t60;
    std::vector<float> eqDb;
    int slopes = 1;
    float maxT60 = 4.0f;
    juce::String freezeText;
};

/** Early-reflection pattern: one stem per reflection (left channel up, right down), coloured by
    reflection order, with the pre-delay, the late-tail onset and the perceptual mixing time. */
class EarlyDisplay final : public juce::Component
{
public:
    void setModel (const DisplayModel& m);
    void paint (juce::Graphics&) override;

private:
    reverb::ReflectionPattern pattern;
    double preDelayMs = 0.0, lateStartMs = 0.0, mixingMs = 0.0, earlyDb = 0.0;
    bool earlyOn = true;
};

/** The ZUEIM routing graph: nodes, active routes (width = send level), feedback cycles and the
    stability verdict of the small-gain analysis. */
class GraphDisplay final : public juce::Component
{
public:
    void setModel (const DisplayModel& m);
    void paint (juce::Graphics&) override;

private:
    juce::Point<float> nodePosition (int index, juce::Rectangle<float> area) const;

    reverb::RoutingMatrix routing;
    int status = 0, cycleMask = 0;
    double marginDb = 0.0, gainBound = 0.0;
    float guardDb = 0.0f;
};

} // namespace zygote::ui
