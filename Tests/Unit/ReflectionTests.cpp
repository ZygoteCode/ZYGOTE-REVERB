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

TEST_CASE ("v0.5 receivers: directional patterns weigh reflections by direction, at the omni early level", "[early]")
{
    RoomGeometry room;
    room.balance = false;
    room.sx = room.rx; // source straight ahead of the listener (+y), the front and back walls at different distances
    room.sy = 5.0;
    const auto omni = computeImageSources (room);
    auto energy = [] (const ReflectionPattern& p) {
        double e = 0.0;
        for (int i = 0; i < p.numLeft; ++i)
            e += p.left[(std::size_t) i].gain * p.left[(std::size_t) i].gain + p.left[(std::size_t) i].diffuse * p.left[(std::size_t) i].diffuse;
        for (int i = 0; i < p.numRight; ++i)
            e += p.right[(std::size_t) i].gain * p.right[(std::size_t) i].gain + p.right[(std::size_t) i].diffuse * p.right[(std::size_t) i].diffuse;
        return e;
    };
    // The image behind the listener (mirror of the source in the wall y = 0) and the one in front
    // (wall y = ly), first order, left receiver: their arrival times from the geometry.
    const double half = 0.5 * room.micSpacing, mx = room.rx - half;
    auto delayOf = [&] (double ix, double iy, double iz) {
        const double d = std::sqrt ((ix - mx) * (ix - mx) + (iy - room.ry) * (iy - room.ry) + (iz - room.rz) * (iz - room.rz));
        const double direct = std::sqrt ((room.sx - room.rx) * (room.sx - room.rx) + (room.sy - room.ry) * (room.sy - room.ry)
                                         + (room.sz - room.rz) * (room.sz - room.rz));
        return (d - direct) / room.speedOfSound;
    };
    auto gainAt = [] (const ReflectionPattern& p, double t) {
        for (int i = 0; i < p.numLeft; ++i)
            if (std::abs (p.left[(std::size_t) i].delaySeconds - t) < 1.0e-9)
                return p.left[(std::size_t) i].gain;
        return 0.0;
    };
    const double tBack = delayOf (room.sx, -room.sy, room.sz), tFront = delayOf (room.sx, 2.0 * room.ly - room.sy, room.sz);
    REQUIRE (gainAt (omni, tBack) > 0.0);
    REQUIRE (gainAt (omni, tFront) > 0.0);

    room.micPattern = 0.5; // cardioids aimed at the source
    room.micAngleRad = 0.0;
    const auto cardioid = computeImageSources (room);
    REQUIRE_THAT (energy (cardioid), WithinAbs (energy (omni), 1.0e-9 * energy (omni))); // same early level
    // Front against back: the cardioid favours the front image by its pickup ratio.
    const double omniRatio = gainAt (omni, tFront) / gainAt (omni, tBack), cardRatio = gainAt (cardioid, tFront) / gainAt (cardioid, tBack);
    REQUIRE (cardRatio > 4.0 * omniRatio);

    room.micPattern = 0.0; // figure-8: the rear lobe has the opposite polarity
    const auto eight = computeImageSources (room);
    REQUIRE (gainAt (eight, tFront) > 0.0);
    REQUIRE (gainAt (eight, tBack) < 0.0);
}

TEST_CASE ("v0.5 diffusing walls: each reflection keeps its energy, split into specular and scattered", "[early]")
{
    RoomGeometry room;
    room.balance = false;
    const auto plain = computeImageSources (room);
    room.scattering = 0.4;
    const auto scattered = computeImageSources (room);
    REQUIRE (scattered.numLeft == plain.numLeft);
    for (int i = 0; i < plain.numLeft; ++i)
    {
        const auto& a = plain.left[(std::size_t) i];
        const auto& b = scattered.left[(std::size_t) i];
        REQUIRE_THAT (b.delaySeconds, WithinAbs (a.delaySeconds, 1.0e-12));
        REQUIRE_THAT (b.gain * b.gain + b.diffuse * b.diffuse, WithinAbs (a.gain * a.gain, 1.0e-12));
        REQUIRE_THAT (b.gain * b.gain, WithinAbs (a.gain * a.gain * std::pow (0.6, b.order), 1.0e-12)); // (1 - s)^order specular
    }

    // In the engine: about the same early energy, much denser in time.
    auto render = [] (const RoomGeometry& r, double& energy, int& dense) {
        EarlyReflections er;
        er.prepare (kFs, 0.15);
        er.setDampingHz (20000.0);
        er.setPattern (computeImageSources (r));
        er.reset();
        energy = 0.0;
        dense = 0;
        std::vector<double> out;
        for (int n = 0; n < (int) (0.3 * kFs); n += EarlyReflections::kMaxBlock)
        {
            double inL[EarlyReflections::kMaxBlock] {}, inR[EarlyReflections::kMaxBlock] {}, l[EarlyReflections::kMaxBlock], rr[EarlyReflections::kMaxBlock];
            if (n == 0)
                inL[0] = inR[0] = 1.0;
            er.process (inL, inR, l, rr, EarlyReflections::kMaxBlock);
            for (int i = 0; i < EarlyReflections::kMaxBlock; ++i)
            {
                energy += l[i] * l[i] + rr[i] * rr[i];
                out.push_back (std::abs (l[i]));
            }
        }
        double peak = 0.0;
        for (double v : out)
            peak = std::max (peak, v);
        for (int i = (int) (0.005 * kFs); i < (int) (0.06 * kFs); ++i)
            dense += out[(std::size_t) i] > 0.01 * peak ? 1 : 0;
    };
    RoomGeometry r;
    double e0 = 0.0, e1 = 0.0;
    int d0 = 0, d1 = 0;
    render (r, e0, d0);
    r.scattering = 0.6;
    render (r, e1, d1);
    REQUIRE_THAT (10.0 * std::log10 (e1 / e0), WithinAbs (0.0, 0.3));
    REQUIRE (d1 > 10 * d0);
}
