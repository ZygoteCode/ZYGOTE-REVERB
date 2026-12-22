#include "DSP/Convolution/SyntheticIr.h"

#include "DSP/Convolution/ConvolutionKernel.h"
#include "DSP/Core/MathUtils.h"
#include "DSP/Core/Random.h"
#include "DSP/Reverb/EarlyReflections/ImageSourceModel.h"

#include <algorithm>
#include <cmath>

namespace zygote::reverb
{
namespace
{
    std::vector<float> velvet (int length, double density, double fs, Random& rng)
    {
        std::vector<float> v ((std::size_t) length, 0.0f);
        const double cell = std::max (1.0, fs / std::max (density, 1.0));
        for (double start = 0.0; start < length; start += cell)
        {
            const int pos = (int) (start + rng.nextUniform() * (cell - 1.0));
            if (pos < length)
                v[(std::size_t) pos] = rng.nextUniform() < 0.5 ? -1.0f : 1.0f;
        }
        return v;
    }

    double shapeEnvelope (const SyntheticIrSpec& s, double t, double length) noexcept
    {
        switch (s.shape)
        {
            case SyntheticShape::Natural:
            case SyntheticShape::Reverse: return 1.0;
            case SyntheticShape::Gated:
            {
                const double fade = 0.015;
                if (t < s.gateS)
                    return 1.0;
                return t < s.gateS + fade ? 0.5 + 0.5 * std::cos (kPi * (t - s.gateS) / fade) : 0.0;
            }
            case SyntheticShape::Nonlinear:
            {
                const double peak = 0.4 * s.gateS;
                if (t < peak)
                    return 0.3 + 0.7 * t / peak;
                return t < s.gateS ? (s.gateS - t) / (s.gateS - peak) : 0.0;
            }
            case SyntheticShape::Bloom: return 1.0 - std::exp (-t / std::max (s.attackS, 1.0e-3));
        }
        (void) length;
        return 1.0;
    }

