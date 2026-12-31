// Reading the space from a recording (docs/SPACE.md).
#include "DSP/Analysis/Rehearsal.h"
#include "DSP/Analysis/Space/EchoFinder.h"
#include "DSP/Analysis/Space/SpaceFinder.h"
#include "DSP/Analysis/Space/SweepFinder.h"
#include "DSP/Core/MathUtils.h"
#include "DSP/Core/Random.h"
#include "DSP/Delay/DelayEngine.h"
#include "DSP/Delay/PingPongEngine.h"
#include "DSP/Engine/ParameterMapping.h"
#include "DSP/Modulation/FlangerEngine.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <map>
#include <set>
#include <utility>
#include <vector>

using namespace zygote::reverb;
using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;

namespace
{
constexpr double kFs = space::kRate;

/** Something like speech: bursts of coloured noise and of harmonics with pauses between them, never twice the same. */
std::vector<float> talk (double seconds, std::uint64_t seed)
{
    Random rng (seed);
    std::vector<float> x ((std::size_t) (seconds * kFs), 0.0f);
    for (double t = 0.1; t < seconds - 0.4;)
    {
        const double length = 0.06 + 0.24 * rng.nextUniform(), level = 0.05 + 0.2 * rng.nextUniform(), pitch = 90.0 * std::exp2 (1.5 * rng.nextUniform());
        const bool voiced = rng.nextUniform() < 0.6;
        const double glide = 0.2 * rng.nextBipolar(), dark = 0.3 + 0.6 * rng.nextUniform();
        double phase = 0.0, low = 0.0;
        for (int i = 0; i < (int) (length * kFs); ++i)
        {
            const double u = i / (length * kFs), envelope = std::sin (kPi * std::pow (u, 0.6));
            double v = 0.0;
            if (voiced)
            {
                phase += pitch * (1.0 + glide * u) / kFs;
                for (int h = 1; h <= 30; ++h)
                    v += std::sin (kTwoPi * h * phase + h * h) / std::pow (h, 0.9);
                v *= 0.4;
            }
            else
                v = rng.nextGaussian();
            low += dark * (v - low);
            x[(std::size_t) (t * kFs) + (std::size_t) i] += (float) (level * envelope * low);
        }
        t += length + (rng.nextUniform() < 0.25 ? 0.25 + 0.4 * rng.nextUniform() : 0.02 + 0.08 * rng.nextUniform());
    }
    return x;
}

template <typename Engine>
space::Recording through (Engine& e, const std::vector<float>& x, double level, double direct = 1.0)
{
    space::Recording y;
    y.stereo = true;
    for (auto& c : y.channel)
        c.resize (x.size());
    for (std::size_t i = 0; i < x.size(); ++i)
    {
        double l = 0.0, r = 0.0;
        e.process (x[i], x[i], l, r);
        y.channel[0][i] = (float) (direct * x[i] + level * l);
        y.channel[1][i] = (float) (direct * x[i] + level * r);
    }
    return y;
}

double difference (const std::vector<float>& a, const std::vector<float>& b)
{
    double d = 0.0, e = 0.0;
    for (std::size_t i = 0; i < a.size(); ++i)
    {
        d += ((double) a[i] - b[i]) * ((double) a[i] - b[i]);
        e += (double) b[i] * b[i];
    }
    return 10.0 * std::log10 (d / e + 1.0e-30);
}

/** A dry sound through the whole plug-in with these settings (the rest at their defaults), and `tail` seconds of silence after it. */
space::Recording played (const std::vector<float>& dry, std::initializer_list<std::pair<int, float>> settings, double tail = 1.0)
{
    auto v = params::defaultValues();
    v[params::modulation] = 0.0f;
    for (const auto& [index, value] : settings)
        v[(std::size_t) index] = value;
    space::Recording x;
    x.channel[0] = dry;
    x.channel[0].resize (dry.size() + (std::size_t) (tail * kFs), 0.0f);
    return rehearse (x, v);
}

std::vector<std::vector<float>> channelsOf (const space::Recording& x)
{
    return x.stereo ? std::vector<std::vector<float>> { x.channel[0], x.channel[1] } : std::vector<std::vector<float>> { x.channel[0] };
}
} // namespace

TEST_CASE ("Taking an echo away gives back the recording without it", "[space][echo]")
{
    const auto dry = talk (4.0, 1u);
    space::Echo e;
    e.level = 0.8;
    e.feedback = 0.45;
    e.highCutHz = 5000.0;
    e.lowCutHz = 120.0;
    space::Recording wet;
    if (GENERATE (false, true))
    {
        PingPongSettings s;
        s.input = GENERATE (PingPongInput::LeftFirst, PingPongInput::RightFirst);
        s.timeS = 0.2371;
        s.feedback = e.feedback;
        s.width = 0.7;
        s.highCutHz = e.highCutHz;
        s.lowCutHz = e.lowCutHz;
        PingPongEngine engine;
        engine.prepare (kFs);
        engine.setSettings (s);
        engine.reset();
        wet = through (engine, dry, e.level);
        e.kind = space::Echo::Kind::PingPong;
        e.timeMs[0] = e.timeMs[1] = 1000.0 * s.timeS;
        e.width = s.width;
        e.rightFirst = s.input == PingPongInput::RightFirst;
    }
    else
    {
        DelaySettings s;
        s.timeLeftS = 0.2;
        s.timeRightS = 0.3003;
        s.feedback = e.feedback;
        s.highCutHz = e.highCutHz;
        s.lowCutHz = e.lowCutHz;
        DelayEngine engine;
        engine.prepare (kFs);
        engine.setSettings (s);
        engine.reset();
        wet = through (engine, dry, e.level);
        e.kind = space::Echo::Kind::Delay;
        e.timeMs[0] = 200.0;
        e.timeMs[1] = 300.3;
    }
    CHECK (difference (wet.channel[0], dry) > -12.0);
    const auto back = space::withoutEcho (wet, e);
    CHECK (difference (back.channel[0], dry) < -80.0);
    CHECK (difference (back.channel[1], dry) < -80.0);
}

