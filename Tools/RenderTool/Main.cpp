// zygote_reverb_render - offline renderer for the measurement harness (docs/MEASUREMENTS.md).
//
//   zygote_reverb_render <out.wav> [--fs 48000] [--seconds 6] [--input impulse|burst]
//                        [--block 512] [id=value ...]
//
// Parameters are given by ID in their natural units (same table as the plug-in, docs/PARAMETERS.md);
// choices by index. The output is the plug-in output (dry + wet) for a unit impulse at t = 0 on both
// channels, or for a 50 ms white-noise burst. Set dry=-60 to measure the wet response only.
#include "../Common/WavWriter.h"

#include "DSP/Core/Random.h"
#include "DSP/Engine/ParameterMapping.h"
#include "DSP/Engine/ZusteEngine.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

int main (int argc, char** argv)
{
    using namespace zygote::reverb;
    if (argc < 2)
    {
        std::printf ("usage: zygote_reverb_render <out.wav> [--fs N] [--seconds S] [--input impulse|burst] [--block N] [id=value ...]\n");
        return 2;
    }
    const std::string out = argv[1];
    double fs = 48000.0, seconds = 6.0, tempo = 120.0;
    int block = 512;
    std::string input = "impulse";
    auto values = params::defaultValues();
    const auto& table = params::specs();
    for (int i = 2; i < argc; ++i)
    {
        const std::string a = argv[i];
        if (a == "--fs" && i + 1 < argc) fs = std::atof (argv[++i]);
        else if (a == "--seconds" && i + 1 < argc) seconds = std::atof (argv[++i]);
        else if (a == "--input" && i + 1 < argc) input = argv[++i];
        else if (a == "--block" && i + 1 < argc) block = std::max (1, std::atoi (argv[++i]));
        else if (a == "--tempo" && i + 1 < argc) tempo = std::atof (argv[++i]);
        else if (const auto eq = a.find ('='); eq != std::string::npos)
        {
            const std::string id = a.substr (0, eq);
            bool found = false;
            for (std::size_t k = 0; k < table.size(); ++k)
                if (table[k].id == id)
                {
                    values[k] = (float) std::atof (a.substr (eq + 1).c_str());
                    found = true;
                }
            if (! found)
            {
                std::fprintf (stderr, "unknown parameter '%s'\n", id.c_str());
                return 2;
            }
        }
        else
        {
            std::fprintf (stderr, "unknown argument '%s'\n", a.c_str());
            return 2;
        }
    }

    ZusteEngine engine;
    const auto settings = params::mapToEngine (values.data(), tempo, fs);
    engine.setSettings (settings);
    engine.prepare (fs, block);
    const auto n = (std::size_t) (seconds * fs);
    std::vector<std::vector<float>> ch (2, std::vector<float> (n, 0.0f));
    if (input == "burst")
    {
        Random rng (12345u);
        for (std::size_t i = 0; i < (std::size_t) (0.05 * fs) && i < n; ++i)
            ch[0][i] = ch[1][i] = (float) (0.5 * rng.nextBipolar());
    }
    else
    {
        ch[0][0] = ch[1][0] = 1.0f;
    }
    for (std::size_t offset = 0; offset < n; offset += (std::size_t) block)
    {
        const int len = (int) std::min ((std::size_t) block, n - offset);
        engine.setSettings (settings);
        engine.process (ch[0].data() + offset, ch[1].data() + offset, len);
    }
    const auto& t = engine.getTelemetry();
    if (! zygote::tools::writeWavFloat (out, ch, (int) fs))
    {
        std::fprintf (stderr, "cannot write %s\n", out.c_str());
        return 1;
    }
    std::string jsonPath = out;
    for (auto& c : jsonPath)
        if (c == '\\')
            c = '/'; // JSON-safe path
    std::printf ("{\"file\": \"%s\", \"lines\": %d, \"stability\": %d, \"rho\": %.6f, \"guardDb\": %.3f, \"protectDb\": %.3f}\n",
                 jsonPath.c_str(), engine.getLateNetwork().getNumLines(), (int) t.stability.status, t.stability.gainBound,
                 t.guardReductionDb, t.protectionReductionDb);
    return 0;
}
