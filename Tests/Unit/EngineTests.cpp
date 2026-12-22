// ZUSTE engine and ZUEIM routing (docs/ARCHITECTURE.md, docs/ROUTING.md).
#include "DSP/Core/MathUtils.h"
#include "DSP/Core/Random.h"
#include "DSP/Engine/ZusteEngine.h"
#include "DSP/Routing/InteractionMatrix.h"
#include "Support/AllocationCounter.h"

#include <memory>

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <vector>

using namespace zygote::reverb;
using Catch::Matchers::WithinAbs;

namespace
{
constexpr double kFs = 48000.0;
constexpr int ER = (int) Node::EarlyReflections, LT = (int) Node::LateTail, DL = (int) Node::Delay,
              PP = (int) Node::PingPong, CH = (int) Node::Chorus, FL = (int) Node::Flanger, DF = (int) Node::Diffusion;

struct Stereo
{
    std::vector<float> l, r;
};

Stereo noiseBurst (double seconds, double burstSeconds, unsigned seed)
{
    Random rng (seed);
    const auto n = (std::size_t) (seconds * kFs);
    Stereo s { std::vector<float> (n, 0.0f), std::vector<float> (n, 0.0f) };
    for (std::size_t i = 0; i < (std::size_t) (burstSeconds * kFs) && i < n; ++i)
    {
        s.l[i] = (float) (0.3 * rng.nextBipolar());
        s.r[i] = (float) (0.3 * rng.nextBipolar());
    }
    return s;
}

Stereo render (const EngineSettings& settings, Stereo in, int blockSize, unsigned randomBlocks = 0)
{
    auto eOwner = std::make_unique<ZusteEngine>(); // (large: on the heap)
    auto& e = *eOwner;
    e.setSettings (settings);
    e.prepare (kFs, 4096);
    Random rng (randomBlocks);
    const int total = (int) in.l.size();
    for (int offset = 0; offset < total;)
    {
        const int len = std::min (total - offset, randomBlocks != 0 ? 1 + rng.nextInt (2000) : blockSize);
        e.setSettings (settings);
        e.process (in.l.data() + offset, in.r.data() + offset, len);
        offset += len;
    }
    return in;
}

EngineSettings everythingOn()
{
    EngineSettings s;
    s.routing = makeRoutingPreset (RoutingPreset::Experimental);
    s.routing.enabled.fill (true);
    s.routing.setSend (kInputSource, PP, 0.4);
    s.routing.setSend (PP, kWetOutput, 0.5);
    s.routing.setSend (DL, DF, 0.5);
    s.routing.setSend (DF, kWetOutput, 0.5);
    s.delay.timeLeftS = 0.21;
    s.delay.timeRightS = 0.27;
    s.chorus.voices = 4;
    return s;
}

double t30 (const std::vector<float>& l, const std::vector<float>& r, int start)
{
    std::vector<double> e (l.size() - (std::size_t) start);
    double acc = 0.0;
    for (std::size_t i = e.size(); i-- > 0;)
    {
        const double v = (double) l[i + (std::size_t) start] + r[i + (std::size_t) start];
        acc += v * v;
        e[i] = acc;
    }
    double sx = 0, sy = 0, sxx = 0, sxy = 0;
    int c = 0;
    for (std::size_t i = 0; i < e.size(); ++i)
    {
        const double db = 10.0 * std::log10 (std::max (e[i] / e[0], 1e-300));
        if (db <= -5.0 && db >= -35.0)
        {
            const double t = (double) i / kFs;
            sx += t; sy += db; sxx += t * t; sxy += t * db;
            ++c;
        }
    }
    return -60.0 / ((c * sxy - sx * sy) / (c * sxx - sx * sx));
}
} // namespace

//==================================================================================================
TEST_CASE ("Engine output does not depend on the host block size, even with feedback cycles", "[engine][realtime]")
{
    const auto settings = everythingOn();
    const auto in = noiseBurst (2.0, 0.3, 1u);
    const auto a = render (settings, in, 512);
    const auto b = render (settings, in, 1);
    const auto c = render (settings, in, 0, 99u);
    REQUIRE (a.l == b.l);
    REQUIRE (a.r == b.r);
    REQUIRE (a.l == c.l);
    REQUIRE (a.r == c.r);
}

