#include "GUI/EqDisplay.h"

#include "DSP/Engine/ParameterSpecs.h"
#include "DSP/Reverb/ReverbSetup.h"
#include "GUI/Theme.h"

#include <algorithm>
#include <cmath>

namespace zygote::ui
{
namespace
{
    namespace params = reverb::params;
    constexpr double kMinF = 20.0, kMaxF = 20000.0, kMaxDb = 24.0, kMinScale = 0.25, kMaxScale = 4.0;

    double freqAtIndex (int i, int n) { return kMinF * std::pow (kMaxF / kMinF, (double) i / (n - 1)); }

    juce::String paramId (int index) { return index >= 0 ? juce::String (params::specs()[(std::size_t) index].id) : juce::String(); }
    juce::String eqParamId (EqView v, int band, params::EqField f) { return paramId (params::eqBandIndex ((int) v, band, f)); }
    juce::String decayGraphicId (int k) { return juce::String ("decEq") + (k + 1 < 10 ? "0" : "") + juce::String (k + 1); }
    juce::String decayBandId (int b, const char* field) { return juce::String ("decB") + juce::String (b + 1) + field; }

    double magDb (std::complex<double> h) { return 20.0 * std::log10 (std::max (std::abs (h), 1.0e-9)); }
} // namespace

juce::Colour eqViewColour (EqView v) noexcept
{
    switch (v)
    {
        case EqView::Input:    return colours::input;
        case EqView::Early:    return colours::early;
        case EqView::Late:     return colours::late;
        case EqView::Delay:    return colours::delay;
        case EqView::Output:   return colours::textPrimary;
        case EqView::Feedback: return colours::pingPong;
        case EqView::Decay:    return colours::decayCurve;
        case EqView::Count:    break;
    }
    return colours::textPrimary;
}

const char* eqViewName (EqView v) noexcept
{
    static const char* const names[] = { "INPUT", "EARLY", "LATE", "DELAY", "OUTPUT", "FEEDBACK", "DECAY" };
    return names[std::clamp ((int) v, 0, 6)];
}

EqDisplay::EqDisplay (juce::AudioProcessorValueTreeState& s) : state (s)
{
    setWantsKeyboardFocus (false);
    setTitle ("EQ display");
    setDescription ("Frequency responses of every EQ (upper pane) and the decay EQ as a T60 multiplier (lower pane).");
}

const reverb::ParametricEqSettings* EqDisplay::parametric (EqView v) const noexcept
{
    const auto& st = model.settings;
    switch (v)
    {
        case EqView::Input:    return &st.eqInput;
        case EqView::Early:    return &st.eqEarly;
        case EqView::Late:     return &st.eqLate;
        case EqView::Delay:    return &st.eqDelay;
        case EqView::Output:   return &st.eqOutput;
        case EqView::Feedback: return &st.delay.feedbackEq;
        case EqView::Decay:
        case EqView::Count:    break;
    }
    return nullptr;
}

void EqDisplay::setModel (const DisplayModel& m)
{
    model = m;
    haveModel = true;
    recompute();
    repaint();
}

void EqDisplay::setSelected (EqView v)
{
    selected = v;
    repaint();
}

void EqDisplay::setTailAnalysis (const reverb::TailAnalysis& a, bool stale)
{
    resonances = a.resonances;
    resonancesStale = stale;
    repaint();
}

void EqDisplay::recompute()
{
    const double fs = model.sampleRate;
    if (fs != preparedFs)
    {
        geqIn.prepare (fs);
        geqOut.prepare (fs);
        decayNet.prepareForDesign (fs, 0.35);
        preparedFs = fs;
    }
    const auto& st = model.settings;
    geqIn.setSettings (st.geqInput);
    geqOut.setSettings (st.geqOutput);
    const auto lc = reverb::designCut (reverb::CutType::LowCut, st.wetLowCutHz, fs, st.matching);
    const auto hc = reverb::designCut (reverb::CutType::HighCut, st.wetHighCutHz, fs, st.matching);

    using reverb::EqStereoMode;
    const auto onA = [] (EqStereoMode m) { return m == EqStereoMode::Stereo || m == EqStereoMode::Mid || m == EqStereoMode::Left; };
    const auto onB = [] (EqStereoMode m) { return m == EqStereoMode::Stereo || m == EqStereoMode::Side || m == EqStereoMode::Right; };
    for (int v = 0; v < 6; ++v)
    {
        const auto view = (EqView) v;
        const auto* p = parametric (view);
        const reverb::GraphicEq* geq = (view == EqView::Input && st.geqInput.bands > 0) ? &geqIn
                                     : (view == EqView::Output && st.geqOutput.bands > 0) ? &geqOut : nullptr;
        const auto geqMode = (view == EqView::Input) ? st.geqInput.stereo : st.geqOutput.stereo;
        const bool cuts = view == EqView::Output && (st.wetLowCutHz > 20.5 || st.wetHighCutHz < 19999.0);

        std::vector<std::pair<reverb::EqBandDesign, EqStereoMode>> bands;
        if (p != nullptr && p->on)
            for (int b = 0; b < params::eqSlotBands (v); ++b)
                if (const auto& band = p->bands[(std::size_t) b]; band.on)
                    bands.emplace_back (reverb::designEqBand (band.type, band.freqHz, band.q, band.gainDb, fs, p->matching), band.stereo);
        const bool on = ! bands.empty() || geq != nullptr || cuts;
        bool alt = geq != nullptr && ! onA (geqMode);
        for (const auto& b : bands)
            alt = alt || ! onA (b.second);
        active[(std::size_t) v] = on;
        hasAlt[(std::size_t) v] = on && alt;
        auto& a = curves[(std::size_t) v];
        auto& b2 = curvesAlt[(std::size_t) v];
        a.assign (kPoints, 0.0f);
        b2.assign (kPoints, 0.0f);
        if (! on)
            continue;
        for (int i = 0; i < kPoints; ++i)
        {
            const double f = std::min (freqAtIndex (i, kPoints), 0.49 * fs);
            const double w = reverb::kTwoPi * f / fs;
            double dbA = 0.0, dbB = 0.0;
            for (const auto& b : bands)
            {
                const double d = magDb (b.first.response (w));
                dbA += onA (b.second) ? d : 0.0;
                dbB += onB (b.second) ? d : 0.0;
            }
            if (geq != nullptr)
            {
                const double d = magDb (geq->response (f));
                dbA += onA (geqMode) ? d : 0.0;
                dbB += onB (geqMode) ? d : 0.0;
            }
            if (cuts)
            {
                double d = 0.0;
                if (st.wetLowCutHz > 20.5)
                    d += magDb (lc.response (w));
                if (st.wetHighCutHz < 19999.0)
                    d += magDb (hc.response (w));
                dbA += d;
                dbB += d;
            }
            a[(std::size_t) i] = (float) dbA;
            b2[(std::size_t) i] = (float) dbB;
        }
    }

    // Decay EQ: T60 multiplier achieved by the late network's representative line.
    const auto& late = st.late;
    decayActive = late.decay.hasDecayEq();
    decayCurve.assign (kPoints, 1.0f);
    if (decayActive)
    {
        reverb::configureLateNetwork (decayNet, late, fs);
        auto base = late.decay;
        base.graphicScale.fill (1.0);
        for (auto& b : base.bands)
            b.on = false;
        decayNet.setDecay (base);
        std::vector<double> plain ((std::size_t) kPoints);
        for (int i = 0; i < kPoints; ++i)
            plain[(std::size_t) i] = decayNet.reverberationTime (std::min (freqAtIndex (i, kPoints), 0.49 * fs));
        decayNet.setDecay (late.decay);
        for (int i = 0; i < kPoints; ++i)
        {
            const double equalised = decayNet.reverberationTime (std::min (freqAtIndex (i, kPoints), 0.49 * fs));
            decayCurve[(std::size_t) i] = (float) std::clamp (equalised / plain[(std::size_t) i], kMinScale * 0.5, kMaxScale * 2.0);
        }
    }
}

void EqDisplay::resized()
{
    auto a = getLocalBounds().toFloat().reduced (10.0f, 8.0f);
    responseArea = a.removeFromTop (a.getHeight() * 0.66f).withTrimmedLeft (34.0f).withTrimmedBottom (16.0f).withTrimmedTop (16.0f);
    a.removeFromTop (6.0f);
    decayArea = a.withTrimmedLeft (34.0f).withTrimmedBottom (14.0f);
}

float EqDisplay::xForFreq (double f) const noexcept
{
    const double t = std::log (std::clamp (f, kMinF, kMaxF) / kMinF) / std::log (kMaxF / kMinF);
    return responseArea.getX() + (float) t * responseArea.getWidth();
}

double EqDisplay::freqForX (float x) const noexcept
{
    const double t = juce::jlimit (0.0, 1.0, (double) ((x - responseArea.getX()) / responseArea.getWidth()));
    return kMinF * std::pow (kMaxF / kMinF, t);
}

float EqDisplay::yForDb (double db) const noexcept
{
    return responseArea.getCentreY() - (float) (juce::jlimit (-kMaxDb, kMaxDb, db) / kMaxDb) * 0.5f * responseArea.getHeight();
}

double EqDisplay::dbForY (float y) const noexcept
{
    return juce::jlimit (-kMaxDb, kMaxDb, (double) ((responseArea.getCentreY() - y) / (0.5f * responseArea.getHeight())) * kMaxDb);
}

float EqDisplay::yForScale (double s) const noexcept
{
    const double t = std::log2 (juce::jlimit (kMinScale, kMaxScale, s)) / 2.0; // -1 .. 1
    return decayArea.getCentreY() - (float) t * 0.5f * decayArea.getHeight();
}

double EqDisplay::scaleForY (float y) const noexcept
{
    const double t = (decayArea.getCentreY() - y) / (0.5 * decayArea.getHeight());
    return juce::jlimit (kMinScale, kMaxScale, std::pow (2.0, 2.0 * t));
}

std::vector<EqDisplay::Handle> EqDisplay::handles() const
{
    std::vector<Handle> h;
    if (! haveModel)
        return h;
    if (selected == EqView::Decay)
    {
        const auto& d = model.settings.late.decay;
        for (int k = 0; k < reverb::DecaySpec::kGraphicBands; ++k)
            h.push_back ({ k, true, false, { xForFreq (reverb::DecaySpec::kGraphicCentres[k]), yForScale (d.graphicScale[(std::size_t) k]) } });
        for (int b = 0; b < reverb::DecaySpec::kParametricBands; ++b)
            if (d.bands[(std::size_t) b].on)
                h.push_back ({ b, false, true, { xForFreq (d.bands[(std::size_t) b].freqHz), yForScale (d.bands[(std::size_t) b].scale) } });
        return h;
    }
    const auto* p = parametric (selected);
    if (p == nullptr)
        return h;
    for (int b = 0; b < params::eqSlotBands ((int) selected); ++b)
    {
        const auto& band = p->bands[(std::size_t) b];
        if (band.on)
            h.push_back ({ b, false, false, { xForFreq (band.freqHz), yForDb (reverb::eqTypeUsesGain (band.type) ? band.gainDb : 0.0) } });
    }
    return h;
}

void EqDisplay::paint (juce::Graphics& g)
{
    g.setColour (colours::background.withAlpha (0.6f));
    g.fillRoundedRectangle (responseArea.expanded (0.0f, 16.0f).withTrimmedBottom (16.0f), 4.0f);
    g.fillRoundedRectangle (decayArea, 4.0f);

    // Grids.
    g.setFont (font (10.0f));
    for (double f : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 })
    {
        const float x = xForFreq (f);
        g.setColour (colours::panelEdge.withAlpha (0.45f));
        g.drawVerticalLine ((int) x, responseArea.getY(), responseArea.getBottom());
        g.drawVerticalLine ((int) x, decayArea.getY(), decayArea.getBottom());
        g.setColour (colours::textMuted);
        g.drawText (f >= 1000.0 ? juce::String ((int) (f / 1000.0)) + "k" : juce::String ((int) f), (int) x - 20, (int) responseArea.getBottom() + 1, 40, 12,
                    juce::Justification::centred);
    }
    for (double db : { 18.0, 12.0, 6.0, 0.0, -6.0, -12.0, -18.0 })
    {
        g.setColour (colours::panelEdge.withAlpha (db == 0.0 ? 0.9f : 0.4f));
        g.drawHorizontalLine ((int) yForDb (db), responseArea.getX(), responseArea.getRight());
        g.setColour (colours::textMuted);
        g.drawText (juce::String ((int) db), (int) responseArea.getX() - 32, (int) yForDb (db) - 6, 28, 12, juce::Justification::right);
    }
    for (double s : { 0.25, 0.5, 1.0, 2.0, 4.0 })
    {
        g.setColour (colours::panelEdge.withAlpha (s == 1.0 ? 0.9f : 0.4f));
        g.drawHorizontalLine ((int) yForScale (s), decayArea.getX(), decayArea.getRight());
        g.setColour (colours::textMuted);
        g.drawText (juce::String ("x") + (s < 1.0 ? juce::String (s, 2) : juce::String ((int) s)), (int) decayArea.getX() - 32, (int) yForScale (s) - 6, 28, 12,
                    juce::Justification::right);
    }
    g.setColour (colours::textSecondary);
    g.drawText ("EQ  (frequency response, dB)", responseArea.toNearestInt().translated (6, -14).withHeight (12), juce::Justification::left);
    g.drawText ("DECAY EQ  (T60 multiplier, not a level)", decayArea.reduced (6.0f, 3.0f).toNearestInt(), juce::Justification::topLeft);
    if (! haveModel)
        return;

