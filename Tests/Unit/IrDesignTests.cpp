// Designed impulse responses: spring tank, morph, sources (docs/CONVOLUTION_ENGINE.md section 7),
// and the hybrid hand-over of v0.4 (section 8).
#include "DSP/Convolution/ConvolutionNode.h"
#include "DSP/Convolution/IrMorph.h"
#include "DSP/Convolution/IrRecipe.h"
#include "DSP/Convolution/IrTools.h"
#include "DSP/Convolution/SyntheticIr.h"
#include "DSP/Core/Fft.h"
#include "DSP/Core/MathUtils.h"
#include "DSP/Core/Random.h"
#include "DSP/Engine/ParameterMapping.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <memory>
#include <vector>

using namespace zygote::reverb;
using Catch::Matchers::WithinAbs;

namespace
{
constexpr double kFs = 48000.0;

double energy (const std::vector<float>& x, double from = 0.0, double to = 1.0e9, double fs = kFs)
{
    double e = 0.0;
    for (auto i = (std::size_t) (from * fs); i < x.size() && (double) i < to * fs; ++i)
        e += (double) x[i] * x[i];
    return e;
}

IrData noiseIr (double t60, double seconds, unsigned seed)
{
    Random rng (seed);
    IrData ir;
    ir.sampleRate = kFs;
    ir.channels.assign (2, std::vector<float> ((std::size_t) (seconds * kFs)));
    for (auto& c : ir.channels)
        for (std::size_t i = 0; i < c.size(); ++i)
            c[i] = (float) (rng.nextGaussian() * std::pow (10.0, -3.0 * (double) i / (t60 * kFs)));
    return ir;
}
} // namespace

TEST_CASE ("Spring tank: echo time, chirps, transition frequency and decay follow the settings", "[ir][spring]")
{
    SpringSettings s;
    s.springs = 1;
    s.wash = 0.0;
    s.echoMs = 50.0;
    s.transitionHz = 4000.0;
    s.decayS = 1.5;
    const double fs = GENERATE (48000.0, 96000.0);
    const auto ir = generateSpringIr (s, fs);
    REQUIRE (ir.channels.size() == 2);
    REQUIRE (ir.channels == generateSpringIr (s, fs).channels); // deterministic

    // Low frequencies return every 50 ms (first crossing after 25 ms), 2.5 kHz later and later.
    auto arrival = [&] (double hz, double from, double to) { // centroid of the band's energy in a window
        const auto b = octaveBand (octaveBand (ir.channels[0], hz, fs), hz, fs);
        double e = 0.0, t = 0.0;
        for (auto i = (std::size_t) (from * fs); i < (std::size_t) (to * fs); ++i)
        {
            const double p = (double) b[i] * b[i];
            e += p;
            t += p * (double) i / fs;
        }
        return t / e;
    };
    REQUIRE_THAT (arrival (300.0, 0.0, 0.045), WithinAbs (0.0255 + 0.005, 0.0035)); // the band filters add 5 ms
    REQUIRE_THAT (arrival (300.0, 0.055, 0.095) - arrival (300.0, 0.0, 0.045), WithinAbs (0.050, 0.004));
    REQUIRE (arrival (2500.0, 0.0, 0.060) - 0.0006 > arrival (300.0, 0.0, 0.045) - 0.005 + 0.006); // the chirp

    REQUIRE_THAT (measureDecayTime (octaveBand (ir.channels[0], 500.0, fs), fs), WithinAbs (1.5, 0.12));
    // Nothing above the transition frequency: only one family of waves is modelled.
    const auto above = octaveBand (octaveBand (ir.channels[0], 9000.0, fs), 9000.0, fs);
    REQUIRE (10.0 * std::log10 (energy (above) / energy (ir.channels[0])) < -50.0); // (the skirts of the test filters)
    REQUIRE_THAT (energy (ir.channels[0]), WithinAbs (1.0, 1.0e-3));

    // More springs and wash: the channels differ, the energy stays normalised.
    s.springs = 3;
    s.wash = 0.6;
    const auto wide = generateSpringIr (s, fs);
    double cross = 0.0;
    for (std::size_t i = 0; i < wide.channels[0].size(); ++i)
        cross += (double) wide.channels[0][i] * wide.channels[1][i];
    REQUIRE (std::abs (cross) / std::sqrt (energy (wide.channels[0]) * energy (wide.channels[1])) < 0.5);
}