TEST_CASE ("Classic serial routing: early reflections first, then a tail with the set decay", "[engine]")
{
    EngineSettings s;
    s.dryDb = -120.0;
    s.wetDb = 0.0;
    s.preDelayS = 0.0;
    s.late.decay = { 1.8, 1.8, 1.8, 250.0, 4000.0 };
    Stereo in { std::vector<float> ((std::size_t) (3.5 * kFs), 0.0f), std::vector<float> ((std::size_t) (3.5 * kFs), 0.0f) };
    in.l[0] = in.r[0] = 1.0f;
    const auto out = render (s, in, 256);
    // Nothing before the first reflection; energy afterwards; tail T30 close to 1.8 s.
    REQUIRE (std::abs (out.l[0]) < 1.0e-6f);
    double early = 0.0;
    for (int i = 0; i < (int) (0.05 * kFs); ++i)
        early += (double) out.l[(std::size_t) i] * out.l[(std::size_t) i];
    REQUIRE (early > 1.0e-4);
    REQUIRE_THAT (t30 (out.l, out.r, (int) (0.1 * kFs)), WithinAbs (1.8, 0.15));
}

TEST_CASE ("Dry path is exact when the wet bus is off", "[engine]")
{
    EngineSettings s = everythingOn();
    s.wetDb = -120.0;
    s.dryDb = 0.0;
    const auto in = noiseBurst (0.5, 0.5, 3u);
    const auto out = render (s, in, 128);
    for (std::size_t i = 0; i < in.l.size(); ++i)
    {
        REQUIRE (out.l[i] == in.l[i]);
        REQUIRE (out.r[i] == in.r[i]);
    }
}

TEST_CASE ("Stability analysis classifies the routing graph", "[routing][stability]")
{
    std::array<double, kNumNodes> gamma {};
    gamma.fill (1.0);

    auto serial = makeRoutingPreset (RoutingPreset::ClassicSerial);
    REQUIRE (analyseStability (serial, gamma).status == StabilityReport::Status::Acyclic);

    RoutingMatrix loop;
    loop.enabled[(std::size_t) DL] = loop.enabled[(std::size_t) LT] = true;
    loop.setSend (DL, LT, 0.5);
    loop.setSend (LT, DL, 0.5);
    gamma[(std::size_t) DL] = 2.0;   // e.g. feedback 0.5
    gamma[(std::size_t) LT] = 1.5;
    auto rep = analyseStability (loop, gamma);
    REQUIRE (rep.status == StabilityReport::Status::GuaranteedStable);
    // Two-node cycle: rho = sqrt(s1 g1 s2 g2) = sqrt(0.5 * 2 * 0.5 * 1.5) = 0.866.
    REQUIRE_THAT (rep.gainBound, WithinAbs (std::sqrt (0.75), 1.0e-6));
    REQUIRE (rep.inCycle[(std::size_t) DL]);
    REQUIRE (rep.inCycle[(std::size_t) LT]);
    REQUIRE_FALSE (rep.inCycle[(std::size_t) CH]);

    loop.setSend (LT, DL, 1.0);
    gamma[(std::size_t) LT] = 20.0;
    REQUIRE (analyseStability (loop, gamma).status == StabilityReport::Status::NotGuaranteed);

    // Disabling a node removes its edges from the analysis.
    loop.enabled[(std::size_t) DL] = false;
    REQUIRE (analyseStability (loop, gamma).status == StabilityReport::Status::Acyclic);

    // Three-node cycle a -> b -> c -> a with unit bounds: rho = cube root of the product of sends.
    RoutingMatrix tri;
    tri.enabled[(std::size_t) CH] = tri.enabled[(std::size_t) FL] = tri.enabled[(std::size_t) PP] = true;
    tri.setSend (CH, FL, 0.8);
    tri.setSend (FL, PP, 0.5);
    tri.setSend (PP, CH, 0.4);
    gamma.fill (1.0);
    REQUIRE_THAT (analyseStability (tri, gamma).gainBound, WithinAbs (std::cbrt (0.8 * 0.5 * 0.4), 1.0e-6));
}

