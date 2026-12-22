#pragma once

#include "DSP/Analysis/DecayFit.h"
#include "GUI/Controls.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <vector>

namespace zygote::ui
{
/** Energy decay of the late tail (mid band, dB over seconds) with its slopes. Dragging across the
    plot draws a decay by hand; on release it is fitted with up to three slopes, and the curve shown
    from then on is what the network does, not the drawing. The points on the slopes can be dragged
    too: at the left edge the level of a slope, on the line its decay time. With the gate on, the
    curve is what is heard of the tail after a short hit (keyed by the input: open for the hold time;
    keyed by the wet: open until a tail that starts at 0 dBFS falls below the threshold, plus the hold). */
class DecayShapeCanvas final : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit DecayShapeCanvas (juce::AudioProcessorValueTreeState& state);
    ~DecayShapeCanvas() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    /** Reads the parameters now (tools). */
    void refresh() { timerCallback(); }

private:
    static constexpr float kRangeDb = 60.0f;

    struct Handle
    {
        int slope = 0;
        bool time = false; // false: level at the start, true: decay time
        juce::Point<float> at;
    };

    void timerCallback() override;
    [[nodiscard]] reverb::DecaySlopes readSlopes() const;
    struct GateView // v0.5
    {
        bool on = false;
        double closesAt = 0.0, release = 0.04; // seconds
        bool operator== (const GateView&) const = default;
        [[nodiscard]] double db (double t) const noexcept; // gain at time t
    };
    [[nodiscard]] GateView readGate() const;
    [[nodiscard]] std::vector<Handle> handles() const;
    [[nodiscard]] int handleAt (juce::Point<float> p) const;
    void setParameter (const char* id, double plain, bool gesture);
    void hold (const char* id); // its gesture lasts until release()
    void release();
    void applyFit (const reverb::DecaySlopes& d);
    [[nodiscard]] float xFor (double seconds) const noexcept { return plot.getX() + plot.getWidth() * (float) (seconds / axisS); }
    [[nodiscard]] float yFor (double db) const noexcept { return plot.getY() + plot.getHeight() * juce::jlimit (0.0f, 1.0f, (float) (-db / kRangeDb)); }

    juce::AudioProcessorValueTreeState& state;
    reverb::DecaySlopes slopes;
    GateView gate;
    double axisS = 3.0;
    juce::Rectangle<float> plot;
    std::vector<juce::Point<float>> drawing; // while the mouse is down
    std::vector<juce::Point<double>> drawn;  // the last drawing (seconds, dB), shown behind the fit
    int hovered = -1, dragged = -1;
    std::vector<juce::RangedAudioParameter*> held;
    juce::String note;
};

/** SHAPE panel: decay slopes with their canvas and the shimmer of the late network (v0.4), the gate
    and the vintage converters (v0.5). */
class ShapePanel final : public juce::Component
{
public:
    explicit ShapePanel (juce::AudioProcessorValueTreeState& state);

    void resized() override;
    void paint (juce::Graphics&) override;
    void refresh() { canvas.refresh(); }

private:
    DecayShapeCanvas canvas;
    ChoiceBox slopes;
    Knob decay, slope2Time, slope2Level, slope3Time, slope3Level;
    Knob shimmer, shimmerPitch, shimmerTone;
    Toggle gateOn;                                 // v0.5 gate on the reverb
    ChoiceBox gateKey;
    Knob gateThreshold, gateHold, gateRelease;
    Toggle vintageOn;                              // v0.5 vintage digital converters
    Knob vintageRate, vintageBits, vintageAlias;
    juce::Rectangle<int> gateArea, vintageArea;
    juce::Rectangle<int> slopesArea, shimmerArea;
};

} // namespace zygote::ui
