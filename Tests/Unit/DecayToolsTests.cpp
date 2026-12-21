// Drawn decays (DecayFit) and tails recorded from the audio (TailRecorder).
#include "DSP/Analysis/DecayFit.h"
#include "DSP/Analysis/TailAnalysis.h"
#include "DSP/Analysis/TailRecorder.h"
#include "DSP/Core/Random.h"
#include "Support/AllocationCounter.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <vector>

using namespace zygote::reverb;
using Catch::Matchers::WithinAbs;

namespace
{
struct Curve
{
    std::vector<double> t, db;
};

template <typename F>
Curve sample (double seconds, F&& f)
{
    Curve c;
    for (int i = 0; i < 80; ++i)
    {
        c.t.push_back (seconds * i / 79.0);
        c.db.push_back (f (c.t.back()));
    }
    return c;
}
} // namespace

TEST_CASE ("Drawn decays are fitted with as few slopes as they need", "[decayfit]")
{
    // One straight line: one slope.
    auto c = sample (2.0, [] (double t) { return -25.0 * t; });
    auto d = fitDecaySlopes (c.t, c.db);
    REQUIRE (d.count == 1);
    REQUIRE_THAT (d.t60[0], WithinAbs (2.4, 0.03));

    // Two and three exponentials come back with their times and levels.
    DecaySlopes two;
    two.count = 2;
    two.t60[0] = 0.8;
    two.t60[1] = 4.0;
    two.levelDb[1] = -18.0;
    c = sample (3.0, [&] (double t) { return two.at (t); });
    d = fitDecaySlopes (c.t, c.db);
    REQUIRE (d.count == 2);
    REQUIRE_THAT (d.t60[0], WithinAbs (0.8, 0.05));
    REQUIRE_THAT (d.t60[1], WithinAbs (4.0, 0.2));
    REQUIRE_THAT (d.levelDb[1], WithinAbs (-18.0, 1.0));

    DecaySlopes three;
    three.count = 3;
    three.t60[0] = 0.3;
    three.t60[1] = 1.5;
    three.t60[2] = 8.0;
    three.levelDb[1] = -10.0;
    three.levelDb[2] = -28.0;
    c = sample (4.0, [&] (double t) { return three.at (t); });
    d = fitDecaySlopes (c.t, c.db);
    REQUIRE (decayDistanceDb (d, c.t, c.db) < 0.5);

    // A rough hand-drawn line stays simple; a concave drawing gets the closest possible decay.
    Random rng (4u);
    c = sample (2.0, [&] (double t) { return -20.0 * t + 0.8 * rng.nextBipolar(); });
    REQUIRE (fitDecaySlopes (c.t, c.db).count == 1);
    c = sample (2.0, [] (double t) { return t < 1.0 ? -5.0 * t : -5.0 - 40.0 * (t - 1.0); });
    d = fitDecaySlopes (c.t, c.db);
    REQUIRE (decayDistanceDb (d, c.t, c.db) > 3.0); // reported to the user as such
    REQUIRE (d.at (0.0) == 0.0);
    for (double t = 0.1; t < 2.0; t += 0.1)
        REQUIRE (d.at (t) < d.at (t - 0.1));
    REQUIRE (fitDecaySlopes ({}, {}).count == 1);
}

TEST_CASE ("Tail recorder: keeps what rings after the input stops, without locks or allocations", "[tail][recorder]")
{
    constexpr double fs = 48000.0;
    constexpr int block = 256;
    TailRecorder rec;
    rec.prepare (fs);
    std::vector<std::vector<float>> tail;
    double rate = 0.0;
    std::vector<float> l (block), r (block);
    // 0.5 s of sound, 2 s of decaying tail with a resonance at 800 Hz, then sound again.
    auto play = [&] (double from, double to) {
        Random rng (9u);
        for (int i = (int) (from * fs); i < (int) (to * fs); i += block)
        {
            const double t0 = i / fs;
            for (int k = 0; k < block; ++k)
            {
                const double t = t0 + k / fs - 0.5;
                const double e = t < 0.0 ? 1.0 : std::pow (10.0, -3.0 * t / 1.2), ring = t < 0.0 ? 0.0 : std::pow (10.0, -3.0 * t / 3.0);
                l[(std::size_t) k] = r[(std::size_t) k] = (float) (0.2 * e * rng.nextBipolar() + 0.05 * ring * std::sin (2.0 * 3.14159265358979 * 800.0 * t));
            }
            rec.process (t0 < 0.5 || t0 >= 2.5 ? 0.3f : 0.0f, l.data(), r.data(), block);
        }
    };
    play (0.0, 2.6);
    REQUIRE_FALSE (rec.take (tail, rate)); // switched off: nothing recorded

    rec.setEnabled (true);
    {
        zygote::test::ScopedAllocationCounter counter;
        play (0.0, 2.6);
        REQUIRE (counter.allocations() == 0);
    }
    REQUIRE (rec.take (tail, rate));
    REQUIRE (rate == fs);
    REQUIRE (tail.size() == 2);
    REQUIRE_THAT ((double) tail[0].size() / fs, WithinAbs (1.97, 0.02)); // from 30 ms after the end of the input
    const auto a = analyseTail (tail, fs);
    REQUIRE_FALSE (a.tooShort);
    REQUIRE_FALSE (a.resonances.empty());
    REQUIRE_THAT (a.resonances[0].freqHz, WithinAbs (800.0, 15.0));
    REQUIRE_FALSE (rec.take (tail, rate)); // once only

    // Short gaps are not worth analysing; silence is not recorded at all.
    play (0.0, 0.9);
    rec.process (0.3f, l.data(), r.data(), block);
    REQUIRE_FALSE (rec.take (tail, rate));
    std::fill (l.begin(), l.end(), 0.0f);
    std::fill (r.begin(), r.end(), 0.0f);
    for (int i = 0; i < 1000; ++i)
        rec.process (0.0f, l.data(), r.data(), block);
    REQUIRE_FALSE (rec.take (tail, rate));
}
