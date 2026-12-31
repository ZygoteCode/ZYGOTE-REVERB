// zygote_reverb_render - offline renderer for the measurement harness (docs/MEASUREMENTS.md).
//
//   zygote_reverb_render <out.wav> [--fs 48000] [--seconds 6] [--input impulse|burst|sine|file.wav] [--freq 1000]
//                        [--block 512] [--preroll S] [--ir file.wav] [--tune key=value ...] [id=value ...]
//
// Parameters are given by ID in their natural units (same table as the plug-in, docs/PARAMETERS.md);
// choices by index. The output is the plug-in output (dry + wet) for a unit impulse at t = 0 on both
// channels, for a 50 ms white-noise burst, or for a steady sine of --freq Hz at -6 dBFS (v0.5: pitch
// stability of the tail). Set dry=-60 to measure the wet response only. A WAV file as input (v0.7, one or two
// channels, at the rate of the render) is followed by --seconds of silence.
// --tune overrides a structural constant of the late network, for research only: scatter (ms),
// taps (1..4), offset and dsize (times the model's tail offset and diffuser size), poly (0/1),
// stages of the input diffuser, seed, lines (number of lines), lenscale (times both delay limits),
// hiscale (times the longest delay only), outscale (output level of the network, v0.5), spreadin (0/1:
// input before the scattering, v0.5), allpass and storescale (coefficient of the all-passes of the v0.6
// network, and what multiplies their delays).
// With onConv=1 the convolution node is prepared exactly as in the plug-in (built-in synthetic IR,
// or --ir for convSource=0), synchronously, before the first sample.
// --preroll S processes S seconds of silence first (not written): the state of a session where the
// settings and the IR were loaded before playback (every glide finished).
#include "../Common/WavReader.h"
#include "../Common/WavWriter.h"

#include "DSP/Core/Random.h"
#include "DSP/Engine/ParameterMapping.h"
#include "DSP/Engine/ZusteEngine.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <utility>
#include <vector>

