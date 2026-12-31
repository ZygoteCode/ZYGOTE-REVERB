#include "DSP/Analysis/TasteFinder.h"

#include <algorithm>
#include <cmath>

namespace zygote::reverb
{
namespace
{
    constexpr double kLittle = 0.15, kALot = 0.55; // differences of liking from which one is better, and much better
    constexpr double kSlip = 0.03;                 // the wrong button

    double below (double x) noexcept { return 0.5 * std::erfc (-x * 0.70710678118654752); }
} // namespace

TasteFinder::TasteFinder()
{
    reset ({}, { 0.6, 0.6, 0.45, 0.45 });
}

void TasteFinder::reset (const Taste& expected, const std::array<double, Taste::kAxes>& spreadOf)
{
    chance.assign ((std::size_t) (kEars * kPoints * kPoints * kPoints * kPoints), 0.0);
    double p[Taste::kAxes][kPoints];
    for (int a = 0; a < Taste::kAxes; ++a)
    {
        const double centre = std::clamp (expected.at[(std::size_t) a], -Taste::kMost, Taste::kMost), s = std::clamp (spreadOf[(std::size_t) a], 0.1, 2.0);
        for (int i = 0; i < kPoints; ++i)
            p[a][i] = std::exp (-0.5 * std::pow ((-Taste::kMost + i * kStep - centre) / s, 2.0));
    }
    constexpr double ear[kEars] { 0.3, 0.4, 0.3 };
    double* out = chance.data();
    for (const double e : ear)
        for (int i = 0; i < kPoints; ++i)
            for (int j = 0; j < kPoints; ++j)
                for (int k = 0; k < kPoints; ++k)
                    for (int l = 0; l < kPoints; ++l)
                        *out++ = e * p[0][i] * p[1][j] * p[2][k] * p[3][l];
    given = 0;
    normalise();
    first = spread();
}

void TasteFinder::normalise()
{
    double sum = 0.0;
    for (const double v : chance)
        sum += v;
    for (double& v : chance)
        v /= sum + 1.0e-300;
}

std::array<double, TasteFinder::kAnswers> TasteFinder::chances (double d, double noise) noexcept
{
    const double cut[4] { below ((-kALot - d) / noise), below ((-kLittle - d) / noise), below ((kLittle - d) / noise), below ((kALot - d) / noise) };
    std::array<double, kAnswers> p { cut[0], cut[1] - cut[0], cut[2] - cut[1], cut[3] - cut[2], 1.0 - cut[3] };
    for (double& v : p)
        v = kSlip / kAnswers + (1.0 - kSlip) * std::max (v, 0.0);
    return p;
}

void TasteFinder::answer (const Pair& q, int which)
{
    which = std::clamp (which, 0, kAnswers - 1);
    double step[Taste::kAxes], start = 0.0;
    for (std::size_t a = 0; a < Taste::kAxes; ++a)
    {
        const double d = q.b.at[a] - q.a.at[a];
        start += d * (-Taste::kMost - 0.5 * (q.a.at[a] + q.b.at[a]));
        step[a] = d * kStep;
    }
    double* p = chance.data();
    for (const double noise : kNoise)
        for (int i = 0; i < kPoints; ++i)
            for (int j = 0; j < kPoints; ++j)
                for (int k = 0; k < kPoints; ++k)
                    for (int l = 0; l < kPoints; ++l)
                        *p++ *= chances (start + i * step[0] + j * step[1] + k * step[2] + l * step[3], noise)[(std::size_t) which];
    normalise();
    ++given;
}

double TasteFinder::bitsOf (const Pair& q) const
{
    // How much better B is depends on the favourite along one line only: the chances are gathered along it.
    constexpr int kBins = 96;
    constexpr double kReach = 6.0;
    double step[Taste::kAxes], start = 0.0;
    for (std::size_t a = 0; a < Taste::kAxes; ++a)
    {
        const double d = q.b.at[a] - q.a.at[a];
        start += d * (-Taste::kMost - 0.5 * (q.a.at[a] + q.b.at[a]));
        step[a] = d * kStep;
    }
    auto bits = [] (const std::array<double, kAnswers>& p) {
        double h = 0.0;
        for (const double v : p)
            h -= v > 1.0e-12 ? v * std::log2 (v) : 0.0;
        return h;
    };
    std::array<double, kAnswers> all {};
    double known = 0.0;
    const double* p = chance.data();
    for (const double noise : kNoise)
    {
        double along[kBins] {};
        for (int i = 0; i < kPoints; ++i)
            for (int j = 0; j < kPoints; ++j)
                for (int k = 0; k < kPoints; ++k)
                {
                    const double base = start + i * step[0] + j * step[1] + k * step[2];
                    for (int l = 0; l < kPoints; ++l)
                        along[std::clamp ((int) ((base + l * step[3] + kReach) * (kBins / (2.0 * kReach))), 0, kBins - 1)] += *p++;
                }
        for (int b = 0; b < kBins; ++b)
            if (along[b] > 0.0)
            {
                const auto c = chances (-kReach + (b + 0.5) * (2.0 * kReach / kBins), noise);
                known += along[b] * bits (c);
                for (std::size_t n = 0; n < kAnswers; ++n)
                    all[n] += along[b] * c[n];
            }
    }
    return bits (all) - known;
}

Taste TasteFinder::best() const
{
    Taste t;
    const double* p = chance.data();
    for (int e = 0; e < kEars; ++e)
        for (int i = 0; i < kPoints; ++i)
            for (int j = 0; j < kPoints; ++j)
                for (int k = 0; k < kPoints; ++k)
                    for (int l = 0; l < kPoints; ++l, ++p)
                    {
                        t.at[0] += *p * i;
                        t.at[1] += *p * j;
                        t.at[2] += *p * k;
                        t.at[3] += *p * l;
                    }
    for (double& v : t.at)
        v = -Taste::kMost + kStep * v;
    return t;
}

std::array<double, Taste::kAxes> TasteFinder::spread() const
{
    const auto m = best();
    std::array<double, Taste::kAxes> s {};
    const double* p = chance.data();
    for (int e = 0; e < kEars; ++e)
        for (int i = 0; i < kPoints; ++i)
            for (int j = 0; j < kPoints; ++j)
                for (int k = 0; k < kPoints; ++k)
                    for (int l = 0; l < kPoints; ++l, ++p)
                    {
                        const int at[] = { i, j, k, l };
                        for (std::size_t a = 0; a < Taste::kAxes; ++a)
                            s[a] += *p * std::pow (-Taste::kMost + kStep * at[a] - m.at[a], 2.0);
                    }
    for (double& v : s)
        v = std::sqrt (v);
    return s;
}

double TasteFinder::settled() const
{
    // 0.3 is less than most can hear.
    const auto now = spread();
    double before = 0.0, left = 0.0;
    for (std::size_t a = 0; a < Taste::kAxes; ++a)
    {
        before += std::max (0.0, first[a] - 0.3);
        left += std::max (0.0, now[a] - 0.3);
    }
    return before > 1.0e-6 ? std::clamp (1.0 - left / before, 0.0, 1.0) : 1.0;
}

TasteFinder::Pair TasteFinder::next() const
{
    const auto centre = best();
    Pair chosen;
    double most = -1.0;
    for (std::size_t a = 0; a < Taste::kAxes; ++a)
        for (const double half : { 0.35, 0.55, 0.8 })
        {
            Pair q;
            q.a = q.b = centre;
            q.axis = (int) a;
            const double middle = std::clamp (centre.at[a], half - Taste::kMost, Taste::kMost - half);
            // Which of the two is "more" changes from question to question, so that no habit settles on one button.
            const double sign = (given + (int) a) % 2 == 0 ? 1.0 : -1.0;
            q.a.at[a] = middle - sign * half;
            q.b.at[a] = middle + sign * half;
            q.bits = bitsOf (q);
            if (q.bits > most + 1.0e-9)
            {
                most = q.bits;
                chosen = q;
            }
        }
    return chosen;
}
} // namespace zygote::reverb