TEST_CASE ("IR morph: exact ends, decay times in between with a single slope", "[ir][morph]")
{
    const auto a = noiseIr (1.0, 1.5, 1u), b = noiseIr (4.0, 5.0, 2u);
    REQUIRE (morphImpulseResponses (a, b, 0.0).channels == a.channels);
    REQUIRE (morphImpulseResponses (a, b, 1.0).channels == b.channels);
    for (double m : { 0.25, 0.5, 0.75 })
    {
        const auto y = morphImpulseResponses (a, b, m);
        const double wanted = 1.0 / ((1.0 - m) / 1.0 + m / 4.0);
        INFO ("morph " << m << ", wanted T60 " << wanted);
        for (double hz : { 250.0, 1000.0, 4000.0 })
        {
            const auto band = octaveBand (y.channels[0], hz, kFs);
            REQUIRE_THAT (measureDecayTime (band, kFs), WithinAbs (wanted, 0.10 * wanted));
            // One slope: the first and the second half of the decay agree (a crossfade of the two
            // responses would start at 1 s and end at 4 s).
            const auto edc = energyDecayCurveDb (band);
            auto timeAt = [&] (double db) {
                std::size_t i = 0;
                while (i < edc.size() && edc[i] > db)
                    ++i;
                return (double) i / kFs;
            };
            const double first = timeAt (-15.0) - timeAt (-5.0), second = timeAt (-35.0) - timeAt (-25.0);
            REQUIRE_THAT (second / first, WithinAbs (1.0, 0.25));
        }
        // Level: between the two on a decibel scale.
        const double la = 10.0 * std::log10 (energy (a.channels[0], 0.0, 0.05)), lb = 10.0 * std::log10 (energy (b.channels[0], 0.0, 0.05));
        REQUIRE_THAT (10.0 * std::log10 (energy (y.channels[0], 0.0, 0.05)), WithinAbs ((1.0 - m) * la + m * lb, 1.5));
    }
    // Mixed layouts: mono with true stereo.
    IrData mono;
    mono.sampleRate = kFs;
    mono.channels = { a.channels[0] };
    IrData four;
    four.sampleRate = kFs;
    four.channels = { b.channels[0], b.channels[1], b.channels[1], b.channels[0] };
    REQUIRE (morphImpulseResponses (mono, four, 0.5).channels.size() == 4);
    REQUIRE (morphImpulseResponses (mono, b, 0.5).channels.size() == 2);
}

TEST_CASE ("IR recipe: unheard sources never trigger a new build", "[ir][params]")
{
    using namespace params;
    auto v = defaultValues();
    v[convSource] = 2.0f;
    const auto plain = irRecipe (v.data());
    v[convSourceB] = 7.0f; // morph is at 0: B is not heard
    v[sprDecay] = 5.0f;    // no spring in use
    REQUIRE (irRecipe (v.data()) == plain);
    v[convMorph] = 100.0f;
    REQUIRE (irRecipe (v.data()).sourceA == 7);
    REQUIRE (irRecipe (v.data()).morph == 0.0); // only B: a plain source
    v[convMorph] = 40.0f;
    REQUIRE (irRecipe (v.data()).usesB());
    v[convSource] = (float) springSource();
    REQUIRE (irRecipe (v.data()).spring.decayS == 5.0);
    REQUIRE ((int) irSourceNames().size() == numIrSources());
    REQUIRE (generateIrSource (springSource(), {}, kFs).channels.size() == 2);
    REQUIRE (generateIrSource (0, {}, kFs).length() == 0);
}

TEST_CASE ("Hybrid mode keeps the early decay and the level of the full convolution", "[ir][hybrid]")
{
    const double splitS = GENERATE (0.080, 0.200);
    const int source = GENERATE (2, 4); // Velvet Hall, Velvet Plate
    const auto ir = generateSyntheticIr (builtInSyntheticIrs()[(std::size_t) source - 1], kFs);
    std::vector<float> out[2];
    for (int hybrid = 0; hybrid < 2; ++hybrid)
    {
        ConvolutionBuildSpec spec;
        spec.mode = hybrid ? ConvolutionMode::Hybrid : ConvolutionMode::Convolution;
        spec.splitS = splitS;
        const auto p = prepareConvolution (ir, spec, kFs);
        auto node = std::make_unique<ConvolutionNode>();
        node->prepare (kFs);
        node->setPrepared (p.get());
        node->reset();
        for (int i = 0; i < (int) (3.5 * kFs); ++i)
        {
            double l = 0.0, r = 0.0;
            node->process (i == 0 ? 1.0 : 0.0, i == 0 ? 1.0 : 0.0, l, r);
            out[hybrid].push_back ((float) l);
        }
        if (hybrid)
            REQUIRE (p->kernel->length < (int) ((splitS + 0.09) * kFs)); // the kernel is only the early part
    }
    auto early = [] (const std::vector<float>& h) { // time to fall 10 dB, times 6
        const auto edc = energyDecayCurveDb (h);
        std::size_t i = 0;
        while (i < edc.size() && edc[i] > -10.0)
            ++i;
        return 6.0 * (double) i / kFs;
    };
    INFO ("source " << source << ", split " << splitS);
    REQUIRE_THAT (early (out[1]) / early (out[0]), WithinAbs (1.0, 0.12)); // v0.3: 10 to 21 % too short
    for (double t : { splitS, splitS + 0.05, splitS + 0.2, splitS + 0.5 })
        REQUIRE_THAT (10.0 * std::log10 (energy (out[1], t, t + 0.05) / energy (out[0], t, t + 0.05)), WithinAbs (0.0, 2.0));
    REQUIRE_THAT (10.0 * std::log10 (energy (out[1], 0.0, 0.08) / energy (out[1], 0.08)) - 10.0 * std::log10 (energy (out[0], 0.0, 0.08) / energy (out[0], 0.08)),
                  WithinAbs (0.0, 1.0)); // C80
}

