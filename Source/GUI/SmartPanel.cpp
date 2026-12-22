#include "GUI/SmartPanel.h"

#include "DSP/Engine/ParameterSpecs.h"
#include "GUI/Panels.h"

namespace zygote::ui
{
namespace
{
    constexpr float kMeterSpanDb = 24.0f;
    constexpr float kMeterReleaseDbPerS = 18.0f;
} // namespace

SmartPanel::SmartPanel (juce::AudioProcessorValueTreeState& s) : state (s)
{
    addSection ("REVERB DUCKING", "Broadband, wet only: the dry signal is never touched.", colours::accent,
                { "duckRange", "duckThresh", "duckAttack", "duckHold", "duckRelease", "duckSource", "duckTarget" },
                { "Range", "Threshold", "Attack", "Hold", "Release", "Key", "Target" }, { "DUCK" }, 4);
    addSection ("TRANSIENT GUARD", "Softens attacks into the reverb only.", colours::early,
                { "tgAmount", "tgSensitivity", "tgRecovery" }, { "Amount", "Sensitivity", "Recovery" }, { "GUARD" }, 2);
    addSection ("VOCAL CLARITY", "Keyed by the signal it processes, no fixed curve.", colours::chorus,
                { "clrDeEss", "clrDeEssFreq", "clrMud", "clrMudFreq" }, { "De-Ess", "De-Ess Freq", "Low-Mid", "Low-Mid Freq" }, { "DE-ESS", "LOW-MID" }, 2);
    addSection ("ADAPTIVE DAMPING", "One band, only while it rings above balance.", colours::convolution,
                { "adDepth", "adFreq", "adQ", "adSensitivity", "adAttack", "adRelease", "adMode" },
                { "Depth", "Frequency", "Q", "Sensitivity", "Attack", "Release", "Acts on" }, { "DAMPING" }, 4);
}

void SmartPanel::addSection (const juce::String& title, const juce::String& note, juce::Colour colour, const juce::StringArray& ids,
                             const juce::StringArray& labels, const juce::StringArray& meterNames, int columns)
{
    auto sec = std::make_unique<Section>();
    sec->title = title;
    sec->note = note;
    sec->colour = colour;
    sec->meterNames = meterNames;
    sec->shown.assign ((std::size_t) meterNames.size(), 0.0f);
    sec->columns = columns;
    for (int i = 0; i < ids.size(); ++i)
    {
        const auto& id = ids[i];
        const reverb::params::Spec* spec = nullptr;
        for (const auto& sp : reverb::params::specs())
            if (juce::String (sp.id) == id)
                spec = &sp;
        if (spec == nullptr)
            continue;
        const juce::String full (spec->name); // (the section's title says the rest of the name)
        const auto tip = parameterTooltip (id, full);
        juce::Component* c = nullptr;
        if (spec->kind == reverb::params::Kind::Choice)
        {
            auto* choice = new ChoiceBox (state, spec->id.c_str(), labels[i], tip);
            choice->box.setTitle (full);
            c = choice;
        }
        else
        {
            auto* knob = new Knob (state, spec->id.c_str(), labels[i], colour, tip);
            knob->slider.setTitle (full);
            c = knob;
        }
        sec->controls.add (c);
        addAndMakeVisible (c);
    }
    sections.push_back (std::move (sec));
}

void SmartPanel::setActivity (const Activity& a, float dt)
{
    const float values[] = { a.duckDb, a.guardDb, a.deEssDb, a.lowMidDb, a.dampingDb };
    int k = 0;
    for (auto& sec : sections)
        for (auto& shown : sec->shown)
        {
            const float v = values[std::min (k++, 4)];
            shown = std::max (v, shown - kMeterReleaseDbPerS * dt);
        }
    const auto* source = state.getRawParameterValue ("duckSource");
    const bool fromSidechain = source != nullptr && source->load() > 0.5f;
    sidechainSilentS = (a.sidechainConnected && a.sidechainPeak < 1.0e-5f) ? sidechainSilentS + dt : 0.0f;
    if (! fromSidechain)
    {
        keyStatus = "Key: plug-in input" + juce::String (a.sidechainConnected ? "  (sidechain connected, unused)" : "");
        keyColour = colours::textSecondary;
    }
    else if (a.sidechainConnected && sidechainSilentS > 1.0f)
    {
        keyStatus = "Key: sidechain connected, but no signal on it";
        keyColour = colours::meterMid;
    }
    else if (a.sidechainConnected)
    {
        keyStatus = "Key: sidechain (connected)";
        keyColour = colours::ok;
    }
    else
    {
        keyStatus = "Key: sidechain NOT connected - the input is used";
        keyColour = colours::warning;
    }
    repaint();
}

void SmartPanel::paint (juce::Graphics& g)
{
    drawPanel (g, getLocalBounds().toFloat());
    g.setColour (colours::accent.withAlpha (0.8f));
    g.fillRect (getLocalBounds().toFloat().removeFromTop (2.0f).reduced (8.0f, 0.0f));
    for (std::size_t i = 0; i < sections.size(); ++i)
    {
        const auto& sec = *sections[i];
        auto r = sec.area;
        if (i > 0)
        {
            g.setColour (colours::panelEdge);
            g.drawVerticalLine (r.getX() - 6, (float) r.getY(), (float) r.getBottom());
        }
        g.setColour (sec.colour);
        g.setFont (font (12.0f, true));
        g.drawText (sec.title, r.removeFromTop (16), juce::Justification::centredLeft);
        g.setColour (colours::textMuted);
        g.setFont (font (10.0f));
        g.drawText (sec.note, r.removeFromTop (14), juce::Justification::centredLeft, true);

        auto m = sec.meterArea;
        for (int k = 0; k < sec.meterNames.size(); ++k)
        {
            auto row = m.removeFromTop (14);
            m.removeFromTop (3);
            g.setColour (colours::textSecondary);
            g.setFont (font (9.5f, true));
            g.drawText (sec.meterNames[k], row.removeFromLeft (56), juce::Justification::centredLeft);
            const float v = sec.shown[(std::size_t) k];
            g.setFont (font (10.0f));
            g.drawText (v > 0.05f ? "-" + juce::String (v, 1) + " dB" : juce::String ("idle"), row.removeFromRight (62),
                        juce::Justification::centredRight);
            auto bar = row.toFloat().reduced (2.0f, 3.0f);
            g.setColour (colours::background);
            g.fillRoundedRectangle (bar, 2.0f);
            g.setColour (sec.colour.withAlpha (0.85f));
            g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * juce::jlimit (0.0f, 1.0f, v / kMeterSpanDb)), 2.0f);
        }
        if (i == 0)
        {
            g.setColour (keyColour);
            g.setFont (font (10.5f, true));
            g.drawText (keyStatus, m.removeFromTop (14), juce::Justification::centredLeft);
        }
    }
}