TEST_CASE ("An echo of the middle alone goes and leaves the sides as they are", "[space][echo]")
{
    const auto dry = talk (4.0, 3u);
    DelaySettings s;
    s.timeLeftS = s.timeRightS = 0.2117;
    s.feedback = 0.55;
    s.highCutHz = 4500.0;
    s.lowCutHz = 90.0;
    DelayEngine engine;
    engine.prepare (kFs);
    engine.setSettings (s);
    engine.reset();
    auto wet = through (engine, dry, 0.7);
    Random rng (5u); // what a room adds to the sides, and the echo never saw
    std::vector<float> side (dry.size());
    for (std::size_t i = 0; i < side.size(); ++i)
    {
        side[i] = (float) (0.02 * rng.nextGaussian());
        wet.channel[0][i] += side[i];
        wet.channel[1][i] -= side[i];
    }
    space::Echo e;
    e.kind = space::Echo::Kind::Delay;
    e.central = true;
    e.timeMs[0] = e.timeMs[1] = 211.7;
    e.level = 0.7;
    e.feedback = s.feedback;
    e.highCutHz = s.highCutHz;
    e.lowCutHz = s.lowCutHz;
    const auto back = space::withoutEcho (wet, e);
    std::vector<float> middle (dry.size()), rest (dry.size());
    for (std::size_t i = 0; i < dry.size(); ++i)
    {
        middle[i] = 0.5f * (back.channel[0][i] + back.channel[1][i]);
        rest[i] = 0.5f * (back.channel[0][i] - back.channel[1][i]);
    }
    CHECK (difference (middle, dry) < -80.0);
    CHECK (difference (rest, side) < -80.0);
}

TEST_CASE ("What the inverse of an echo does to a room beside it is known", "[space][echo]")
{
    // Diffuse noise, half a second of it, through the inverse of an echo that never was on it.
    space::Echo e;
    const int kind = GENERATE (0, 1, 2);
    e.kind = kind == 1 ? space::Echo::Kind::PingPong : space::Echo::Kind::Delay;
    e.central = kind == 2;
    e.timeMs[0] = 260.0;
    e.timeMs[1] = kind == 0 ? 390.0 : 260.0;
    e.level = 0.6;
    e.feedback = kind == 1 ? 0.7 : 0.5; // (the two ways round a ping-pong interfere: with a high feedback the repeats it leaves last longest)
    e.highCutHz = 4000.0;
    e.lowCutHz = 60.0;
    e.width = 0.8;
    Random rng (17u);
    space::Recording x;
    x.stereo = true;
    for (auto& c : x.channel)
    {
        c.assign ((std::size_t) (4.0 * kFs), 0.0f);
        for (std::size_t i = 4800; i < 4800 + 24000; ++i)
            c[i] = (float) (0.1 * rng.nextGaussian());
    }
    const auto before = energySteps (x), after = energySteps (space::withoutEcho (x, e));
    for (int o = 3; o < 7; ++o)
    {
        std::vector<double> energy;
        for (const auto& row : before)
            energy.push_back (row[(std::size_t) o]);
        const auto expected = space::energyThroughInverse (energy, e, 62.5 * std::exp2 (o), 256);
        // In stretches of a tenth of a second, where the repeats lie.
        for (std::size_t t = 0; t + 19 <= energy.size() / 2; t += 19)
        {
            double a = 0.0, b = 0.0, all = 0.0;
            for (std::size_t k = t; k < t + 19; ++k)
            {
                a += after[k][(std::size_t) o];
                b += expected[k];
            }
            for (const double v : energy)
                all += v;
            INFO ("octave " << o << ", " << (double) t * 256.0 / kFs << " s: " << a / all << ", expected " << b / all);
            CHECK (std::abs (a - b) < 0.03 * all + 0.2 * b);
        }
    }
}

TEST_CASE ("The energy of the repeats is known", "[space][echo]")
{
    Random rng (23u);
    std::vector<float> x ((std::size_t) (4.0 * kFs), 0.0f);
    for (std::size_t i = 4800; i < 4800 + 9600; ++i)
        x[i] = (float) (0.1 * rng.nextGaussian());
    DelaySettings s;
    s.timeLeftS = 0.24;
    s.timeRightS = 0.36;
    s.feedback = 0.6;
    s.highCutHz = 5000.0;
    s.lowCutHz = 80.0;
    DelayEngine engine;
    engine.prepare (kFs);
    engine.setSettings (s);
    engine.reset();
    const auto wet = through (engine, x, 0.7, 0.0);
    space::Recording dry;
    dry.stereo = true;
    dry.channel[0] = dry.channel[1] = x;
    space::Echo e;
    e.kind = space::Echo::Kind::Delay;
    e.timeMs[0] = 240.0;
    e.timeMs[1] = 360.0;
    e.level = 0.7;
    e.feedback = s.feedback;
    e.highCutHz = s.highCutHz;
    e.lowCutHz = s.lowCutHz;
    const auto before = energySteps (dry), after = energySteps (wet);
    for (int o = 3; o < 7; ++o)
    {
        std::vector<double> energy;
        for (const auto& row : before)
            energy.push_back (row[(std::size_t) o]);
        const auto expected = space::energyOfRepeats (energy, e, 62.5 * std::exp2 (o), 256);
        double a = 0.0, b = 0.0;
        for (std::size_t t = 0; t < energy.size(); ++t)
        {
            a += after[t][(std::size_t) o];
            b += expected[t];
        }
        INFO ("octave " << o);
        CHECK_THAT (b / a, WithinRel (1.0, 0.1));
    }
}

