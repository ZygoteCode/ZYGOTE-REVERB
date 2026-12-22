#include "GUI/Displays.h"

#include "DSP/Filters/Biquad.h"

namespace zygote::ui
{
namespace
{
    constexpr int kPoints = 240;
    constexpr double kFMin = 20.0, kFMax = 20000.0;

    double freqAt (int i) { return kFMin * std::pow (kFMax / kFMin, (double) i / (kPoints - 1)); }

    float xForFreq (double f, juce::Rectangle<float> r)
    {
        return r.getX() + r.getWidth() * (float) (std::log (f / kFMin) / std::log (kFMax / kFMin));
    }

    void drawFrequencyGrid (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setFont (font (10.0f));
        for (double f : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 })
        {
            const float x = xForFreq (f, r);
            g.setColour (colours::panelEdge.withAlpha (0.6f));
            g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
            g.setColour (colours::textMuted);
            g.drawText (f >= 1000.0 ? juce::String (f / 1000.0, 0) + "k" : juce::String ((int) f), (int) x - 15,
                        (int) r.getBottom() + 1, 30, 12, juce::Justification::centred);
        }
    }
} // namespace

//==================================================================================================
void DecayDisplay::setModel (const DisplayModel& m)
{
    const auto& late = m.settings.late;
    const double fs = m.sampleRate;
    if (fs != networkRate)
    {
        network.prepareForDesign (fs, 0.35);
        networkRate = fs;
    }
    reverb::configureLateNetwork (network, late, fs);
    const auto lc = reverb::designCut (reverb::CutType::LowCut, m.settings.wetLowCutHz, fs, m.settings.matching);
    const auto hc = reverb::designCut (reverb::CutType::HighCut, m.settings.wetHighCutHz, fs, m.settings.matching);

    slopes = juce::jlimit (1, (int) t60.size(), late.structure.slopes);
    eqDb.assign (kPoints, 0.0f);
    maxT60 = 1.0f;
    for (int k = 0; k < (int) t60.size(); ++k)
        t60[(std::size_t) k].assign (k < slopes ? kPoints : 0, 0.0f);
    for (int i = 0; i < kPoints; ++i)
    {
        const double f = std::min (freqAt (i), 0.49 * fs);
        const double w = reverb::kTwoPi * f / fs;
        for (int k = 0; k < slopes; ++k)
        {
            auto& t = t60[(std::size_t) k][(std::size_t) i];
            t = (float) std::min (network.reverberationTime (f, k), 120.0);
            maxT60 = std::max (maxT60, t);
        }
        double eq = 0.0;
        if (m.settings.wetLowCutHz > 20.5)
            eq += 20.0 * std::log10 (std::abs (lc.response (w)));
        if (m.settings.wetHighCutHz < 19999.0)
            eq += 20.0 * std::log10 (std::abs (hc.response (w)));
        eqDb[(std::size_t) i] = (float) eq;
    }
    maxT60 = std::ceil (maxT60 * 1.15f);
    freezeText = {};
    if (late.freeze)
        switch (late.freezeMode)
        {
            case reverb::FreezeMode::Freeze:       freezeText = "FREEZE: tail held, input muted"; break;
            case reverb::FreezeMode::Infinite:     freezeText = "INFINITE: tail held, input added"; break;
            case reverb::FreezeMode::NearInfinite: freezeText = "NEAR-INFINITE: 90 s decay, input added"; break;
            case reverb::FreezeMode::KillInput:    freezeText = "KILL INPUT: input muted, tail decays"; break;
            case reverb::FreezeMode::Count:        break;
        }
    repaint();
}