    // Legend (click to select).
    {
        int x = (int) responseArea.getRight() - 6;
        for (int v = (int) EqView::Count - 1; v >= 0; --v)
        {
            const auto view = (EqView) v;
            const juce::String name (eqViewName (view));
            const int w = (int) juce::GlyphArrangement::getStringWidth (font (9.5f, true), name) + 10;
            x -= w;
            const bool on = (view == EqView::Decay) ? decayActive : active[(std::size_t) v];
            g.setColour (eqViewColour (view).withAlpha (view == selected ? 1.0f : (on ? 0.75f : 0.3f)));
            g.setFont (font (9.5f, view == selected));
            g.drawText (name, x, (int) responseArea.getY() - 15, w, 12, juce::Justification::centred);
            if (view == selected)
                g.fillRect ((float) x + 3.0f, responseArea.getY() - 3.0f, (float) w - 6.0f, 1.5f);
        }
    }

    // Curves.
    auto drawCurve = [&] (const std::vector<float>& c, juce::Colour colour, float thickness, bool decayPane, bool dashed = false) {
        juce::Path p;
        for (int i = 0; i < kPoints; ++i)
        {
            const float x = xForFreq (freqAtIndex (i, kPoints));
            const float y = decayPane ? yForScale (c[(std::size_t) i]) : yForDb (c[(std::size_t) i]);
            if (i == 0)
                p.startNewSubPath (x, y);
            else
                p.lineTo (x, y);
        }
        g.setColour (colour);
        if (dashed)
        {
            juce::Path d;
            const float pattern[] = { 6.0f, 4.0f };
            juce::PathStrokeType (thickness).createDashedStroke (d, p, pattern, 2);
            g.fillPath (d);
        }
        else
            g.strokePath (p, juce::PathStrokeType (thickness));
    };
    for (int v = 0; v < 6; ++v)
        if (active[(std::size_t) v] && (EqView) v != selected)
        {
            drawCurve (curves[(std::size_t) v], eqViewColour ((EqView) v).withAlpha (0.55f), 1.2f, false);
            if (hasAlt[(std::size_t) v])
                drawCurve (curvesAlt[(std::size_t) v], eqViewColour ((EqView) v).withAlpha (0.55f), 1.2f, false, true);
        }
    if ((int) selected < 6 && active[(std::size_t) selected])
    {
        drawCurve (curves[(std::size_t) selected], eqViewColour (selected), 2.2f, false);
        if (hasAlt[(std::size_t) selected])
        {
            drawCurve (curvesAlt[(std::size_t) selected], eqViewColour (selected), 1.8f, false, true);
            g.setFont (font (9.5f));
            g.setColour (colours::textSecondary);
            g.drawText ("solid: stereo / mid / left bands   dashed: side / right bands",
                        responseArea.reduced (6.0f, 4.0f).toNearestInt(), juce::Justification::bottomLeft);
        }
    }
    if (decayActive)
        drawCurve (decayCurve, eqViewColour (EqView::Decay).withAlpha (selected == EqView::Decay ? 1.0f : 0.7f), selected == EqView::Decay ? 2.2f : 1.4f, true);

