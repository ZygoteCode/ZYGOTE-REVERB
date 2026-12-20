// Spectral tail analysis (docs/SMART.md section 6): finds persistent resonances, ignores plain decaying noise.
#include "DSP/Analysis/TailAnalysis.h"
#include "DSP/Core/MathUtils.h"
#include "DSP/Core/Random.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <vector>

using namespace zygote::reverb;

namespace
{
constexpr double kFs = 48000.0;

/** Impulse, then white noise decaying with t60, plus an optional decaying sinusoid. */
std::vector<float> tail (double seconds, double t60, std::uint64_t seed, double sineHz = 0.0, double sineT60 = 1.0, double sineAmp = 0.0)
{
    Random rng (seed);
    const int n = (int) (seconds * kFs);
    std::vector<float> x ((std::size_t) n);
    for (int i = 0; i < n; ++i)
    {
        const double t = i / kFs;
        const double noise = 0.3 * rng.nextBipolar() * std::pow (10.0, -3.0 * t / t60);
        const double sine = sineAmp * std::sin (kTwoPi * sineHz * t) * std::pow (10.0, -3.0 * t / sineT60);
        x[(std::size_t) i] = (float) (noise + sine);
    }
    x[0] = 1.0f;
    return x;
}
} // namespace

TEST_CASE ("Tail analysis finds a resonance hidden at first in a faster-decaying tail", "[analysis]")
{
    // Sine 25 dB below the noise per bin at the start (amplitude 5 % of the noise RMS), decaying in
    // 4 s while the noise decays in 1.5 s: it surfaces after a few hundred milliseconds.
    const double noiseRms = 0.3 / std::sqrt (3.0);
    const auto x = tail (3.0, 1.5, 21u, 1234.0, 4.0, 0.05 * noiseRms);
    const auto a = analyseTail ({ x }, kFs);
    REQUIRE_FALSE (a.tooShort);
    REQUIRE_FALSE (a.resonances.empty());
    const auto& r = a.resonances[0];
    INFO ("f " << r.freqHz << " Hz, width " << r.widthHz << " Hz, intensity " << r.intensityDb << " dB, T60 " << r.t60s << " s vs "
               << r.neighbourT60s << " s, persistence " << r.persistence << ", confidence " << r.confidence);
    CHECK (std::abs (r.freqHz - 1234.0) < 3.0);
    CHECK (r.t60s > 3.0);
    CHECK (r.t60s < 5.0);
    CHECK (r.neighbourT60s > 1.2);
    CHECK (r.neighbourT60s < 1.8);
    CHECK (r.persistence > 0.5);
    CHECK (r.confidence > 0.5);
    CHECK (r.widthHz < 60.0);
    CHECK (a.fromS > 0.07);
    CHECK (a.resonances.size() <= (std::size_t) TailAnalysis::kMaxResonances);
}

TEST_CASE ("Tail analysis reports nothing confident in plain decaying noise", "[analysis]")
{
    for (std::uint64_t seed : { 1u, 2u, 3u, 4u, 5u })
    {
        const auto a = analyseTail ({ tail (2.5, 1.2 + 0.2 * (double) seed, seed) }, kFs);
        REQUIRE_FALSE (a.tooShort);
        for (const auto& r : a.resonances)
        {
            INFO ("seed " << seed << ": " << r.freqHz << " Hz, intensity " << r.intensityDb << " dB, confidence " << r.confidence);
            CHECK (r.confidence < 0.3);
        }
    }
}

TEST_CASE ("Tail analysis sums channel energies and refuses tails that are too short", "[analysis]")
{
    const double noiseRms = 0.3 / std::sqrt (3.0);
    const auto x = tail (3.0, 1.5, 9u, 640.0, 4.0, 0.08 * noiseRms);
    auto inverted = x;
    for (auto& v : inverted)
        v = -v;
    const auto one = analyseTail ({ x }, kFs), two = analyseTail ({ x, inverted }, kFs);
    REQUIRE_FALSE (one.resonances.empty());
    REQUIRE (two.resonances.size() == one.resonances.size());
    CHECK (std::abs (two.resonances[0].freqHz - one.resonances[0].freqHz) < 1.0e-6);
    CHECK (std::abs (two.resonances[0].intensityDb - one.resonances[0].intensityDb) < 1.0e-6);

    const auto shortTail = analyseTail ({ tail (0.15, 0.5, 3u) }, kFs);
    CHECK (shortTail.tooShort);
    CHECK (shortTail.resonances.empty());
    CHECK (analyseTail ({}, kFs).tooShort);
}

TEST_CASE ("Tail analysis works at every supported sample rate", "[analysis]")
{
    for (double fs : { 44100.0, 96000.0, 192000.0 })
    {
        Random rng (5u);
        const int n = (int) (2.5 * fs);
        std::vector<float> x ((std::size_t) n);
        for (int i = 0; i < n; ++i)
        {
            const double t = i / fs;
            x[(std::size_t) i] = (float) (0.3 * rng.nextBipolar() * std::pow (10.0, -3.0 * t / 1.2)
                                          + 0.02 * std::sin (kTwoPi * 2500.0 * t) * std::pow (10.0, -3.0 * t / 3.5));
        }
        x[0] = 1.0f;
        const auto a = analyseTail ({ x }, fs);
        INFO ("fs " << fs);
        REQUIRE_FALSE (a.resonances.empty());
        CHECK (std::abs (a.resonances[0].freqHz - 2500.0) < 2.0 * a.resolutionHz);
        CHECK (a.resolutionHz < 12.0);
    }
}
