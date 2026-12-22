#include "GUI/ShapePanel.h"

#include "GUI/Panels.h"
#include "GUI/Theme.h"

#include <cmath>

namespace zygote::ui
{
namespace
{
    const char* const kTimeIds[] = { "decay", "slope2Time", "slope3Time" };
    const char* const kLevelIds[] = { "", "slope2Level", "slope3Level" };

    juce::Colour slopeColour (int k)
    {
        return k == 0 ? colours::late : (k == 1 ? colours::early : colours::chorus);
    }

    double niceAxis (double seconds)
    {
        for (double s : { 0.5, 1.0, 2.0, 3.0, 5.0, 8.0, 12.0, 20.0, 30.0, 60.0, 120.0 })
            if (seconds <= s)
                return s;
        return 240.0;
    }
} // namespace

DecayShapeCanvas::DecayShapeCanvas (juce::AudioProcessorValueTreeState& s) : state (s)
{
    setTooltip ("Energy decay of the late tail in the mid band. Drag across the plot to draw a decay: it is fitted with up to three "
                "slopes when you let go (the curve shown is what the reverb does). Drag the points to change a slope's level or time.");
    refresh();
    startTimerHz (15);
}

DecayShapeCanvas::~DecayShapeCanvas()
{
    stopTimer();
    release();
}

void DecayShapeCanvas::hold (const char* id)
{
    if (auto* p = state.getParameter (id))
    {
        p->beginChangeGesture();
        held.push_back (p);
    }
}

void DecayShapeCanvas::release()
{
    for (auto* p : held)
        p->endChangeGesture();
    held.clear();
}

reverb::DecaySlopes DecayShapeCanvas::readSlopes() const
{
    auto value = [this] (const char* id) {
        const auto* v = state.getRawParameterValue (id);
        return v != nullptr ? (double) v->load() : 0.0;
    };
    reverb::DecaySlopes d;
    d.count = juce::roundToInt (value ("engine")) == 1 ? 1 : 1 + juce::jlimit (0, 2, juce::roundToInt (value ("slopes"))); // (Classic 0.3 has one)
    d.t60[0] = std::max (0.05, value ("decay"));
    for (int k = 1; k < 3; ++k)
    {
        d.t60[k] = d.t60[0] * value (kTimeIds[k]);
        d.levelDb[k] = value (kLevelIds[k]);
    }
    return d;
}

DecayShapeCanvas::GateView DecayShapeCanvas::readGate() const
{
    auto value = [this] (const char* id) {
        const auto* v = state.getRawParameterValue (id);
        return v != nullptr ? (double) v->load() : 0.0;
    };
    GateView g;
    g.on = value ("gateOn") >= 0.5;
    if (! g.on)
        return {};
    g.closesAt = 1.0e-3 * value ("gateHold");
    g.release = std::max (1.0e-3, 1.0e-3 * value ("gateRelease"));
    if (value ("gateKey") >= 0.5)
    {
        const double threshold = value ("gateThreshold");
        double t = 0.0;
        while (slopes.at (t) > threshold && t < 200.0)
            t = 1.02 * t + 0.002;
        g.closesAt += t;
    }
    return g;
}

double DecayShapeCanvas::GateView::db (double t) const noexcept
{
    if (! on || t <= closesAt)
        return 0.0;
    return 20.0 * std::log10 (1.0e-4 + (1.0 - 1.0e-4) * std::exp (-(t - closesAt) / release)); // (ReverbGate: down to -80 dB)
}

void DecayShapeCanvas::timerCallback()
{
    const auto now = readSlopes();
    bool same = now.count == slopes.count;
    for (int k = 0; k < now.count; ++k)
        same = same && now.t60[k] == slopes.t60[k] && now.levelDb[k] == slopes.levelDb[k];
    if (! same)
    {
        slopes = now;
        repaint();
    }
    if (const auto g = readGate(); ! (g == gate))
    {
        gate = g;
        repaint();
    }
    if (dragged < 0 && drawing.empty()) // the axis stays put under the mouse
    {
        double end = 0.02;
        while (slopes.at (end) > -kRangeDb && end < 200.0)
            end *= 1.05;
        if (const double axis = niceAxis (1.02 * end); axis != axisS)
        {
            axisS = axis;
            repaint();
        }
    }
}

void DecayShapeCanvas::resized()
{
    plot = getLocalBounds().toFloat().reduced (8.0f, 6.0f).withTrimmedLeft (30.0f).withTrimmedBottom (14.0f).withTrimmedTop (14.0f);
}

std::vector<DecayShapeCanvas::Handle> DecayShapeCanvas::handles() const
{
    std::vector<Handle> h;
    double total = 0.0;
    for (int k = 0; k < slopes.count; ++k)
        total += std::pow (10.0, 0.1 * slopes.levelDb[k]);
    const double reference = 10.0 * std::log10 (total);
    for (int k = 0; k < slopes.count; ++k)
    {
        const double level = slopes.levelDb[k] - reference;
        if (k > 0)
            h.push_back ({ k, false, { plot.getX(), yFor (level) } });
        // On the line where it has lost two thirds of what is visible of it.
        const double drop = 0.66 * std::max (6.0, (double) kRangeDb + level);
        const double t = drop * slopes.t60[k] / 60.0;
        const double shown = std::min (t, 0.97 * axisS);
        h.push_back ({ k, true, { xFor (shown), yFor (level - 60.0 * shown / slopes.t60[k]) } });
    }
    return h;
}

int DecayShapeCanvas::handleAt (juce::Point<float> p) const
{
    const auto h = handles();
    int best = -1;
    float distance = 10.0f;
    for (int i = 0; i < (int) h.size(); ++i)
        if (const float d = h[(std::size_t) i].at.getDistanceFrom (p); d < distance)
        {
            distance = d;
            best = i;
        }
    return best;
}

void DecayShapeCanvas::setParameter (const char* id, double plain, bool gesture)
{
    if (auto* p = state.getParameter (id))
    {
        const auto range = p->getNormalisableRange();
        if (gesture)
            p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (juce::jlimit (range.start, range.end, (float) plain)));
        if (gesture)
            p->endChangeGesture();
    }
}