    // Resonances found by the tail analysis: a dashed line through both panes, numbered at the top.
    for (std::size_t i = 0; i < resonances.size(); ++i)
    {
        const auto& r = resonances[i];
        const float x = xForFreq (r.freqHz);
        const float alpha = (resonancesStale ? 0.25f : 0.45f) + (resonancesStale ? 0.2f : 0.5f) * (float) r.confidence;
        g.setColour (colours::warning.withAlpha (alpha));
        const float dash[] = { 3.0f, 3.0f };
        g.drawDashedLine ({ x, responseArea.getY(), x, responseArea.getBottom() }, dash, 2, 1.2f);
        g.drawDashedLine ({ x, decayArea.getY(), x, decayArea.getBottom() }, dash, 2, 1.2f);
        g.setFont (font (9.0f, true));
        g.drawText ("R" + juce::String ((int) i + 1), (int) x - 12, (int) responseArea.getY() + 1, 24, 11, juce::Justification::centred);
    }

    // Handles of the selected EQ.
    for (const auto& h : handles())
    {
        const float r = h.decayGraphic ? 4.0f : 6.0f;
        g.setColour (colours::panelRaised);
        g.fillEllipse (h.position.x - r, h.position.y - r, 2 * r, 2 * r);
        g.setColour (eqViewColour (selected));
        g.drawEllipse (h.position.x - r, h.position.y - r, 2 * r, 2 * r, 1.6f);
        if (! h.decayGraphic)
        {
            g.setFont (font (9.0f, true));
            g.drawText (juce::String (h.band + 1), (int) (h.position.x - r), (int) (h.position.y - r), (int) (2 * r), (int) (2 * r), juce::Justification::centred);
        }
    }
}

