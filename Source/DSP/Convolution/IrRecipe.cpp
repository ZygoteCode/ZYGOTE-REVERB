#include "DSP/Convolution/IrRecipe.h"

#include "DSP/Convolution/IrMorph.h"
#include "DSP/Convolution/SyntheticIr.h"

namespace zygote::reverb
{
int springSource() noexcept { return (int) builtInSyntheticIrs().size() + 1; }
int numIrSources() noexcept { return springSource() + 1; }

std::vector<std::string> irSourceNames()
{
    std::vector<std::string> v { "User IR File" };
    for (const auto& ir : builtInSyntheticIrs())
        v.push_back (ir.name);
    v.push_back ("Spring Tank");
    return v;
}

IrData generateIrSource (int source, const SpringSettings& spring, double fs)
{
    if (source == springSource())
        return generateSpringIr (spring, fs);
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
