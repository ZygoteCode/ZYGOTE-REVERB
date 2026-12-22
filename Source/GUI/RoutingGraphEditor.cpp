#include "GUI/RoutingGraphEditor.h"

#include "DSP/Engine/ParameterSpecs.h"
#include "GUI/Controls.h"

namespace zygote::ui
{
namespace
{
    const char* const kNames[reverb::kNumNodes] = { "EARLY", "TAIL", "DELAY", "P-PONG", "CHORUS", "FLANGER", "DIFFUSE", "CONV" };
    const char* const kSwitchIds[reverb::kNumNodes] = { "onEarly", "onLate", "onDelay", "onPingPong", "onChorus", "onFlanger", "onDiffusion", "onConv" };
    juce::Colour colourOf (int node)
    {
        static const juce::Colour c[] = { colours::early, colours::late, colours::delay, colours::pingPong,
                                          colours::chorus, colours::flanger, colours::diffusion, colours::convolution };
        return node >= 0 && node < reverb::kNumNodes ? c[node] : colours::input;
    }
    constexpr float kRadius = 30.0f;
} // namespace

RoutingGraphEditor::RoutingGraphEditor (juce::AudioProcessorValueTreeState& s) : state (s)
{
    setTitle ("Routing graph editor");
    startTimerHz (15);
}

RoutingGraphEditor::~RoutingGraphEditor()
{
    stopTimer();
}

juce::Point<float> RoutingGraphEditor::position (int point) const
{
    const auto a = getLocalBounds().toFloat().reduced (kRadius + 6.0f, kRadius + 10.0f);
    if (point == kIn)
        return { a.getX(), a.getCentreY() };
    if (point == kOut)
        return { a.getRight(), a.getCentreY() };
    // Two rows of four between them (the panel is wide and low): reverb nodes above, effects below,
    // the bottom row shifted half a step so that edges between rows stay apart.
    const int row = point / 4, column = point % 4;
    const float span = a.getWidth() - 2.0f * 150.0f, step = span / 3.6f;
    const float x = a.getX() + 150.0f + step * (column + (row == 1 ? 0.6f : 0.0f));
    const float y = a.getY() + a.getHeight() * (row == 0 ? 0.12f : 0.82f);
    return { x, y };
}

int RoutingGraphEditor::nodeAt (juce::Point<float> p) const
{
    for (int i = 0; i < kPoints; ++i)
        if (p.getDistanceFrom (position (i)) <= kRadius)
            return i;
    return -1;
}

juce::RangedAudioParameter* RoutingGraphEditor::sendParameter (int source, int destination) const
{
    // Source: a node or the input (kInputSource == kNumNodes); destination: a node or the wet output.
    const int src = source == kIn ? reverb::kInputSource : source;
    const int dst = destination == kOut ? reverb::kWetOutput : destination;
    const int index = reverb::params::sendIndex (src, dst);
    if (index < 0)
        return nullptr;
    return dynamic_cast<juce::RangedAudioParameter*> (state.getParameter (juce::String (reverb::params::specs()[(std::size_t) index].id)));
}

float RoutingGraphEditor::sendLevel (int source, int destination) const
{
    if (auto* p = sendParameter (source, destination))
        return p->getValue();
    return 0.0f;
}

void RoutingGraphEditor::setSend (int source, int destination, float level)
{
    if (auto* p = sendParameter (source, destination))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, level));
        p->endChangeGesture();
    }
}

juce::Path RoutingGraphEditor::edgePath (int source, int destination) const
{
    const auto p0 = position (source), p1 = position (destination);
    const auto d = p1 - p0;
    const float len = std::max (1.0f, d.getDistanceFromOrigin());
    const auto u = d / len, normal = juce::Point<float> (-u.y, u.x);
    const auto a = p0 + u * kRadius, b = p1 - u * kRadius;
    // Edges bend a little (both directions of a pair stay apart).
    const auto mid = (a + b) * 0.5f + normal * (0.12f * len);
    juce::Path path;
    path.startNewSubPath (a);
    path.quadraticTo (mid, b);
    return path;
}