TEST_CASE ("Whether the repeats went through the room is heard", "[space][echo][room]")
{
    const bool behind = GENERATE (false, true);
    const float into = behind ? 60.0f : 0.0f;
    const auto wet = played (talk (12.0, 31u), { { params::algorithm, 2.0f }, { params::decay, 1.6f }, { params::wet, 0.0f }, { params::earlyLevel, -8.0f }, { params::lateLevel, -8.0f },
                                                 { params::onDelay, 1.0f }, { params::dlySync, 0.0f }, { params::dlyTimeL, 420.0f }, { params::dlyTimeR, 420.0f }, { params::dlyFeedback, 50.0f },
                                                 { params::sendIndex (kInputSource, (int) Node::Delay), 100.0f }, { params::sendIndex ((int) Node::Delay, kWetOutput), 60.0f },
                                                 { params::sendIndex ((int) Node::Delay, (int) Node::EarlyReflections), into }, { params::sendIndex ((int) Node::Delay, (int) Node::LateTail), into } });
    auto echo = space::findEcho (wet, space::whitened (wet));
    REQUIRE (echo.found());
    CHECK (echo.central == ! behind);
    CHECK_THAT (echo.level, WithinRel (0.6, 0.25));
    const auto room = space::findRoom (space::withoutEcho (wet, echo), true, nullptr, nullptr, &echo, true);
    CHECK (echo.throughRoom == behind);
    CHECK_THAT (room.t60[4], WithinRel (1.6, 0.35)); // (not the 2.8 s of the echo)
}

TEST_CASE ("A loop, a held note and vibrato are no effects", "[space][echo][sweep]")
{
    std::vector<float> x ((std::size_t) (12.0 * kFs));
    const int kind = GENERATE (0, 1, 2);
    if (kind == 0) // 1.1 s of talk, over and over
    {
        const auto piece = talk (1.6, 11u);
        for (std::size_t i = 0; i < x.size(); ++i)
            x[i] = piece[4800 + i % 52800];
    }
    double phase = 0.0;
    for (std::size_t i = 0; i < x.size() && kind > 0; ++i)
    {
        const double t = (double) i / kFs;
        phase += (kind == 2 ? 220.0 * std::exp2 (0.04 * std::sin (kTwoPi * 5.6 * t)) : 220.0) / kFs;
        for (int h = 1; h < 16; ++h)
            x[i] += (float) (0.05 * std::sin (kTwoPi * h * phase + h) / h);
    }
    space::Recording r;
    r.channel[0] = x;
    const auto white = space::whitened (r);
    CHECK_FALSE (space::findEcho (r, white).found());
    const auto sweep = space::findSweep (r, white);
    INFO ((kind == 0 ? "loop" : kind == 1 ? "held note" : "vibrato") << ": centre " << sweep.centreMs << " ms, depth " << sweep.depthMs << " ms, rate " << sweep.rateHz << " Hz, mix " << sweep.mix
                                                                    << ", feedback " << sweep.feedback << ", simpler " << sweep.simpler);
    CHECK_FALSE (sweep.found());
}

TEST_CASE ("A delay on a recording is found with its times, its level and its feedback", "[space][echo]")
{
    const auto dry = talk (9.0, 2u);
    const bool room = GENERATE (false, true);
    const auto wet = played (dry, { { params::onDelay, 1.0f }, { params::dlySync, 0.0f }, { params::dlyTimeL, 287.4f }, { params::dlyTimeR, 431.1f }, { params::dlyFeedback, 40.0f }, { params::dlyHighCut, 5000.0f },
                                    { params::sendIndex (kInputSource, (int) Node::Delay), 100.0f }, { params::sendIndex ((int) Node::Delay, kWetOutput), 100.0f }, { params::wet, -8.0f },
                                    { params::onLate, room ? 1.0f : 0.0f }, { params::onEarly, room ? 1.0f : 0.0f }, { params::decay, 1.2f }, { params::lateLevel, -6.0f }, { params::earlyLevel, -6.0f } });
    const auto e = space::findEcho (wet, space::whitened (wet));
    INFO (e.timeMs[0] << " / " << e.timeMs[1] << " ms, level " << e.level << ", feedback " << e.feedback << ", steadiness " << e.steadiness);
    REQUIRE (e.kind == space::Echo::Kind::Delay);
    CHECK_THAT (e.timeMs[0], WithinAbs (287.4, 0.05));
    CHECK_THAT (e.timeMs[1], WithinAbs (431.1, 0.05));
    CHECK_THAT (e.feedback, WithinAbs (0.40, room ? 0.08 : 0.02));
    if (! room)
        CHECK_THAT (e.level, WithinRel (0.398, 0.05));
}

TEST_CASE ("A flanger on a recording is found with its movement", "[space][sweep]")
{
    const auto dry = talk (9.0, 3u);
    FlangerSettings s;
    s.manualMs = 3.1;
    s.depth = 0.6;
    s.rateHz = 0.43;
    s.feedback = 0.3;
    s.mix = 0.7;
    s.shape = LfoShape::Sine;
    s.stereoPhase = GENERATE (0.0, 0.25);
    FlangerEngine engine;
    engine.prepare (kFs);
    engine.setSettings (s);
    engine.reset();
    auto wet = through (engine, dry, 1.0, 0.0); // (its output holds the direct sound)
    if (s.stereoPhase == 0.0)
    {
        wet.stereo = false;
        wet.channel[1].clear();
    }
    const auto f = space::findSweep (wet, space::whitened (wet));
    INFO (f.centreMs << " +- " << f.depthMs << " ms, " << f.rateHz << " Hz, mix " << f.mix << ", feedback " << f.feedback << ", sides " << 360.0 * f.stereoPhase << ", clearness " << f.clearness);
    REQUIRE (f.found());
    CHECK (f.isFlanger());
    CHECK_THAT (f.centreMs, WithinAbs (3.1, 0.05));
    CHECK_THAT (f.depthMs, WithinAbs (1.86, 0.06));
    CHECK_THAT (f.rateHz, WithinAbs (0.43, 0.005));
    CHECK_THAT (f.mix, WithinAbs (0.7, 0.08));
    CHECK_THAT (f.feedback, WithinAbs (0.3, 0.08));
    CHECK_THAT (std::abs (360.0 * f.stereoPhase), WithinAbs (360.0 * s.stereoPhase, 3.0));
    // Taken away, little of it is left.
    CHECK (difference (space::withoutSweep (wet, f).channel[0], dry) < difference (wet.channel[0], dry) - 8.0);
}

