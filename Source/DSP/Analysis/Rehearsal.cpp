#include "DSP/Analysis/Rehearsal.h"

#include "DSP/Engine/ParameterMapping.h"
#include "DSP/Engine/ZusteEngine.h"
#include "DSP/Filters/Biquad.h"

#include <algorithm>
#include <memory>

namespace zygote::reverb
{
space::Recording rehearse (const space::Recording& x, const std::vector<float>& values, double tempo, space::Cancel cancel)
{
    constexpr int kBlock = 512;
    auto engine = std::make_unique<ZusteEngine>();
    auto s = params::mapToEngine (values.data(), tempo, space::kRate);
    s.outputProtection = false; // (nobody listens)
    engine->setSettings (s);
    engine->prepare (space::kRate, kBlock);
    engine->setSettings (s);
    space::Recording y;
    y.stereo = true;
    y.channel[0] = x.channel[0];
    y.channel[1] = x.stereo ? x.channel[1] : x.channel[0];
    for (int at = 0; at < y.length() && ! space::cancelled (cancel); at += kBlock)
    {
        const int n = std::min (kBlock, y.length() - at);
        engine->setSettings (s);
        engine->process (y.channel[0].data() + at, y.channel[1].data() + at, n);
    }
    return y;
}

std::vector<std::array<double, kRehearsalOctaves>> energySteps (const space::Recording& h)
{
    std::vector<std::array<double, kRehearsalOctaves>> e ((std::size_t) (h.length() / 256));
    for (int o = 0; o < kRehearsalOctaves; ++o)
        for (const auto& c : h.channel)
        {
            if (c.empty())
                continue;
            const double centre = o == 0 ? 63.0 : 125.0 * std::exp2 (o - 1), lo = centre / std::sqrt (2.0), hi = std::min (centre * std::sqrt (2.0), 0.47 * space::kRate);
            Biquad f[4];
            f[0].setCoefficients (designBiquad (FilterType::HighPass, lo, 0.5412, 0.0, space::kRate));
            f[1].setCoefficients (designBiquad (FilterType::HighPass, lo, 1.3066, 0.0, space::kRate));
            f[2].setCoefficients (designBiquad (FilterType::LowPass, hi, 0.5412, 0.0, space::kRate));
            f[3].setCoefficients (designBiquad (FilterType::LowPass, hi, 1.3066, 0.0, space::kRate));
            for (std::size_t t = 0; t < e.size(); ++t)
                for (int i = 0; i < 256; ++i)
                {
                    double v = c[t * 256 + (std::size_t) i];
                    for (auto& b : f)
                        v = b.process (v);
                    e[t][(std::size_t) o] += v * v;
                }
        }
    return e;
}

double loudnessOf (const space::Recording& x)
{
    // The filters of BS.1770-4 at 48 kHz: the head (a high shelf), then a high pass.
    constexpr double b1[3] { 1.53512485958697, -2.69169618940638, 1.19839281085285 }, a1[2] { -1.69065929318241, 0.73248077421585 };
    constexpr double b2[3] { 1.0, -2.0, 1.0 }, a2[2] { -1.99004745483398, 0.99007225036621 };
    constexpr int kStep = 4800; // 100 ms; a block is four of them
    const int steps = x.length() / kStep;
    if (steps < 4)
        return -120.0;
    std::vector<double> power ((std::size_t) steps, 0.0);
    for (int c = 0; c < 2; ++c)
    {
        const auto& y = x.stereo ? x.channel[c] : x.channel[0];
        double s1 = 0.0, s2 = 0.0, s3 = 0.0, s4 = 0.0;
        for (int k = 0; k < steps; ++k)
            for (int i = k * kStep; i < (k + 1) * kStep; ++i)
            {
                const double in = y[(std::size_t) i], u = b1[0] * in + s1;
                s1 = b1[1] * in - a1[0] * u + s2;
                s2 = b1[2] * in - a1[1] * u;
                const double v = b2[0] * u + s3;
                s3 = b2[1] * u - a2[0] * v + s4;
                s4 = b2[2] * u - a2[1] * v;
                power[(std::size_t) k] += v * v / kStep;
            }
    }
    std::vector<double> blocks;
    for (int k = 0; k + 4 <= steps; ++k)
        blocks.push_back (0.25 * (power[(std::size_t) k] + power[(std::size_t) k + 1] + power[(std::size_t) k + 2] + power[(std::size_t) k + 3]));
    auto mean = [&blocks] (double least) {
        double sum = 0.0;
        int n = 0;
        for (const double p : blocks)
            if (p > least)
            {
                sum += p;
                ++n;
            }
        return n > 0 ? sum / n : 0.0;
    };
    const double absolute = std::pow (10.0, 0.1 * (-70.0 + 0.691)), first = mean (absolute);
    if (first <= 0.0)
        return -120.0;
    return -0.691 + 10.0 * std::log10 (mean (std::max (absolute, 0.1 * first)));
}
} // namespace zygote::reverb