TEST_CASE ("Cycle Guard bounds a deliberately unstable feedback graph and reports it", "[engine][stability]")
{
    EngineSettings s;
    s.routing = RoutingMatrix {};
    s.routing.enabled[(std::size_t) DL] = s.routing.enabled[(std::size_t) LT] = true;
    s.routing.setSend (kInputSource, DL, 1.0);
    s.routing.setSend (DL, LT, 1.0);
    s.routing.setSend (LT, DL, 1.0);
    s.routing.setSend (LT, kWetOutput, 1.0);
    s.delay.feedback = 0.9;
    s.late.decay = { 12.0, 12.0, 12.0, 250.0, 4000.0 };
    s.lateLevelDb = 12.0; // a loud tail inside the loop: loop gain well above 1
    s.dryDb = -120.0;
    s.wetDb = 0.0;

    auto eOwner = std::make_unique<ZusteEngine>(); // (large: on the heap)

    auto& e = *eOwner;
    e.setSettings (s);
    e.prepare (kFs, 512);
    REQUIRE (e.getTelemetry().stability.status == StabilityReport::Status::NotGuaranteed);

    Random rng (6u);
    std::vector<float> l (512), r (512);
    double peak = 0.0, maxReduction = 0.0;
    for (int block = 0; block < (int) (20.0 * kFs / 512); ++block)
    {
        for (int i = 0; i < 512; ++i)
        {
            const bool burst = block < 20;
            l[(std::size_t) i] = burst ? (float) (0.5 * rng.nextBipolar()) : 0.0f;
            r[(std::size_t) i] = burst ? (float) (0.5 * rng.nextBipolar()) : 0.0f;
        }
        e.setSettings (s);
        e.process (l.data(), r.data(), 512);
        for (int i = 0; i < 512; ++i)
        {
            REQUIRE (std::isfinite (l[(std::size_t) i]));
            peak = std::max (peak, (double) std::abs (l[(std::size_t) i]));
        }
        maxReduction = std::max (maxReduction, (double) e.getTelemetry().guardReductionDb);
    }
    REQUIRE (maxReduction > 1.0);   // the guard engaged and said so
    REQUIRE (peak <= 3.99);         // output protection: never above +12 dBFS

    // The same graph with the guard off and small sends is analysed as stable and never engages.
    s.routing.setSend (DL, LT, 0.05);
    s.routing.setSend (LT, DL, 0.05);
    s.lateLevelDb = 0.0;
    s.late.decay = { 2.0, 2.0, 2.0, 250.0, 4000.0 };
    s.cycleGuard = false;
    e.setSettings (s);
    std::fill (l.begin(), l.end(), 0.0f);
    std::fill (r.begin(), r.end(), 0.0f);
    for (int block = 0; block < 40; ++block) // (the network takes up to 0.2 s to its new decay times, the report follows)
    {
        e.setSettings (s);
        e.process (l.data(), r.data(), 512);
    }
    REQUIRE (e.getTelemetry().stability.status == StabilityReport::Status::GuaranteedStable);
}

TEST_CASE ("Switching nodes and routes while running is click-free", "[engine][smoothing]")
{
    EngineSettings s = everythingOn();
    s.dryDb = -120.0;
    s.wetDb = 0.0;
    auto eOwner = std::make_unique<ZusteEngine>(); // (large: on the heap)
    auto& e = *eOwner;
    e.setSettings (s);
    e.prepare (kFs, 256);
    std::vector<float> l (256), r (256);
    double prev = 0.0, worst = 0.0;
    int n = 0;
    for (int block = 0; block < 400; ++block)
    {
        if (block == 100)
            s.routing.enabled[(std::size_t) CH] = false;
        if (block == 200)
            s.routing.setSend (kInputSource, DL, 0.0);
        if (block == 300)
            s.routing = makeRoutingPreset (RoutingPreset::ParallelSpace);
        for (int i = 0; i < 256; ++i, ++n)
            l[(std::size_t) i] = r[(std::size_t) i] = (float) (0.25 * std::sin (kTwoPi * 180.0 * n / kFs));
        e.setSettings (s);
        e.process (l.data(), r.data(), 256);
        for (int i = 0; i < 256; ++i)
        {
            if (block > 20)
                worst = std::max (worst, std::abs ((double) l[(std::size_t) i] - prev));
            prev = l[(std::size_t) i];
        }
    }
    REQUIRE (worst < 0.25);
}