bool RoutingGraphEditor::edgeAt (juce::Point<float> p, int& source, int& destination) const
{
    float best = 8.0f;
    bool found = false;
    for (int s = 0; s < kPoints; ++s)
        for (int d = 0; d < kPoints; ++d)
        {
            if (s == d || s == kOut || d == kIn || sendParameter (s, d) == nullptr || sendLevel (s, d) <= 0.0f)
                continue;
            juce::Point<float> nearest;
            edgePath (s, d).getNearestPoint (p, nearest);
            if (const float dist = nearest.getDistanceFrom (p); dist < best)
            {
                best = dist;
                source = s;
                destination = d;
                found = true;
            }
        }
    return found;
}

void RoutingGraphEditor::paint (juce::Graphics& g)
{
    g.setColour (colours::background.withAlpha (0.6f));
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 4.0f);
    // Edges first.
    for (int s = 0; s < kPoints; ++s)
        for (int d = 0; d < kPoints; ++d)
        {
            if (s == d || s == kOut || d == kIn)
                continue;
            const float level = sendLevel (s, d);
            if (level <= 0.0f || sendParameter (s, d) == nullptr)
                continue;
            const bool selected = s == selectedSource && d == selectedDestination;
            const auto path = edgePath (s, d);
            g.setColour (colourOf (s == kIn ? -1 : s).withAlpha (selected ? 1.0f : 0.75f));
            g.strokePath (path, juce::PathStrokeType (1.0f + 5.0f * level + (selected ? 1.5f : 0.0f)));
            // Arrow head and level.
            const auto end = path.getPointAlongPath (path.getLength() - 1.0f), before = path.getPointAlongPath (path.getLength() - 12.0f);
            juce::Path head;
            head.addArrow ({ before, end }, 0.0f, 10.0f, 10.0f);
            g.fillPath (head);
            if (selected)
            {
                const auto at = path.getPointAlongPath (path.getLength() * 0.5f);
                g.setFont (font (11.0f, true));
                g.setColour (colours::textPrimary);
                g.drawText (juce::String (juce::roundToInt (level * 100.0f)) + " %", juce::Rectangle<float> (at.x - 30.0f, at.y - 20.0f, 60.0f, 16.0f),
                            juce::Justification::centred);
            }
        }
    if (dragFrom >= 0 && ! draggingLevel)
    {
        g.setColour (colours::textPrimary.withAlpha (0.6f));
        g.drawArrow ({ position (dragFrom), dragTo }, 2.0f, 10.0f, 10.0f);
    }
    // Nodes.
    for (int i = 0; i < kPoints; ++i)
    {
        const auto c = position (i);
        const bool on = i >= reverb::kNumNodes || (state.getRawParameterValue (kSwitchIds[i]) != nullptr && state.getRawParameterValue (kSwitchIds[i])->load() >= 0.5f);
        const auto col = i == kIn || i == kOut ? colours::input : colourOf (i);
        g.setColour (colours::panelRaised);
        g.fillEllipse (juce::Rectangle<float> (2.0f * kRadius, 2.0f * kRadius).withCentre (c));
        g.setColour (col.withAlpha (on ? 1.0f : 0.3f));
        g.drawEllipse (juce::Rectangle<float> (2.0f * kRadius, 2.0f * kRadius).withCentre (c), on ? 2.5f : 1.2f);
        g.setFont (font (10.5f, true));
        g.setColour (on ? colours::textPrimary : colours::textMuted);
        g.drawText (i == kIn ? "INPUT" : (i == kOut ? "OUTPUT" : kNames[i]), juce::Rectangle<float> (2.0f * kRadius + 20.0f, 16.0f).withCentre (c),
                    juce::Justification::centred);
    }
    g.setFont (font (10.0f));
    g.setColour (colours::textMuted);
    g.drawText ("Drag node to node: new send  |  click a send, then wheel or drag: level  |  double-click a send: delete  |  "
                "double-click a node: on / off",
                getLocalBounds().removeFromBottom (16), juce::Justification::centred);
}