TEST_CASE ("Nothing is found on a dry recording", "[space]")
{
    const auto seed = GENERATE (4u, 5u, 6u);
    space::Recording x;
    x.channel[0] = talk (9.0, seed);
    const auto white = space::whitened (x);
    CHECK_FALSE (space::findEcho (x, white).found());
    CHECK_FALSE (space::findSweep (x, white).found());
    space::SpaceFinder finder;
    const auto f = finder.listen ({ x.channel[0] }, kFs, {});
    REQUIRE (f.valid);
    CHECK_FALSE (f.reverberant);
    INFO ("a room of " << f.room.wetDb << " dB");
    CHECK (f.room.wetDb < -20.0);
}

TEST_CASE ("The arrow of time tells when the room answers", "[space][room]")
{
    const auto dry = talk (9.0, 7u);
    const float preDelay = GENERATE (0.0f, 40.0f, 90.0f);
    const bool stereo = GENERATE (true, false);
    auto wet = played (dry, { { params::algorithm, 2.0f }, { params::preDelay, preDelay }, { params::decay, 1.0f }, { params::wet, -10.0f } });
    if (! stereo)
    {
        wet.stereo = false;
        wet.channel[1].clear();
    }
    // The truth: a click through the same settings.
    std::vector<float> click (4800, 0.0f);
    click[0] = 1.0f;
    const auto h = played (click, { { params::algorithm, 2.0f }, { params::preDelay, preDelay }, { params::decay, 1.0f }, { params::wet, -10.0f }, { params::dry, -60.0f } }, 0.4);
    double all = 0.0, sum = 0.0, truth = 0.0;
    const auto steps = energySteps (h);
    for (std::size_t t = 1; t < 40; ++t)
        for (int o = 3; o < 7; ++o)
            all += steps[t][(std::size_t) o];
    for (std::size_t t = 1; t < 40 && sum < 0.2 * all; ++t, truth = (double) t * 256.0 / 48.0)
        for (int o = 3; o < 7; ++o)
            sum += steps[t][(std::size_t) o];
    const auto a = space::findArrival (wet);
    CHECK (a.fromSide == stereo);
    all = sum = 0.0;
    double found = 0.0;
    for (const double e : a.energy)
        all += e;
    for (std::size_t k = 0; k < a.energy.size() && sum < 0.2 * all; ++k)
    {
        sum += a.energy[k];
        found = (k + 1) * space::Arrival::kStepMs;
    }
    INFO ("a fifth of the energy by " << found << " ms, true " << truth << " ms, clearness " << a.clearness);
    if (stereo) // (one microphone says it roughly; the copy is listened to in the same way, and there the error cancels)
        CHECK_THAT (found, WithinAbs (truth, 8.0));
    else
        CHECK (a.clearness > 1.0);
}

TEST_CASE ("The copy of a room rings and answers like the room", "[space][room][plan]")
{
    // A recording in a room, its space taken; then a click through both.
    const auto dry = talk (12.0, 8u);
    const auto wet = played (dry, { { params::algorithm, 0.0f }, { params::size, 40.0f }, { params::preDelay, 35.0f }, { params::decay, 1.3f }, { params::lowDecay, 1.0f }, { params::highDecay, 0.6f }, { params::wet, -11.0f } });
    space::SpaceFinder finder;
    space::Options options;
    options.neural = GENERATE (true, false);
    const auto f = finder.listen (channelsOf (wet), kFs, options);
    REQUIRE (f.valid);
    REQUIRE (f.reverberant);
    CHECK (f.room.neural == options.neural);
    CHECK_FALSE (f.echo.found());
    CHECK_FALSE (f.sweep.found());
    const auto p = finder.plan();
    REQUIRE (p.valid);
    INFO ((options.neural ? "network" : "rule") << ": match " << p.match << ", decay " << f.room.t60[4] << " s, level " << f.room.wetDb << " dB, pre-delay " << p.preDelayMs << " ms");
    CHECK (p.match > (options.neural ? 0.9 : 0.75));
    CHECK_THAT (f.room.t60[4], WithinRel (1.3, options.neural ? 0.12 : 0.25));
    CHECK_THAT (p.playedT60[4], WithinRel (f.room.t60[4], options.neural ? 0.1 : 0.2));

    // Response against response: decay and level by octave.
    auto values = params::defaultValues();
    for (const auto& [index, value] : space::SpaceFinder::values (f, p, {}))
        values[(std::size_t) index] = value;
    values[params::dry] = -60.0f;
    space::Recording click;
    click.channel[0].assign ((std::size_t) (1.5 * kFs), 0.0f);
    click.channel[0][0] = 1.0f;
    const auto copy = energySteps (rehearse (click, values));
    std::vector<float> one (1, 1.0f);
    const auto truth = energySteps (played (one, { { params::algorithm, 0.0f }, { params::size, 40.0f }, { params::preDelay, 35.0f }, { params::decay, 1.3f }, { params::lowDecay, 1.0f }, { params::highDecay, 0.6f }, { params::wet, -11.0f }, { params::dry, -60.0f } }, 1.5));
    for (int o = 2; o < 7; ++o)
    {
        double a = 0.0, b = 0.0;
        for (std::size_t t = 1; t < std::min (copy.size(), truth.size()); ++t)
        {
            a += copy[t][(std::size_t) o];
            b += truth[t][(std::size_t) o];
        }
        INFO ("octave " << o << ": " << 10.0 * std::log10 (a / b) << " dB");
        CHECK (std::abs (10.0 * std::log10 (a / b)) < (options.neural ? 3.0 : 5.0));
    }
}