TEST_CASE ("Engine processing and settings updates do not allocate", "[engine][realtime]")
{
    EngineSettings s = everythingOn();
    auto eOwner = std::make_unique<ZusteEngine>(); // (large: on the heap)
    auto& e = *eOwner;
    e.setSettings (s);
    e.prepare (kFs, 480);
    std::vector<float> l (480, 0.1f), r (480, -0.1f);
    zygote::test::ScopedAllocationCounter counter;
    for (int block = 0; block < 200; ++block)
    {
        s.late.decay.t60Mid = 1.0 + 0.01 * block;   // forces decay-filter updates
        s.early.room.lx = 6.0 + 0.02 * block;       // forces image-source recomputation
        e.setSettings (s);
        e.process (l.data(), r.data(), 480);
    }
    REQUIRE (counter.allocations() == 0);
}

//==================================================================================================
#include "DSP/Engine/AlgorithmModels.h"

TEST_CASE ("Algorithm models respect Schroeder's modal-density rule and Lindau's mixing time", "[engine][models]")
{
    for (int a = 0; a < kNumAlgorithms; ++a)
        for (double size : { 0.0, 0.5, 1.0 })
            for (double decay : { 0.4, 2.0, 8.0 })
            {
                SpaceControls c;
                c.algorithm = (Algorithm) a;
                c.size = size;
                c.decayS = decay;
                c.quality = 1;
                const auto m = buildSpaceModel (c, kFs);
                REQUIRE (m.late.lines >= 16);
                REQUIRE (m.late.maxDelayMs > m.late.minDelayMs);
                REQUIRE (m.late.maxDelayMs <= 300.0);
                // Mixing time formula and the derived early window.
                REQUIRE_THAT (m.mixingTimeS, WithinAbs ((0.58 * std::sqrt (m.roomVolume) + 21.2) * 1.0e-3, 1.0e-12));
                REQUIRE (m.early.room.maxTimeSeconds >= 0.030);
                REQUIRE (m.early.room.maxTimeSeconds <= 0.150);
                // Source and listener inside the room.
                const auto& r = m.early.room;
                REQUIRE (r.sx > 0.0); REQUIRE (r.sx < r.lx);
                REQUIRE (r.sy > 0.0); REQUIRE (r.sy < r.ly);
                REQUIRE (r.sz > 0.0); REQUIRE (r.sz < r.lz);
                if (decay <= 2.0)
                    REQUIRE (m.modalDensityOk);
            }
}

TEST_CASE ("Every algorithm model renders a stable tail with the requested decay", "[engine][models]")
{
    for (int a = 0; a < kNumAlgorithms; ++a)
    {
        SpaceControls c;
        c.algorithm = (Algorithm) a;
        c.size = 0.5;
        c.decayS = 1.5;
        c.lowDecayRatio = c.highDecayRatio = 1.0;
        const auto m = buildSpaceModel (c, kFs);
        EngineSettings s;
        s.late = m.late;
        s.early = m.early;
        s.lateOffsetS = m.lateOffsetS;
        s.earlyLevelDb = m.earlyOffsetDb;
        s.preDelayS = 0.0;
        s.dryDb = -120.0;
        s.wetDb = 0.0;
        Stereo in { std::vector<float> ((std::size_t) (3.0 * kFs), 0.0f), std::vector<float> ((std::size_t) (3.0 * kFs), 0.0f) };
        in.l[0] = in.r[0] = 1.0f;
        const auto out = render (s, in, 512);
        REQUIRE_THAT (t30 (out.l, out.r, (int) (0.15 * kFs)), WithinAbs (1.5, 0.15));
    }
}

