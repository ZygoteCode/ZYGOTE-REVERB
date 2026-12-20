// Diffusion and early reflections (docs/FDN_THEORY.md section 5, ARCHITECTURE.md section 2.2).
#include "DSP/Core/MathUtils.h"
#include "DSP/Reverb/Diffusion/AllpassDiffuser.h"
#include "DSP/Reverb/EarlyReflections/EarlyReflections.h"
#include "DSP/Reverb/EarlyReflections/ImageSourceModel.h"
#include "Support/AllocationCounter.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <vector>

using namespace zygote::reverb;
using Catch::Matchers::WithinAbs;

namespace
{
constexpr double kFs = 48000.0;
}

TEST_CASE ("Allpass diffuser preserves energy and magnitude while adding echoes", "[diffusion]")
{
    AllpassDiffuser d;
    d.prepare (kFs, 0.05);
    const int delays[4] = { 142, 107, 379, 277 };
    d.setDelays (delays, 4);
    d.setCoefficient (0.7);

    // Impulse response energy of an allpass cascade is exactly 1 (Parseval with |H| = 1).
    double energy = 0.0;
    int nonzero = 0;
    for (int n = 0; n < (int) kFs; ++n)
    {
        const double y = d.process (n == 0 ? 1.0 : 0.0);
        energy += y * y;
        if (n < 4800 && std::abs (y) > 1.0e-4)
            ++nonzero;
    }
    REQUIRE_THAT (energy, WithinAbs (1.0, 1.0e-6));
    REQUIRE (nonzero > 100); // one impulse became a dense train within 100 ms

    // Steady-state sine gain is 0 dB at several frequencies.
    for (double hz : { 120.0, 1000.0, 7000.0 })
    {
        d.reset();
        double sumIn = 0.0, sumOut = 0.0;
        for (int n = 0; n < (int) (2 * kFs); ++n)
        {
            const double x = std::sin (kTwoPi * hz * n / kFs);
            const double y = d.process (x);
            if (n >= (int) kFs)
            {
                sumIn += x * x;
                sumOut += y * y;
            }
        }
        REQUIRE_THAT (10.0 * std::log10 (sumOut / sumIn), WithinAbs (0.0, 0.02));
    }
}

TEST_CASE ("Image-source model reproduces first-order reflection geometry", "[early]")
{
    RoomGeometry room;
    room.lx = room.ly = room.lz = 10.0;
    room.sx = 2.0; room.sy = 5.0; room.sz = 5.0;
    room.rx = 8.0; room.ry = 5.0; room.rz = 5.0;
    room.micSpacing = 0.0;
    room.reflectivity = 0.8;
    room.maxOrder = 1;
    room.maxTimeSeconds = 0.2;
    const auto p = computeImageSources (room);

    // Walls x = 0 and x = 10: images at x = -2 and x = 18, path 10 m (direct 6 m).
    // Walls y and z: path sqrt(36 + 100) m. Six first-order reflections in total.
    REQUIRE (p.numLeft == 6);
    const double tX = (10.0 - 6.0) / 343.0, tYZ = (std::sqrt (136.0) - 6.0) / 343.0;
    REQUIRE_THAT (p.left[0].delaySeconds, WithinAbs (tX, 1.0e-12));
    REQUIRE_THAT (p.left[1].delaySeconds, WithinAbs (tX, 1.0e-12));
    REQUIRE_THAT (p.left[0].gain, WithinAbs (0.8 * 6.0 / 10.0, 1.0e-12));
    for (int i = 2; i < 6; ++i)
    {
        REQUIRE_THAT (p.left[(std::size_t) i].delaySeconds, WithinAbs (tYZ, 1.0e-12));
        REQUIRE_THAT (p.left[(std::size_t) i].gain, WithinAbs (0.8 * 6.0 / std::sqrt (136.0), 1.0e-12));
    }
}