void DecayShapeCanvas::mouseMove (const juce::MouseEvent& e)
{
    if (const int h = handleAt (e.position); h != hovered)
    {
        hovered = h;
        const auto list = handles();
        setMouseCursor (h < 0 ? juce::MouseCursor::CrosshairCursor
                              : (list[(std::size_t) h].time ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::UpDownResizeCursor));
        repaint();
    }
}

void DecayShapeCanvas::mouseDown (const juce::MouseEvent& e)
{
    release();
    dragged = handleAt (e.position);
    drawing.clear();
    if (dragged < 0)
    {
        drawing.push_back (e.position);
        return;
    }
    // Everything the drag may move is one gesture: one undo step, one touch for the host.
    if (const auto h = handles()[(std::size_t) dragged]; ! h.time)
        hold (kLevelIds[h.slope]);
    else if (h.slope > 0)
        hold (kTimeIds[h.slope]);
    else
    {
        hold ("decay");
        for (int k = 1; k < slopes.count; ++k)
            hold (kTimeIds[k]);
    }
}

void DecayShapeCanvas::mouseDrag (const juce::MouseEvent& e)
{
    if (dragged >= 0)
    {
        const auto list = handles();
        if (dragged >= (int) list.size())
            return;
        const auto h = list[(std::size_t) dragged];
        double total = 0.0;
        for (int k = 0; k < slopes.count; ++k)
            total += std::pow (10.0, 0.1 * slopes.levelDb[k]);
        const double reference = 10.0 * std::log10 (total);
        const double db = -kRangeDb * juce::jlimit (0.0f, 1.0f, (e.position.y - plot.getY()) / plot.getHeight());
        if (! h.time)
        {
            // Level of this slope so that its line starts at the mouse (the others keep theirs).
            const double others = total - std::pow (10.0, 0.1 * slopes.levelDb[h.slope]);
            const double share = std::min (std::pow (10.0, 0.1 * db), 0.98);
            setParameter (kLevelIds[h.slope], 10.0 * std::log10 (std::max (share * others / (1.0 - share), 1.0e-7)), false);
        }
        else
        {
            const double t = axisS * juce::jlimit (0.005f, 1.0f, (e.position.x - plot.getX()) / plot.getWidth());
            const double drop = std::max (3.0, 0.66 * std::max (6.0, (double) kRangeDb + slopes.levelDb[h.slope] - reference));
            const double t60 = 60.0 * t / drop;
            if (h.slope == 0)
            {
                // The other slopes are set as multiples of this one: they keep their times.
                setParameter ("decay", t60, false);
                const auto* now = state.getRawParameterValue ("decay");
                for (int k = 1; k < slopes.count && now != nullptr; ++k)
                    setParameter (kTimeIds[k], slopes.t60[k] / now->load(), false);
            }
            else
                setParameter (kTimeIds[h.slope], t60 / slopes.t60[0], false);
        }
        drawn.clear();
        note.clear();
        timerCallback();
        return;
    }
    // Freehand: time only moves forwards, so going back erases.
    const auto p = plot.getConstrainedPoint (e.position);
    while (! drawing.empty() && drawing.back().x >= p.x)
        drawing.pop_back();
    drawing.push_back (p);
    repaint();
}