void DecayDisplay::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat().reduced (10.0f, 8.0f);
    auto top = area.removeFromTop (area.getHeight() * 0.62f).withTrimmedLeft (34.0f).withTrimmedBottom (16.0f);
    area.removeFromTop (6.0f);
    auto bottom = area.withTrimmedLeft (34.0f).withTrimmedBottom (14.0f);

    g.setColour (colours::background.withAlpha (0.6f));
    g.fillRoundedRectangle (top, 4.0f);
    g.fillRoundedRectangle (bottom, 4.0f);
    drawFrequencyGrid (g, top);
    drawFrequencyGrid (g, bottom);

    // Decay pane.
    g.setFont (font (10.0f));
    for (int k = 0; k <= 4; ++k)
    {
        const float v = maxT60 * (float) k / 4.0f;
        const float y = top.getBottom() - top.getHeight() * (float) k / 4.0f;
        g.setColour (colours::panelEdge.withAlpha (0.5f));
        g.drawHorizontalLine ((int) y, top.getX(), top.getRight());
        g.setColour (colours::textMuted);
        g.drawText (juce::String (v, v < 10.0f ? 1 : 0) + "s", (int) top.getX() - 34, (int) y - 6, 30, 12, juce::Justification::right);
    }
    g.setColour (colours::textSecondary);
    const juce::String title = slopes > 1 ? "DECAY TIME T60 (late tail, " + juce::String (slopes) + " slopes)" : juce::String ("DECAY TIME T60 (late tail)");
    g.drawText (freezeText.isNotEmpty() ? title + "  -  " + freezeText : title, top.reduced (6.0f, 4.0f).toNearestInt(),
                juce::Justification::topLeft);
    for (int k = slopes - 1; k >= 0 && ! t60[0].empty(); --k)
    {
        const auto& curve = t60[(std::size_t) k];
        juce::Path p;
        for (int i = 0; i < kPoints; ++i)
        {
            const float x = top.getX() + top.getWidth() * (float) i / (kPoints - 1);
            const float y = top.getBottom() - top.getHeight() * juce::jlimit (0.0f, 1.0f, curve[(std::size_t) i] / maxT60);
            i == 0 ? p.startNewSubPath (x, y) : p.lineTo (x, y);
        }
        if (k == 0)
        {
            juce::Path fill (p);
            fill.lineTo (top.getRight(), top.getBottom());
            fill.lineTo (top.getX(), top.getBottom());
            fill.closeSubPath();
            g.setColour (colours::decayCurve.withAlpha (0.12f));
            g.fillPath (fill);
        }
        g.setColour (colours::decayCurve.withAlpha (k == 0 ? 1.0f : 0.5f));
        g.strokePath (p, juce::PathStrokeType (k == 0 ? 2.0f : 1.4f));
        if (k > 0) // name of the slope at the left end of its curve
            g.drawText (juce::String (k + 1), juce::Rectangle<float> (top.getX() + 4.0f, juce::jlimit (top.getY() + 14.0f, top.getBottom() - 12.0f, top.getBottom() - top.getHeight() * curve[0] / maxT60 - 6.0f), 12.0f, 12.0f), juce::Justification::centredLeft);
    }

    // EQ pane (dB): -24 .. +6.
    auto yForDb = [&bottom] (float db) { return bottom.getY() + bottom.getHeight() * (6.0f - juce::jlimit (-24.0f, 6.0f, db)) / 30.0f; };
    for (float db : { 0.0f, -12.0f, -24.0f })
    {
        g.setColour (colours::panelEdge.withAlpha (0.5f));
        g.drawHorizontalLine ((int) yForDb (db), bottom.getX(), bottom.getRight());
        g.setColour (colours::textMuted);
        g.drawText (juce::String ((int) db) + " dB", (int) bottom.getX() - 34, (int) yForDb (db) - 6, 32, 12, juce::Justification::right);
    }
    g.setColour (colours::textSecondary);
    g.drawText ("WET EQ (frequency response)", bottom.reduced (6.0f, 4.0f).toNearestInt(), juce::Justification::topLeft);
    if (! eqDb.empty())
    {
        juce::Path p;
        for (int i = 0; i < kPoints; ++i)
        {
            const float x = bottom.getX() + bottom.getWidth() * (float) i / (kPoints - 1);
            const float y = yForDb (eqDb[(std::size_t) i]);
            i == 0 ? p.startNewSubPath (x, y) : p.lineTo (x, y);
        }
        g.setColour (colours::eqCurve);
        g.strokePath (p, juce::PathStrokeType (1.6f));
    }
}

//==================================================================================================
void EarlyDisplay::setModel (const DisplayModel& m)
{
    pattern = m.pattern;
    preDelayMs = m.settings.preDelayS * 1000.0;
    lateStartMs = (m.settings.preDelayS + m.settings.lateOffsetS) * 1000.0;
    mixingMs = m.mixingTimeS * 1000.0;
    earlyDb = m.settings.earlyLevelDb;
    earlyOn = m.settings.routing.enabled[(std::size_t) reverb::Node::EarlyReflections] && earlyDb > -90.0;
    repaint();
}

