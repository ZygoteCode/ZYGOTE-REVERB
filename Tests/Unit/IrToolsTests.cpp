// IR preparation, analysis and synthetic IRs (docs/CONVOLUTION_ENGINE.md sections 4-6).
#include "DSP/Convolution/IrTools.h"
#include "DSP/Convolution/SyntheticIr.h"
#include "DSP/Core/MathUtils.h"
#include "DSP/Core/Random.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <cmath>

using namespace zygote::reverb;
using Catch::Matchers::WithinAbs;

namespace
{
double energy (const std::vector<float>& x, std::size_t from, std::size_t to)
{
    double e = 0.0;
    for (std::size_t i = from; i < std::min (to, x.size()); ++i)
        e += (double) x[i] * x[i];
    return e;
}

IrData exponentialNoise (double t60, double seconds, double fs, unsigned seed)
{
    Random rng (seed);
    IrData ir;
    ir.sampleRate = fs;
    ir.channels.resize (2);
    const auto n = (std::size_t) (seconds * fs);
    for (auto& c : ir.channels)
    {
        c.resize (n);
        for (std::size_t i = 0; i < n; ++i)
            c[i] = (float) (rng.nextGaussian() * std::pow (10.0, -3.0 * (double) i / (fs * t60)));
    }
    return ir;
}
} // namespace

TEST_CASE ("Offline resampling preserves band-limited signals and rejects aliases", "[ir]")
{
    const double from = 44100.0, to = 48000.0;
    std::vector<float> x (44100);
    for (std::size_t i = 0; i < x.size(); ++i)
        x[i] = (float) std::sin (kTwoPi * 1000.0 * (double) i / from);
    const auto y = resampleOffline (x, from, to);
    REQUIRE (y.size() == 48000);
    double worst = 0.0;
    for (std::size_t n = 2000; n < y.size() - 2000; ++n)
        worst = std::max (worst, std::abs ((double) y[n] - std::sin (kTwoPi * 1000.0 * (double) n / to)));
    REQUIRE (worst < 1.0e-3);

    // 30 kHz at 96 kHz lies above the 24 kHz Nyquist of 48 kHz: it must be removed.
    std::vector<float> hi (96000);
    for (std::size_t i = 0; i < hi.size(); ++i)
        hi[i] = (float) std::sin (kTwoPi * 30000.0 * (double) i / 96000.0);
    const auto down = resampleOffline (hi, 96000.0, 48000.0);
    const double rms = std::sqrt (energy (down, 2000, down.size() - 2000) / (double) (down.size() - 4000));
    REQUIRE (20.0 * std::log10 (rms) < -60.0);
}

TEST_CASE ("IR processing trims, shortens, fades, reverses and normalises", "[ir]")
{
    IrData ir;
    ir.sampleRate = 48000.0;
    ir.channels = { std::vector<float> (48000, 0.0f), std::vector<float> (48000, 0.0f) };
    for (int i = 4800; i < 48000; ++i) // onset at 100 ms
    {
        ir.channels[0][(std::size_t) i] = (float) std::exp (-(i - 4800) / 6000.0);
        ir.channels[1][(std::size_t) i] = 0.5f * (float) std::exp (-(i - 4800) / 6000.0);
    }
    IrProcessOptions o;
    o.targetRate = 48000.0;
    o.lengthFraction = 0.5;
    const auto p = processImpulseResponse (ir, o);
    // Onset kept 1 ms (48 samples) before the first sample within 40 dB of the peak.
    REQUIRE (p.channels.size() == 2);
    REQUIRE (std::abs (p.channels[0][47]) < 1.0e-6f);
    REQUIRE (p.channels[0][48] > 0.0f);
    REQUIRE ((int) p.channels[0].size() == (48000 - 4800 + 48 + 1) / 2);
    REQUIRE (std::abs (p.channels[0].back()) < 1.0e-6f); // faded
    REQUIRE_THAT (energy (p.channels[0], 0, p.channels[0].size()), WithinAbs (1.0, 1.0e-6)); // loudest channel at unit energy
    REQUIRE_THAT (energy (p.channels[1], 0, p.channels[1].size()), WithinAbs (0.25, 1.0e-6));

    o.reverse = true;
    const auto r = processImpulseResponse (ir, o);
    REQUIRE (energy (r.channels[0], r.channels[0].size() - 2000, r.channels[0].size()) > energy (r.channels[0], 0, 2000));
}

