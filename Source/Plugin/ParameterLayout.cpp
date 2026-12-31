#include "Plugin/ParameterLayout.h"

namespace zygote::reverb::plugin
{
namespace
{
    juce::String formatValue (float v, const std::string& unit)
    {
        if (unit == "dB")
            return (v <= -59.95f ? juce::String ("-inf") : juce::String (v, 1)) + " dB";
        if (unit == "Hz")
        {
            if (v >= 1000.0f)
                return juce::String (v / 1000.0f, v >= 10000.0f ? 1 : 2) + " kHz";
            return (v < 10.0f ? juce::String (v, 2) : (v < 100.0f ? juce::String (v, 1) : juce::String (juce::roundToInt (v)))) + " Hz";
        }
        if (unit == "ms")
            return v < 10.0f ? juce::String (v, 2) + " ms" : (v < 100.0f ? juce::String (v, 1) + " ms" : juce::String (juce::roundToInt (v)) + " ms");
        if (unit == "s")
            return juce::String (v, v < 10.0f ? 2 : 1) + " s";
        if (unit == "%")
            return juce::String (juce::roundToInt (v)) + " %";
        if (unit == "x")
            return juce::String (v, 2) + "x";
        if (unit == "m")
            return juce::String (v, v < 10.0f ? 1 : 0) + " m";
        if (unit == "dB/s")
            return (v > 0.0f ? "+" : "") + juce::String (v, std::abs (v) < 10.0f ? 1 : 0) + " dB/s";
        if (unit == "deg")
            return juce::String (juce::roundToInt (v)) + juce::String::fromUTF8 (" \xc2\xb0");
        return juce::String (v, 2);
    }

    float parseValue (const juce::String& text)
    {
        const auto t = text.trim();
        float v = t.getFloatValue();
        if (t.containsIgnoreCase ("khz"))
            v *= 1000.0f;
        if (t.containsIgnoreCase ("-inf"))
            v = -60.0f;
        return v;
    }
} // namespace

bool earlierDefault (const juce::String& id, int version, float& value) noexcept
{
    if (version >= kStateVersion)
        return false;
    if (id == "engine")
        value = (float) juce::jmax (1, version); // 1: Classic 0.3, 2: Classic 0.4, 3: Classic 0.5, 4: Classic 0.6
    else if (version >= 4)
        return false;
    else if (id == "erScatter")
        value = 0.0f;
    else if (id == "snd_er_late")
        value = 30.0f;
    else
        return false;
    return true;
}

bool isExcludedFromPresets (const juce::String& id)
{
    // Session settings: the bypass, the safety switches, and (v0.5) the A/B morph and MIDI control.
    return id == "bypass" || id == "cycleGuard" || id == "protection" || id == "abMorph" || id == "midiFreeze" || id == "midiMorphCc";
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (const auto& s : params::specs())
    {
        const juce::ParameterID pid { juce::String (s.id), 1 };
        const juce::String name (s.name);
        switch (s.kind)
        {
            case params::Kind::Float:
            {
                juce::NormalisableRange<float> range (s.min, s.max);
                if (s.skewCentre > s.min && s.skewCentre < s.max)
                    range.setSkewForCentre (s.skewCentre);
                const std::string unit = s.unit;
                layout.add (std::make_unique<juce::AudioParameterFloat> (
                    pid, name, range, s.def,
                    juce::AudioParameterFloatAttributes()
                        .withLabel (juce::String (unit))
                        .withStringFromValueFunction ([unit] (float v, int) { return formatValue (v, unit); })
                        .withValueFromStringFunction ([] (const juce::String& t) { return parseValue (t); })));
                break;
            }
            case params::Kind::Bool:
                layout.add (std::make_unique<juce::AudioParameterBool> (pid, name, s.def >= 0.5f));
                break;
            case params::Kind::Choice:
            {
                juce::StringArray choices;
                for (const auto& c : s.choices)
                    choices.add (juce::String (c));
                layout.add (std::make_unique<juce::AudioParameterChoice> (pid, name, choices, (int) s.def));
                break;
            }
            case params::Kind::Int:
            {
                // v0.5: the targets of the modulation matrix are settings, not automation lanes.
                const bool target = juce::String (s.id).startsWith ("mod") && juce::String (s.id).endsWith ("Dst");
                auto attributes = juce::AudioParameterIntAttributes().withAutomatable (! target);
                if (! s.unit.empty())
                {
                    const juce::String unit (s.unit);
                    attributes = attributes.withLabel (unit).withStringFromValueFunction ([unit] (int v, int) { return juce::String (v) + " " + unit; })
                                     .withValueFromStringFunction ([] (const juce::String& t) { return t.getIntValue(); });
                }
                layout.add (std::make_unique<juce::AudioParameterInt> (pid, name, (int) s.min, (int) s.max, (int) s.def, attributes));
                break;
            }
        }
    }
    return layout;
}

ParameterReader::ParameterReader (juce::AudioProcessorValueTreeState& state)
{
    const auto& table = params::specs();
    count = std::min ((int) table.size(), kMaxParameters);
    for (int i = 0; i < count; ++i)
    {
        raw[(std::size_t) i] = state.getRawParameterValue (juce::String (table[(std::size_t) i].id));
        jassert (raw[(std::size_t) i] != nullptr);
    }
}

void ParameterReader::read (std::array<float, kMaxParameters>& out) const noexcept
{
    for (int i = 0; i < count; ++i)
        out[(std::size_t) i] = raw[(std::size_t) i]->load (std::memory_order_relaxed);
}

} // namespace zygote::reverb::plugin
