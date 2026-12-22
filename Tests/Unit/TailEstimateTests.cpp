// Tail length reported to the host (docs/VALIDATION.md): never shorter than the real tail.
#include "DSP/Analysis/TailEstimate.h"
#include "DSP/Core/Random.h"
#include "DSP/Engine/ParameterMapping.h"
#include "DSP/Engine/ZusteEngine.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <memory>
#include <vector>

using namespace zygote::reverb;

namespace
{
constexpr double kFs = 48000.0;

using Values = std::vector<float>;
void set (Values& v, int id, float x) { v[(std::size_t) id] = x; }

/** Seconds from the end of a noise burst until the wet output stays 60 dB below its level then. */
double measuredTail (const Values& v, double limit)
{
    auto settings = params::mapToEngine (v.data(), 120.0, kFs);
    settings.dryDb = -120.0;
    settings.outputProtection = false;
    auto e = std::make_unique<ZusteEngine>();
    e->setSettings (settings);
    e->prepare (kFs, 960);
    Random rng (4u);
    std::vector<float> l (960), r (960);
    double reference = 0.0, last = 0.0;
    const int burst = 40; // 0.8 s
    for (int block = 0; block < burst + (int) (limit / 0.02); ++block)
    {
        for (std::size_t i = 0; i < 960; ++i)
        {
            l[i] = block < burst ? 0.2f * (float) rng.nextBipolar() : 0.0f;
            r[i] = block < burst ? 0.2f * (float) rng.nextBipolar() : 0.0f;
        }
        e->process (l.data(), r.data(), 960);
        double energy = 0.0;
        for (std::size_t i = 0; i < 960; ++i)
            energy += (double) l[i] * l[i] + (double) r[i] * r[i];
        if (block >= burst - 10 && block < burst + 10)
            reference = std::max (reference, energy);
        if (block >= burst && energy > 1.0e-6 * reference)
            last = 0.02 * (block - burst + 1);
    }
    return last;
}
} // namespace