TEST_CASE ("IR analysis measures decay times and the mixing time", "[ir]")
{
    const auto ir = exponentialNoise (1.5, 2.5, 48000.0, 5u);
    const auto a = analyseImpulseResponse (ir);
    REQUIRE (a.valid);
    REQUIRE_THAT (a.t30, WithinAbs (1.5, 0.06));
    REQUIRE_THAT (a.t30Mid, WithinAbs (1.5, 0.08));
    REQUIRE (a.mixingReached);
    REQUIRE (a.mixingTimeS < 0.05);            // Gaussian noise is fully mixed from the start
    REQUIRE (std::abs (a.correlation) < 0.05);  // independent channels
}

TEST_CASE ("Synthetic IRs: band decays, shapes, width and determinism", "[ir][synthetic]")
{
    const double fs = 48000.0;
    SyntheticIrSpec s;
    s.t60Low = 3.0;
    s.t60Mid = 2.0;
    s.t60High = 1.0;
    s.width = 1.0;
    const auto ir = generateSyntheticIr (s, fs);
    const auto a = analyseImpulseResponse (ir);
    REQUIRE_THAT (a.t30Low, WithinAbs (3.0, 0.3));
    REQUIRE_THAT (a.t30Mid, WithinAbs (2.0, 0.2));
    REQUIRE_THAT (a.t30High, WithinAbs (1.0, 0.1));
    REQUIRE (std::abs (a.correlation) < 0.1);
    REQUIRE (ir.channels == generateSyntheticIr (s, fs).channels); // bit-identical regeneration

    SyntheticIrSpec g = s;
    g.shape = SyntheticShape::Gated;
    g.gateS = 0.3;
    g.t60Low = g.t60Mid = g.t60High = 4.0; // inside the gate only a slow decay: -2.9 dB between the windows below
    const auto gated = generateSyntheticIr (g, fs);
    const auto& gl = gated.channels[0];
    const double before = energy (gl, (std::size_t) (0.20 * fs), (std::size_t) (0.29 * fs));
    const double early = energy (gl, (std::size_t) (0.01 * fs), (std::size_t) (0.10 * fs));
    REQUIRE (gl.size() <= (std::size_t) (0.36 * fs));
    REQUIRE (before > 0.4 * early);             // the gate envelope adds no attenuation before the gate time
    REQUIRE (energy (gl, (std::size_t) (0.33 * fs), gl.size()) < 1.0e-6);

    SyntheticIrSpec rv = s;
    rv.shape = SyntheticShape::Reverse;
    const auto rev = generateSyntheticIr (rv, fs);
    const auto& rl = rev.channels[0];
    REQUIRE (energy (rl, rl.size() * 9 / 10, rl.size()) > 100.0 * energy (rl, 0, rl.size() / 10));

    SyntheticIrSpec ts = s;
    ts.trueStereo = true;
    REQUIRE (generateSyntheticIr (ts, fs).channels.size() == 4);

    for (const auto& b : builtInSyntheticIrs())
    {
        const auto x = generateSyntheticIr (b, fs);
        INFO (b.name);
        REQUIRE (x.length() > 0);
        double loudest = 0.0;
        for (const auto& c : x.channels)
        {
            REQUIRE (std::all_of (c.begin(), c.end(), [] (float v) { return std::isfinite (v); }));
            loudest = std::max (loudest, energy (c, 0, c.size()));
        }
        REQUIRE_THAT (loudest, WithinAbs (1.0, 1.0e-4)); // unit energy on the loudest channel
    }
}