void EqDisplay::setParameter (const juce::String& id, float plain)
{
    if (auto* p = state.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (plain));
}

bool EqDisplay::bandsInRates() const
{
    const auto* unit = state.getRawParameterValue ("decBandUnit");
    return unit != nullptr && unit->load() >= 0.5f;
}

void EqDisplay::setDecayBand (int band, juce::Point<float> at)
{
    const double f = juce::jlimit (20.0, 16000.0, freqForX (at.x)), scale = juce::jlimit (0.1, 4.0, scaleForY (at.y));
    setParameter (decayBandId (band, "Freq"), (float) f);
    if (bandsInRates()) // the rate that gives this multiple of the decay time (the inverse of params::mapToEngine)
        setParameter (decayBandId (band, "Rate"), (float) juce::jlimit (-60.0, 240.0, 60.0 / model.settings.late.decay.baseTime (f) * (1.0 / scale - 1.0)));
    else
        setParameter (decayBandId (band, "Scale"), (float) scale);
}

void EqDisplay::beginGesture (const juce::String& id)
{
    if (auto* p = state.getParameter (id))
        p->beginChangeGesture();
    dragIds.add (id);
}

void EqDisplay::endGesture (const juce::String& id)
{
    if (auto* p = state.getParameter (id))
        p->endChangeGesture();
}

