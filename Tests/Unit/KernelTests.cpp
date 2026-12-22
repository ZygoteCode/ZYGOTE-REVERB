// Shared vector kernels and fast level functions (docs/ARCHITECTURE.md section 2.3).
#include "DSP/Core/CpuFeatures.h"
#include "DSP/Core/FastMath.h"
#include "DSP/Core/MathUtils.h"
#include "DSP/Core/Random.h"
#include "DSP/Core/VectorKernels.h"
#include "DSP/Eq/EqBand.h"
#include "DSP/Reverb/Diffusion/AllpassDiffuser.h"
#include "DSP/Reverb/EarlyReflections/EarlyReflections.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <memory>
#include <vector>

using namespace zygote::reverb;

namespace
{
std::unique_ptr<SvfCascade> randomCascade (unsigned seed)
{
    auto c = std::make_unique<SvfCascade>();
    Random rng (seed);
    for (int s = 0; s < SvfCascade::kMaxStages; ++s)
        for (int ch = 0; ch < 2; ++ch)
        {
            const auto f = svfBell (40.0 * std::pow (400.0, rng.nextUniform()), 0.5 + 3.0 * rng.nextUniform(), 9.0 * rng.nextBipolar(), 48000.0);
            setCascadeStage (*c, s, ch, rng.nextInt (6) == 0 ? SvfCoefficients {} : f);
            c->ic1[s][ch] = 0.1 * rng.nextBipolar();
            c->ic2[s][ch] = 0.1 * rng.nextBipolar();
        }
    return c;
}

std::vector<double> noise (int n, unsigned seed)
{
    Random rng (seed);
    std::vector<double> x ((std::size_t) n);
    for (auto& v : x)
        v = rng.nextBipolar();
    return x;
}
} // namespace

TEST_CASE ("SVF cascade kernel equals the stages run one after the other", "[simd][eq]")
{
    for (const auto* kernels : { &vectorKernelsBaseline(), vectorKernelsAvx2() })
    {
        if (kernels == nullptr)
            continue;
        INFO (kernels->name);
        for (int stages : { 2, 4, 6, 8, 10, 16, 32 })
            for (int n : { 1, 2, 3, 7, 8, 9, 16, 33, 64, 200 })
            {
                const int first = stages <= 16 ? 4 : 0;
                auto a = randomCascade ((unsigned) (stages * 100 + n)), b = std::make_unique<SvfCascade> (*a);
                auto l = noise (n, 1u), r = noise (n, 2u), wl = l, wr = r;
                kernels->svfCascade (*a, first, stages, l.data(), r.data(), n);
                for (int ch = 0; ch < 2; ++ch)
                {
                    auto& x = ch == 0 ? wl : wr;
                    for (int s = first; s < first + stages; ++s)
                    {
                        SvfCoefficients c;
                        c.a1 = b->a1[s][ch];
                        c.a2 = b->a2[s][ch];
                        c.a3 = b->a3[s][ch];
                        c.m0 = b->m0[s][ch];
                        c.m1 = b->m1[s][ch];
                        c.m2 = b->m2[s][ch];
                        SvfState st { b->ic1[s][ch], b->ic2[s][ch] };
                        for (auto& v : x)
                            v = st.process (c, v);
                        REQUIRE (st.ic1 == a->ic1[s][ch]);
                        REQUIRE (st.ic2 == a->ic2[s][ch]);
                    }
                }
                REQUIRE (l == wl);
                REQUIRE (r == wr);
            }
    }
}