void SmartPanel::resized()
{
    auto r = getLocalBounds().reduced (12, 8);
    const float weights[] = { 0.34f, 0.18f, 0.22f, 0.26f };
    const int total = r.getWidth() - 12 * (int) (sections.size() - 1);
    for (std::size_t i = 0; i < sections.size(); ++i)
    {
        auto& sec = *sections[i];
        sec.area = r.removeFromLeft ((int) (total * weights[std::min<std::size_t> (i, 3)]));
        r.removeFromLeft (12);
        auto a = sec.area;
        a.removeFromTop (32);
        sec.meterArea = a.removeFromTop (i == 0 ? 34 : 17 * sec.meterNames.size());
        if (i != 0)
            a.removeFromTop (34 - 17 * sec.meterNames.size() > 0 ? 34 - 17 * sec.meterNames.size() : 0);
        a.removeFromTop (4);
        const int n = sec.controls.size();
        const int cols = juce::jmax (1, sec.columns);
        const int rows = (n + cols - 1) / cols;
        const int cw = a.getWidth() / cols, ch = a.getHeight() / juce::jmax (1, rows);
        for (int k = 0; k < n; ++k)
        {
            auto cell = juce::Rectangle<int> (a.getX() + (k % cols) * cw, a.getY() + (k / cols) * ch, cw, ch).reduced (3, 2);
            auto* c = sec.controls[k];
            if (k == n - 1 && dynamic_cast<ChoiceBox*> (c) != nullptr) // the last one takes the rest of its row
                cell.setRight (a.getX() + juce::jmin (cols, k % cols + 2) * cw - 3);
            if (dynamic_cast<ChoiceBox*> (c) != nullptr)
                c->setBounds (cell.withSizeKeepingCentre (cell.getWidth(), juce::jmin (46, cell.getHeight())));
            else
                c->setBounds (cell);
        }
    }
}

} // namespace zygote::ui
