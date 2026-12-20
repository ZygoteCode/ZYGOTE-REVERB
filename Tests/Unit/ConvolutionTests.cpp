// Partitioned convolution engine (docs/CONVOLUTION_ENGINE.md): exactness against direct
// convolution, zero latency, true-stereo routing, seamless kernel switching, real-time safety.
#include "DSP/Convolution/ConvolutionEngine.h"
#include "DSP/Convolution/ConvolutionKernel.h"
#include "DSP/Core/MathUtils.h"
#include "DSP/Core/Random.h"
#include "Support/AllocationCounter.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <vector>

using namespace zygote::reverb;

namespace
{
constexpr double kFs = 48000.0;

std::vector<float> randomIr (int n, unsigned seed)
{
    Random rng (seed);
    std::vector<float> h ((std::size_t) n);
    const double scale = 1.0 / std::sqrt ((double) n);
    for (int i = 0; i < n; ++i)
        h[(std::size_t) i] = (float) (scale * rng.nextBipolar() * std::exp (-3.0 * i / n));
    return h;
}

std::vector<double> directConvolution (const std::vector<double>& x, const std::vector<float>& h)
{
    std::vector<double> y (x.size(), 0.0);
    for (std::size_t n = 0; n < x.size(); ++n)
    {
        double acc = 0.0;
        const std::size_t mMax = std::min (h.size(), n + 1);
        for (std::size_t m = 0; m < mMax; ++m)
            acc += (double) h[m] * x[n - m];
        y[n] = acc;
    }
    return y;
}

std::vector<double> randomSignal (int n, unsigned seed)
{
    Random rng (seed);
    std::vector<double> x ((std::size_t) n);
    for (auto& v : x)
        v = rng.nextBipolar();
    return x;
}
} // namespace

TEST_CASE ("Partition plan covers every tap exactly once", "[convolution]")
{
    for (int length : { 1, 63, 64, 65, 1023, 1024, 1025, 8191, 8192, 8193, 100000, ConvolutionPlan::kMaxIrSamples })
    {
        int covered = std::min (length, ConvolutionPlan::kHeadTaps);
        for (int s = 0; s < ConvolutionPlan::kNumSegments; ++s)
        {
            const int p = ConvolutionPlan::partitions (s, length);
            const int begin = ConvolutionPlan::kOffset[s];
            const int end = (s < ConvolutionPlan::kNumSegments - 1) ? std::min (length, ConvolutionPlan::kEnd[s]) : length;
            if (p > 0)
            {
                REQUIRE (begin >= ConvolutionPlan::kBlock[s]);                    // zero latency
                if (ConvolutionPlan::kSpread[s])
                    REQUIRE (begin >= 2 * ConvolutionPlan::kBlock[s]);            // one block of slack to spread work
                covered += end - begin;
                REQUIRE (p * ConvolutionPlan::kBlock[s] >= end - begin);
            }
        }
        REQUIRE (covered == length);
    }
    REQUIRE (ConvolutionPlan::maxPartitions (2, 480000) == (480000 - 8192 + 4095) / 4096);
}

TEST_CASE ("Convolution equals direct convolution with zero latency (stereo IR)", "[convolution]")
{
    const int n = GENERATE (50, 700, 6000, 20000);
    const auto hl = randomIr (n, 1u), hr = randomIr (n, 2u);
    auto kernel = buildConvolutionKernel ({ hl, hr });
    REQUIRE (kernel != nullptr);
    REQUIRE_FALSE (kernel->trueStereo);

    ConvolutionEngine e;
    e.prepare (kFs);
    e.setKernel (kernel.get());
    const auto xl = randomSignal (n + 9000, 3u), xr = randomSignal (n + 9000, 4u);
    const auto yl = directConvolution (xl, hl), yr = directConvolution (xr, hr);
    double worst = 0.0;
    for (std::size_t i = 0; i < xl.size(); ++i)
    {
        double l = 0.0, r = 0.0;
        e.process (xl[i], xr[i], l, r);
        worst = std::max ({ worst, std::abs (l - yl[i]), std::abs (r - yr[i]) });
    }
    REQUIRE (worst < 2.0e-5);
}

TEST_CASE ("Impulse response of the engine is the IR, sample-aligned from sample 0", "[convolution]")
{
    const auto h = randomIr (12000, 9u);
    auto kernel = buildConvolutionKernel ({ h }); // mono IR -> applied to both channels
    ConvolutionEngine e;
    e.prepare (kFs);
    e.setKernel (kernel.get());
    double worst = 0.0;
    for (int i = 0; i < 14000; ++i)
    {
        double l = 0.0, r = 0.0;
        e.process (i == 0 ? 1.0 : 0.0, i == 0 ? 1.0 : 0.0, l, r);
        const double ref = i < (int) h.size() ? h[(std::size_t) i] : 0.0;
        worst = std::max ({ worst, std::abs (l - ref), std::abs (r - ref) });
    }
    REQUIRE (worst < 1.0e-6);
}