TEST_CASE ("The reported tail length covers the real one", "[engine][tail]")
{
    using namespace params;
    struct Case
    {
        const char* name;
        std::vector<std::pair<int, float>> values;
        double slack; // the estimate may be this many times longer than the measured tail
    };
    std::vector<std::pair<int, float>> allBands;
    for (int k = 0; k < DecaySpec::kGraphicBands; ++k)
        allBands.emplace_back (decEq01 + k, 3.0f);
    const Case cases[] = {
        { "default", {}, 1.5 },
        { "decay EQ, every band x3", allBands, 1.5 },
        // A single band stretched four times over a 1 s decay: the v0.5 network realises it 7 % short
        // (3.7 s at 500 Hz; v0.4: 3.5 % short) and that band starts below the broadband peak, so the
        // estimate (from the designed decay) is generous here.
        { "decay EQ, one band x4", { { decEq01 + 4, 4.0f }, { decay, 1.0f } }, 1.8 },
        { "decay EQ, shorter", { { decEq01 + 0, 0.5f }, { decEq01 + 1, 0.5f }, { decEq01 + 2, 0.5f }, { decEq01 + 3, 0.5f }, { decEq01 + 4, 0.5f },
                                 { decEq01 + 5, 0.5f }, { decEq01 + 6, 0.5f }, { decEq01 + 7, 0.5f }, { decEq01 + 8, 0.5f }, { decEq01 + 9, 0.5f }, { decay, 4.0f } }, 1.7 },
        { "parametric decay band x4", { { decB1On, 1.0f }, { decB1Freq, 700.0f }, { decB1Q, 1.0f }, { decB1Scale, 4.0f }, { decay, 1.0f } }, 1.6 },
        { "second slope", { { slopes, 1.0f }, { slope2Time, 4.0f }, { slope2Level, -12.0f }, { decay, 1.0f } }, 1.6 },
        { "echoes into the reverb", { { onDelay, 1.0f }, { dlyFeedback, 70.0f }, { dlyTimeL, 300.0f }, { dlyTimeR, 300.0f }, { decay, 1.5f },
                                      { sendIndex (kInputSource, (int) Node::Delay), 100.0f }, { sendIndex ((int) Node::Delay, (int) Node::LateTail), 100.0f } }, 2.0 },
        { "a delay without a route", { { onDelay, 1.0f }, { dlyFeedback, 90.0f } }, 1.5 },
        // Found by the reviews of v0.5:
        { "second slope, Classic 0.4", { { engine, 2.0f }, { slopes, 1.0f }, { slope2Time, 4.0f }, { slope2Level, -12.0f }, { decay, 1.0f } }, 1.6 },
        { "decay band in dB/s", { { decBandUnit, 1.0f }, { decB1On, 1.0f }, { decB1Freq, 700.0f }, { decB1Q, 0.7f }, { decB1Rate, -45.0f }, { decay, 1.0f } }, 1.6 },
        { "decay band in dB/s, its multiplier not in use", { { decBandUnit, 1.0f }, { decB1On, 1.0f }, { decB1Scale, 4.0f }, { decay, 1.0f } }, 1.5 },
        { "long pre-delay, Classic 0.4", { { engine, 2.0f }, { preDelay, 500.0f }, { decay, 0.4f } }, 1.8 },
        { "synchronised pre-delay", { { preDelaySync, 1.0f }, { preDelayDiv, 11.0f }, { decay, 0.4f } }, 1.8 },
        { "transposed repeats, 1 ms apart", { { onLate, 0.0f }, { onEarly, 0.0f }, { onDelay, 1.0f }, { dlySync, 0.0f }, { dlyTimeL, 1.0f }, { dlyTimeR, 1.0f },
                                              { dlyFeedback, 98.0f }, { dlyPitch, 1.0f }, { sendIndex (kInputSource, (int) Node::Delay), 100.0f },
                                              { sendIndex ((int) Node::Delay, kWetOutput), 100.0f } }, 2.5 },
    };
    for (const auto& c : cases)
    {
        auto v = defaultValues();
        for (const auto& [id, x] : c.values)
            set (v, id, x);
        const double estimate = estimateTailSeconds (v.data(), 120.0, 0.0);
        const double real = measuredTail (v, 1.3 * estimate + 1.0);
        INFO (c.name << ": reported " << estimate << " s, measured " << real << " s");
        CHECK (real <= 1.02 * estimate);
        CHECK (estimate <= c.slack * real + 0.2);
    }
}

TEST_CASE ("Held tails are reported as endless, the other freeze modes are not", "[engine][tail]")
{
    using namespace params;
    auto v = defaultValues();
    REQUIRE (std::isfinite (estimateTailSeconds (v.data(), 120.0, 0.0)));
    set (v, freeze, 1.0f);
    REQUIRE (std::isinf (estimateTailSeconds (v.data(), 120.0, 0.0)));
    set (v, freezeMode, (float) FreezeMode::Infinite);
    REQUIRE (std::isinf (estimateTailSeconds (v.data(), 120.0, 0.0)));
    set (v, freezeMode, (float) FreezeMode::NearInfinite);
    REQUIRE (estimateTailSeconds (v.data(), 120.0, 0.0) >= 90.0);
    REQUIRE (std::isfinite (estimateTailSeconds (v.data(), 120.0, 0.0)));
    set (v, freezeMode, (float) FreezeMode::KillInput);
    REQUIRE (estimateTailSeconds (v.data(), 120.0, 0.0) < 10.0);
    set (v, onLate, 0.0f);
    set (v, onDelay, 1.0f);
    set (v, dlyFreeze, 1.0f);
    REQUIRE (std::isfinite (estimateTailSeconds (v.data(), 120.0, 0.0))); // no route: not heard
    set (v, sendIndex (kInputSource, (int) Node::Delay), 100.0f);
    set (v, sendIndex ((int) Node::Delay, kWetOutput), 100.0f);
    REQUIRE (std::isinf (estimateTailSeconds (v.data(), 120.0, 0.0)));
    // The convolution node counts with its own length.
    v = defaultValues();
    set (v, onConv, 1.0f);
    set (v, sendIndex (kInputSource, (int) Node::Convolution), 100.0f);
    set (v, sendIndex ((int) Node::Convolution, kWetOutput), 100.0f);
    REQUIRE (estimateTailSeconds (v.data(), 120.0, 9.0) > 9.0);
}