TEST_CASE ("v0.5 Lundeby truncation: a noise floor no longer lengthens the measured decay", "[ir][analysis]")
{
    Random rng (31u);
    const double t60 = 1.2;
    const int n = (int) (3.0 * kFs);
    std::vector<float> clean ((std::size_t) n), noisy ((std::size_t) n);
    for (int i = 0; i < n; ++i)
    {
        const double env = std::pow (10.0, -3.0 * i / (kFs * t60));
        const double v = env * rng.nextBipolar();
        clean[(std::size_t) i] = (float) v;
        noisy[(std::size_t) i] = (float) (v + 3.0e-3 * rng.nextBipolar()); // floor about 50 dB down
    }
    // Clean: no floor found, the compensated time equals the plain one.
    REQUIRE_FALSE (findNoiseFloor (clean, kFs).noisy);
    REQUIRE (measureDecayTimeCompensated (clean, kFs) == measureDecayTime (clean, kFs));
    // Noisy: the plain Schroeder curve flattens; the truncated and compensated one does not.
    const auto floor = findNoiseFloor (noisy, kFs);
    REQUIRE (floor.noisy);
    const double crossS = floor.crossing / kFs, expected = 50.0 / 60.0 * t60; // where -50 dB is reached
    REQUIRE_THAT (crossS, WithinAbs (expected, 0.2 * expected));
    const double plain = measureDecayTime (noisy, kFs), compensated = measureDecayTimeCompensated (noisy, kFs);
    INFO ("plain " << plain << " s, compensated " << compensated << " s");
    REQUIRE (plain > 1.1 * t60);
    REQUIRE_THAT (compensated, WithinAbs (t60, 0.05 * t60));
    // The built-in synthetic IRs decay into their end: nothing to truncate.
    for (int source : { 1, 2, 4 })
    {
        const auto ir = generateSyntheticIr (builtInSyntheticIrs()[(std::size_t) source - 1], kFs);
        const auto a = analyseImpulseResponse (ir);
        REQUIRE (a.t30Compensated == a.t30);
    }
}

namespace
{
    /** T20 between two frequencies, from the energy decay curve. */
    double bandT60 (const std::vector<float>& x, double lo, double hi)
    {
        std::vector<float> y = x;
        zeroPhaseButterworth4 (y, true, lo, kFs);
        zeroPhaseButterworth4 (y, false, hi, kFs);
        std::vector<double> edc (y.size());
        double sum = 0.0;
        for (std::size_t i = y.size(); i-- > 0;)
            edc[i] = (sum += (double) y[i] * y[i]);
        auto at = [&] (double db) {
            for (std::size_t i = 0; i < edc.size(); ++i)
                if (10.0 * std::log10 (edc[i] / edc[0]) < db)
                    return (double) i / kFs;
            return (double) edc.size() / kFs;
        };
        return 3.0 * (at (-25.0) - at (-5.0));
    }
} // namespace

TEST_CASE ("v0.5 physical plate: decays from physics", "[ir][physical]")
{
    // Plate: low band decays with the set time, highs faster with low damping; two different pickups.
    PlateSettings plate;
    plate.decayS = 2.0;
    plate.dampingHz = 2000.0;
    const auto ir = generatePlateIr (plate, kFs);
    REQUIRE (ir.channels.size() == 2);
    const double low = bandT60 (ir.channels[0], 200.0, 600.0), high = bandT60 (ir.channels[0], 6000.0, 9000.0);
    INFO ("plate T20 low " << low << " s, high " << high << " s");
    CHECK (low == Catch::Approx (2.0 / std::sqrt (1.0 + 0.04)).epsilon (0.15));
    CHECK (high < 0.5 * low);
    double cross = 0.0, e0 = 0.0, e1 = 0.0;
    for (std::size_t i = 0; i < ir.channels[0].size(); ++i)
    {
        cross += (double) ir.channels[0][i] * ir.channels[1][i];
        e0 += (double) ir.channels[0][i] * ir.channels[0][i];
        e1 += (double) ir.channels[1][i] * ir.channels[1][i];
    }
    CHECK (std::abs (cross) / std::sqrt (e0 * e1) < 0.5);

    REQUIRE (generateIrSource (plateSource(), IrRecipe {}, kFs).channels.size() == 2);
}

