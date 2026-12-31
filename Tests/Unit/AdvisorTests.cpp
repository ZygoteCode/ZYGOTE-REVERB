// The assistant that calculates and the finder of taste (docs/ASSISTANT.md).
#include "DSP/Analysis/Advisor.h"
#include "DSP/Core/MathUtils.h"
#include "DSP/Core/Random.h"
#include "DSP/Engine/ParameterMapping.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

using namespace zygote::reverb;
using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;

namespace
{
constexpr double kFs = 48000.0;

std::vector<float> drums (double seconds, double fs)
{
    Random rng (21u);
    std::vector<float> x ((std::size_t) (seconds * fs));
    for (std::size_t i = 0; i < x.size(); ++i)
    {
        const double at = (double) i / fs, t = std::fmod (at, 0.25);
        const bool snare = (int) (at / 0.25) % 2 == 1;
        x[i] = (float) (std::exp (-t * (snare ? 28.0 : 18.0)) * (snare ? 0.3 * rng.nextBipolar() : 0.5 * std::sin (kTwoPi * 62.0 * t)));
    }
    return x;
}

std::vector<float> pad (double seconds, double fs)
{
    std::vector<float> x ((std::size_t) (seconds * fs));
    for (std::size_t i = 0; i < x.size(); ++i)
    {
        const double t = (double) i / fs;
        double v = 0.0;
        for (const double hz : { 220.0, 277.2, 329.6, 440.0 })
            for (int h = 1; h < 6; ++h)
                v += std::sin (kTwoPi * h * hz * t + h) / (h * h);
        x[i] = (float) (0.05 * v * std::min (1.0, 2.0 * std::fmod (t, 4.0)) * std::min (1.0, 2.0 * (4.0 - std::fmod (t, 4.0))));
    }
    return x;
}

float valueOf (const Proposal& p, int index)
{
    for (const auto& [i, v] : p.values)
        if (i == index)
            return v;
    return -1.0e9f;
}
} // namespace

TEST_CASE ("Loudness is that of BS.1770", "[advisor][loudness]")
{
    // The test signals of the recommendation's compliance material: a tone of 1 kHz at -23 dBFS in both channels is -23 LUFS, and pauses do not count.
    space::Recording x;
    x.stereo = true;
    for (auto& c : x.channel)
        c.assign ((std::size_t) (20.0 * kFs), 0.0f);
    for (std::size_t i = 0; i < x.channel[0].size() / 2; ++i)
        x.channel[0][i] = x.channel[1][i] = (float) (std::pow (10.0, -23.0 / 20.0) * std::sin (kTwoPi * 1000.0 * (double) i / kFs));
    CHECK_THAT (loudnessOf (x), WithinAbs (-23.0, 0.15));
    for (std::size_t i = 0; i < x.channel[0].size() / 2; ++i)
        x.channel[1][i] = 0.0f;
    CHECK_THAT (loudnessOf (x), WithinAbs (-26.0, 0.15));
    x.channel[0].assign (x.channel[0].size(), 0.0f);
    CHECK (loudnessOf (x) == -120.0);
}

TEST_CASE ("A listener's taste is found in a few answers", "[advisor][taste]")
{
    // Three hundred listeners with favourites of their own and ears that are not always sure.
    Random rng (31u);
    double start = 0.0, end = 0.0, worst = 0.0;
    int asked = 0;
    constexpr int kListeners = 300;
    for (int n = 0; n < kListeners; ++n)
    {
        Taste favourite;
        const double spread[] { 0.6, 0.6, 0.45, 0.45 };
        for (std::size_t a = 0; a < Taste::kAxes; ++a)
            favourite.at[a] = std::clamp (spread[a] * rng.nextGaussian(), -Taste::kMost, Taste::kMost);
        const double unsure = n % 3 == 0 ? 0.15 : n % 3 == 1 ? 0.3 : 0.5;
        TasteFinder finder;
        for (int q = 0; q < 9 && finder.settled() < 0.93; ++q, ++asked)
        {
            const auto p = finder.next();
            double better = unsure * rng.nextGaussian(); // B over A
            for (std::size_t a = 0; a < Taste::kAxes; ++a)
                better += 0.5 * (std::pow (p.a.at[a] - favourite.at[a], 2.0) - std::pow (p.b.at[a] - favourite.at[a], 2.0));
            finder.answer (p, better < -0.55 ? 0 : better < -0.15 ? 1 : better <= 0.15 ? 2 : better <= 0.55 ? 3 : 4);
        }
        const auto found = finder.best();
        double before = 0.0, after = 0.0;
        for (std::size_t a = 0; a < Taste::kAxes; ++a)
        {
            before += std::pow (favourite.at[a], 2.0);
            after += std::pow (found.at[a] - favourite.at[a], 2.0);
        }
        start += before / kListeners;
        end += after / kListeners;
        worst = std::max (worst, after);
    }
    INFO ("distance from the favourite, square: " << start << " before, " << end << " after " << (double) asked / kListeners << " answers; worst " << worst);
    CHECK (end < 0.4 * start);
    CHECK (asked <= 9 * kListeners);
}