TEST_CASE ("Image-source model gives each receiver its own pattern and orders taps by delay", "[early]")
{
    RoomGeometry room; // defaults: 8 x 6 x 3 m, order 3, 30 cm spacing
    const auto p = computeImageSources (room);
    REQUIRE (p.numLeft > 20);
    REQUIRE (p.numRight > 20);
    bool differs = false;
    for (int i = 1; i < p.numLeft; ++i)
        REQUIRE (p.left[(std::size_t) i].delaySeconds >= p.left[(std::size_t) i - 1].delaySeconds);
    for (int i = 0; i < std::min (p.numLeft, p.numRight); ++i)
        differs = differs || std::abs (p.left[(std::size_t) i].delaySeconds - p.right[(std::size_t) i].delaySeconds) > 1.0e-6;
    REQUIRE (differs);
    for (int i = 0; i < p.numLeft; ++i)
    {
        REQUIRE (p.left[(std::size_t) i].gain > 0.0);
        REQUIRE (p.left[(std::size_t) i].gain < 1.0);
        REQUIRE (p.left[(std::size_t) i].delaySeconds <= room.maxTimeSeconds);
    }
}

TEST_CASE ("Early reflections place taps at the computed times and crossfade pattern changes", "[early]")
{
    RoomGeometry room;
    room.maxOrder = 1;
    room.micSpacing = 0.0;
    const auto pattern = computeImageSources (room);
    EarlyReflections er;
    er.prepare (kFs, 0.12);
    er.setDampingHz (0.49 * kFs); // nearly transparent group filters
    er.setPattern (pattern);
    er.reset();                   // start with the pattern in place (no fade)

    std::vector<double> l ((std::size_t) (0.12 * kFs));
    for (std::size_t n = 0; n < l.size(); ++n)
    {
        double r = 0.0;
        er.process (n == 0 ? 2.0 : 0.0, 0.0, l[n], r); // mono sum of (2, 0) is 1
    }
    const int first = (int) std::lround (pattern.left[0].delaySeconds * kFs);
    REQUIRE (std::abs (l[(std::size_t) first]) > 0.5 * pattern.left[0].gain);
    for (int n = 0; n < first - 2; ++n)
        REQUIRE (std::abs (l[(std::size_t) n]) < 1.0e-9);

    // Geometry automation: a continuous sine through two pattern changes shows no jump larger
    // than the sine's own slope allows.
    er.reset();
    RoomGeometry bigger = room;
    bigger.lx *= 1.6;
    bigger.ly *= 1.4;
    double prev = 0.0, worst = 0.0;
    for (int n = 0; n < (int) kFs; ++n)
    {
        if (n == 12000)
            er.setPattern (computeImageSources (bigger));
        if (n == 12500)
            er.setPattern (pattern); // queued while the first fade runs
        double y = 0.0, r = 0.0;
        er.process (std::sin (kTwoPi * 220.0 * n / kFs), 0.0, y, r);
        if (n > 6000)
            worst = std::max (worst, std::abs (y - prev));
        prev = y;
    }
    REQUIRE (worst < 0.2);
}

TEST_CASE ("Early reflections and diffusion do not allocate while processing", "[early][realtime]")
{
    EarlyReflections er;
    er.prepare (kFs, 0.12);
    const auto pattern = computeImageSources (RoomGeometry {});
    AllpassDiffuser d;
    d.prepare (kFs, 0.05);
    const int delays[3] = { 101, 211, 317 };
    d.setDelays (delays, 3);
    d.setCoefficient (0.6);

    zygote::test::ScopedAllocationCounter counter;
    er.setPattern (pattern);
    double l = 0.0, r = 0.0;
    for (int n = 0; n < 48000; ++n)
    {
        er.process (n == 0 ? 1.0 : 0.0, 0.0, l, r);
        (void) d.process (l);
    }
    REQUIRE (counter.allocations() == 0);
}