TEST_CASE ("Only what is chosen is set", "[space][plan]")
{
    space::Findings f;
    f.valid = f.reverberant = f.stereo = true;
    space::Plan p;
    p.valid = true;
    p.t60.fill (1.0);
    p.toneDb.fill (1.0);
    p.echo.kind = space::Echo::Kind::PingPong;
    p.echo.timeMs[0] = p.echo.timeMs[1] = 300.0;
    p.echo.level = 0.5;
    p.sweep.present = true;
    p.sweep.centreMs = 12.0;
    p.sweep.depthMs = 2.0;
    p.sweep.mix = 0.5;
    p.sweep.rateHz = 0.5;
    auto only = [&] (auto member) {
        space::Choice c { false, false, false, false, false, false, false };
        c.*member = true;
        std::set<int> indices;
        for (const auto& [index, value] : space::SpaceFinder::values (f, p, c))
        {
            const auto& s = params::specs()[(std::size_t) index];
            CHECK (value >= s.min);
            CHECK (value <= s.max);
            CHECK (indices.insert (index).second); // (each once)
        }
        return indices;
    };
    using Choice = space::Choice;
    CHECK (only (&Choice::tail).count (params::decay) == 1);
    CHECK (only (&Choice::tail).count (params::algorithm) == 0);
    CHECK (only (&Choice::tail).count (params::wet) == 0);
    CHECK (only (&Choice::space).count (params::algorithm) == 1);
    CHECK (only (&Choice::space).count (params::decay) == 0);
    CHECK (only (&Choice::width) == std::set<int> { params::width, params::bassMono });
    CHECK (only (&Choice::echo).count (params::ppTime) == 1);
    CHECK (only (&Choice::echo).count (params::algorithm) == 0);
    CHECK (only (&Choice::sweep).count (params::choRate) == 1);
    CHECK (only (&Choice::sweep).count (params::decay) == 0);
    CHECK (only (&Choice::level).count (params::wet) == 1);
    // Beside an effect the reverb is narrowed by itself: Width would take the effect too.
    p.width = 50.0;
    for (const bool own : { false, true })
    {
        p.ownWidth = own;
        std::map<int, float> set;
        for (const auto& [index, value] : space::SpaceFinder::values (f, p, {}))
            set[index] = value;
        const int gain = params::eqBandIndex ((int) params::EqSlot::Late, 1, params::EqField::Gain), side = params::eqBandIndex ((int) params::EqSlot::Late, 1, params::EqField::Stereo);
        CHECK (set[params::width] == (own ? 100.0f : 50.0f));
        CHECK (std::abs (set[gain] - (own ? -6.0f : 1.0f)) < 0.05f);
        CHECK (set[side] == (own ? (float) (int) EqStereoMode::Side : 0.0f));
    }
    p.sweep.centreMs = 3.0; // now a flanger: the whole sound goes through it
    for (const auto& [index, value] : space::SpaceFinder::values (f, p, {}))
    {
        if (index == params::dry)
            CHECK (value == -60.0f);
        if (index == params::onFlanger)
            CHECK (value == 1.0f);
        if (index == params::onChorus)
            CHECK (value == 0.0f);
    }
}

namespace
{
    /** `values` with what is chosen of the findings put in force. */
    std::vector<float> with (std::vector<float> values, const space::Findings& f, const space::Plan& p, const space::Choice& c)
    {
        const auto own = values;
        for (const auto& [index, value] : space::SpaceFinder::values (f, p, c, &own))
            values[(std::size_t) index] = value;
        return values;
    }
    float dbOf (float percent) { return 20.0f * std::log10 (0.01f * percent); }
} // namespace