void DecayShapeCanvas::mouseUp (const juce::MouseEvent&)
{
    dragged = -1;
    release();
    if (drawing.size() < 6 || drawing.back().x - drawing.front().x < 20.0f)
    {
        drawing.clear();
        repaint();
        return;
    }
    // Even samples of the polyline, relative to its first point.
    std::vector<double> t, db;
    drawn.clear();
    const float x0 = drawing.front().x, x1 = drawing.back().x;
    std::size_t segment = 0;
    for (int i = 0; i < 80; ++i)
    {
        const float x = x0 + (x1 - x0) * (float) i / 79.0f;
        while (segment + 2 < drawing.size() && drawing[segment + 1].x < x)
            ++segment;
        const auto a = drawing[segment], b = drawing[segment + 1];
        const float y = a.y + (b.y - a.y) * juce::jlimit (0.0f, 1.0f, (x - a.x) / std::max (b.x - a.x, 1.0e-3f));
        t.push_back (axisS * (x - x0) / plot.getWidth());
        db.push_back (-kRangeDb * (y - plot.getY()) / plot.getHeight());
        drawn.push_back ({ axisS * (x - plot.getX()) / plot.getWidth(), db.back() });
    }
    drawing.clear();
    const auto fit = reverb::fitDecaySlopes (t, db);
    const double distance = reverb::decayDistanceDb (fit, t, db);
    applyFit (fit);
    note = juce::String (fit.count) + (fit.count == 1 ? " slope, " : " slopes, ") + juce::String (distance, 1) + " dB from the drawing";
    if (distance > 3.0)
        note << " (a decay can only get slower, never faster)";
    timerCallback();
    repaint();
}

void DecayShapeCanvas::applyFit (const reverb::DecaySlopes& d)
{
    const OneUndoStep step (state);
    if (const auto* engine = state.getRawParameterValue ("engine"); engine != nullptr && std::lround (engine->load()) == 1)
        setParameter ("engine", 0.0, true); // Classic 0.3 has one slope (Classic 0.4 has them all)
    setParameter ("decay", d.t60[0], true);
    setParameter ("slopes", d.count - 1, true);
    const auto* now = state.getRawParameterValue ("decay");
    const double base = now != nullptr ? (double) now->load() : d.t60[0];
    for (int k = 1; k < d.count; ++k)
    {
        setParameter (kTimeIds[k], d.t60[k] / base, true);
        setParameter (kLevelIds[k], d.levelDb[k], true);
    }
}

