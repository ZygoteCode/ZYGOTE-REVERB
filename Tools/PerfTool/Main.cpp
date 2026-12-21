// zygote_reverb_perf - CPU cost of the engine (docs/MEASUREMENTS.md section 5).
// Prints, per configuration and sample rate, the processing time as a percentage of real time
// for one core (stereo, 512-sample blocks, 20 s of noise; robust estimate: per-block times, median
// over the cycles of the longest partition for each position in the cycle, averaged), then the cost of the
// convolution node per IR length and layout, and the distribution of per-block processing times
// (mean, 99.9th percentile, maximum) to show whether long IRs cause CPU spikes.
//
//   zygote_reverb_perf [--conv-only | --eq-smart]
//
// --eq-smart: cost of the v0.3 EQ system and intelligent controls (every parametric EQ with all its
// bands, both graphic EQs at 31 bands, the decay EQ, every smart stage) against the same routing
// without them.
#include "DSP/Convolution/ConvolutionNode.h"
#include "DSP/Core/Fft.h"
#include "DSP/Core/Random.h"
#include "DSP/Engine/ParameterMapping.h"
#include "DSP/Engine/ZusteEngine.h"

#include <algorithm>
#include <chrono>
#include <complex>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace
{
using namespace zygote::reverb;

IrData noiseIr (double seconds, int channels, double fs)
{
    Random rng (77u);
    IrData ir;
    ir.sampleRate = fs;
    const int n = (int) std::lround (seconds * fs);
    ir.channels.assign ((std::size_t) channels, std::vector<float> ((std::size_t) n));
    for (auto& c : ir.channels)
        for (int i = 0; i < n; ++i)
            c[(std::size_t) i] = (float) (rng.nextBipolar() * std::pow (10.0, -3.0 * i / (0.8 * n)));
    return ir;
}

EngineSettings convolutionOnly (double fs)
{
    auto v = params::defaultValues();
    auto s = params::mapToEngine (v.data(), 120.0, fs);
    s.routing = makeRoutingPreset (RoutingPreset::ConvolutionSpace);
    s.dryDb = -120.0;
    return s;
}

/** Per-block times (seconds) of `seconds` of noise through the engine. */
std::vector<double> blockTimes (const EngineSettings& settings, const PreparedConvolution* conv, double fs, int block, double seconds)
{
    auto e = std::make_unique<ZusteEngine>();
    e->setSettings (settings);
    e->prepare (fs, block);
    e->setConvolution (conv);
    std::vector<float> l ((std::size_t) block), r ((std::size_t) block);
    Random rng (1u);
    const int blocks = (int) (seconds * fs / block);
    std::vector<double> times;
    times.reserve ((std::size_t) blocks);
    for (int b = 0; b < blocks; ++b)
    {
        for (int i = 0; i < block; ++i)
        {
            l[(std::size_t) i] = (float) (0.1 * rng.nextBipolar());
            r[(std::size_t) i] = (float) (0.1 * rng.nextBipolar());
        }
        const auto t0 = std::chrono::steady_clock::now();
        e->setSettings (settings);
        e->process (l.data(), r.data(), block);
        times.push_back (std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count());
    }
    return times;
}

/** Robust load: for each position in the 32768-sample cycle (the longest partition at any rate), the median block time over all cycles;
    returns {mean of those medians, worst of them} in seconds. Insensitive to bursts of other
    processes (a burst must hit the same position in most cycles to move a median). */
std::pair<double, double> robustBlockTime (const std::vector<double>& t, int block)
{
    const int perCycle = std::max (1, 32768 / block);
    const std::size_t skip = std::min (t.size() / 4, (std::size_t) perCycle); // warm-up
    double sum = 0.0, worst = 0.0;
    for (int pos = 0; pos < perCycle; ++pos)
    {
        std::vector<double> v;
        for (std::size_t i = skip + (std::size_t) pos; i < t.size(); i += (std::size_t) perCycle)
            v.push_back (t[i]);
        std::nth_element (v.begin(), v.begin() + (std::ptrdiff_t) (v.size() / 2), v.end());
        sum += v[v.size() / 2];
        worst = std::max (worst, v[v.size() / 2]);
    }
    return { sum / perCycle, worst };
}

void convolutionTables()
{
    struct Row
    {
        const char* name;
        double seconds;
        int channels;
        bool hybrid;
    };
    const Row rows[] = { { "0.5 s stereo IR", 0.5, 2, false },  { "2 s stereo IR", 2.0, 2, false },
                         { "5 s stereo IR", 5.0, 2, false },    { "10 s stereo IR", 10.0, 2, false },
                         { "10 s true-stereo IR", 10.0, 4, false }, { "Hybrid (80 ms of a 5 s IR + tail)", 5.0, 2, true } };
    std::printf ("\n| Convolution node only | 44.1 kHz | 48 kHz | 96 kHz | 192 kHz |\n|---|---|---|---|---|\n");
    for (const auto& row : rows)
    {
        std::printf ("| %s |", row.name);
        for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
        {
            ConvolutionBuildSpec spec;
            spec.mode = row.hybrid ? ConvolutionMode::Hybrid : ConvolutionMode::Convolution;
            auto prepared = prepareConvolution (noiseIr (row.seconds, row.channels, fs), spec, fs);
            const auto t = blockTimes (convolutionOnly (fs), prepared.get(), fs, 512, 20.0);
            std::printf (" %.2f %% |", 100.0 * robustBlockTime (t, 512).first / (512.0 / fs));
            std::fflush (stdout);
        }
        std::printf ("\n");
    }

    // Raw maxima include operating-system noise; the per-position median (median over all 32768-sample
    // cycles of the block at each position in the cycle) shows the deterministic load pattern.
    std::printf ("\n| Per-block time, 10 s stereo IR, 48 kHz | block | mean | worst cycle position (median) | 99.9 %% | max (incl. OS noise) |\n|---|---|---|---|---|---|\n");
    for (int block : { 32, 64, 512 })
    {
        ConvolutionBuildSpec spec;
        auto prepared = prepareConvolution (noiseIr (10.0, 2, 48000.0), spec, 48000.0);
        auto t = blockTimes (convolutionOnly (48000.0), prepared.get(), 48000.0, block, 20.0);
        const auto [mean, worstMedian] = robustBlockTime (t, block);
        const std::size_t skip = std::min (t.size() / 4, (std::size_t) std::max (1, 4096 / block) * 8);
        std::vector<double> sorted (t.begin() + (std::ptrdiff_t) skip, t.end());
        std::sort (sorted.begin(), sorted.end());
        const double p999 = sorted[(std::size_t) (0.999 * (double) (sorted.size() - 1))], mx = sorted.back();
        const double duration = block / 48000.0;
        std::printf ("| | %d (%.2f ms) | %.0f us (%.0f %%) | %.0f us (%.0f %%) | %.0f us | %.0f us |\n", block, duration * 1.0e3,
                     mean * 1.0e6, 100.0 * mean / duration, worstMedian * 1.0e6, 100.0 * worstMedian / duration, p999 * 1.0e6, mx * 1.0e6);
        std::fflush (stdout);
    }
}
} // namespace