    /** One channel's diffuse part: a velvet sequence split into low / mid / high by the zero-phase
        complementary bank, each band with its own exponential decay. */
    std::vector<float> diffuse (const SyntheticIrSpec& s, int length, double fs, Random& rng)
    {
        auto x = velvet (length, s.density, fs, rng);
        auto low = x;
        zeroPhaseButterworth4 (low, false, 250.0, fs);
        std::vector<float> rest ((std::size_t) length);
        for (int i = 0; i < length; ++i)
            rest[(std::size_t) i] = x[(std::size_t) i] - low[(std::size_t) i];
        auto high = rest;
        zeroPhaseButterworth4 (high, true, 4000.0, fs);
        const std::vector<float>* bands[3] = { &low, &rest, &high }; // mid = rest - high, below
        const double t60[3] = { s.t60Low, s.t60Mid, s.t60High };
        double step[3], envelope[3] = { 1.0, 1.0, 1.0 };
        for (int b = 0; b < 3; ++b)
            step[b] = std::pow (10.0, -3.0 / (std::max (t60[b], 0.01) * fs)); // 10^(-3 t / T60) per sample
        std::vector<float> out ((std::size_t) length);
        for (int i = 0; i < length; ++i)
        {
            const double l = (*bands[0])[(std::size_t) i], h = (*bands[2])[(std::size_t) i];
            const double m = (*bands[1])[(std::size_t) i] - h;
            out[(std::size_t) i] = (float) (envelope[0] * l + envelope[1] * m + envelope[2] * h);
            for (int b = 0; b < 3; ++b)
                envelope[b] *= step[b];
        }
        return out;
    }
} // namespace

IrData generateSyntheticIr (const SyntheticIrSpec& s, double fs)
{
    const double longest = std::max ({ s.t60Low, s.t60Mid, s.t60High });
    double lengthS = s.lengthS > 0.0 ? s.lengthS : 1.5 * longest;
    if (s.shape == SyntheticShape::Gated || s.shape == SyntheticShape::Nonlinear)
        lengthS = s.gateS + 0.05;
    lengthS = std::min (lengthS, 10.0);
    const int length = std::min ((int) std::lround (lengthS * fs), ConvolutionPlan::maxIrSamples (fs));

    Random rng (s.seed * 0x9E3779B97F4A7C15ull + 17u);
    const int numChannels = s.trueStereo ? 4 : 2;
    const auto common = diffuse (s, length, fs, rng);
    const double rho = 1.0 - clamp01 (s.width);
    // Each channel = a C + b I_c (C common, I_c independent, unit variance): correlation a^2/(a^2+b^2) = rho.
    const double a = std::sqrt (rho), b = std::sqrt (1.0 - rho);

    IrData ir;
    ir.sampleRate = fs;
    ir.channels.resize ((std::size_t) numChannels);
    for (int c = 0; c < numChannels; ++c)
    {
        const auto independent = diffuse (s, length, fs, rng);
        auto& ch = ir.channels[(std::size_t) c];
        ch.resize ((std::size_t) length);
        // True stereo: cross paths (LR, RL) 3 dB lower than the direct-side paths.
        const bool cross = s.trueStereo && (c == 1 || c == 2);
        const double level = cross ? 0.70710678 : 1.0;
        for (int i = 0; i < length; ++i)
            ch[(std::size_t) i] = (float) (level * (a * common[(std::size_t) i] + b * independent[(std::size_t) i]));
    }

    // Discrete early reflections (image-source room), left and right receivers.
    if (s.roomSize > 0.0 || s.roomLx > 0.0)
    {
        RoomGeometry room;
        const double size = clamp01 (s.roomSize);
        room.lx = s.roomLx > 0.0 ? s.roomLx : 4.0 + 36.0 * size;
        room.ly = s.roomLy > 0.0 ? s.roomLy : 3.0 + 22.0 * size;
        room.lz = s.roomLz > 0.0 ? s.roomLz : 2.6 + 12.0 * size;
        room.rx = 0.5 * room.lx;
        room.ry = 0.35 * room.ly;
        room.rz = std::min (1.6, 0.6 * room.lz);
        room.sx = room.rx + 0.05 * room.lx;
        room.sy = s.roomLx > 0.0 ? std::min (room.ry + std::max (0.5, clamp01 (s.sourceDistance) * (room.ly - room.ry - 0.3)), room.ly - 0.3)
                                 : std::min (room.ry + 0.3 * room.ly, room.ly - 0.3);
        room.sz = room.rz;
        if (s.reflectivity > 0.0)
            room.reflectivity = std::clamp (s.reflectivity, 0.05, 0.99);
        room.micSpacing = 0.5;
        room.maxOrder = 2;
        room.maxTimeSeconds = 0.12;
        const auto pattern = computeImageSources (room);
        double diffuseEnergy = 0.0;
        for (float v : ir.channels[0])
            diffuseEnergy += (double) v * v;
        const double scale = 0.6 * std::sqrt (diffuseEnergy / std::max (1.0, 0.02 * fs)); // comparable to the early diffuse level
        for (int c = 0; c < numChannels; ++c)
        {
            const bool rightReceiver = s.trueStereo ? (c == 1 || c == 3) : (c == 1);
            const auto& taps = rightReceiver ? pattern.right : pattern.left;
            const int n = rightReceiver ? pattern.numRight : pattern.numLeft;
            const double level = (s.trueStereo && (c == 1 || c == 2)) ? 0.5 : 1.0;
            for (int i = 0; i < n; ++i)
            {
                const int pos = (int) std::lround (taps[(std::size_t) i].delaySeconds * fs);
                if (pos < length)
                    ir.channels[(std::size_t) c][(std::size_t) pos] += (float) (scale * level * taps[(std::size_t) i].gain);
            }
        }
    }

    for (auto& ch : ir.channels)
    {
        for (int i = 0; i < length; ++i)
            ch[(std::size_t) i] *= (float) shapeEnvelope (s, i / fs, lengthS);
        // Short fade at the very end against truncation clicks.
        const int fade = std::min (length, (int) (0.01 * fs));
        for (int i = 0; i < fade; ++i)
            ch[(std::size_t) (length - fade + i)] *= (float) (0.5 + 0.5 * std::cos (kPi * (i + 1) / (double) fade));
        if (s.shape == SyntheticShape::Reverse)
            std::reverse (ch.begin(), ch.end());
    }

    double maxEnergy = 0.0;
    for (const auto& ch : ir.channels)
    {
        double e = 0.0;
        for (float v : ch)
            e += (double) v * v;
        maxEnergy = std::max (maxEnergy, e);
    }
    if (maxEnergy > 0.0)
        for (auto& ch : ir.channels)
            for (auto& v : ch)
                v = (float) (v / std::sqrt (maxEnergy));
    return ir;
}

const std::vector<SyntheticIrSpec>& builtInSyntheticIrs()
{
    static const std::vector<SyntheticIrSpec> list = [] {
        std::vector<SyntheticIrSpec> v;
        auto add = [&v] (const char* name, SyntheticShape shape, double lo, double mid, double hi, double room, double density,
                         double width, std::uint64_t seed) {
            SyntheticIrSpec s;
            s.name = name;
            s.shape = shape;
            s.t60Low = lo;
            s.t60Mid = mid;
            s.t60High = hi;
            s.roomSize = room;
            s.density = density;
            s.width = width;
            s.seed = seed;
            v.push_back (s);
            return &v.back();
        };
        add ("Velvet Room", SyntheticShape::Natural, 0.9, 0.8, 0.5, 0.15, 4000.0, 0.85, 101);
        add ("Velvet Hall", SyntheticShape::Natural, 3.2, 2.6, 1.4, 0.6, 4000.0, 0.95, 102);
        add ("Velvet Cathedral", SyntheticShape::Natural, 7.0, 6.0, 3.0, 0.95, 4000.0, 0.95, 103);
        add ("Velvet Plate", SyntheticShape::Natural, 2.0, 2.0, 1.7, 0.0, 6000.0, 0.9, 104);
        add ("Dark Velvet Chamber", SyntheticShape::Natural, 2.0, 1.6, 0.6, 0.3, 4000.0, 0.8, 105);
        add ("Gated Room", SyntheticShape::Gated, 3.0, 3.0, 2.0, 0.2, 5000.0, 0.85, 106)->gateS = 0.32;
        add ("Gated Hall", SyntheticShape::Gated, 3.0, 3.0, 2.0, 0.5, 5000.0, 0.95, 107)->gateS = 0.6;
        add ("Reverse Swell", SyntheticShape::Reverse, 1.4, 1.2, 0.8, 0.0, 4000.0, 0.9, 108);
        add ("Reverse Long", SyntheticShape::Reverse, 3.0, 2.6, 1.6, 0.0, 4000.0, 0.95, 109);
        add ("Nonlinear Burst", SyntheticShape::Nonlinear, 3.0, 3.0, 2.0, 0.2, 5000.0, 0.9, 110)->gateS = 0.45;
        add ("Bloom Space", SyntheticShape::Bloom, 4.5, 4.0, 2.2, 0.0, 4000.0, 0.95, 111)->attackS = 0.4;
        add ("Sparse Grain", SyntheticShape::Natural, 1.8, 1.5, 1.0, 0.0, 300.0, 0.9, 112);
        return v;
    }();
    return list;
}

} // namespace zygote::reverb