void DecayShapeCanvas::paint (juce::Graphics& g)
{
    g.setColour (colours::background.withAlpha (0.6f));
    g.fillRoundedRectangle (plot, 4.0f);
    g.setFont (font (10.0f));
    for (int db = 0; db <= (int) kRangeDb; db += 20)
    {
        const float y = yFor (-db);
        g.setColour (colours::panelEdge.withAlpha (0.5f));
        g.drawHorizontalLine ((int) y, plot.getX(), plot.getRight());
        g.setColour (colours::textMuted);
        g.drawText (juce::String (-db), (int) plot.getX() - 30, (int) y - 6, 26, 12, juce::Justification::right);
    }
    for (int i = 0; i <= 5; ++i)
    {
        const float x = plot.getX() + plot.getWidth() * (float) i / 5.0f;
        g.setColour (colours::panelEdge.withAlpha (0.35f));
        g.drawVerticalLine ((int) x, plot.getY(), plot.getBottom());
        g.setColour (colours::textMuted);
        const double s = axisS * i / 5.0;
        g.drawText (juce::String (s, axisS < 5.0 ? 1 : 0) + " s", (int) x - 24, (int) plot.getBottom() + 1, 48, 12, juce::Justification::centred);
    }
    g.setColour (colours::textSecondary);
    g.drawText ("ENERGY DECAY (dB)  -  drag to draw" + (note.isNotEmpty() ? "   |   " + note : juce::String()),
                juce::Rectangle<float> (plot.getX(), plot.getY() - 14.0f, plot.getWidth(), 12.0f), juce::Justification::centredLeft);

    juce::Graphics::ScopedSaveState clip (g);
    g.reduceClipRegion (plot.expanded (8.0f, 4.0f).toNearestInt());
    double total = 0.0;
    for (int k = 0; k < slopes.count; ++k)
        total += std::pow (10.0, 0.1 * slopes.levelDb[k]);
    const double reference = 10.0 * std::log10 (total);
    if (slopes.count > 1)
        for (int k = 0; k < slopes.count; ++k)
        {
            const double level = slopes.levelDb[k] - reference;
            const double end = std::min (axisS, (kRangeDb + level) * slopes.t60[k] / 60.0);
            if (end <= 0.0)
                continue;
            g.setColour (slopeColour (k).withAlpha (0.55f));
            g.drawLine (juce::Line<float> (plot.getX(), yFor (level), xFor (end), yFor (level - 60.0 * end / slopes.t60[k])), 1.2f);
        }
    auto stroke = [&] (const auto& points, juce::Colour colour) {
        juce::Path p;
        bool first = true;
        for (const auto& q : points)
        {
            first ? p.startNewSubPath (q) : p.lineTo (q);
            first = false;
        }
        const float dashes[] = { 4.0f, 3.0f };
        juce::Path dashed;
        juce::PathStrokeType (1.4f).createDashedStroke (dashed, p, dashes, 2);
        g.setColour (colour);
        g.fillPath (dashed);
    };
    if (! drawing.empty())
        stroke (drawing, colours::textPrimary);
    else if (! drawn.empty())
    {
        std::vector<juce::Point<float>> pixels;
        for (const auto& q : drawn)
            pixels.push_back ({ xFor (q.x), yFor (q.y) });
        stroke (pixels, colours::textMuted);
    }
    auto curveOf = [&] (bool gated) {
        juce::Path curve;
        const int points = gated ? 800 : 200; // (the closing gate is steep)
        for (int i = 0; i <= points; ++i)
        {
            const double t = axisS * i / points, db = slopes.at (t) + (gated ? gate.db (t) : 0.0);
            i == 0 ? curve.startNewSubPath (xFor (t), yFor (db)) : curve.lineTo (xFor (t), yFor (db));
            if (db < -kRangeDb)
                break;
        }
        return curve;
    };
    if (gate.on)
    {
        g.setColour (colours::decayCurve.withAlpha (0.35f));
        g.strokePath (curveOf (false), juce::PathStrokeType (1.4f));
        if (gate.closesAt < axisS)
        {
            const float x = xFor (gate.closesAt);
            const float dashes[] = { 3.0f, 3.0f };
            g.setColour (colours::delay.withAlpha (0.7f));
            g.drawDashedLine (juce::Line<float> (x, plot.getY(), x, plot.getBottom()), dashes, 2, 1.0f);
            const bool fits = x + 90.0f < plot.getRight();
            g.drawText ("GATE CLOSES", juce::Rectangle<float> (fits ? x + 4.0f : x - 94.0f, plot.getY() + 2.0f, 90.0f, 12.0f),
                        fits ? juce::Justification::centredLeft : juce::Justification::centredRight);
        }
    }
    g.setColour (colours::decayCurve);
    g.strokePath (curveOf (gate.on), juce::PathStrokeType (2.2f));
    const auto list = handles();
    for (int i = 0; i < (int) list.size(); ++i)
    {
        const auto& h = list[(std::size_t) i];
        const float r = i == hovered || i == dragged ? 6.0f : 4.5f;
        g.setColour (colours::panel);
        g.fillEllipse (juce::Rectangle<float> (2.0f * r, 2.0f * r).withCentre (h.at));
        g.setColour (slopeColour (h.slope));
        g.drawEllipse (juce::Rectangle<float> (2.0f * r, 2.0f * r).withCentre (h.at), 1.8f);
    }
}