TEST_CASE ("True-stereo kernels route the four source-receiver paths", "[convolution]")
{
    const auto ll = randomIr (3000, 11u), lr = randomIr (3000, 12u), rl = randomIr (3000, 13u), rr = randomIr (3000, 14u);
    for (auto order : { TrueStereoOrder::LL_LR_RL_RR, TrueStereoOrder::LL_RL_LR_RR })
    {
        const std::vector<std::vector<float>> file = (order == TrueStereoOrder::LL_LR_RL_RR)
                                                         ? std::vector<std::vector<float>> { ll, lr, rl, rr }
                                                         : std::vector<std::vector<float>> { ll, rl, lr, rr };
        auto kernel = buildConvolutionKernel (file, order);
        REQUIRE (kernel->trueStereo);
        for (int side = 0; side < 2; ++side)
        {
            ConvolutionEngine e;
            e.prepare (kFs);
            e.setKernel (kernel.get());
            double worst = 0.0;
            for (int i = 0; i < 3500; ++i)
            {
                double l = 0.0, r = 0.0;
                const double x = (i == 0) ? 1.0 : 0.0;
                e.process (side == 0 ? x : 0.0, side == 1 ? x : 0.0, l, r);
                const auto& toL = side == 0 ? ll : rl;
                const auto& toR = side == 0 ? lr : rr;
                const double refL = i < 3000 ? toL[(std::size_t) i] : 0.0, refR = i < 3000 ? toR[(std::size_t) i] : 0.0;
                worst = std::max ({ worst, std::abs (l - refL), std::abs (r - refR) });
            }
            REQUIRE (worst < 1.0e-6);
        }
    }
}

TEST_CASE ("Kernel switching while running is seamless and releases the old kernel", "[convolution]")
{
    const auto a = randomIr (9000, 21u), b = randomIr (16000, 22u);
    auto ka = buildConvolutionKernel ({ a }), kb = buildConvolutionKernel ({ b });
    ConvolutionEngine e;
    e.prepare (kFs);
    e.setKernel (ka.get());
    const int total = 60000, switchAt = 20000;
    const auto x = randomSignal (total, 23u);
    std::vector<double> y ((std::size_t) total);
    for (int i = 0; i < total; ++i)
    {
        if (i == switchAt)
            e.setKernel (kb.get());
        double l = 0.0, r = 0.0;
        e.process (x[(std::size_t) i], x[(std::size_t) i], l, r);
        y[(std::size_t) i] = l;
    }
    REQUIRE_FALSE (e.isInUse (ka.get()));
    REQUIRE (e.isInUse (kb.get()));
    // After warm-up (<= 2 x 4096 samples) and the 50 ms fade, the output is exactly x * b,
    // including the part of the tail that comes from input older than the switch.
    const auto yb = directConvolution (x, b);
    double worst = 0.0;
    for (int i = switchAt + 8192 + 2400 + 10; i < total; ++i)
        worst = std::max (worst, std::abs (y[(std::size_t) i] - yb[(std::size_t) i]));
    REQUIRE (worst < 2.0e-5);
    // Before the switch: exactly x * a.
    const auto ya = directConvolution (x, a);
    for (int i = 0; i < switchAt; ++i)
        REQUIRE (std::abs (y[(std::size_t) i] - ya[(std::size_t) i]) < 2.0e-5);
}

TEST_CASE ("Reset during a switch keeps the newest kernel; idle engine fades a new kernel in", "[convolution]")
{
    const auto a = randomIr (5000, 51u), b = randomIr (7000, 52u);
    auto ka = buildConvolutionKernel ({ a }), kb = buildConvolutionKernel ({ b });
    ConvolutionEngine e;
    e.prepare (kFs);
    e.setKernel (ka.get());
    double l = 0.0, r = 0.0;
    Random rng (53u);
    for (int i = 0; i < 3000; ++i)
        e.process (rng.nextBipolar(), rng.nextBipolar(), l, r);
    e.setKernel (kb.get());
    REQUIRE (e.isSwitching());
    e.reset();
    REQUIRE_FALSE (e.isSwitching());
    REQUIRE (e.getKernel() == kb.get());
    REQUIRE_FALSE (e.isInUse (ka.get()));
    double worst = 0.0; // after a reset the output is exactly the new IR, from the first sample
    for (int i = 0; i < 8000; ++i)
    {
        e.process (i == 0 ? 1.0 : 0.0, 0.0, l, r);
        worst = std::max (worst, std::abs (l - (i < 7000 ? b[(std::size_t) i] : 0.0f)));
    }
    REQUIRE (worst < 1.0e-6);

    // Remove the kernel while running: fade to silence, then idle (zero output, no work).
    for (int i = 0; i < 1000; ++i)
        e.process (rng.nextBipolar(), rng.nextBipolar(), l, r);
    e.setKernel (nullptr);
    for (int i = 0; i < 5000; ++i)
        e.process (rng.nextBipolar(), rng.nextBipolar(), l, r);
    REQUIRE (e.getKernel() == nullptr);
    REQUIRE_FALSE (e.isInUse (kb.get()));
    e.process (1.0, 1.0, l, r);
    REQUIRE (l == 0.0);

    // Install while input flows: 50 ms fade-in from silence, then exact convolution of the input
    // received since the installation.
    const int total = 12000;
    const auto x = randomSignal (total, 54u);
    e.setKernel (ka.get());
    std::vector<double> y ((std::size_t) total);
    for (int i = 0; i < total; ++i)
    {
        e.process (x[(std::size_t) i], x[(std::size_t) i], l, r);
        y[(std::size_t) i] = l;
    }
    REQUIRE (std::abs (y[0]) <= std::abs (a[0] * x[0]) * 1.0e-3 + 1.0e-9); // starts from silence
    const auto ya = directConvolution (x, a);
    worst = 0.0;
    for (int i = 2400 + 2; i < total; ++i)
        worst = std::max (worst, std::abs (y[(std::size_t) i] - ya[(std::size_t) i]));
    REQUIRE (worst < 2.0e-5);
}

