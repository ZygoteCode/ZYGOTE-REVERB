// CONV node: convolution and hybrid modes, tail matching, gain bound, lifetime, real-time safety
// (docs/CONVOLUTION_ENGINE.md sections 7-8).
#include "DSP/Convolution/ConvolutionNode.h"
#include "DSP/Convolution/SyntheticIr.h"
#include "DSP/Core/MathUtils.h"
#include "DSP/Core/Random.h"
#include "Support/AllocationCounter.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <complex>

using namespace zygote::reverb;
using Catch::Matchers::WithinAbs;

namespace
{
constexpr double kFs = 48000.0;

IrData noiseIr (int n, unsigned seed, int channels = 2)
{
    Random rng (seed);
    IrData ir;
    ir.sampleRate = kFs;
    ir.channels.resize ((std::size_t) channels);
    for (auto& c : ir.channels)
    {
        c.resize ((std::size_t) n);
        for (int i = 0; i < n; ++i)
            c[(std::size_t) i] = (float) (rng.nextBipolar() * std::exp (-4.0 * i / n));
    }
    return ir;
}

ConvolutionBuildSpec plainSpec()
{
    ConvolutionBuildSpec s;
    s.processing.trimOnset = false;
    s.processing.fadeOutMs = 0.0;
    s.processing.normalize = false;
    return s;
}

std::vector<std::vector<float>> impulseResponse (ConvolutionNode& node, int n)
{
    std::vector<std::vector<float>> y (2, std::vector<float> ((std::size_t) n));
    for (int i = 0; i < n; ++i)
    {
        double l = 0.0, r = 0.0;
        node.process (i == 0 ? 1.0 : 0.0, i == 0 ? 1.0 : 0.0, l, r);
        y[0][(std::size_t) i] = (float) l;
        y[1][(std::size_t) i] = (float) r;
    }
    return y;
}

double energyFrom (const std::vector<float>& x, std::size_t from)
{
    double e = 0.0;
    for (std::size_t i = from; i < x.size(); ++i)
        e += (double) x[i] * x[i];
    return e;
}
} // namespace

TEST_CASE ("CONV node in convolution mode is the IR, sample-aligned, after its pre-delay", "[convnode]")
{
    const auto ir = noiseIr (6000, 1u);
    auto p = prepareConvolution (ir, plainSpec(), kFs);
    REQUIRE (p != nullptr);
    ConvolutionNode node;
    node.prepare (kFs);
    ConvolutionSettings s;
    s.preDelayS = 0.010; // 480 samples
    node.setSettings (s);
    node.reset();
    node.setPrepared (p.get());
    const auto y = impulseResponse (node, 7000);
    double worst = 0.0;
    for (int i = 0; i < 7000; ++i)
    {
        const double refL = (i >= 480 && i - 480 < 6000) ? ir.channels[0][(std::size_t) (i - 480)] : 0.0;
        const double refR = (i >= 480 && i - 480 < 6000) ? ir.channels[1][(std::size_t) (i - 480)] : 0.0;
        worst = std::max ({ worst, std::abs (y[0][(std::size_t) i] - refL), std::abs (y[1][(std::size_t) i] - refR) });
    }
    REQUIRE (worst < 1.0e-5);
    REQUIRE (node.isInUse (p.get()));
}

TEST_CASE ("CONV node: what is set before the first sample does not fade in", "[convnode][review6]")
{
    auto render = [] (bool before) {
        auto p = prepareConvolution (noiseIr (3000, 2u), plainSpec(), kFs);
        ConvolutionNode node;
        node.prepare (kFs);
        ConvolutionSettings s;
        s.preDelayS = 0.010;
        s.levelDb = -12.0;
        s.width = 0.2;
        s.highCutHz = 3000.0;
        if (before)
            node.setSettings (s);
        node.reset();
        node.setPrepared (p.get());
        node.setSettings (s);
        return impulseResponse (node, 6000);
    };
    CHECK (render (false) == render (true));
}

TEST_CASE ("Kernel gain bound is an upper bound of the largest gain over frequency", "[convnode]")
{
    // Single tap: |H| = 1 everywhere; two taps: max |H| = 2 at DC.
    REQUIRE_THAT (estimateKernelGainBound ({ { 1.0f }, { 1.0f } }, TrueStereoOrder::LL_LR_RL_RR, 1 << 21), WithinAbs (dbToAmplitude (1.0), 1.0e-4));
    REQUIRE_THAT (estimateKernelGainBound ({ { 1.0f, 1.0f } }, TrueStereoOrder::LL_LR_RL_RR, 1 << 21), WithinAbs (2.0 * dbToAmplitude (1.0), 1.0e-3));

    // Random IR: bound >= max |H| on a dense direct-DTFT grid, and within the 1 dB margin + grid loss.
    Random rng (7u);
    std::vector<float> h (300);
    for (auto& v : h)
        v = (float) rng.nextBipolar();
    const double bound = estimateKernelGainBound ({ h, h }, TrueStereoOrder::LL_LR_RL_RR, 1 << 21);
    double peak = 0.0;
    for (int k = 0; k < 20000; ++k)
    {
        const double w = kPi * k / 20000.0;
        std::complex<double> H {};
        for (std::size_t n = 0; n < h.size(); ++n)
            H += (double) h[n] * std::polar (1.0, -w * (double) n);
        peak = std::max (peak, std::abs (H));
    }
    REQUIRE (bound >= peak);
    REQUIRE (bound <= peak * dbToAmplitude (1.3));

    // Longer than a quarter of the largest FFT: segments + triangle inequality, still >= the true max.
    std::vector<float> longIr (560000, 0.0f);
    longIr[0] = 1.0f;
    longIr[550000] = 1.0f; // |H| reaches 2
    const double b2 = estimateKernelGainBound ({ longIr }, TrueStereoOrder::LL_LR_RL_RR, 1 << 21);
    REQUIRE (b2 >= 2.0);
    REQUIRE (b2 <= 2.0 * dbToAmplitude (1.5));
}

