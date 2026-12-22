#include "DSP/Convolution/IrRecipe.h"

#include "DSP/Convolution/IrMorph.h"
#include "DSP/Convolution/SyntheticIr.h"

namespace zygote::reverb
{
int springSource() noexcept { return (int) builtInSyntheticIrs().size() + 1; }
int numIrSources() noexcept { return springSource() + 3; }
int plateSource() noexcept { return springSource() + 1; }
int roomSource() noexcept { return springSource() + 2; }

std::vector<std::string> irSourceNames()
{
    std::vector<std::string> v { "User IR File" };
    for (const auto& ir : builtInSyntheticIrs())
        v.push_back (ir.name);
    v.push_back ("Spring Tank");
    v.push_back ("Physical Plate");
    v.push_back ("Room Designer");
    return v;
}

IrRecipe settingsForSource (const IrRecipe& recipe, int source)
{
    IrRecipe r;
    r.sourceA = r.sourceB = source;
    if (source == springSource())
        r.spring = recipe.spring;
    else if (source == plateSource())
        r.plate = recipe.plate;
    else if (source == roomSource())
        r.room = recipe.room;
    return r;
}

IrData generateIrSource (int source, const IrRecipe& recipe, double fs, const std::function<bool()>& cancelled)
{
    if (source == springSource())
        return generateSpringIr (recipe.spring, fs);
    if (source == plateSource())
        return generatePlateIr (recipe.plate, fs, cancelled);
    if (source == roomSource())
        return generateDesignedRoomIr (recipe.room, fs, cancelled);
    if (source >= 1 && source < springSource())
        return generateSyntheticIr (builtInSyntheticIrs()[(std::size_t) source - 1], fs);
    return {};
}

IrData morphIrSources (const IrData& a, const IrData& b, double morph, double fs)
{
    IrProcessOptions options;
    options.targetRate = fs;
    options.fadeOutMs = 5.0;
    return morphImpulseResponses (processImpulseResponse (a, options), processImpulseResponse (b, options), morph);
}

} // namespace zygote::reverb