TEST_CASE ("Convolution processing and kernel installation do not allocate", "[convolution][realtime]")
{
    auto k1 = buildConvolutionKernel ({ randomIr (30000, 31u), randomIr (30000, 32u) });
    auto k2 = buildConvolutionKernel ({ randomIr (20000, 33u), randomIr (20000, 34u), randomIr (20000, 35u), randomIr (20000, 36u) });
    ConvolutionEngine e;
    e.prepare (kFs);
    Random rng (37u);
    zygote::test::ScopedAllocationCounter counter;
    e.setKernel (k1.get());
    double l = 0.0, r = 0.0;
    for (int i = 0; i < 60000; ++i)
    {
        if (i == 25000)
            e.setKernel (k2.get());
        e.process (rng.nextBipolar(), rng.nextBipolar(), l, r);
    }
    REQUIRE (counter.allocations() == 0);
}

TEST_CASE ("IRs up to 10 s run in full; longer ones are cut", "[convolution]")
{
    const int maxLength = ConvolutionPlan::maxIrSamples (kFs);
    REQUIRE (maxLength == 480000);
    REQUIRE (ConvolutionPlan::maxIrSamples (192000.0) == 1920000);
    std::vector<float> h ((std::size_t) maxLength + 5000, 0.0f);
    h[0] = 1.0f;
    h[(std::size_t) maxLength - 1] = 0.5f;
    h[(std::size_t) maxLength + 100] = 0.25f; // beyond 10 s: dropped
    auto k = buildConvolutionKernel ({ h }, TrueStereoOrder::LL_LR_RL_RR, maxLength);
    REQUIRE (k->length == maxLength);
    REQUIRE (k->partitions[2] == ConvolutionPlan::maxPartitions (2, maxLength));
    ConvolutionEngine e;
    e.prepare (kFs);
    REQUIRE (e.maxIrSamples() == maxLength);
    e.setKernel (k.get());
    double last = 0.0, after = 0.0;
    for (int i = 0; i < maxLength + 200; ++i)
    {
        double l = 0.0, r = 0.0;
        e.process (i == 0 ? 1.0 : 0.0, 0.0, l, r);
        if (i == 0)
            REQUIRE (std::abs (l - 1.0) < 1.0e-6);
        if (i == maxLength - 1)
            last = l;
        if (i == maxLength + 100)
            after = l;
    }
    REQUIRE (std::abs (last - 0.5) < 1.0e-5);
    REQUIRE (std::abs (after) < 1.0e-6);
}

TEST_CASE ("A kernel longer than the engine capacity is cut safely", "[convolution]")
{
    // Engine prepared at 8 kHz: capacity 80 000 taps; segment 2 covers 8192 + 18 x 4096 = 81 920 taps.
    ConvolutionEngine e;
    e.prepare (8000.0);
    const auto h = randomIr (100000, 41u);
    auto k = buildConvolutionKernel ({ h });
    REQUIRE (k->length == 100000);
    e.setKernel (k.get());
    const int covered = 8192 + ConvolutionPlan::maxPartitions (2, e.maxIrSamples()) * 4096;
    double worst = 0.0, beyond = 0.0;
    for (int i = 0; i < 100000; ++i)
    {
        double l = 0.0, r = 0.0;
        e.process (i == 0 ? 1.0 : 0.0, 0.0, l, r);
        if (i < covered)
            worst = std::max (worst, std::abs (l - h[(std::size_t) i]));
        else
            beyond = std::max (beyond, std::abs (l));
    }
    REQUIRE (worst < 1.0e-6);
    REQUIRE (beyond < 1.0e-6);
}