TEST_CASE ("v0.5 room designer: decays of its materials, a dense tail, nothing before the first reflection", "[ir][physical]")
{
    RoomDesign room; // 12 x 20 x 8 m, plaster walls and ceiling, wood floor
    const auto hard = designedDecayTimes (room); // 63 Hz .. 16 kHz
    const auto ir = generateDesignedRoomIr (room, kFs);
    REQUIRE (ir.channels.size() == 2);
    for (int octave : { 3, 4, 5 }) // 500 Hz, 1 kHz, 2 kHz
    {
        const double f = 63.0 * std::pow (2.0, octave), t = bandT60 (ir.channels[0], f / 1.35, f * 1.35);
        INFO (f << " Hz: Eyring " << hard[(std::size_t) octave] << " s, T20 " << t << " s");
        CHECK (t == Catch::Approx (hard[(std::size_t) octave]).epsilon (0.10));
    }
    const auto a = analyseImpulseResponse (ir);
    INFO ("mixing time " << a.mixingTimeS << " s, L/R " << a.correlation);
    CHECK (a.mixingReached);
    CHECK ((a.mixingTimeS > 0.03 && a.mixingTimeS < 0.15)); // sqrt(V) = 44 ms
    CHECK (std::abs (a.correlation) < 0.25);
    // The shortest way over a surface is the floor bounce, 1.07 m (3.1 ms) longer than the direct sound.
    double before = 0.0, all = 0.0;
    for (std::size_t i = 0; i < ir.channels[0].size(); ++i)
    {
        const double e = (double) ir.channels[0][i] * ir.channels[0][i];
        all += e;
        if (i < (std::size_t) (0.0028 * kFs))
            before += e;
    }
    CHECK (before < 1.0e-5 * all);
    REQUIRE (generateDesignedRoomIr (room, kFs).channels == ir.channels); // the same samples on every run

    // Soft materials shorten the decay, the highs above all; a larger room of the same materials rings longer.
    room.floor = 5; // carpet
    const auto soft = designedDecayTimes (room);
    INFO ("hard 1k " << hard[4] << " s, carpet 1k " << soft[4] << " s, 4k " << soft[6] << " s");
    CHECK (soft[4] < hard[4]);
    CHECK (soft[6] < soft[2]);
    room.width *= 2.0;
    room.length *= 2.0;
    room.height *= 2.0;
    CHECK (designedDecayTimes (room)[4] > soft[4]);
    REQUIRE (generateIrSource (roomSource(), IrRecipe {}, kFs).channels == ir.channels);
}

TEST_CASE ("v0.5 decay match: decay and octaves of the decay EQ that ring like a response", "[ir][decay]")
{
    // Three decay rates: long lows, short highs; the noise bands meet at 250 Hz and 4 kHz.
    SyntheticIrSpec spec;
    spec.t60Low = 3.0;
    spec.t60Mid = 2.0;
    spec.t60High = 0.8;
    const auto a = analyseImpulseResponse (generateSyntheticIr (spec, kFs));
    const auto m = matchDecay (a);
    REQUIRE (m.valid());
    INFO ("decay " << m.decayS << " s; x" << m.scale[1] << " at 63 Hz, x" << m.scale[5] << " at 1 kHz, x" << m.scale[9] << " at 16 kHz");
    CHECK (m.decayS == Catch::Approx (2.0).epsilon (0.05));
    CHECK (m.scale[5] == Catch::Approx (1.0).epsilon (0.01));
    CHECK (m.scale[1] == Catch::Approx (1.5).epsilon (0.12));
    CHECK (m.scale[2] == Catch::Approx (1.5).epsilon (0.12));
    CHECK (m.scale[9] == Catch::Approx (0.4).epsilon (0.12));
    // Octaves out of reach take the neighbour's; a spread beyond the range of the EQ moves the decay.
    IrAnalysis wide;
    wide.valid = true;
    wide.lengthS = 10.0;
    wide.steepT60 = { 0, 0, 10, 8, 4, 2, 1, 1, 0.8, 0 };
    const auto w = matchDecay (wide);
    CHECK (w.decayS == Catch::Approx (2.53).epsilon (0.02)); // a quarter of 10 s: no more than it takes
    CHECK (w.scale[0] == w.scale[2]);
    CHECK (w.scale[9] == w.scale[8]);
    CHECK (w.scale[2] * w.decayS == Catch::Approx (10.0));
    CHECK_FALSE (matchDecay (IrAnalysis {}).valid());
}