int main (int argc, char** argv)
{
    using namespace zygote::reverb;
    if (argc < 2)
    {
        std::printf ("usage: zygote_reverb_render <out.wav> [--fs N] [--seconds S] [--input impulse|burst] [--block N] [--preroll S] [id=value ...]\n");
        return 2;
    }
    const std::string out = argv[1];
    double fs = 48000.0, seconds = 6.0, tempo = 120.0, preroll = 0.0, freq = 1000.0;
    int block = 512;
    std::string input = "impulse", irFile;
    std::vector<std::pair<std::string, double>> tuning;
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
        else if (a == "--preroll" && i + 1 < argc) preroll = std::max (0.0, std::atof (argv[++i]));
        else if (a == "--freq" && i + 1 < argc) freq = std::atof (argv[++i]);
        else if (a == "--ir" && i + 1 < argc) irFile = argv[++i];
        else if (a == "--tune" && i + 1 < argc)
        {
            const std::string t = argv[++i];
            const auto eq = t.find ('=');
            tuning.emplace_back (t.substr (0, eq), eq == std::string::npos ? 0.0 : std::atof (t.substr (eq + 1).c_str()));
        }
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

    auto enginePtr = std::make_unique<ZusteEngine>();
    auto& engine = *enginePtr;
    auto settings = params::mapToEngine (values.data(), tempo, fs);
    for (const auto& [key, value] : tuning)
    {
        if (key == "scatter") settings.late.structure.scatterMs = value;
        else if (key == "taps") settings.late.structure.outputTaps = (int) value;
        else if (key == "offset") settings.lateOffsetS *= value;
        else if (key == "poly") settings.late.structure.polyphase = value > 0.5;
        else if (key == "stages") settings.late.diffusionStages = (int) value;
        else if (key == "dsize") settings.late.diffusionSizeMs *= value;
        else if (key == "seed") settings.late.seed = (std::uint64_t) value;
        else if (key == "lines") settings.late.lines = (int) value;
        else if (key == "lenscale")
        {
            settings.late.minDelayMs *= value;
            settings.late.maxDelayMs *= value;
        }
        else if (key == "hiscale") settings.late.maxDelayMs *= value;
        else if (key == "outscale") settings.late.structure.outputScale = value;
        else if (key == "spreadin") settings.late.structure.scatteredInput = value > 0.5;
        else if (key == "direct") settings.late.structure.directInput = value;
        else if (key == "allpass") settings.late.structure.allpass = value;
        else if (key == "storescale")
        {
            settings.late.structure.storeMinMs *= value;
            settings.late.structure.storeMaxMs *= value;
        }
        else
        {
            std::fprintf (stderr, "unknown tuning key '%s'\n", key.c_str());
            return 2;
        }
    }
    engine.setSettings (settings);
    engine.prepare (fs, block);

    std::unique_ptr<PreparedConvolution> conv;
    if (values[(std::size_t) params::onConv] >= 0.5f)
    {
        const auto recipe = params::irRecipe (values.data());
        IrData file;
        if (recipe.uses (0) && (irFile.empty() || ! zygote::tools::readWav (irFile, file.channels, file.sampleRate)))
        {
            std::fprintf (stderr, "the IR source \"User IR File\" needs a readable --ir file\n");
            return 2;
        }
        if (file.channels.size() == 3)
            file.channels.resize (2);
        else if (file.channels.size() > 4)
            file.channels.resize (4);
        auto source = [&] (int index) { return index == 0 ? file : generateIrSource (index, recipe, fs); };
        const IrData ir = recipe.morph > 0.0 ? morphIrSources (source (recipe.sourceA), source (recipe.sourceB), recipe.morph, fs)
                                             : source (recipe.sourceA);
        conv = prepareConvolution (ir, params::convolutionBuildSpec (values.data()), fs);
        engine.setConvolution (conv.get());
    }
    auto n = (std::size_t) (seconds * fs);
    std::vector<std::vector<float>> ch (2, std::vector<float> (n, 0.0f));
    if (input.size() > 4 && input.substr (input.size() - 4) == ".wav")
    {
        std::vector<std::vector<float>> file;
        double rate = 0.0;
        if (! zygote::tools::readWav (input, file, rate) || file.empty() || rate != fs)
        {
            std::fprintf (stderr, "cannot read %s at %.0f Hz\n", input.c_str(), fs);
            return 2;
        }
        n += file[0].size();
        for (std::size_t c = 0; c < 2; ++c)
        {
            ch[c] = file[std::min (c, file.size() - 1)];
            ch[c].resize (n, 0.0f);
        }
    }
    else if (input == "sine")
    {
        for (std::size_t i = 0; i < n; ++i)
            ch[0][i] = ch[1][i] = (float) (0.5 * std::sin (2.0 * 3.14159265358979323846 * freq * (double) i / fs));
    }
    else if (input == "burst")
    {
        Random rng (12345u);
        for (std::size_t i = 0; i < (std::size_t) (0.05 * fs) && i < n; ++i)
            ch[0][i] = ch[1][i] = (float) (0.5 * rng.nextBipolar());
    }
    else
    {
        ch[0][0] = ch[1][0] = 1.0f;
    }
    {
        std::vector<float> silence[2] = { std::vector<float> ((std::size_t) block, 0.0f), std::vector<float> ((std::size_t) block, 0.0f) };
        for (std::size_t done = 0, total = (std::size_t) (preroll * fs); done < total; done += (std::size_t) block)
        {
            const int len = (int) std::min ((std::size_t) block, total - done);
            std::fill (silence[0].begin(), silence[0].end(), 0.0f);
            std::fill (silence[1].begin(), silence[1].end(), 0.0f);
            engine.setSettings (settings);
            engine.process (silence[0].data(), silence[1].data(), len);
        }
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
    std::printf ("{\"file\": \"%s\", \"lines\": %d, \"minMs\": %.3f, \"maxMs\": %.3f, \"scatterMs\": %.3f, \"outScale\": %.4f, "
                 "\"stability\": %d, \"rho\": %.6f, \"guardDb\": %.3f, \"protectDb\": %.3f",
                 jsonPath.c_str(), engine.getLateNetwork().getNumLines(), settings.late.minDelayMs, settings.late.maxDelayMs,
                 settings.late.structure.scatterMs, settings.late.structure.outputScale, (int) t.stability.status,
                 t.stability.gainBound, t.guardReductionDb, t.protectionReductionDb);
    if (conv != nullptr)
        std::printf (", \"conv\": {\"lengthS\": %.4f, \"t30\": %.4f, \"t30Low\": %.4f, \"t30Mid\": %.4f, \"t30High\": %.4f, "
                     "\"gainBound\": %.4f, \"hybrid\": %s, \"tailGain\": %.6f, \"matchErrorDb\": [%.3f, %.3f, %.3f]}",
                     conv->irLengthS, conv->analysis.t30, conv->analysis.t30Low, conv->analysis.t30Mid, conv->analysis.t30High,
                     conv->kernelGainBound, conv->mode == ConvolutionMode::Hybrid ? "true" : "false", conv->tail.gain,
                     conv->tail.matchErrorDb[0], conv->tail.matchErrorDb[1], conv->tail.matchErrorDb[2]);
    std::printf ("}\n");
    return 0;
}