//==================================================================================================
ShapePanel::ShapePanel (juce::AudioProcessorValueTreeState& s)
    : canvas (s),
      slopes (s, "slopes", "Decay Slopes", parameterTooltip ("slopes", "Decay Slopes")),
      decay (s, "decay", "Decay", slopeColour (0), parameterTooltip ("decay", "Decay")),
      slope2Time (s, "slope2Time", "2 Time", slopeColour (1), parameterTooltip ("slope2Time", "Slope 2 Time")),
      slope2Level (s, "slope2Level", "2 Level", slopeColour (1), parameterTooltip ("slope2Level", "Slope 2 Level")),
      slope3Time (s, "slope3Time", "3 Time", slopeColour (2), parameterTooltip ("slope3Time", "Slope 3 Time")),
      slope3Level (s, "slope3Level", "3 Level", slopeColour (2), parameterTooltip ("slope3Level", "Slope 3 Level")),
      shimmer (s, "shimAmount", "Shimmer", colours::pingPong, parameterTooltip ("shimAmount", "Shimmer")),
      shimmerPitch (s, "shimPitch", "Pitch", colours::pingPong, parameterTooltip ("shimPitch", "Shimmer Pitch")),
      shimmerTone (s, "shimTone", "Tone", colours::pingPong, parameterTooltip ("shimTone", "Shimmer Tone")),
      gateOn (s, "gateOn", "GATE", parameterTooltip ("gateOn", "Gate")),
      gateKey (s, "gateKey", "Key", parameterTooltip ("gateKey", "Gate Key")),
      gateThreshold (s, "gateThreshold", "Threshold", colours::delay, parameterTooltip ("gateThreshold", "Gate Threshold")),
      gateHold (s, "gateHold", "Hold", colours::delay, parameterTooltip ("gateHold", "Gate Hold")),
      gateRelease (s, "gateRelease", "Release", colours::delay, parameterTooltip ("gateRelease", "Gate Release")),
      vintageOn (s, "vinOn", "VINTAGE", parameterTooltip ("vinOn", "Vintage Digital")),
      vintageRate (s, "vinRate", "Clock", colours::early, parameterTooltip ("vinRate", "Converter Clock")),
      vintageBits (s, "vinBits", "Bits", colours::early, parameterTooltip ("vinBits", "Converter Bits")),
      vintageAlias (s, "vinAlias", "Aliasing", colours::early, parameterTooltip ("vinAlias", "Aliasing"))
{
    for (auto* c : std::initializer_list<juce::Component*> { &canvas, &slopes, &decay, &slope2Time, &slope2Level, &slope3Time, &slope3Level,
                                                             &shimmer, &shimmerPitch, &shimmerTone, &gateOn, &gateKey, &gateThreshold,
                                                             &gateHold, &gateRelease, &vintageOn, &vintageRate, &vintageBits,
                                                             &vintageAlias })
        addAndMakeVisible (c);
}

