// Parameter model and mapping to the engine (docs/PARAMETERS.md).
#include "DSP/Engine/ParameterMapping.h"
#include "DSP/Engine/ParameterSpecs.h"
#include "Support/AllocationCounter.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <set>

using namespace zygote::reverb;
using namespace zygote::reverb::params;
using Catch::Matchers::WithinAbs;

TEST_CASE ("Parameter table: unique stable IDs, valid ranges and defaults", "[params]")
{
    const auto& t = specs();
    REQUIRE ((int) t.size() == numParameters());
    // 7 node sources + input, 7 node destinations + output, minus 7 self-sends and input->output.
    REQUIRE (numParameters() == kNumFixed + 8 * 8 - 7 - 1);
    std::set<std::string> ids;
    for (const auto& s : t)
    {
        REQUIRE (ids.insert (s.id).second);
        REQUIRE (s.max > s.min);
        REQUIRE (s.def >= s.min);
        REQUIRE (s.def <= s.max);
        if (s.kind == Kind::Choice)
            REQUIRE ((int) s.choices.size() == (int) s.max + 1);
        if (s.skewCentre != 0.0f)
        {
            REQUIRE (s.skewCentre > s.min);
            REQUIRE (s.skewCentre < s.max);
        }
    }
    REQUIRE (t[(std::size_t) algorithm].id == "algorithm");
    REQUIRE (t[(std::size_t) sendIndex (kInputSource, (int) Node::LateTail)].id == "snd_in_late");
    REQUIRE (sendIndex (kInputSource, kWetOutput) == -1);
    REQUIRE (sendIndex ((int) Node::Delay, (int) Node::Delay) == -1);
}

TEST_CASE ("Default parameters map to the Classic Serial routing and the Hall model", "[params]")
{
    const auto v = defaultValues();
    SpaceModel model;
    const auto e = mapToEngine (v.data(), 120.0, 48000.0, model);
    const auto classic = makeRoutingPreset (RoutingPreset::ClassicSerial);
    for (int s = 0; s <= kNumNodes; ++s)
        for (int d = 0; d <= kNumNodes; ++d)
            if (sendIndex (s, d) >= 0)
                REQUIRE_THAT (e.routing.send (s, d), WithinAbs (classic.send (s, d), 1.0e-6));
    REQUIRE (e.routing.enabled[(std::size_t) Node::EarlyReflections]);
    REQUIRE (e.routing.enabled[(std::size_t) Node::LateTail]);
    REQUIRE_FALSE (e.routing.enabled[(std::size_t) Node::Delay]);
    REQUIRE_THAT (e.late.decay.t60Mid, WithinAbs (2.5, 1.0e-6));
    REQUIRE_THAT (e.preDelayS, WithinAbs (0.020, 1.0e-9));
    REQUIRE_THAT (e.wetDb, WithinAbs (-6.0, 1.0e-6));
}

TEST_CASE ("Tempo sync: note divisions follow the host tempo", "[params]")
{
    auto v = defaultValues();
    v[(std::size_t) dlySync] = 1.0f;
    v[(std::size_t) dlyDivL] = 11.0f; // 1/4
    v[(std::size_t) dlyDivR] = 10.0f; // 1/8 dotted
    const auto e = mapToEngine (v.data(), 100.0, 48000.0);
    REQUIRE_THAT (e.delay.timeLeftS, WithinAbs (0.6, 1.0e-9));
    REQUIRE_THAT (e.delay.timeRightS, WithinAbs (0.45, 1.0e-9));
    v[(std::size_t) dlySync] = 0.0f;
    v[(std::size_t) dlyTimeL] = 333.0f;
    REQUIRE_THAT (mapToEngine (v.data(), 100.0, 48000.0).delay.timeLeftS, WithinAbs (0.333, 1.0e-6));
}

TEST_CASE ("Mapping is allocation-free", "[params][realtime]")
{
    const auto v = defaultValues();
    (void) mapToEngine (v.data(), 120.0, 48000.0); // static tables initialised
    zygote::test::ScopedAllocationCounter counter;
    for (int i = 0; i < 100; ++i)
        (void) mapToEngine (v.data(), 90.0 + i, 48000.0);
    REQUIRE (counter.allocations() == 0);
}