TEST_CASE ("Complex, scaling and dot-product kernels agree on every instruction set", "[simd]")
{
    const auto* avx2 = vectorKernelsAvx2();
    if (avx2 == nullptr)
    {
        WARN ("no AVX2 on this machine: only the baseline kernels exist");
        return;
    }
    const auto& base = vectorKernelsBaseline();
    Random rng (6u);
    for (int n : { 1, 2, 3, 4, 5, 8, 65, 257 })
    {
        std::vector<float> x ((std::size_t) (2 * n)), h (x.size()), a (x.size());
        for (std::size_t i = 0; i < x.size(); ++i)
        {
            x[i] = (float) rng.nextBipolar();
            h[i] = (float) rng.nextBipolar();
            a[i] = (float) rng.nextBipolar();
        }
        auto a1 = a, a2 = a, x1 = x, x2 = x;
        base.complexMultiplyAdd (a1.data(), x.data(), h.data(), n);
        avx2->complexMultiplyAdd (a2.data(), x.data(), h.data(), n);
        REQUIRE (a1 == a2);
        for (int k = 0; k < n; ++k)
        {
            const auto want = std::complex<float> (a[(std::size_t) (2 * k)], a[(std::size_t) (2 * k + 1)])
                              + std::complex<float> (x[(std::size_t) (2 * k)], x[(std::size_t) (2 * k + 1)])
                                    * std::complex<float> (h[(std::size_t) (2 * k)], h[(std::size_t) (2 * k + 1)]);
            REQUIRE (std::abs (want - std::complex<float> (a1[(std::size_t) (2 * k)], a1[(std::size_t) (2 * k + 1)])) < 1.0e-6f);
        }
        base.butterflies (a1.data(), x1.data(), h.data(), n);
        avx2->butterflies (a2.data(), x2.data(), h.data(), n);
        REQUIRE (a1 == a2);
        REQUIRE (x1 == x2);

        auto y1 = noise (n, 3u), y2 = y1;
        const auto z = noise (n, 4u);
        base.addScaled (y1.data(), z.data(), 0.37, n);
        avx2->addScaled (y2.data(), z.data(), 0.37, n);
        REQUIRE (y1 == y2);
    }
    std::vector<float> x (64), h (64);
    double want = 0.0;
    for (std::size_t i = 0; i < 64; ++i)
    {
        x[i] = (float) rng.nextBipolar();
        h[i] = (float) rng.nextBipolar();
        want += (double) x[i] * h[i];
    }
    REQUIRE (base.dotProduct (h.data(), x.data(), 64) == avx2->dotProduct (h.data(), x.data(), 64));
    REQUIRE (std::abs (base.dotProduct (h.data(), x.data(), 64) - want) < 1.0e-12);
    {
        // tapPair: x and h through the taps a + t (b - a).
        std::vector<float> a (64), b (64);
        double wantX = 0.0, wantH = 0.0;
        for (std::size_t i = 0; i < 64; ++i)
        {
            a[i] = (float) rng.nextBipolar();
            b[i] = (float) rng.nextBipolar();
            const double w = a[i] + 0.3 * ((double) b[i] - a[i]);
            wantX += w * x[i];
            wantH += w * h[i];
        }
        float one[2] {}, two[2] {};
        base.tapPair (a.data(), b.data(), 0.3f, x.data(), h.data(), 64, one);
        avx2->tapPair (a.data(), b.data(), 0.3f, x.data(), h.data(), 64, two);
        REQUIRE (one[0] == two[0]);
        REQUIRE (one[1] == two[1]);
        REQUIRE (std::abs (one[0] - wantX) < 1.0e-5);
        REQUIRE (std::abs (one[1] - wantH) < 1.0e-5);
    }
}

TEST_CASE ("Fast logarithm and exponential are accurate to 1e-9 dB", "[simd][math]")
{
    REQUIRE (fastExp2 (0.0) == 1.0);
    REQUIRE (fastLog2 (1.0) == 0.0);
    REQUIRE (fastDbToAmplitude (0.0) == 1.0);
    double worstLog = 0.0, worstExp = 0.0;
    for (double x = 1.0e-9; x < 1.0e6; x *= 1.0037)
        worstLog = std::max (worstLog, std::abs (fastLog2 (x) - std::log2 (x)));
    for (double x = -200.0; x < 60.0; x += 0.0137)
        worstExp = std::max (worstExp, std::abs (20.0 * std::log10 (fastDbToAmplitude (x)) - x));
    REQUIRE (worstLog < 1.0e-10);
    REQUIRE (worstExp < 1.0e-9);
}

TEST_CASE ("Block versions of the diffuser and of the reflections equal the sample versions", "[simd][blocks]")
{
    Random rng (12u);
    for (int trial = 0; trial < 6; ++trial)
    {
        AllpassDiffuser a, b;
        int delays[5];
        for (int& d : delays)
            d = 1 + rng.nextInt (trial < 3 ? 40 : 700);
        for (auto* d : { &a, &b })
        {
            d->prepare (48000.0, 0.02);
            d->setDelays (delays, 5);
            d->setCoefficient (0.7);
        }
        const auto x = noise (3000, 9u + (unsigned) trial);
        auto y = x;
        for (int i = 0; i < 3000;)
        {
            if (rng.nextUniform() < 0.05) // new delays, stages and coefficient: 20 ms crossfades
            {
                const int stages = rng.nextInt (6);
                const double g = 0.8 * rng.nextUniform();
                for (int& d : delays)
                    d = 1 + rng.nextInt (trial < 3 ? 40 : 700);
                a.configure (delays, stages, g);
                b.configure (delays, stages, g);
            }
            const int n = std::min (3000 - i, 1 + rng.nextInt (64));
            a.process (y.data() + i, n);
            for (int k = i; k < i + n; ++k)
                REQUIRE (b.process (x[(std::size_t) k]) == y[(std::size_t) k]);
            i += n;
        }
    }

    RoomGeometry room;
    EarlyReflections one, block;
    for (auto* e : { &one, &block })
    {
        e->prepare (48000.0, 0.15);
        e->setPattern (computeImageSources (room));
        e->setDampingHz (5000.0);
    }
    const auto l = noise (9000, 21u), r = noise (9000, 22u);
    std::vector<double> bl (l.size()), br (l.size());
    for (int i = 0; i < 9000;) // includes the 30 ms fade of the pattern
    {
        const int n = std::min (9000 - i, 1 + rng.nextInt (64));
        block.process (l.data() + i, r.data() + i, bl.data() + i, br.data() + i, n);
        i += n;
    }
    double worst = 0.0;
    for (std::size_t i = 0; i < l.size(); ++i)
    {
        double ol = 0.0, orr = 0.0;
        one.process (l[i], r[i], ol, orr);
        worst = std::max ({ worst, std::abs (ol - bl[i]), std::abs (orr - br[i]) });
    }
    REQUIRE (worst < 1.0e-13);
}