void EarlyDisplay::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (10.0f, 8.0f).withTrimmedLeft (34.0f).withTrimmedBottom (16.0f);
    g.setColour (colours::background.withAlpha (0.6f));
    g.fillRoundedRectangle (r, 4.0f);
    const double spanMs = std::max (60.0, std::ceil ((preDelayMs + 160.0) / 20.0) * 20.0);
    auto xForMs = [&] (double ms) { return r.getX() + r.getWidth() * (float) (ms / spanMs); };
    const float mid = r.getCentreY();

    g.setFont (font (10.0f));
    for (double ms = 0.0; ms <= spanMs; ms += spanMs > 200.0 ? 50.0 : 20.0)
    {
        const float x = xForMs (ms);
        g.setColour (colours::panelEdge.withAlpha (0.5f));
        g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
        g.setColour (colours::textMuted);
        const auto place = juce::Rectangle<int> ((int) x - 20, (int) r.getBottom() + 1, 40, 12).constrainedWithin (getLocalBounds());
        g.drawText (juce::String ((int) ms) + " ms", place, juce::Justification::centred);
    }
    g.setColour (colours::panelEdge);
    g.drawHorizontalLine ((int) mid, r.getX(), r.getRight());
    g.setColour (colours::textSecondary);
    g.drawText ("EARLY REFLECTIONS (image-source model)  L up / R down", r.reduced (6.0f, 4.0f).toNearestInt(), juce::Justification::topLeft);

    auto marker = [&] (double ms, juce::Colour c, const juce::String& text) {
        const float x = xForMs (ms);
        g.setColour (c.withAlpha (0.8f));
        const float dashes[] = { 4.0f, 3.0f };
        g.drawDashedLine (juce::Line<float> (x, r.getY() + 14.0f, x, r.getBottom()), dashes, 2, 1.0f);
        g.drawText (text, (int) x + 3, (int) r.getBottom() - 14, 120, 12, juce::Justification::left);
    };
    marker (preDelayMs, colours::textSecondary, "pre-delay");
    marker (lateStartMs, colours::late, "tail onset");
    marker (preDelayMs + mixingMs, colours::textMuted, "mixing time");

    if (! earlyOn)
    {
        g.setColour (colours::textMuted);
        g.drawText ("early reflections off for this model / routing", r.toNearestInt(), juce::Justification::centred);
        return;
    }
    const float scale = (float) reverb::dbToAmplitude (earlyDb);
    auto stems = [&] (const std::array<reverb::ReflectionTap, reverb::ReflectionPattern::kMaxTaps>& taps, int n, float direction) {
        for (int i = 0; i < n; ++i)
        {
            const auto& t = taps[(std::size_t) i];
            const float x = xForMs (preDelayMs + t.delaySeconds * 1000.0);
            const float db = (float) reverb::amplitudeToDb (t.gain * scale);
            const float h = (r.getHeight() * 0.45f) * juce::jlimit (0.0f, 1.0f, (db + 48.0f) / 48.0f);
            const juce::Colour c = t.order <= 1 ? colours::early : (t.order == 2 ? colours::early.darker (0.3f) : colours::early.darker (0.6f));
            g.setColour (c);
            g.drawLine (x, mid, x, mid - direction * h, 1.6f);
        }
    };
    stems (pattern.left, pattern.numLeft, 1.0f);
    stems (pattern.right, pattern.numRight, -1.0f);
}

//==================================================================================================
void GraphDisplay::setModel (const DisplayModel& m)
{
    routing = m.settings.routing;
    status = m.stabilityStatus;
    cycleMask = m.cycleMask;
    marginDb = m.marginDb;
    gainBound = m.gainBound;
    guardDb = m.guardReductionDb;
    repaint();
}

juce::Point<float> GraphDisplay::nodePosition (int index, juce::Rectangle<float> a) const
{
    // Input on the left, output on the right, the effect nodes on an arc between them.
    if (index == reverb::kInputSource)
        return { a.getX() + 40.0f, a.getCentreY() };
    if (index == reverb::kNumNodes + 1)
        return { a.getRight() - 40.0f, a.getCentreY() };
    const float t = (float) index / (reverb::kNumNodes - 1);
    const float angle = juce::MathConstants<float>::pi * (1.0f - t);
    return { a.getCentreX() + std::cos (angle) * (a.getWidth() * 0.5f - 130.0f),
             a.getCentreY() - std::sin (angle) * (a.getHeight() * 0.5f - 30.0f) + 18.0f };
}