TEST_CASE ("Hybrid mode matches the IR's late energy per band and its decay", "[convnode][hybrid]")
{
    SyntheticIrSpec spec;
    spec.t60Low = 2.6;
    spec.t60Mid = 2.2;
    spec.t60High = 1.3;
    spec.width = 0.95;
    spec.seed = 9;
    const auto ir = generateSyntheticIr (spec, kFs);
    auto build = plainSpec();
    build.processing.normalize = true;
    build.mode = ConvolutionMode::Hybrid;
    build.splitS = 0.080;
    build.classic = GENERATE (false, true);
    INFO ("classic " << build.classic);
    auto p = prepareConvolution (ir, build, kFs);
    REQUIRE (p != nullptr);
    REQUIRE (p->mode == ConvolutionMode::Hybrid);
    if (build.classic)
        REQUIRE (p->kernel->length == (int) std::lround (0.080 * kFs));
    else
        REQUIRE (p->kernel->length < (int) std::lround (0.170 * kFs)); // until the tail has built up
    REQUIRE (p->tail.gain > 0.0);
    for (double e : p->tail.matchErrorDb)
        REQUIRE (std::abs (e) < 0.5); // iterative 3-band match converged
    REQUIRE_THAT (p->tail.decay.t60Mid, WithinAbs (2.2, 0.25));
    REQUIRE_THAT (p->tail.decay.t60High * p->tail.decay.graphicScale[8], WithinAbs (1.3, 0.15)); // 8 kHz

    ConvolutionNode node;
    node.prepare (kFs);
    node.setPrepared (p.get());
    node.reset(); // tail starts from its target gain
    const int n = (int) ir.channels[0].size();
    const auto y = impulseResponse (node, n);

    // Same processing as the kernel source: the normalised IR, mono excitation (L+R inputs).
    auto ref = processImpulseResponse (ir, build.processing);
    IrData hybrid;
    hybrid.sampleRate = kFs;
    hybrid.channels = y;
    const auto aRef = analyseImpulseResponse (ref), aHyb = analyseImpulseResponse (hybrid);
    INFO ("ref T30 " << aRef.t30 << " hybrid T30 " << aHyb.t30);
    REQUIRE (std::abs (aHyb.t30 / aRef.t30 - 1.0) < 0.10);
    REQUIRE (std::abs (aHyb.t30Mid / aRef.t30Mid - 1.0) < 0.12);

    for (double centre : { 125.0, 1000.0, 8000.0 })
    {
        const auto from = (std::size_t) std::lround (0.12 * kFs); // after split + fade
        const double eRef = energyFrom (octaveBand (ref.channels[0], centre, kFs), from)
                            + energyFrom (octaveBand (ref.channels[1], centre, kFs), from);
        const double eHyb = energyFrom (octaveBand (y[0], centre, kFs), from) + energyFrom (octaveBand (y[1], centre, kFs), from);
        INFO ("band " << centre << " Hz: " << 10.0 * std::log10 (eHyb / eRef) << " dB");
        REQUIRE (std::abs (10.0 * std::log10 (eHyb / eRef)) < 1.5);
    }
}

TEST_CASE ("CONV node: lifetime of node data and allocation-free audio thread", "[convnode][realtime]")
{
    auto a = prepareConvolution (noiseIr (20000, 3u), plainSpec(), kFs);
    auto hybridSpec = plainSpec();
    hybridSpec.mode = ConvolutionMode::Hybrid;
    auto b = prepareConvolution (noiseIr (30000, 4u, 4), hybridSpec, kFs);
    REQUIRE (b->kernel->trueStereo);
    auto wrongRate = prepareConvolution (noiseIr (2000, 5u), plainSpec(), 44100.0);

    ConvolutionNode node;
    node.prepare (kFs);
    Random rng (6u);
    zygote::test::ScopedAllocationCounter counter;
    node.setPrepared (a.get());
    double l = 0.0, r = 0.0;
    for (int i = 0; i < 20000; ++i)
        node.process (rng.nextBipolar(), rng.nextBipolar(), l, r);
    node.setPrepared (wrongRate.get()); // ignored: built for another rate
    REQUIRE (node.getPrepared() == a.get());
    node.setPrepared (b.get());
    ConvolutionSettings s;
    s.tailDecayScale = 1.5;
    s.lowCutHz = 120.0;
    s.width = 1.4;
    node.setSettings (s);
    REQUIRE (node.isInUse (a.get())); // its kernel is still fading out
    for (int i = 0; i < 30000; ++i)
        node.process (rng.nextBipolar(), rng.nextBipolar(), l, r);
    REQUIRE (counter.allocations() == 0);
    REQUIRE_FALSE (node.isInUse (a.get()));
    REQUIRE (node.isInUse (b.get()));
    REQUIRE_FALSE (node.isInUse (wrongRate.get()));
    REQUIRE (std::isfinite (l));
    REQUIRE (node.gainBound() > b->kernelGainBound); // tail term included
}