void EqDisplay::mouseDown (const juce::MouseEvent& e)
{
    // Legend: select a view.
    if (e.position.y < responseArea.getY() && e.position.y > responseArea.getY() - 16.0f)
    {
        int x = (int) responseArea.getRight() - 6;
        for (int v = (int) EqView::Count - 1; v >= 0; --v)
        {
            const int w = (int) juce::GlyphArrangement::getStringWidth (font (9.5f, true), eqViewName ((EqView) v)) + 10;
            x -= w;
            if (e.position.x >= (float) x && e.position.x < (float) (x + w))
            {
                setSelected ((EqView) v);
                if (onSelect)
                    onSelect ((EqView) v);
                return;
            }
        }
    }
    dragging = {};
    float best = 12.0f;
    for (const auto& h : handles())
    {
        const float d = h.position.getDistanceFrom (e.position);
        if (d < best)
        {
            best = d;
            dragging = h;
        }
    }
    dragIds.clear();
    if (dragging.band < 0)
        return;
    if (dragging.decayGraphic)
        beginGesture (decayGraphicId (dragging.band));
    else if (dragging.decayBand)
    {
        beginGesture (decayBandId (dragging.band, "Freq"));
        beginGesture (decayBandId (dragging.band, bandsInRates() ? "Rate" : "Scale"));
    }
    else
    {
        beginGesture (eqParamId (selected, dragging.band, params::EqField::Freq));
        beginGesture (eqParamId (selected, dragging.band, params::EqField::Gain));
    }
}

