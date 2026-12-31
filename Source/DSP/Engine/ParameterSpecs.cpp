#include "DSP/Engine/ParameterSpecs.h"

#include "DSP/Convolution/IrRecipe.h"
#include "DSP/Eq/EqBand.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace zygote::reverb::params
{
namespace
{
    const std::vector<std::string>& lfoShapes()
    {
        static const std::vector<std::string> v { "Sine", "Triangle", "Saw", "Smooth Random", "Sample & Hold" };
        return v;
    }

    std::vector<std::string> choicesFor (Index i)
    {
        switch (i)
        {
            case algorithm:   return { "Room", "Chamber", "Hall", "Cathedral", "Plate", "Ambience" };
            case quality:     return { "Eco (8 lines)", "Standard (16 lines)", "High (32 lines)" };
            case dlyMode:     return { "Stereo", "Mono", "Multi-Tap" };
            case dlyDivL:
            case dlyDivR:
            case ppDiv:
            case preDelayDiv: return noteDivisionNames();
            case dlyTimeMode: return { "Crossfade", "Glide", "Tape", "Jump", "Hold" };
            case engine:      return { "Current", "Classic 0.3", "Classic 0.4", "Classic 0.5", "Classic 0.6" };
            case freezeMode:  return { "Freeze", "Infinite", "Near-Infinite", "Kill Input" };
            case slopes:      return { "Single", "Double", "Triple" };
            case erMicPattern: return { "Omni", "Wide Cardioid", "Cardioid", "Supercardioid", "Hypercardioid", "Figure-8" };
            case dlyInterp:   return { "Hermite", "Lagrange" };
            case decBandUnit: return { "Multiplier", "Decay Rate" };
            case adMode:      return { "Wet EQ", "Decay" };
            case midiFreeze:  return { "Off", "Hold (any note)", "Toggle (any note)" };
            case gateKey:     return { "Input", "Wet" };
            case rdWalls:
            case rdFloor:
            case rdCeiling:
            {
                std::vector<std::string> v;
                for (const char* m : roomMaterialNames())
                    v.emplace_back (m);
                return v;
            }
            case lfo1Shape:
            case lfo2Shape:   return { "Sine", "Triangle", "Saw Up", "Saw Down", "Square", "Smooth Random", "Sample & Hold" };
            case lfo1Div:
            case lfo2Div:     return noteDivisionNames();
            case mod1Src:
            case mod2Src:
            case mod3Src:
            case mod4Src:
            case mod5Src:
            case mod6Src:     return { "Off", "LFO 1", "LFO 2", "Envelope" };
            case midiMorphCc: return { "Off", "CC1 Mod Wheel", "CC2 Breath", "CC4 Foot", "CC11 Expression", "CC64 Sustain" };
            case ppInput:     return { "Left First", "Right First", "Stereo" };
            case choMode:     return { "Ensemble", "Classic" };
            case choShape:
            case flaShape:    return lfoShapes();
            case flaMode:     return { "Classic", "Through-Zero" };
            case convMode:    return { "Convolution", "Hybrid" };
            case convOrder:   return { "LL LR RL RR", "LL RL LR RR" };
            case duckSource:  return { "Input", "Sidechain" };
            case duckTarget:  return { "Wet", "Reverb", "Late" };
            case convSource:
            case convSourceB: return irSourceNames(); // sources are only ever appended
            default:          return {};
        }
    }

    const char* const kSourceIds[kNumSendSources] = { "er", "late", "dly", "pp", "cho", "fla", "dif", "conv", "in" };
    const char* const kDestinationIds[kNumSendDestinations] = { "er", "late", "dly", "pp", "cho", "fla", "dif", "conv", "out" };

    bool hasSend (int source, int destination) noexcept
    {
        if (source == destination)
            return false;                                       // self-send
        return ! (source == kInputSource && destination == kWetOutput); // that is the Dry control
    }

    struct SendTable
    {
        int index[kNumSendSources][kNumSendDestinations] {};
        int count = 0;
        SendTable()
        {
            for (int s = 0; s < kNumSendSources; ++s)
                for (int d = 0; d < kNumSendDestinations; ++d)
                    index[s][d] = hasSend (s, d) ? kNumFixed + count++ : -1;
        }
    };

    const SendTable& sendTable()
    {
        static const SendTable t;
        return t;
    }

    // ---- generated EQ parameters (v0.3) ----------------------------------------------------
    constexpr const char* kEqSlotIds[kEqSlots] = { "In", "Er", "Late", "Dly", "Out", "Fb" };
    constexpr const char* kEqSlotNames[kEqSlots] = { "Input", "Early", "Late", "Delay", "Output", "Feedback" };
    constexpr const char* kGeqSlotIds[kGeqSlots] = { "In", "Out" };
    constexpr const char* kGeqSlotNames[kGeqSlots] = { "Input", "Output" };
    constexpr const char* kEqFieldIds[kEqFields] = { "On", "Type", "Freq", "Gain", "Q", "Stereo" };
    constexpr int kGeqParams = 3 + 31;

    int eqBase() noexcept { return kNumFixed + sendTable().count; }
    int eqSlotOffset (int slot) noexcept
    {
        int o = 0;
        for (int s = 0; s < slot; ++s)
            o += 1 + eqSlotBands (s) * kEqFields;
        return o;
    }
    int eqCount() noexcept { return eqSlotOffset (kEqSlots); }
    int geqBase() noexcept { return eqBase() + eqCount(); }

    // Default band layout of an 8-band EQ: cut, shelf, four bells, shelf, cut.
    constexpr double kBandFreq[kEqMaxBands] = { 40.0, 120.0, 300.0, 800.0, 2000.0, 5000.0, 10000.0, 16000.0 };
    constexpr EqBandType kBandType[kEqMaxBands] = { EqBandType::LowCut12, EqBandType::LowShelf, EqBandType::Bell, EqBandType::Bell,
                                                    EqBandType::Bell,     EqBandType::Bell,     EqBandType::HighShelf, EqBandType::HighCut12 };
    constexpr double kFbFreq[3] = { 300.0, 1500.0, 6000.0 };
    constexpr EqBandType kFbType[3] = { EqBandType::LowShelf, EqBandType::Bell, EqBandType::HighShelf };

    std::string frequencyLabel (double hz)
    {
        char buf[32];
        if (hz >= 1000.0)
            std::snprintf (buf, sizeof buf, hz == std::floor (hz / 1000.0) * 1000.0 ? "%.0f kHz" : "%.2g kHz", hz / 1000.0);
        else
            std::snprintf (buf, sizeof buf, hz == std::floor (hz) ? "%.0f Hz" : "%.1f Hz", hz);
        return buf;
    }
} // namespace

const char* eqSlotId (int slot) noexcept { return kEqSlotIds[std::clamp (slot, 0, kEqSlots - 1)]; }
const char* eqSlotName (int slot) noexcept { return kEqSlotNames[std::clamp (slot, 0, kEqSlots - 1)]; }

int eqOnIndex (int slot) noexcept
{
    return (slot < 0 || slot >= kEqSlots) ? -1 : eqBase() + eqSlotOffset (slot);
}

int eqBandIndex (int slot, int band, EqField field) noexcept
{
    if (slot < 0 || slot >= kEqSlots || band < 0 || band >= eqSlotBands (slot))
        return -1;
    return eqOnIndex (slot) + 1 + band * kEqFields + (int) field;
}

int geqIndex (int slot, GeqField field) noexcept
{
    return (slot < 0 || slot >= kGeqSlots) ? -1 : geqBase() + slot * kGeqParams + (int) field;
}

int geqSliderIndex (int slot, int isoSlot) noexcept
{
    if (slot < 0 || slot >= kGeqSlots || isoSlot < 0 || isoSlot >= 31)
        return -1;
    return geqBase() + slot * kGeqParams + 3 + isoSlot;
}

const std::vector<std::string>& eqTypeNames()
{
    static const std::vector<std::string> v { "Bell", "Low Shelf", "High Shelf", "Low Cut 12", "Low Cut 24",
                                              "High Cut 12", "High Cut 24", "Notch", "Band Pass", "Tilt" };
    return v;
}

const std::vector<std::string>& eqStereoNames()
{
    static const std::vector<std::string> v { "Stereo", "Mid", "Side", "Left", "Right" };
    return v;
}

int sendIndex (int source, int destination) noexcept
{
    if (source < 0 || source >= kNumSendSources || destination < 0 || destination >= kNumSendDestinations)
        return -1;
    return sendTable().index[source][destination];
}

int numParameters() noexcept { return geqBase() + kGeqSlots * kGeqParams; }

double defaultSend (int source, int destination) noexcept
{
    static const RoutingMatrix classic = makeRoutingPreset (RoutingPreset::ClassicSerial);
    return classic.send (source, destination);
}

const std::vector<std::string>& noteDivisionNames()
{
    static const std::vector<std::string> v { "1/64", "1/32T", "1/32", "1/16T", "1/32D", "1/16", "1/8T", "1/16D", "1/8", "1/4T",
                                              "1/8D", "1/4", "1/2T", "1/4D", "1/2", "1/1T", "1/2D", "1/1", "2/1" };
    return v;
}

bool buildsImpulse (int index) noexcept
{
    static constexpr int own[] = { convStart, convLength, convSplit, convMorph, sprDecay, sprEcho, sprTone, sprCount, sprWash,
                                   plSize, plDecay, plDamping, plWidth, rdWidth, rdLength, rdHeight, rdDistance };
    return std::find (std::begin (own), std::end (own), index) != std::end (own);
}

const std::vector<int>& modulationTargets()
{
    static const std::vector<int> targets = [] {
        std::vector<int> t;
        const auto& table = specs();
        // First the bands of the parametric EQs (frequency, gain, Q), the graphic EQ sliders and the
        // sends: structures that have not changed since v0.3; then the fixed table, which only grows at
        // its end.
        for (int slot = 0; slot < kEqSlots; ++slot)
            for (int band = 0; band < eqSlotBands (slot); ++band)
                for (auto field : { EqField::Freq, EqField::Gain, EqField::Q })
                    if (const int idx = eqBandIndex (slot, band, field); idx >= 0)
                        t.push_back (idx);
        for (int slot = 0; slot < kGeqSlots; ++slot)
            for (int iso = 0; iso < 31; ++iso)
                if (const int idx = geqSliderIndex (slot, iso); idx >= 0)
                    t.push_back (idx);
        for (int source = 0; source < kNumSendSources; ++source)
            for (int destination = 0; destination < kNumSendDestinations; ++destination)
                if (const int idx = sendIndex (source, destination); idx >= 0)
                    t.push_back (idx);
        for (int i = 0; i < kNumFixed; ++i)
        {
            const auto& s = table[(std::size_t) i];
            const auto& id = s.id;
            const bool own = id.rfind ("lfo1", 0) == 0 || id.rfind ("lfo2", 0) == 0 || id == "envAttack" || id == "envRelease"
                             || (id.size() >= 4 && id[0] == 'm' && id[1] == 'o' && id[2] == 'd' && id[3] >= '1' && id[3] <= '9');
            if (! own && ! buildsImpulse (i) && (s.kind == Kind::Float || s.kind == Kind::Int))
                t.push_back (i);
        }
        return t;
    }();
    return targets;
}

int modSourceIndex (int slot) noexcept
{
    constexpr int kSources[kModSlots] = { mod1Src, mod2Src, mod3Src, mod4Src, mod5Src, mod6Src };
    return kSources[std::clamp (slot, 0, kModSlots - 1)];
}
int modTargetIndex (int slot) noexcept
{
    constexpr int kTargets[kModSlots] = { mod1Dst, mod2Dst, mod3Dst, mod4Dst, mod5Dst, mod6Dst };
    return kTargets[std::clamp (slot, 0, kModSlots - 1)];
}
int modAmountIndex (int slot) noexcept
{
    constexpr int kAmounts[kModSlots] = { mod1Amt, mod2Amt, mod3Amt, mod4Amt, mod5Amt, mod6Amt };
    return kAmounts[std::clamp (slot, 0, kModSlots - 1)];
}

double noteDivisionBeats (int index) noexcept
{
    static constexpr double beats[] = { 1.0 / 16.0, 1.0 / 12.0, 1.0 / 8.0, 1.0 / 6.0, 3.0 / 16.0, 1.0 / 4.0, 1.0 / 3.0,
                                        3.0 / 8.0,  1.0 / 2.0,  2.0 / 3.0, 3.0 / 4.0, 1.0,        4.0 / 3.0,  3.0 / 2.0,
                                        2.0,        8.0 / 3.0,  3.0,       4.0,       8.0 };
    constexpr int n = (int) (sizeof (beats) / sizeof (beats[0]));
    return beats[std::clamp (index, 0, n - 1)];
}

const std::vector<Spec>& specs()
{
    static const std::vector<Spec> table = [] {
        std::vector<Spec> t;
#define ZYGOTE_REVERB_SPEC(name, id, label, kind, mn, mx, df, sk, unit, group) \
    t.push_back (Spec { id, label, Kind::kind, mn, mx, df, sk, unit, choicesFor (Index::name), group });
        ZYGOTE_REVERB_PARAMS (ZYGOTE_REVERB_SPEC)
#undef ZYGOTE_REVERB_SPEC
        for (int s = 0; s < kNumSendSources; ++s)
            for (int d = 0; d < kNumSendDestinations; ++d)
                if (sendIndex (s, d) >= 0)
                {
                    Spec sp;
                    sp.id = std::string ("snd_") + kSourceIds[s] + "_" + kDestinationIds[d];
                    // Row index kNumNodes is the input, column index kNumNodes the output (same number).
                    sp.name = std::string ("Send ") + (s == kInputSource ? "Input" : nodeName (s)) + " > "
                              + (d == kWetOutput ? "Output" : nodeName (d));
                    sp.kind = Kind::Float;
                    sp.min = 0.0f;
                    sp.max = 100.0f;
                    sp.def = (float) (100.0 * defaultSend (s, d));
                    sp.unit = "%";
                    sp.group = "Routing";
                    t.push_back (sp);
                }
        // Parametric EQs.
        auto add = [&t] (std::string id, std::string name, Kind kind, float mn, float mx, float def, float skew, std::string unit,
                         std::vector<std::string> choices, std::string group) {
            t.push_back (Spec { std::move (id), std::move (name), kind, mn, mx, def, skew, std::move (unit), std::move (choices), std::move (group) });
        };
        for (int slot = 0; slot < kEqSlots; ++slot)
        {
            const std::string sid = std::string ("eq") + kEqSlotIds[slot], sname = std::string (kEqSlotNames[slot]) + " EQ";
            add (sid + "On", sname + " On", Kind::Bool, 0.0f, 1.0f, 0.0f, 0.0f, "", {}, "EQ");
            for (int b = 0; b < eqSlotBands (slot); ++b)
            {
                const bool fb = slot == (int) EqSlot::Feedback;
                const std::string bid = sid + "B" + std::to_string (b + 1), bname = sname + " B" + std::to_string (b + 1);
                const auto type = fb ? kFbType[b] : kBandType[b];
                const double freq = fb ? kFbFreq[b] : kBandFreq[b];
                const float q = (type == EqBandType::Bell) ? 1.0f : 0.707f;
                add (bid + kEqFieldIds[0], bname + " On", Kind::Bool, 0.0f, 1.0f, 0.0f, 0.0f, "", {}, "EQ");
                add (bid + kEqFieldIds[1], bname + " Type", Kind::Choice, 0.0f, (float) (eqTypeNames().size() - 1), (float) (int) type, 0.0f, "",
                     eqTypeNames(), "EQ");
                add (bid + kEqFieldIds[2], bname + " Freq", Kind::Float, 10.0f, 20000.0f, (float) freq, 1000.0f, "Hz", {}, "EQ");
                add (bid + kEqFieldIds[3], bname + " Gain", Kind::Float, -24.0f, 24.0f, 0.0f, 0.0f, "dB", {}, "EQ");
                add (bid + kEqFieldIds[4], bname + " Q", Kind::Float, 0.1f, 18.0f, q, 1.0f, "", {}, "EQ");
                add (bid + kEqFieldIds[5], bname + " Stereo", Kind::Choice, 0.0f, (float) (eqStereoNames().size() - 1), 0.0f, 0.0f, "",
                     eqStereoNames(), "EQ");
            }
        }
        // Graphic EQs.
        for (int slot = 0; slot < kGeqSlots; ++slot)
        {
            const std::string sid = std::string ("geq") + kGeqSlotIds[slot], sname = std::string (kGeqSlotNames[slot]) + " GEQ";
            add (sid + "Bands", sname + " Bands", Kind::Choice, 0.0f, 3.0f, 0.0f, 0.0f, "", { "Off", "10 Bands", "15 Bands", "31 Bands" }, "GEQ");
            add (sid + "Range", sname + " Range", Kind::Choice, 0.0f, 2.0f, 1.0f, 0.0f, "", { "6 dB", "12 dB", "18 dB" }, "GEQ");
            add (sid + "Stereo", sname + " Stereo", Kind::Choice, 0.0f, (float) (eqStereoNames().size() - 1), 0.0f, 0.0f, "", eqStereoNames(), "GEQ");
            static constexpr double kIso[31] = { 20.0,   25.0,   31.5,   40.0,   50.0,   63.0,   80.0,   100.0,  125.0,  160.0, 200.0,
                                                 250.0,  315.0,  400.0,  500.0,  630.0,  800.0,  1000.0, 1250.0, 1600.0, 2000.0, 2500.0,
                                                 3150.0, 4000.0, 5000.0, 6300.0, 8000.0, 10000.0, 12500.0, 16000.0, 20000.0 };
            for (int i = 0; i < 31; ++i)
            {
                char num[8];
                std::snprintf (num, sizeof num, "S%02d", i + 1);
                add (sid + num, sname + " " + frequencyLabel (kIso[i]), Kind::Float, -100.0f, 100.0f, 0.0f, 0.0f, "%", {}, "GEQ");
            }
        }
        return t;
    }();
    return table;
}

} // namespace zygote::reverb::params