void microBenchmarks()
{
    // FFT cost per transform.
    for (int order : { 7, 10, 13 })
    {
        RealFft<float> fft;
        fft.prepare (order);
        const int n = 1 << order;
        std::vector<float> x ((std::size_t) n, 0.25f);
        std::vector<std::complex<float>> X ((std::size_t) (n / 2 + 1));
        const int reps = std::max (50, 4000000 / n);
        const auto t0 = std::chrono::steady_clock::now();
        for (int r = 0; r < reps; ++r)
        {
            fft.forward (x.data(), X.data());
            fft.inverse (X.data(), x.data());
        }
        const double us = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() * 1.0e6 / (2.0 * reps);
        std::printf ("RealFft<float> %5d points: %8.2f us per transform\n", n, us);
    }
    // Cost of one setSettings() call with nothing changed (done once per host block).
    {
        auto e = std::make_unique<ZusteEngine>();
        const auto settings = params::mapToEngine (params::defaultValues().data(), 120.0, 48000.0);
        e->setSettings (settings);
        e->prepare (48000.0, 512);
        const int reps = 2000;
        const auto t0 = std::chrono::steady_clock::now();
        for (int r = 0; r < reps; ++r)
            e->setSettings (settings);
        const double us = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() * 1.0e6 / reps;
        std::printf ("ZusteEngine::setSettings (unchanged): %8.2f us per call\n", us);
        const auto t1 = std::chrono::steady_clock::now();
        double sink = 0.0;
        for (int r = 0; r < reps; ++r)
            sink += e->getLateNetwork().maxLoopGain();
        const double us2 = std::chrono::duration<double> (std::chrono::steady_clock::now() - t1).count() * 1.0e6 / reps;
        std::printf ("FeedbackDelayNetwork::maxLoopGain: %8.2f us per call (%g)\n", us2, sink / reps);
    }
}