TEST_CASE ("What is chosen becomes what it is on the recording, also when there is nothing of it", "[space][plan]")
{
    using namespace params;
    const int lateOut = sendIndex ((int) Node::LateTail, kWetOutput), earlyOut = sendIndex ((int) Node::EarlyReflections, kWetOutput);
    space::Plan p;
    p.valid = true;
    p.t60.fill (1.0);
    space::Findings f;
    f.valid = f.stereo = true;

    SECTION ("an echo without a room: no reverb plays")
    {
        p.echo.kind = space::Echo::Kind::Delay;
        p.echo.timeMs[0] = p.echo.timeMs[1] = 350.0;
        p.echo.level = 0.4;
        p.echo.feedback = 0.3;
        auto own = defaultValues();
        own[wetLowCut] = 300.0f;
        own[width] = 150.0f;
        own[bassMono] = own[gateOn] = own[onConv] = 1.0f;
        own[eqOnIndex ((int) EqSlot::Output)] = 1.0f;
        const auto v = with (own, f, p, {});
        for (const int i : std::vector<int> { onEarly, onLate, onConv, onDiffusion, onChorus, onFlanger, onPingPong, bassMono, gateOn, eqOnIndex ((int) EqSlot::Output) })
        {
            INFO (specs()[(std::size_t) i].name);
            CHECK (v[(std::size_t) i] == 0.0f);
        }
        CHECK (v[onDelay] == 1.0f);
        CHECK (v[wetLowCut] == 20.0f);
        CHECK (v[width] == 100.0f);
        CHECK_THAT (v[wet], WithinAbs (-8.0, 0.06));
        // Played: the sound, and its repeats at their level. Nothing in between.
        std::vector<float> click (1, 1.0f);
        space::Recording x;
        x.channel[0].assign (48000, 0.0f);
        x.channel[0][0] = 1.0f;
        const auto y = rehearse (x, v);
        double between = 0.0;
        for (std::size_t i = 200; i < 16000; ++i)
            between = std::max (between, (double) std::abs (y.channel[0][i]));
        CHECK (between < 1.0e-6);
        // The user keeps the reverb: it stays, as loud as it was.
        const auto mine = with (own, f, p, { false, false, false, false, true, true, true });
        CHECK (mine[onLate] == 1.0f);
        CHECK (mine[wet] == own[wet]); // (-6 dB: louder than the echo, so it leads)
        CHECK (mine[lateOut] == own[(std::size_t) lateOut]);
        CHECK_THAT (mine[wet] + dbOf (mine[(std::size_t) sendIndex ((int) Node::Delay, kWetOutput)]), WithinAbs (-7.96, 0.06));
    }
    SECTION ("a room without effects: those of a preset go, unless they are kept")
    {
        f.reverberant = true;
        p.reverbDb = -14.0;
        auto own = defaultValues();
        own[onChorus] = own[onDelay] = 1.0f;
        own[(std::size_t) sendIndex ((int) Node::LateTail, (int) Node::Chorus)] = 80.0f;
        own[(std::size_t) sendIndex ((int) Node::Chorus, kWetOutput)] = 70.0f;
        own[(std::size_t) sendIndex ((int) Node::Delay, kWetOutput)] = 50.0f;
        own[wet] = -10.0f;
        const auto v = with (own, f, p, {});
        CHECK (v[onChorus] == 0.0f);
        CHECK (v[onDelay] == 0.0f);
        CHECK (v[wet] == -14.0f);
        space::Choice keep;
        keep.echo = false;
        const auto mine = with (own, f, p, keep);
        CHECK (mine[onChorus] == 0.0f);
        CHECK (mine[onDelay] == 1.0f);
        const auto delayOut = (std::size_t) sendIndex ((int) Node::Delay, kWetOutput);
        CHECK_THAT (mine[wet] + dbOf (mine[delayOut]), WithinAbs (own[wet] + dbOf (own[delayOut]), 0.01)); // the user's delay is as loud as before
        CHECK_THAT (mine[wet] + mine[lateLevel], WithinAbs (-14.0, 0.01));                                 // and so is the reverb of the recording
        // On a slot of the modulation matrix: one turns a control of the copy, one does not.
        const auto& targets = modulationTargets();
        auto slotFor = [&] (int index) { return (float) (std::find (targets.begin(), targets.end(), index) - targets.begin()); };
        own[mod1Src] = own[mod2Src] = 1.0f;
        own[mod1Amt] = own[mod2Amt] = 40.0f;
        own[mod1Dst] = slotFor (size);
        own[mod2Dst] = slotFor (outputGain);
        const auto still = with (own, f, p, {});
        CHECK (still[mod1Amt] == 0.0f);
        CHECK (still[mod2Amt] == 40.0f);
    }
    SECTION ("a chorus is fed by the sound alone")
    {
        f.reverberant = true;
        p.reverbDb = -14.0;
        p.sweep.present = true;
        p.sweep.centreMs = 15.0;
        p.sweep.depthMs = 3.0;
        p.sweep.rateHz = 0.6;
        p.sweep.mix = -0.5; // (upside down, and too slow for the flanger: its Manual ends at 10 ms)
        auto own = defaultValues();
        own[(std::size_t) sendIndex ((int) Node::LateTail, (int) Node::Chorus)] = 80.0f;
        own[(std::size_t) sendIndex ((int) Node::Chorus, (int) Node::LateTail)] = 30.0f;
        const auto v = with (own, f, p, {});
        CHECK (v[onChorus] == 1.0f);
        CHECK (v[onFlanger] == 0.0f);
        CHECK (v[choDelay] == 15.0f);
        CHECK (v[(std::size_t) sendIndex ((int) Node::LateTail, (int) Node::Chorus)] == 0.0f);
        CHECK (v[(std::size_t) sendIndex ((int) Node::Chorus, (int) Node::LateTail)] == 0.0f);
        CHECK_THAT (v[wet] + dbOf (v[(std::size_t) sendIndex ((int) Node::Chorus, kWetOutput)]), WithinAbs (-6.02, 0.06));
    }
    SECTION ("a flanger that carries the sound goes, the sound stays")
    {
        f.reverberant = true;
        p.reverbDb = -14.0;
        auto own = defaultValues();
        own[dry] = -60.0f;
        own[wet] = 0.0f;
        own[onEarly] = own[onLate] = 0.0f;
        own[onFlanger] = 1.0f;
        const auto in = (std::size_t) sendIndex (kInputSource, (int) Node::Flanger), out = (std::size_t) sendIndex ((int) Node::Flanger, kWetOutput);
        own[in] = 100.0f;
        own[out] = GENERATE (100.0f, 50.0f);
        REQUIRE (soundThroughFlanger (own.data()).has_value());
        for (const bool level : { true, false })
        {
            space::Choice c;
            c.level = level;
            const auto v = with (own, f, p, c);
            CHECK (v[onFlanger] == 0.0f);
            CHECK (v[dry] == 0.0f);
            CHECK (v[onLate] == 1.0f);
            CHECK_THAT (v[wet] + v[lateLevel], WithinAbs (-14.0, 0.01));
        }
        // Nothing but the modulation, and there was none: the sound alone.
        CHECK (with (own, f, p, { false, false, false, false, false, false, true })[dry] == 0.0f);
        // The flanger is kept: it goes on carrying the sound, now at 0 dB, and the reverb is as loud as on the recording.
        space::Choice keep;
        keep.sweep = false;
        const auto mine = with (own, f, p, keep);
        CHECK (mine[onFlanger] == 1.0f);
        CHECK (mine[dry] == -60.0f);
        CHECK_THAT (mine[wet] + dbOf (mine[out]), WithinAbs (0.0, 0.06));
        CHECK_THAT (mine[wet] + mine[lateLevel], WithinAbs (-14.0, 0.06));
        // A recording with a chorus: the direct sound has to come from Dry.
        p.sweep.present = true;
        p.sweep.centreMs = 12.0;
        p.sweep.depthMs = 2.0;
        p.sweep.rateHz = 0.5;
        p.sweep.mix = 0.5;
        CHECK (with (own, f, p, {})[dry] == 0.0f);
        // On a send nothing carries the direct sound, and nothing brings it in.
        own[onFlanger] = 0.0f;
        own[onLate] = 1.0f;
        CHECK_FALSE (soundThroughFlanger (own.data()).has_value());
        CHECK (with (own, f, p, {})[dry] == -60.0f);
    }
    SECTION ("what came out through the diffuser finds its way without it")
    {
        f.reverberant = true;
        p.reverbDb = -14.0;
        auto own = defaultValues();
        const auto out = (std::size_t) sendIndex ((int) Node::Delay, kWetOutput);
        own[wet] = -10.0f;
        own[onDelay] = own[onDiffusion] = 1.0f;
        own[out] = 0.0f;
        own[(std::size_t) sendIndex ((int) Node::Delay, (int) Node::Diffusion)] = 80.0f;
        own[(std::size_t) sendIndex ((int) Node::Diffusion, kWetOutput)] = 50.0f;
        space::Choice keep;
        keep.echo = false;
        const auto v = with (own, f, p, keep);
        CHECK (v[onDiffusion] == 0.0f);
        CHECK (v[onDelay] == 1.0f);
        CHECK_THAT (v[wet] + dbOf (v[out]), WithinAbs (-10.0 + dbOf (40.0f), 0.02));
    }
    SECTION ("a flanger brings Wet up, not the reverb")
    {
        f.reverberant = true;
        p.reverbDb = -15.0;
        p.earlyDb = -15.0;
        p.sweep.present = true;
        p.sweep.centreMs = 3.0;
        p.sweep.depthMs = 2.0;
        p.sweep.rateHz = 0.3;
        p.sweep.mix = 0.6;
        auto own = defaultValues();
        own[wet] = -18.0f;
        own[(std::size_t) earlyOut] = 50.0f;
        // The modulation alone, or with the decay: the user's own reverb is as loud against the sound as it was.
        for (const bool tail : { false, true })
        {
            const auto v = with (own, f, p, { false, tail, false, false, false, false, true });
            CHECK (v[onFlanger] == 1.0f);
            CHECK (v[wet] == 0.0f);
            CHECK (v[dry] == -60.0f);
            CHECK (v[lateLevel] == own[lateLevel]);
            CHECK_THAT (dbOf (v[(std::size_t) lateOut]), WithinAbs (-18.0, 0.02));
            CHECK_THAT (dbOf (v[(std::size_t) earlyOut]), WithinAbs (-18.0 + dbOf (50.0f), 0.02));
        }
        // Everything: the levels of the recording, also below the end of the controls.
        const auto all = with (own, f, p, {});
        CHECK (all[lateLevel] == -15.0f);
        CHECK (all[(std::size_t) lateOut] == 100.0f);
        CHECK (all[earlyLevel] == -24.0f);
        CHECK_THAT (all[earlyLevel] + dbOf (all[(std::size_t) earlyOut]), WithinAbs (-30.0, 0.02));
    }
}

