#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "DSP/Routing/InteractionMatrix.h"
#include "GUI/Theme.h"

#include <array>

namespace zygote::ui
{
/** v0.5 graphical routing editor: the input on the left, the output on the right, the eight nodes
    on an arc between them; every send above zero is a curve whose thickness follows its level.
    Drag from one node to another: a send at 100 % (an existing one is kept). Click a curve to
    select it, then the wheel or a vertical drag sets its level; double-click deletes it; the
    right button offers levels. Double-click a node switches it on or off. Every change goes
    through the parameters (undoable, automatable). */
class RoutingGraphEditor final : public juce::Component, private juce::Timer
{
public:
    explicit RoutingGraphEditor (juce::AudioProcessorValueTreeState& state);
    ~RoutingGraphEditor() override;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    static constexpr int kPoints = reverb::kNumNodes + 2; // input, the nodes, output
    static constexpr int kIn = reverb::kNumNodes, kOut = reverb::kNumNodes + 1;
    void timerCallback() override { repaint(); }
    [[nodiscard]] juce::Point<float> position (int point) const;
    [[nodiscard]] int nodeAt (juce::Point<float> p) const;
    [[nodiscard]] juce::Path edgePath (int source, int destination) const;
    [[nodiscard]] juce::RangedAudioParameter* sendParameter (int source, int destination) const;
    [[nodiscard]] float sendLevel (int source, int destination) const; // 0 .. 1
    void setSend (int source, int destination, float level);
    [[nodiscard]] bool edgeAt (juce::Point<float> p, int& source, int& destination) const;

    juce::AudioProcessorValueTreeState& state;
    int selectedSource = -1, selectedDestination = -1;
    int dragFrom = -1;
    juce::Point<float> dragTo;
    float dragStartLevel = 0.0f;
    bool draggingLevel = false;
};

} // namespace zygote::ui