void ShapePanel::paint (juce::Graphics& g)
{
    drawPanel (g, getLocalBounds().toFloat());
    g.setColour (colours::late.withAlpha (0.8f));
    g.fillRect (getLocalBounds().toFloat().removeFromTop (2.0f).reduced (8.0f, 0.0f));
    g.setFont (font (12.0f, true));
    g.setColour (colours::late);
    g.drawText ("DECAY SLOPES", slopesArea.withHeight (16), juce::Justification::centredLeft);
    g.setColour (colours::pingPong);
    g.drawText ("SHIMMER", shimmerArea.withHeight (16), juce::Justification::centredLeft);
    g.setColour (colours::delay);
    g.drawText ("GATE", gateArea.withHeight (16), juce::Justification::centredLeft);
    g.setColour (colours::early);
    g.drawText ("VINTAGE DIGITAL", vintageArea.withHeight (16), juce::Justification::centredLeft);
    g.setColour (colours::panelEdge);
    g.drawVerticalLine (vintageArea.getX() - 10, (float) vintageArea.getY(), (float) vintageArea.getBottom());
    g.drawVerticalLine (shimmerArea.getX() - 10, (float) shimmerArea.getY(), (float) shimmerArea.getBottom());
    g.drawVerticalLine (gateArea.getX() - 10, (float) gateArea.getY(), (float) gateArea.getBottom());
}

void ShapePanel::resized()
{
    auto r = getLocalBounds().reduced (10, 8);
    vintageArea = r.removeFromRight (160);
    r.removeFromRight (20);
    gateArea = r.removeFromRight (190);
    r.removeFromRight (20);
    shimmerArea = r.removeFromRight (140);
    r.removeFromRight (20);
    slopesArea = r.removeFromRight (300);
    r.removeFromRight (10);
    canvas.setBounds (r);

    auto place = [] (juce::Component& c, juce::Rectangle<int> cell) { c.setBounds (cell.reduced (3, 2).withSizeKeepingCentre (juce::jmin (cell.getWidth() - 6, 96), cell.getHeight() - 4)); };
    auto s = slopesArea.withTrimmedTop (18);
    auto top = s.removeFromTop (s.getHeight() / 2);
    slopes.setBounds (top.removeFromLeft (130).withSizeKeepingCentre (124, 48));
    place (decay, top.removeFromLeft (100));
    const int w = s.getWidth() / 4;
    for (auto* k : { &slope2Time, &slope2Level, &slope3Time, &slope3Level })
        place (*k, s.removeFromLeft (w));

    auto m = shimmerArea.withTrimmedTop (18);
    auto first = m.removeFromTop (m.getHeight() / 2);
    place (shimmer, first);
    place (shimmerPitch, m.removeFromLeft (m.getWidth() / 2));
    place (shimmerTone, m);

    auto gArea = gateArea.withTrimmedTop (18);
    auto gTop = gArea.removeFromTop (gArea.getHeight() / 2);
    gateOn.setBounds (gTop.removeFromLeft (80).withSizeKeepingCentre (76, 26));
    gateKey.setBounds (gTop.withSizeKeepingCentre (gTop.getWidth() - 4, 48));
    const int gw = gArea.getWidth() / 3;
    place (gateThreshold, gArea.removeFromLeft (gw));
    place (gateHold, gArea.removeFromLeft (gw));
    place (gateRelease, gArea);

    auto v = vintageArea.withTrimmedTop (18);
    auto vTop = v.removeFromTop (v.getHeight() / 2);
    vintageOn.setBounds (vTop.removeFromLeft (vTop.getWidth() / 2).withSizeKeepingCentre (80, 26));
    place (vintageRate, vTop);
    place (vintageBits, v.removeFromLeft (v.getWidth() / 2));
    place (vintageAlias, v);
}

} // namespace zygote::ui