TEST_CASE ("The finder of taste asks the same questions after the same answers, and stays sane", "[advisor][taste]")
{
    TasteFinder a, b;
    for (int q = 0; q < 12; ++q)
    {
        const auto p = a.next(), r = b.next();
        CHECK (p.a.at == r.a.at);
        CHECK (p.b.at == r.b.at);
        CHECK (p.bits > 0.0);
        const int answer = (q * 7 + 3) % TasteFinder::kAnswers;
        a.answer (p, answer);
        b.answer (r, answer);
        for (std::size_t i = 0; i < Taste::kAxes; ++i)
        {
            CHECK (std::abs (p.a.at[i]) <= Taste::kMost);
            CHECK (std::abs (p.b.at[i]) <= Taste::kMost);
            CHECK (std::isfinite (a.best().at[i]));
        }
        CHECK (a.settled() >= 0.0);
        CHECK (a.settled() <= 1.0);
    }
    TasteFinder same;
    for (int q = 0; q < 8; ++q)
        same.answer (same.next(), 2); // "no difference": the first proposal was right
    for (const double v : same.best().at)
        CHECK_THAT (v, WithinAbs (0.0, 0.1));
}

TEST_CASE ("The assistant weighs thousands of settings and plays the best at the loudness it meant", "[advisor]")
{
    const double fs = GENERATE (44100.0, 48000.0, 96000.0);
    const auto x = drums (9.0, fs);
    Advisor advisor;
    REQUIRE (advisor.listen (x, fs, 120.0, params::defaultValues()));
    CHECK (advisor.profile().kind == "drums");
    const int model = advisor.characters()[0];
    const auto plain = advisor.propose ({}, model);
    REQUIRE (plain.valid);
    INFO (fs << " Hz: " << plain.decayS << " s, " << plain.amountLu << " LU, pre-delay " << plain.preDelayMs << " ms, " << advisor.settingsWeighed() << " settings");
    CHECK (advisor.settingsWeighed() > 2000);
    CHECK_THAT (plain.amountLu, WithinAbs (-15.0, 0.2));
    CHECK (plain.decayS > 0.4);
    CHECK (plain.decayS < 2.5);
    for (const auto& [index, value] : plain.values)
    {
        CHECK (value >= params::specs()[(std::size_t) index].min);
        CHECK (value <= params::specs()[(std::size_t) index].max);
    }
    // What it says of a setting is what the setting does.
    auto values = params::defaultValues();
    for (const auto& [index, value] : plain.values)
        values[(std::size_t) index] = value;
    const auto again = advisor.judge (values);
    CHECK_THAT (again.amountLu, WithinAbs (plain.amountLu, 0.2));
    CHECK (std::abs (again.taste.at[Taste::Much]) < 0.1);
    CHECK (std::abs (again.taste.at[Taste::Longer]) < 0.1);
}

TEST_CASE ("Taste moves the settings the way it says", "[advisor]")
{
    Advisor advisor;
    REQUIRE (advisor.listen (pad (10.0, kFs), kFs, 100.0, params::defaultValues()));
    CHECK (advisor.profile().kind == "sustained");
    const int model = advisor.characters()[0];
    const auto plain = advisor.propose ({}, model);
    auto with = [&] (Taste::Axis axis, double amount) {
        Taste t;
        t.at[(std::size_t) axis] = amount;
        return advisor.propose (t, model);
    };
    CHECK_THAT (with (Taste::Much, 1.0).amountLu - plain.amountLu, WithinAbs (4.0, 0.4));
    CHECK_THAT (with (Taste::Much, -1.0).amountLu - plain.amountLu, WithinAbs (-4.0, 0.4));
    CHECK_THAT (with (Taste::Longer, 1.0).decayS / plain.decayS, WithinRel (std::exp (0.55), 0.02));
    CHECK_THAT (with (Taste::Longer, -1.0).decayS / plain.decayS, WithinRel (std::exp (-0.55), 0.02));
    CHECK (with (Taste::Near, 1.0).preDelayMs > plain.preDelayMs);
    CHECK (with (Taste::Near, -1.0).preDelayMs < plain.preDelayMs);
    CHECK (with (Taste::Bright, 1.0).highDecay > plain.highDecay);
    CHECK (valueOf (with (Taste::Bright, -1.0), params::wetHighCut) < 10000.0f);
    // Every proposal sets the same controls: what one of them leaves nothing of the other behind.
    auto indices = [] (const Proposal& p) {
        std::vector<int> i;
        for (const auto& v : p.values)
            i.push_back (v.first);
        std::sort (i.begin(), i.end());
        return i;
    };
    const auto all = indices (plain);
    CHECK (std::adjacent_find (all.begin(), all.end()) == all.end());
    CHECK (indices (with (Taste::Near, 1.5)) == all);
    CHECK (indices (advisor.propose ({}, advisor.characters()[1])) == all);
}

TEST_CASE ("The assistant says no to silence", "[advisor]")
{
    Advisor advisor;
    CHECK_FALSE (advisor.listen (std::vector<float> (480000, 0.0f), kFs, 120.0, params::defaultValues()));
    CHECK_FALSE (advisor.propose ({}, 2).valid);
    CHECK_FALSE (advisor.listen ({}, kFs, 120.0, params::defaultValues()));
}
