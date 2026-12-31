// zygote_reverb_advise: the assistant that calculates (docs/ASSISTANT.md) from the command line, one line of JSON per file. For the
// measurements in Research/Python; the plug-in does the same in its own window.
//
//   zygote_reverb_advise [--tempo 120] [--taste much longer near bright] [--profile] file.wav [file.wav ...]
//
// --profile stops after what is heard of the source.
#include "../Common/WavReader.h"

#include "DSP/Analysis/Advisor.h"
#include "DSP/Engine/ParameterMapping.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using namespace zygote::reverb;

int main (int argc, char** argv)
{
    double tempo = 120.0;
    Taste taste;
    bool proposing = true;
    std::vector<std::string> files;
    for (int i = 1; i < argc; ++i)
    {
        const std::string a = argv[i];
        if (a == "--tempo" && i + 1 < argc)
            tempo = std::atof (argv[++i]);
        else if (a == "--taste" && i + Taste::kAxes < argc)
            for (double& v : taste.at)
                v = std::atof (argv[++i]);
        else if (a == "--profile")
            proposing = false;
        else
            files.push_back (a);
    }
    if (files.empty())
    {
        std::printf ("usage: zygote_reverb_advise [--tempo 120] [--taste much longer near bright] [--profile] file.wav ...\n");
        return 1;
    }
    for (const auto& file : files)
    {
        std::vector<std::vector<float>> channels;
        double rate = 0.0;
        if (! zygote::tools::readWav (file, channels, rate))
        {
            std::printf ("{\"file\": \"%s\", \"error\": \"cannot be read\"}\n", file.c_str());
            continue;
        }
        const auto t0 = std::chrono::steady_clock::now();
        auto since = [&] { return std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(); };
        std::vector<float> mono (channels[0]);
        for (std::size_t c = 1; c < channels.size(); ++c)
            for (std::size_t i = 0; i < mono.size(); ++i)
                mono[i] += (channels[c][i] - mono[i]) / (float) (c + 1);
        Advisor advisor;
        const bool heard = advisor.listen (mono, rate, tempo, params::defaultValues());
        const double t1 = since();
        std::string name = file;
        for (char& c : name)
            if (c == '\\')
                c = '/';
        std::printf ("{\"file\": \"%s\", \"heard\": %d, \"kind\": \"%s\", \"onsets\": %.2f, \"crest\": %.2f, \"voice\": %.3f, \"mid\": %.3f, \"steady\": %.3f, \"air\": %.2f, \"uneven\": %.2f, \"fall\": %.2f, \"centroid\": %.0f, "
                     "\"proposals\": [",
                     name.c_str(), heard ? 1 : 0, advisor.profile().kind.c_str(), advisor.profile().onsetsPerSecond, advisor.profile().crestDb, advisor.profile().voiceShare, advisor.profile().midShare,
                     advisor.profile().steadiness, advisor.profile().airWanderDb, advisor.profile().unevennessDb, advisor.profile().fallDb, advisor.profile().centroidHz);
        if (heard && proposing)
            for (int k = 0; k < 2; ++k)
            {
                const auto p = advisor.propose (taste, advisor.characters()[(std::size_t) k]);
                std::printf ("%s{\"algorithm\": %d, \"decay\": %.3f, \"high\": %.3f, \"preDelay\": %.1f, \"size\": %.0f, \"amount\": %.2f, \"together\": %.2f, \"covered\": %.4f, \"values\": {", k > 0 ? ", " : "", p.algorithm, p.decayS, p.highDecay,
                             p.preDelayMs, p.size, p.amountLu, p.togetherLu, p.covered);
                bool first = true;
                for (const auto& [index, value] : p.values)
                {
                    std::printf ("%s\"%s\": %.6g", first ? "" : ", ", params::specs()[(std::size_t) index].id.c_str(), (double) value);
                    first = false;
                }
                std::printf ("}, \"reasons\": [");
                for (std::size_t i = 0; i < p.reasons.size(); ++i)
                    std::printf ("%s\"%s\"", i > 0 ? ", " : "", p.reasons[i].c_str());
                std::printf ("]}");
            }
        std::printf ("], \"weighed\": %lld, \"seconds\": [%.2f, %.2f]}\n", advisor.settingsWeighed(), t1, since() - t1);
        std::fflush (stdout);
    }
    return 0;
}