void EqDisplay::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging.band < 0)
        return;
    if (dragging.decayGraphic)
        setParameter (decayGraphicId (dragging.band), (float) scaleForY (e.position.y));
    else if (dragging.decayBand)
    {
        setDecayBand (dragging.band, e.position);
    }
    else
    {
        setParameter (eqParamId (selected, dragging.band, params::EqField::Freq), (float) juce::jlimit (10.0, 20000.0, freqForX (e.position.x)));
        const auto* p = parametric (selected);
        if (p != nullptr && reverb::eqTypeUsesGain (p->bands[(std::size_t) dragging.band].type))
            setParameter (eqParamId (selected, dragging.band, params::EqField::Gain), (float) dbForY (e.position.y));
    }
}

void EqDisplay::mouseUp (const juce::MouseEvent&)
{
    for (const auto& id : dragIds)
        endGesture (id);
    dragIds.clear();
    dragging = {};
}

void EqDisplay::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (! haveModel)
        return;
    for (const auto& h : handles())
        if (! h.decayGraphic && h.position.getDistanceFrom (e.position) < 10.0f)
        {
            // Remove the band (switch it off).
            const auto id = h.decayBand ? decayBandId (h.band, "On") : eqParamId (selected, h.band, params::EqField::On);
            beginGesture (id);
            setParameter (id, 0.0f);
            endGesture (id);
            dragIds.clear();
            return;
        }
    if (selected == EqView::Decay && decayArea.contains (e.position))
    {
        for (int b = 0; b < reverb::DecaySpec::kParametricBands; ++b)
            if (! model.settings.late.decay.bands[(std::size_t) b].on)
            {
                for (const char* f : { "On", "Freq", bandsInRates() ? "Rate" : "Scale" })
                    beginGesture (decayBandId (b, f));
                setDecayBand (b, e.position);
                setParameter (decayBandId (b, "On"), 1.0f);
                for (const auto& id : dragIds)
                    endGesture (id);
                dragIds.clear();
                return;
            }
        return;
    }
    const auto* p = parametric (selected);
    if (p == nullptr || ! responseArea.contains (e.position))
        return;
    for (int b = 0; b < params::eqSlotBands ((int) selected); ++b)
        if (! p->bands[(std::size_t) b].on)
        {
            // Add a bell where the user double-clicked; also switch the EQ on.
            const juce::String ids[] = { eqParamId (selected, b, params::EqField::Type), eqParamId (selected, b, params::EqField::Freq),
                                         eqParamId (selected, b, params::EqField::Gain), eqParamId (selected, b, params::EqField::On),
                                         paramId (params::eqOnIndex ((int) selected)) };
            for (const auto& id : ids)
                beginGesture (id);
            setParameter (ids[0], (float) (int) reverb::EqBandType::Bell);
            setParameter (ids[1], (float) juce::jlimit (10.0, 20000.0, freqForX (e.position.x)));
            setParameter (ids[2], (float) dbForY (e.position.y));
            setParameter (ids[3], 1.0f);
            setParameter (ids[4], 1.0f);
            for (const auto& id : dragIds)
                endGesture (id);
            dragIds.clear();
            return;
        }
}

void EqDisplay::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (! haveModel || selected == EqView::Decay)
    {
        if (! haveModel)
            return;
        for (const auto& h : handles())
            if (h.decayBand && h.position.getDistanceFrom (e.position) < 12.0f)
            {
                const double q = model.settings.late.decay.bands[(std::size_t) h.band].q * (wheel.deltaY > 0 ? 1.12 : 1.0 / 1.12);
                const auto id = decayBandId (h.band, "Q");
                beginGesture (id);
                setParameter (id, (float) juce::jlimit (0.2, 12.0, q));
                endGesture (id);
                dragIds.clear();
                return;
            }
        return;
    }
    const auto* p = parametric (selected);
    if (p == nullptr)
        return;
    for (const auto& h : handles())
        if (h.position.getDistanceFrom (e.position) < 12.0f)
        {
            const double q = p->bands[(std::size_t) h.band].q * (wheel.deltaY > 0 ? 1.12 : 1.0 / 1.12);
            const auto id = eqParamId (selected, h.band, params::EqField::Q);
            beginGesture (id);
            setParameter (id, (float) juce::jlimit (0.1, 18.0, q));
            endGesture (id);
            dragIds.clear();
            return;
        }
}

} // namespace zygote::ui
