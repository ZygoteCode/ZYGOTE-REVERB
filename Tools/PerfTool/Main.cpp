// zygote_reverb_perf - CPU cost of the engine (docs/MEASUREMENTS.md section 5).
// Prints, per configuration and sample rate, the processing time as a percentage of real time
// for one core (stereo, 512-sample blocks, 20 s of noise; best of 3 runs).
#include "DSP/Core/Random.h"
#include "DSP/Engine/ParameterMapping.h"
#include "DSP/Engine/ZusteEngine.h"

#include <chrono>
#include <cstdio>
#include <string>
#include <vector>

int main()
{
    using namespace zygote::reverb;
    struct Config
    {
        const char* name;
        std::vector<std::pair<int, float>> set; // parameter index, plain value
        bool everything;
    };
    using namespace params;
    const std::vector<Config> configs = {
        { "Hall, 16 lines (default)", {}, false },
        { "Cathedral, 32 lines, 8 s", { { algorithm, 3.0f }, { quality, 2.0f }, { decay, 8.0f } }, false },
        { "Plate, 16 lines", { { algorithm, 4.0f } }, false },
        { "All seven nodes on (Experimental routing)", { { quality, 1.0f } }, true },
    };
    std::printf ("| Configuration | 44.1 kHz | 48 kHz | 96 kHz | 192 kHz |\n|---|---|---|---|---|\n");
    for (const auto& c : configs)
    {
        std::printf ("| %s |", c.name);
        for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
        {
            auto v = defaultValues();
            for (const auto& [idx, val] : c.set)
                v[(std::size_t) idx] = val;
            if (c.everything)
            {
                const auto m = makeRoutingPreset (RoutingPreset::Experimental);
                for (int s = 0; s <= kNumNodes; ++s)
                    for (int d = 0; d <= kNumNodes; ++d)
                        if (const int i = sendIndex (s, d); i >= 0)
                            v[(std::size_t) i] = (float) (100.0 * m.send (s, d));
                for (int idx : { onEarly, onLate, onDelay, onPingPong, onChorus, onFlanger, onDiffusion })
                    v[(std::size_t) idx] = 1.0f;
                v[(std::size_t) sendIndex (kInputSource, (int) Node::PingPong)] = 40.0f;
                v[(std::size_t) choVoices] = 8.0f;
            }
            const auto settings = mapToEngine (v.data(), 120.0, fs);
            const int block = 512;
            const int blocks = (int) (20.0 * fs / block);
            std::vector<float> l (block), r (block);
            Random rng (1u);
            double best = 1.0e9;
            for (int run = 0; run < 3; ++run)
            {
                ZusteEngine e;
                e.setSettings (settings);
                e.prepare (fs, block);
                const auto t0 = std::chrono::steady_clock::now();
                for (int b = 0; b < blocks; ++b)
                {
                    for (int i = 0; i < block; ++i)
                    {
                        l[(std::size_t) i] = (float) (0.1 * rng.nextBipolar());
                        r[(std::size_t) i] = (float) (0.1 * rng.nextBipolar());
                    }
                    e.setSettings (settings);
                    e.process (l.data(), r.data(), block);
                }
                const double elapsed = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
                best = std::min (best, elapsed);
            }
            std::printf (" %.2f %% |", 100.0 * best / 20.0);
            std::fflush (stdout);
        }
        std::printf ("\n");
    }
    return 0;
}