void GraphDisplay::paint (juce::Graphics& g)
{
    auto a = getLocalBounds().toFloat().reduced (10.0f, 8.0f);
    g.setColour (colours::background.withAlpha (0.6f));
    g.fillRoundedRectangle (a, 4.0f);
    auto area = a.reduced (8.0f, 22.0f);
    const int outIndex = reverb::kNumNodes + 1;

    auto pos = [&] (int i) { return nodePosition (i, area); };
    auto drawEdge = [&] (juce::Point<float> p0, juce::Point<float> p1, float level, juce::Colour c, bool back) {
        juce::Path path;
        const auto midPt = (p0 + p1) * 0.5f;
        const auto normal = juce::Point<float> (p1.y - p0.y, p0.x - p1.x) * (back ? 0.25f : 0.12f);
        path.startNewSubPath (p0);
        path.quadraticTo (midPt + normal, p1);
        g.setColour (c.withAlpha (0.25f + 0.65f * level));
        g.strokePath (path, juce::PathStrokeType (1.0f + 3.0f * level));
    };

    for (int s = 0; s <= reverb::kNumNodes; ++s)
        for (int d = 0; d <= reverb::kNumNodes; ++d)
        {
            const double send = routing.activeSend (s, d);
            if (send <= 0.0)
                continue;
            const bool toOut = d == reverb::kWetOutput;
            const bool inCycle = s < reverb::kNumNodes && d < reverb::kNumNodes && ((cycleMask >> s) & 1) && ((cycleMask >> d) & 1);
            juce::Colour c = s == reverb::kInputSource ? colours::input : nodeColour (s);
            if (inCycle)
                c = (status == 2) ? colours::warning : colours::diffusion;
            const bool backEdge = s != reverb::kInputSource && ! toOut && s > d; // carries the one-sample delay
            drawEdge (pos (s), pos (toOut ? outIndex : d), (float) send, c, backEdge);
        }

    auto drawNode = [&] (int i, const juce::String& label, juce::Colour c, bool enabled) {
        const auto p = pos (i);
        auto box = juce::Rectangle<float> (92.0f, 26.0f).withCentre (p);
        g.setColour (colours::panelRaised.withAlpha (enabled ? 1.0f : 0.5f));
        g.fillRoundedRectangle (box, 6.0f);
        g.setColour (c.withAlpha (enabled ? 1.0f : 0.35f));
        g.drawRoundedRectangle (box, 6.0f, i < reverb::kNumNodes && ((cycleMask >> i) & 1) ? 2.2f : 1.2f);
        g.setFont (font (11.0f, true));
        g.setColour (enabled ? colours::textPrimary : colours::textMuted);
        g.drawText (label, box.toNearestInt(), juce::Justification::centred);
    };
    drawNode (reverb::kInputSource, "INPUT", colours::input, true);
    drawNode (outIndex, "OUTPUT", colours::output, true);
    static const char* labels[reverb::kNumNodes] = { "EARLY", "TAIL", "DELAY", "PING-PONG", "CHORUS", "FLANGER", "DIFFUSER", "CONVOLUTION" };
    for (int n = 0; n < reverb::kNumNodes; ++n)
        drawNode (n, labels[n], nodeColour (n), routing.enabled[(std::size_t) n]);

    // Verdict of the stability analysis.
    juce::String verdict;
    juce::Colour vc = colours::ok;
    if (status == 0)
        verdict = "NO FEEDBACK BETWEEN NODES  -  stable";
    else if (status == 1)
        verdict = "FEEDBACK CYCLE  -  stable by small-gain bound (margin " + juce::String (marginDb, 1) + " dB)";
    else
    {
        verdict = "FEEDBACK CYCLE  -  stability NOT guaranteed (bound " + juce::String (20.0 * std::log10 (std::max (gainBound, 1.0e-9)), 1)
                  + " dB over unity): Cycle Guard protects";
        vc = colours::warning;
    }
    if (guardDb > 0.1f)
        verdict << "  |  guard active -" << juce::String (guardDb, 1) << " dB";
    g.setFont (font (11.0f, true));
    g.setColour (vc);
    g.drawText (verdict, a.reduced (8.0f, 4.0f).toNearestInt(), juce::Justification::bottomLeft);
    g.setColour (colours::textSecondary);
    g.drawText ("ZUEIM ROUTING GRAPH", a.reduced (8.0f, 4.0f).toNearestInt(), juce::Justification::topLeft);
}

} // namespace zygote::ui
