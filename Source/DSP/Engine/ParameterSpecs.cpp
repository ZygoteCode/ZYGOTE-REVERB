#include "DSP/Engine/ParameterSpecs.h"

#include "DSP/Convolution/SyntheticIr.h"

#include <algorithm>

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
            case ppDiv:       return noteDivisionNames();
            case dlyTimeMode: return { "Crossfade", "Glide" };
            case ppInput:     return { "Left First", "Right First", "Stereo" };
            case choShape:
            case flaShape:    return lfoShapes();
            case flaMode:     return { "Classic", "Through-Zero" };
            case convMode:    return { "Convolution", "Hybrid" };
            case convOrder:   return { "LL LR RL RR", "LL RL LR RR" };
            case convSource:
            {
                // Index 0 is the user's file; built-in IRs follow and are only ever appended.
                std::vector<std::string> v { "User IR File" };
                for (const auto& ir : builtInSyntheticIrs())
                    v.push_back (ir.name);
                return v;
            }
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
} // namespace

int sendIndex (int source, int destination) noexcept
{
    if (source < 0 || source >= kNumSendSources || destination < 0 || destination >= kNumSendDestinations)
        return -1;
    return sendTable().index[source][destination];
}

int numParameters() noexcept { return kNumFixed + sendTable().count; }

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
        return t;
    }();
    return table;
}

} // namespace zygote::reverb::params