TEST_CASE ("What takes an effect off never runs away", "[space][echo][sweep]")
{
    // Repeats louder than the sound, a copy as loud as the sound, on 20 s with rumble below the low cut of the loop.
    space::Recording x;
    x.channel[0] = talk (20.0, 21u);
    for (std::size_t i = 0; i < x.channel[0].size(); ++i)
        x.channel[0][i] += (float) (0.02 * std::sin (kTwoPi * 25.0 * (double) i / kFs));
    auto level = [] (const std::vector<float>& v) {
        double e = 0.0;
        for (const float s : v)
            e += (double) s * s;
        return 10.0 * std::log10 (e / (double) v.size());
    };
    const double before = level (x.channel[0]);
    space::Echo e;
    e.kind = space::Echo::Kind::Delay;
    e.timeMs[0] = e.timeMs[1] = 300.0;
    e.level = 1.25;
    e.feedback = 0.4;
    e.lowCutHz = 100.0;
    e.highCutHz = 6000.0;
    CHECK (level (space::withoutEcho (x, e).channel[0]) < before + 15.0);
    std::vector<double> energy (3000, 0.0);
    energy[0] = 1.0;
    const auto rest = space::energyThroughInverse (energy, e, 63.0, 256);
    CHECK (rest.back() < 0.5);
    for (const auto& [mix, feedback] : { std::pair { 1.0, 0.0 }, { -1.0, 0.0 }, { 0.84, -0.3 }, { 1.05, 0.0 } })
    {
        space::Sweep s;
        s.present = true;
        s.centreMs = 12.0;
        s.depthMs = 2.0;
        s.rateHz = 0.5;
        s.mix = mix;
        s.feedback = feedback;
        const auto y = space::withoutSweep (x, s).channel[0];
        INFO ("mix " << mix << ", feedback " << feedback << ": " << level (y) - before << " dB");
        CHECK (level (y) < before + 12.0);
        CHECK (level ({ y.end() - 48000, y.end() }) < before + 14.0);
    }
}

TEST_CASE ("One sound at two levels is a recording in mono", "[space]")
{
    const auto dry = talk (9.0, 2u);
    auto wet = played (dry, { { params::onDelay, 1.0f }, { params::dlySync, 0.0f }, { params::dlyTimeL, 287.4f }, { params::dlyTimeR, 287.4f }, { params::dlyFeedback, 40.0f }, { params::sendIndex (kInputSource, (int) Node::Delay), 100.0f },
                              { params::sendIndex ((int) Node::Delay, kWetOutput), 100.0f }, { params::wet, -8.0f }, { params::onLate, 0.0f }, { params::onEarly, 0.0f } });
    const auto& one = wet.channel[0];
    std::vector<std::vector<float>> two { one, one };
    const float left = GENERATE (1.0f, 0.0f, 0.4f, -1.0f);
    for (float& v : two[0])
        v *= left;
    const auto x = space::Recording::from (two, kFs, 30.0);
    INFO ("left at " << left);
    CHECK_FALSE (x.stereo);
    CHECK (x.numChannels() == 1);
    const auto e = space::findEcho (x, space::whitened (x));
    REQUIRE (e.kind == space::Echo::Kind::Delay);
    CHECK_THAT (e.timeMs[0], WithinAbs (287.4, 0.05));
    // Two sounds are two, also when one of them is soft.
    auto other = talk (9.0, 3u);
    other.resize (one.size(), 0.0f);
    for (float& v : other)
        v *= 0.02f;
    CHECK (space::Recording::from ({ one, other }, kFs, 30.0).stereo);
}

TEST_CASE ("Digital silence says nothing of the room", "[space][room]")
{
    // A recording that is cut in the middle of its last tail, and the same with half a second of nothing before it and one second behind it. Its
    // own noise lies 50 dB down: what is under it is no part of the recording.
    const auto dry = talk (10.0, 23u);
    const bool neural = GENERATE (true, false), stereo = GENERATE (true, false);
    auto wet = played (dry, { { params::algorithm, 2.0f }, { params::decay, 1.6f }, { params::wet, -9.0f } });
    Random rng (5u);
    for (auto& c : wet.channel)
        for (float& v : c)
            v += (float) (3.0e-4 * rng.nextGaussian());
    if (! stereo)
    {
        wet.stereo = false;
        wet.channel[1].clear();
    }
    for (auto& c : wet.channel)
        c.resize (std::max<std::size_t> (c.size(), 48000) - 48000);
    const auto plain = space::findRoom (wet, neural);
    auto cut = wet;
    for (auto& c : cut.channel)
        if (! c.empty())
        {
            c.insert (c.begin(), 24576, 0.0f); // (whole steps of the ears: only the silence differs)
            c.insert (c.end(), 48000, 0.0f);
        }
    const auto same = space::findRoom (cut, neural);
    INFO ((neural ? "network, " : "rule, ") << (stereo ? "stereo" : "mono") << ": decay " << plain.t60[4] << " and " << same.t60[4] << " s, distance " << plain.distance << " and " << same.distance);
    CHECK_THAT (same.t60[4], WithinRel (plain.t60[4], neural ? 0.08 : 0.15));
    CHECK_THAT (same.distance, WithinRel (plain.distance, 0.25));
}

