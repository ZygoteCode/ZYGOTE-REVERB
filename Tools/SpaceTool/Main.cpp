// zygote_reverb_space: "Take the space" (docs/SPACE.md) from the command line, one line of JSON per file. For the measurements in
// Research/Python; the plug-in does the same in its own window.
//
//   zygote_reverb_space [--seconds 30] [--no-ear] [--no-plan] [--direct out.wav] file.wav [file.wav ...]
//
// --no-ear listens with the rule instead of the network, --no-plan stops after the findings, --direct writes the recording as it is left
// without its space.
#include "../Common/WavReader.h"
#include "../Common/WavWriter.h"

#include "DSP/Analysis/Space/SpaceFinder.h"
#include "DSP/Engine/ParameterMapping.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using namespace zygote::reverb;

int main (int argc, char** argv)
{
    space::Options options;
    bool planning = true;
    std::string directFile;
    std::vector<std::string> files;
    for (int i = 1; i < argc; ++i)
    {
        const std::string a = argv[i];
        if (a == "--seconds" && i + 1 < argc)
            options.mostSeconds = std::atof (argv[++i]);
        else if (a == "--direct" && i + 1 < argc)
            directFile = argv[++i];
        else if (a == "--no-ear")
            options.neural = false;
        else if (a == "--no-plan")
            planning = false;
        else
            files.push_back (a);
    }
    if (files.empty())
    {
        std::printf ("usage: zygote_reverb_space [--seconds S] [--no-ear] [--no-plan] [--direct out.wav] file.wav ...\n");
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
        space::SpaceFinder finder;
        const auto f = finder.listen (channels, rate, options);
        const double t1 = since();
        space::Plan p;
        if (planning)
            p = finder.plan();
        const auto after = finder.findings(); // (what listening to itself made of them)
        const double t2 = since();
        if (! directFile.empty())
        {
            std::vector<std::vector<float>> out { finder.direct().channel[0] };
            if (finder.direct().stereo)
                out.push_back (finder.direct().channel[1]);
            (void) zygote::tools::writeWavFloat (directFile, out, 48000);
        }
        std::string name = file;
        for (char& c : name)
            if (c == '\\')
                c = '/';
        const auto &e = f.echo, &pe = p.echo;
        const auto &s = f.sweep, &ps = p.sweep;
        const auto& r = after.room;
        std::printf ("{\"file\": \"%s\", \"valid\": %d, \"problem\": \"%s\", \"stereo\": %s, ", name.c_str(), f.valid ? 1 : 0, f.problem.c_str(), f.stereo ? "true" : "false");
        auto echoOf = [] (const char* title, const space::Echo& x) {
            std::printf ("\"%s\": {\"kind\": %d, \"timeL\": %.4f, \"timeR\": %.4f, \"level\": %.4f, \"feedback\": %.4f, \"highCut\": %.0f, \"lowCut\": %.0f, \"width\": %.3f, \"rightFirst\": %d, \"throughRoom\": %d, \"central\": %d, "
                         "\"simpler\": %.5f, \"steadiness\": %.4f}, ",
                         title, (int) x.kind, x.timeMs[0], x.timeMs[1], x.level, x.feedback, x.highCutHz, x.lowCutHz, x.width, x.rightFirst ? 1 : 0, x.throughRoom ? 1 : 0, x.central ? 1 : 0, x.simpler, x.steadiness);
        };
        auto sweepOf = [] (const char* title, const space::Sweep& x) {
            std::printf ("\"%s\": {\"present\": %d, \"triangle\": %d, \"centre\": %.4f, \"depth\": %.4f, \"rate\": %.5f, \"stereoPhase\": %.4f, \"mix\": %.4f, \"feedback\": %.4f, "
                         "\"simpler\": %.5f, \"clearness\": %.3f}, ",
                         title, x.present ? 1 : 0, x.triangle ? 1 : 0, x.centreMs, x.depthMs, x.rateHz, x.stereoPhase, x.mix, x.feedback, x.simpler, x.clearness);
        };
        auto list = [] (const char* title, auto&& value) {
            std::printf ("\"%s\": [", title);
            for (int o = 0; o < space::Room::kOctaves; ++o)
                std::printf ("%s%.5g", o > 0 ? ", " : "", (double) value ((std::size_t) o));
            std::printf ("], ");
        };
        echoOf ("echo", e);
        sweepOf ("sweep", s);
        std::printf ("\"room\": {\"neural\": %d, \"width\": %.4f, \"wetDb\": %.3f, ", r.neural ? 1 : 0, r.width, r.wetDb);
        list ("t60", [&] (std::size_t o) { return r.t60[o]; });
        list ("tail", [&] (std::size_t o) { return r.tail[o]; });
        for (int g = 0; g < space::Room::kGroups; ++g)
            list (("early" + std::to_string (g)).c_str(), [&] (std::size_t o) { return r.early[o][(std::size_t) g]; });
        list ("heard", [&] (std::size_t o) { return r.heard[o]; });
        std::printf ("\"arrival\": [");
        for (std::size_t k = 0; k < r.arrival.size(); ++k)
            std::printf ("%s%.4g", k > 0 ? ", " : "", r.arrival[k]);
        std::printf ("], \"found\": %d}, ", f.reverberant ? 1 : 0);
        echoOf ("planEcho", pe);
        sweepOf ("planSweep", ps);
        std::printf ("\"plan\": {\"valid\": %d, \"match\": %.4f, \"decayError\": %.2f, \"levelError\": %.3f, \"reverbDb\": %.2f}, \"values\": {", p.valid ? 1 : 0, p.match, p.decayErrorPercent, p.levelErrorDb, p.reverbDb);
        if (p.valid)
        {
            bool first = true;
            for (const auto& [index, value] : space::SpaceFinder::values (f, p, {}))
            {
                std::printf ("%s\"%s\": %.6g", first ? "" : ", ", params::specs()[(std::size_t) index].id.c_str(), (double) value);
                first = false;
            }
        }
        std::printf ("}, \"seconds\": [%.2f, %.2f]}\n", t1, t2 - t1);
        std::fflush (stdout);
    }
    return 0;
}