TEST_CASE ("Convolution node inside the graph: exact wet path, gain bound, block-size invariance", "[engine][convolution]")
{
    constexpr int CV = (int) Node::Convolution;
    IrData ir;
    ir.sampleRate = kFs;
    Random rng (91u);
    ir.channels.assign (2, std::vector<float> (9000));
    for (auto& c : ir.channels)
        for (std::size_t i = 0; i < c.size(); ++i)
            c[i] = (float) (0.5 * rng.nextBipolar() * std::exp (-5.0 * (double) i / (double) c.size()));
    ConvolutionBuildSpec spec;
    spec.processing.trimOnset = false;
    spec.processing.fadeOutMs = 0.0;
    spec.processing.normalize = false;
    auto prepared = prepareConvolution (ir, spec, kFs);

    EngineSettings s;
    s.routing = makeRoutingPreset (RoutingPreset::ConvolutionSpace);
    s.dryDb = -120.0;
    s.wetDb = 0.0;
    auto eOwner = std::make_unique<ZusteEngine>(); // (large: on the heap)
    auto& e = *eOwner;
    e.setSettings (s);
    e.prepare (kFs, 512);
    e.setConvolution (prepared.get());
    REQUIRE (e.getConvolution() == prepared.get());
    REQUIRE (e.isConvolutionInUse (prepared.get()));
    REQUIRE_THAT (e.getTelemetry().nodeGainBounds[(std::size_t) CV], WithinAbs (prepared->kernelGainBound, 1.0e-9));
    REQUIRE (e.getTelemetry().stability.status == StabilityReport::Status::Acyclic);

    std::vector<float> l (12000, 0.0f), r (12000, 0.0f);
    l[0] = r[0] = 0.25f;
    for (int offset = 0; offset < 12000; offset += 512)
        e.process (l.data() + offset, r.data() + offset, std::min (512, 12000 - offset));
    double worst = 0.0;
    for (int i = 0; i < 12000; ++i)
    {
        const double refL = i < 9000 ? 0.25 * ir.channels[0][(std::size_t) i] : 0.0;
        const double refR = i < 9000 ? 0.25 * ir.channels[1][(std::size_t) i] : 0.0;
        worst = std::max ({ worst, std::abs (l[(std::size_t) i] - refL), std::abs (r[(std::size_t) i] - refR) });
    }
    REQUIRE (worst < 1.0e-5);

    // A feedback loop through the convolution node is analysed with its estimated H-inf bound.
    EngineSettings loop = s;
    loop.routing.enabled[(std::size_t) DL] = true;
    loop.routing.setSend (CV, DL, 0.5);
    loop.delay.feedback = 0.0;
    const double gammaDelay = 1.0; // (1 + taps) / (1 - feedback) with no taps, no feedback
    const double small = 0.5 / (prepared->kernelGainBound * 0.5 * gammaDelay); // rho = sqrt(0.5) ~ 0.71
    loop.routing.setSend (DL, CV, small);
    e.setSettings (loop);
    REQUIRE (e.getTelemetry().stability.status == StabilityReport::Status::GuaranteedStable);
    REQUIRE_THAT (e.getTelemetry().stability.gainBound, WithinAbs (std::sqrt (0.5 * small * prepared->kernelGainBound * gammaDelay * 1.0), 1.0e-3));
    loop.routing.setSend (DL, CV, std::min (1.0, 4.0 * small)); // rho = sqrt(2) when not clamped
    e.setSettings (loop);
    REQUIRE (e.getTelemetry().stability.status == StabilityReport::Status::NotGuaranteed);

    // Block-size invariance with the convolution node in a feedback loop.
    loop.routing.setSend (DL, CV, small);
    loop.delay.timeLeftS = loop.delay.timeRightS = 0.05;
    auto aOwner = std::make_unique<ZusteEngine>(), bOwner = std::make_unique<ZusteEngine>(); // (large: on the heap)
    auto& a = *aOwner;
    auto& b = *bOwner;
    for (ZusteEngine* x : { &a, &b })
    {
        x->setSettings (loop);
        x->prepare (kFs, 4096);
        x->setConvolution (prepared.get());
    }
    auto inA = noiseBurst (0.6, 0.05, 92u), inB = inA;
    for (int offset = 0, k = 0; offset < (int) inA.l.size(); ++k)
    {
        const int len = std::min ((int) inA.l.size() - offset, 1 + (k * 7919) % 1500);
        a.setSettings (loop);
        a.process (inA.l.data() + offset, inA.r.data() + offset, len);
        offset += len;
    }
    for (int offset = 0; offset < (int) inB.l.size(); offset += 256)
    {
        b.setSettings (loop);
        b.process (inB.l.data() + offset, inB.r.data() + offset, std::min (256, (int) inB.l.size() - offset));
    }
    for (std::size_t i = 0; i < inA.l.size(); ++i)
        REQUIRE (inA.l[i] == inB.l[i]);
}