TEST_CASE ("A cut and a sound that has died away are told apart", "[space]")
{
    // Energy of 100 moments: nothing at first, a sound that is cut off, one that dies away by itself, one that goes on to the end of the file.
    std::vector<double> e (100, 0.0);
    for (std::size_t t = 10; t < 30; ++t)
        e[t] = 1.0;
    for (std::size_t t = 40; t < 60; ++t)
        e[t] = std::pow (10.0, -0.5 * (double) (t - 40));
    for (std::size_t t = 70; t < 95; ++t)
        e[t] = 0.5;
    const auto cut = space::cutsOf (e, 4);
    for (std::size_t t = 0; t < e.size(); ++t)
    {
        INFO ("moment " << t);
        const bool nothing = t < 10 || (t >= 27 && t < 40) || t >= 92; // (three moments before each reach into it)
        CHECK (cut[t] == (nothing ? 1 : 0));
    }
}

TEST_CASE ("A hole in a recording does not make the rest of it sound dry", "[space][room]")
{
    const auto dry = talk (12.0, 25u);
    const bool stereo = GENERATE (true, false);
    auto wet = played (dry, { { params::algorithm, 0.0f }, { params::decay, 1.1f }, { params::wet, -8.0f } });
    if (! stereo)
    {
        wet.stereo = false;
        wet.channel[1].clear();
    }
    auto holed = wet;
    for (auto& c : holed.channel)
        if (! c.empty())
            std::fill (c.begin() + 250000, c.begin() + 284000, 0.0f);
    const auto whole = space::findRoom (wet, true), rest = space::findRoom (holed, true);
    INFO ((stereo ? "stereo" : "mono") << ": " << whole.wetDb << " and " << rest.wetDb << " dB, " << whole.t60[4] << " and " << rest.t60[4] << " s");
    CHECK_THAT (rest.wetDb, WithinAbs (whole.wetDb, 2.0));
    CHECK_THAT (rest.t60[4], WithinRel (whole.t60[4], 0.15));
    double off = 0.0;
    for (std::size_t k = 0; k < whole.arrival.size(); ++k)
        off += 0.5 * std::pow (std::sqrt (whole.arrival[k]) - std::sqrt (rest.arrival[k]), 2.0);
    CHECK (off < 0.05);
}

TEST_CASE ("The noise of a recording does not pass for an endless tail", "[space][room]")
{
    // Hiss 50 dB below the voice. In the highs, where a tail is short, all that is left between the words is hiss.
    const auto dry = talk (12.0, 26u);
    const auto wet = played (dry, { { params::algorithm, 1.0f }, { params::decay, 1.2f }, { params::highDecay, 0.5f }, { params::wet, -9.0f } });
    auto hissing = wet;
    double level = 0.0;
    for (const float v : wet.channel[0])
        level += (double) v * v / (double) wet.channel[0].size();
    Random rng (8u);
    for (auto& c : hissing.channel)
        for (float& v : c)
            v += (float) (std::sqrt (level) * 3.0e-3 * rng.nextGaussian());
    const bool neural = GENERATE (true, false);
    const auto clean = space::findRoom (wet, neural), noisy = space::findRoom (hissing, neural);
    for (std::size_t o = 3; o < 8; ++o)
    {
        INFO ((neural ? "network" : "rule") << ", octave " << o << ": " << clean.t60[o] << " s, with hiss " << noisy.t60[o] << " s");
        CHECK (std::abs (std::log (noisy.t60[o] / clean.t60[o])) < std::log (1.45));
    }
}

TEST_CASE ("An echo with different times is found among all their multiples, the same every time", "[space][echo]")
{
    const auto dry = talk (12.0, 24u);
    const auto wet = played (dry, { { params::onDelay, 1.0f }, { params::dlySync, 0.0f }, { params::dlyTimeL, 120.0f }, { params::dlyTimeR, 180.0f }, { params::dlyFeedback, 55.0f }, { params::dlyLowCut, 20.0f }, { params::dlyHighCut, 15000.0f },
                                    { params::sendIndex (kInputSource, (int) Node::Delay), 100.0f }, { params::sendIndex ((int) Node::Delay, kWetOutput), 100.0f }, { params::wet, -4.0f }, { params::onLate, 0.0f }, { params::onEarly, 0.0f } });
    const auto white = space::whitened (wet);
    const auto a = space::findEcho (wet, white);
    REQUIRE (a.kind == space::Echo::Kind::Delay);
    CHECK_THAT (a.timeMs[0], WithinAbs (120.0, 0.05));
    CHECK_THAT (a.timeMs[1], WithinAbs (180.0, 0.05));
    CHECK_THAT (a.feedback, WithinAbs (0.55, 0.03));
    const auto b = space::findEcho (wet, white);
    CHECK (a.level == b.level);
    CHECK (a.simpler == b.simpler);
    CHECK (a.steadiness == b.steadiness);
}

TEST_CASE ("An analysis that is no longer wanted stops", "[space]")
{
    const auto x = talk (12.0, 9u);
    std::atomic<bool> stop { true };
    space::SpaceFinder finder;
    CHECK_FALSE (finder.listen ({ x }, kFs, {}, &stop).valid);
    CHECK_FALSE (finder.plan (&stop).valid);
    space::SpaceFinder other;
    CHECK_FALSE (other.listen ({ std::vector<float> (48000 * 5, 0.0f) }, kFs, {}).valid); // silence
    CHECK_FALSE (other.listen ({ talk (1.0, 1u) }, kFs, {}).valid);                       // too short
    CHECK_FALSE (other.listen ({}, kFs, {}).valid);
}