void RoutingGraphEditor::mouseDown (const juce::MouseEvent& e)
{
    const auto p = e.position;
    int s = -1, d = -1;
    if (const int node = nodeAt (p); node >= 0 && node != kOut)
    {
        dragFrom = node;
        dragTo = p;
        draggingLevel = false;
        return;
    }
    if (edgeAt (p, s, d))
    {
        selectedSource = s;
        selectedDestination = d;
        if (e.mods.isPopupMenu())
        {
            juce::PopupMenu menu;
            for (int v : { 25, 50, 75, 100 })
                menu.addItem (v, juce::String (v) + " %");
            menu.addSeparator();
            menu.addItem (1, "Delete");
            menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (*this).withMousePosition(),
                                [safe = juce::Component::SafePointer<RoutingGraphEditor> (this), s, d] (int chosen) {
                                    if (safe != nullptr && chosen > 0)
                                        safe->setSend (s, d, chosen == 1 ? 0.0f : (float) chosen / 100.0f);
                                });
            return;
        }
        dragStartLevel = sendLevel (s, d);
        draggingLevel = true;
        if (auto* param = sendParameter (s, d))
            param->beginChangeGesture();
    }
    else
    {
        selectedSource = selectedDestination = -1;
    }
    repaint();
}

void RoutingGraphEditor::mouseDrag (const juce::MouseEvent& e)
{
    if (draggingLevel && selectedSource >= 0)
    {
        if (auto* param = sendParameter (selectedSource, selectedDestination))
            param->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, dragStartLevel - (float) e.getDistanceFromDragStartY() / 200.0f));
    }
    else if (dragFrom >= 0)
    {
        dragTo = e.position;
    }
    repaint();
}

void RoutingGraphEditor::mouseUp (const juce::MouseEvent& e)
{
    if (draggingLevel && selectedSource >= 0)
    {
        if (auto* param = sendParameter (selectedSource, selectedDestination))
            param->endChangeGesture();
    }
    else if (dragFrom >= 0)
    {
        const int to = nodeAt (e.position);
        if (to >= 0 && to != dragFrom && to != kIn && sendParameter (dragFrom, to) != nullptr)
        {
            const OneUndoStep step (state); // the connection and the node it may switch on
            if (sendLevel (dragFrom, to) <= 0.0f)
                setSend (dragFrom, to, 1.0f);
            selectedSource = dragFrom;
            selectedDestination = to;
            if (to < reverb::kNumNodes)
                if (auto* on = state.getParameter (kSwitchIds[to]); on != nullptr && on->getValue() < 0.5f)
                {
                    on->beginChangeGesture();
                    on->setValueNotifyingHost (1.0f);
                    on->endChangeGesture();
                }
        }
    }
    dragFrom = -1;
    draggingLevel = false;
    repaint();
}

void RoutingGraphEditor::mouseDoubleClick (const juce::MouseEvent& e)
{
    int s = -1, d = -1;
    if (const int node = nodeAt (e.position); node >= 0 && node < reverb::kNumNodes)
    {
        if (auto* on = state.getParameter (kSwitchIds[node]))
        {
            on->beginChangeGesture();
            on->setValueNotifyingHost (on->getValue() >= 0.5f ? 0.0f : 1.0f);
            on->endChangeGesture();
        }
    }
    else if (edgeAt (e.position, s, d))
    {
        setSend (s, d, 0.0f);
        selectedSource = selectedDestination = -1;
    }
    repaint();
}

void RoutingGraphEditor::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    if (selectedSource < 0)
        return;
    setSend (selectedSource, selectedDestination, sendLevel (selectedSource, selectedDestination) + wheel.deltaY * 0.1f);
    repaint();
}

} // namespace zygote::ui