int main (int argc, char** argv)
{
    using namespace zygote::reverb;
    if (argc > 1 && std::strcmp (argv[1], "--conv-only") == 0)
    {
        convolutionTables();
        return 0;
    }
    if (argc > 1 && std::strcmp (argv[1], "--micro") == 0)
    {
        microBenchmarks();
        return 0;
    }
    if (argc > 1 && std::strcmp (argv[1], "--spikes") == 0)
    {
        // Diagnostic: the slowest blocks and where they fall in the partition periods.
        const int block = 64;
        ConvolutionBuildSpec spec;
        auto prepared = prepareConvolution (noiseIr (10.0, 2, 48000.0), spec, 48000.0);
        const auto t = blockTimes (convolutionOnly (48000.0), prepared.get(), 48000.0, block, 20.0);
        std::vector<int> order (t.size());
        for (std::size_t i = 0; i < order.size(); ++i)
            order[i] = (int) i;
        std::sort (order.begin(), order.end(), [&t] (int a, int b) { return t[(std::size_t) a] > t[(std::size_t) b]; });
        for (int k = 0; k < 40; ++k)
        {
            const int i = order[(std::size_t) k];
            const long long first = (long long) i * block;
            std::printf ("block %6d  %8.1f us  start mod 4096 = %4lld  mod 512 = %3lld\n", i, t[(std::size_t) i] * 1.0e6, first % 4096, first % 512);
        }
        return 0;
    }
    struct Config
    {
        const char* name;
        std::vector<std::pair<int, float>> set; // parameter index, plain value
        bool everything;
    };
    using namespace params;
    // Every v0.3 EQ and intelligent control active (worst case of the EQ system), and its parts.
    std::vector<std::pair<int, float>> peq, graphic, decayEq, smartAll;
    for (int slot = 0; slot < (int) EqSlot::Count; ++slot)
    {
        auto& eqSmart = peq;
        eqSmart.emplace_back (eqOnIndex (slot), 1.0f);
        for (int b = 0; b < eqSlotBands (slot); ++b)
        {
            eqSmart.emplace_back (eqBandIndex (slot, b, EqField::On), 1.0f);
            eqSmart.emplace_back (eqBandIndex (slot, b, EqField::Type), 0.0f); // bell
            eqSmart.emplace_back (eqBandIndex (slot, b, EqField::Freq), (float) (60.0 * std::pow (2.0, b)));
            eqSmart.emplace_back (eqBandIndex (slot, b, EqField::Gain), (b % 2 == 0) ? 3.0f : -3.0f);
            eqSmart.emplace_back (eqBandIndex (slot, b, EqField::Stereo), (float) (b % 3)); // stereo, mid, side
        }
    }
    for (int slot = 0; slot < kGeqSlots; ++slot)
    {
        graphic.emplace_back (geqIndex (slot, GeqField::Bands), 3.0f); // 31 bands
        for (int i = 0; i < 31; ++i)
            graphic.emplace_back (geqSliderIndex (slot, i), (i % 2 == 0) ? 40.0f : -40.0f);
    }
    for (int idx : { decEq01, decEq03, decEq05, decEq07, decEq09 })
        decayEq.emplace_back (idx, 0.7f);
    for (int idx : { decEq02, decEq04, decEq06, decEq08, decEq10 })
        decayEq.emplace_back (idx, 1.3f);
    decayEq.insert (decayEq.end(), { { decB1On, 1.0f }, { decB1Scale, 1.5f }, { decB2On, 1.0f }, { decB2Scale, 0.6f } });
    smartAll = { { duckRange, 9.0f }, { tgAmount, 6.0f }, { clrDeEss, 6.0f }, { clrMud, 4.0f }, { adDepth, 6.0f }, { modLowDepth, 30.0f } };
    auto with = [] (std::vector<std::pair<int, float>> a, const std::vector<std::pair<int, float>>& b) {
        a.insert (a.end(), b.begin(), b.end());
        return a;
    };
    const auto eqSmart = with (with (with (peq, graphic), decayEq), smartAll);
    const bool eqSmartOnly = argc > 1 && std::strcmp (argv[1], "--eq-smart") == 0;
    const std::vector<Config> configs = eqSmartOnly
        ? std::vector<Config> {
              { "Hall, classic engine", { { engine, 1.0f } }, false },
              { "Hall, 16 lines (default)", {}, false },
              { "Hall + parametric EQs (all bands of every location)", peq, false },
              { "Hall + both graphic EQs (31 bands)", graphic, false },
              { "Hall + decay EQ (10 octaves + 2 bands)", decayEq, false },
              { "Hall + every intelligent control", smartAll, false },
              { "Hall + every EQ and intelligent control", eqSmart, false },
              { "Experimental routing, seven algorithmic nodes", { { quality, 1.0f } }, true },
              { "Experimental routing + every EQ and intelligent control", with ({ { quality, 1.0f } }, eqSmart), true },
          }
        : std::vector<Config> {
              { "Hall, 16 lines (default)", {}, false },
              { "Cathedral, 32 lines, 8 s", { { algorithm, 3.0f }, { quality, 2.0f }, { decay, 8.0f } }, false },
              { "Plate, 16 lines", { { algorithm, 4.0f } }, false },
              { "Experimental routing, seven algorithmic nodes", { { quality, 1.0f } }, true },
              { "Hall + every EQ and intelligent control (v0.3)", eqSmart, false },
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
            const auto t = blockTimes (settings, nullptr, fs, 512, eqSmartOnly ? 6.0 : 20.0);
            std::printf (" %.2f %% |", 100.0 * robustBlockTime (t, 512).first / (512.0 / fs));
            std::fflush (stdout);
        }
        std::printf ("\n");
    }
    if (! eqSmartOnly)
        convolutionTables();
    return 0;
}
