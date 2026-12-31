#include "DSP/Analysis/Space/Ear.h"

#include "DSP/Analysis/Space/EarWeights.h"
#include "DSP/Core/MathUtils.h"

#include <algorithm>
#include <cstring>
#include <mutex>

namespace zygote::reverb::space
{
Energies Energies::of (const Recording& x)
{
    Energies e;
    e.frames = std::max (0, (x.length() - kSize) / kHop + 1);
    e.middle.assign ((std::size_t) (e.frames * kBands), 0.0f);
    e.side = e.middle;
    std::vector<float> window ((std::size_t) kSize);
    for (int i = 0; i < kSize; ++i)
        window[(std::size_t) i] = (float) ((0.5 - 0.5 * std::cos (kTwoPi * i / kSize)) / std::sqrt (0.375 * kSize));
    int first[kBands], end[kBands];
    for (int b = 0; b < kBands; ++b)
    {
        first[b] = firstBin (b);
        end[b] = endBin (b);
    }
    const int parts = 8;
    forEach (parts, kThreads, [&] (int part) {
        RealFft<float> fft;
        fft.prepare (11);
        std::vector<float> in ((std::size_t) kSize);
        std::vector<std::complex<float>> out ((std::size_t) (kSize / 2 + 1));
        for (int t = part * e.frames / parts; t < (part + 1) * e.frames / parts; ++t)
            for (int c = 0; c < (x.stereo ? 2 : 1); ++c)
            {
                const float* l = x.channel[0].data() + (std::ptrdiff_t) t * kHop;
                const float* r = x.stereo ? x.channel[1].data() + (std::ptrdiff_t) t * kHop : l;
                for (int i = 0; i < kSize; ++i)
                    in[(std::size_t) i] = 0.70710678f * window[(std::size_t) i] * (c == 0 ? l[i] + r[i] : l[i] - r[i]);
                fft.forward (in.data(), out.data());
                float* row = (c == 0 ? e.middle : e.side).data() + (std::ptrdiff_t) t * kBands;
                for (int b = 0; b < kBands; ++b)
                    for (int k = first[b]; k < end[b]; ++k)
                        row[b] += std::norm (out[(std::size_t) k]);
            }
    });
    return e;
}

namespace
{
    /** The weights as numbers, unpacked once. */
    struct Network
    {
        struct Block
        {
            int dilation = 1;
            std::vector<float> time, timeBias, up, upBias, down, downBias, gain; // up: [in][2 inner], down: [inner][out], time: [tap][channel]
        };
        int width = 0, inner = 0;
        std::vector<float> enter, enterBias, leave, leaveBias; // [in][out]
        std::vector<Block> blocks;

        static float half (std::uint16_t h) noexcept
        {
            const std::uint32_t sign = (std::uint32_t) (h & 0x8000u) << 16, mantissa = h & 0x3FFu;
            const int exponent = (h >> 10) & 31;
            float f = 0.0f;
            if (exponent == 0)
                f = (float) mantissa * 5.9604645e-8f; // 2^-24
            else
            {
                const std::uint32_t bits = ((std::uint32_t) (exponent + 112) << 23) | (mantissa << 13);
                std::memcpy (&f, &bits, 4);
            }
            return sign != 0 ? -f : f;
        }

        Network()
        {
            const auto* bytes = reinterpret_cast<const unsigned char*> (kEarData);
            std::size_t at = 0;
            auto take = [&] (std::size_t n) {
                std::vector<float> v (n);
                for (auto& x : v)
                {
                    std::uint16_t h = 0;
                    std::memcpy (&h, bytes + 2 * at++, 2);
                    x = half (h);
                }
                return v;
            };
            width = kEarWidth;
            inner = kEarInner;
            const auto w = (std::size_t) width, m = (std::size_t) inner, in = (std::size_t) (3 * Energies::kBands * kEarPace), out = (std::size_t) (Energies::kBands * kEarPace);
            enter = take (in * w);
            enterBias = take (w);
            for (int k = 0; k < kEarBlocks; ++k)
            {
                Block b;
                b.dilation = kEarDilation[k];
                b.time = take ((std::size_t) kEarKernel * w);
                b.timeBias = take (w);
                b.up = take (w * 2 * m);
                b.upBias = take (2 * m);
                b.down = take (m * w);
                b.downBias = take (w);
                b.gain = take (w);
                blocks.push_back (std::move (b));
            }
            leave = take (w * out);
            leaveBias = take (out);
        }

        /** y = bias + x W, one frame. */
        static void multiply (const float* x, int in, const std::vector<float>& weight, const std::vector<float>& bias, float* y, int out) noexcept
        {
            std::copy_n (bias.data(), out, y);
            const float* w = weight.data();
            int i = 0;
            for (; i + 4 <= in; i += 4, w += 4 * (std::ptrdiff_t) out)
            {
                const float a = x[i], b = x[i + 1], c = x[i + 2], d = x[i + 3];
                const float *p = w, *q = w + out, *r = q + out, *s = r + out;
                for (int j = 0; j < out; ++j)
                    y[j] += a * p[j] + b * q[j] + c * r[j] + d * s[j];
            }
            for (; i < in; ++i, w += out)
                for (int j = 0; j < out; ++j)
                    y[j] += x[i] * w[j];
        }
    };

    const Network& network()
    {
        static const Network n;
        return n;
    }

    /** Digital silence, where a recording was cut or a gate shut it off, is nothing the ear has ever met: in its place it hears the quietest that
        the recording has, band by band, as if the pause had been left alone. */
    Energies withoutCuts (const Energies& e)
    {
        constexpr int kBands = Energies::kBands;
        std::vector<double> all ((std::size_t) e.frames, 0.0);
        for (int t = 0; t < e.frames; ++t)
            for (int b = 0; b < kBands; ++b)
                all[(std::size_t) t] += (double) e.middle[(std::size_t) (t * kBands + b)] + e.side[(std::size_t) (t * kBands + b)];
        const double least = 1.0e-14 * *std::max_element (all.begin(), all.end());
        const auto sounding = (std::size_t) std::count_if (all.begin(), all.end(), [least] (double v) { return v > least; });
        if (sounding == all.size() || sounding < 10)
            return e;
        Energies filled = e;
        for (auto* part : { &filled.middle, &filled.side })
            for (int b = 0; b < kBands; ++b)
            {
                std::vector<float> levels;
                for (int t = 0; t < e.frames; ++t)
                    if (all[(std::size_t) t] > least)
                        levels.push_back ((*part)[(std::size_t) (t * kBands + b)]);
                const auto k = (std::ptrdiff_t) (levels.size() / 20);
                std::nth_element (levels.begin(), levels.begin() + k, levels.end());
                for (int t = 0; t < e.frames; ++t)
                    if (all[(std::size_t) t] <= least)
                        (*part)[(std::size_t) (t * kBands + b)] = levels[(std::size_t) k];
            }
        return filled;
    }
} // namespace

bool Ear::available() noexcept { return kEarBlocks > 0; }

std::vector<float> Ear::directShare (const Energies& energies, const std::vector<float>* expected, Cancel cancel)
{
    constexpr int kBands = Energies::kBands;
    const auto cells = (std::size_t) (energies.frames * kBands);
    std::vector<float> share (cells, 1.0f);
    if (! available() || energies.frames == 0)
        return share;
    const auto e = withoutCuts (energies);
    const auto& net = network();
    // It takes kEarPace moments at a time; the last ones are held to fill the last step.
    const int width = net.width, pace = kEarPace, frames = (e.frames + pace - 1) / pace, inputs = 3 * kBands;

    // What it hears (ear.py, features()).
    float loudest = 0.0f;
    for (std::size_t i = 0; i < cells; ++i)
        loudest = std::max (loudest, e.middle[i] + e.side[i]);
    const float floor = 1.0e-8f * loudest + 1.0e-14f;
    std::vector<float> heard ((std::size_t) (e.frames * inputs)), mean (kBands, 0.0f);
    for (int t = 0; t < e.frames; ++t)
        for (int b = 0; b < kBands; ++b)
        {
            const auto i = (std::size_t) (t * kBands + b);
            const float total = e.middle[i] + e.side[i], level = std::log (total + floor);
            float* f = heard.data() + (std::ptrdiff_t) t * inputs;
            f[b] = level;
            mean[(std::size_t) b] += level / (float) e.frames;
            f[kBands + b] = std::log (e.side[i] / (total + floor) + 1.0e-3f) / 3.0f;
            f[2 * kBands + b] = expected == nullptr ? -1.5f : std::clamp (std::log (((*expected)[i] + floor) / (total + floor)), -4.5f, 3.0f) / 3.0f;
        }
    std::vector<float> x ((std::size_t) (frames * width)), y (x.size());
    const int parts = 16;
    auto rows = [&] (auto&& row) {
        forEach (parts, kThreads, [&] (int part) { row (part * frames / parts, (part + 1) * frames / parts); });
    };
    rows ([&] (int from, int to) {
        std::vector<float> in ((std::size_t) (inputs * pace));
        for (int t = from; t < to; ++t)
        {
            for (int p = 0; p < pace; ++p)
            {
                const float* f = heard.data() + (std::ptrdiff_t) std::min (t * pace + p, e.frames - 1) * inputs;
                for (int k = 0; k < inputs; ++k)
                    in[(std::size_t) (k * pace + p)] = k < kBands ? (f[k] - mean[(std::size_t) k]) / 3.0f : f[k];
            }
            Network::multiply (in.data(), inputs * pace, net.enter, net.enterBias, x.data() + (std::ptrdiff_t) t * width, width);
        }
    });
    for (const auto& block : net.blocks)
    {
        if (cancelled (cancel))
            return share;
        rows ([&] (int from, int to) {
            for (int t = from; t < to; ++t) // every frame to the same size
            {
                const float* in = x.data() + (std::ptrdiff_t) t * width;
                float* out = y.data() + (std::ptrdiff_t) t * width;
                float sum = 0.0f;
                for (int c = 0; c < width; ++c)
                    sum += in[c] * in[c];
                const float g = 1.0f / std::sqrt (sum / (float) width + 1.0e-5f);
                for (int c = 0; c < width; ++c)
                    out[c] = g * in[c];
            }
        });
        rows ([&] (int from, int to) {
            std::vector<float> now ((std::size_t) width), wide ((std::size_t) (2 * net.inner)), back ((std::size_t) width);
            for (int t = from; t < to; ++t)
            {
                std::copy (block.timeBias.begin(), block.timeBias.end(), now.begin());
                for (int k = 0; k < kEarKernel; ++k)
                {
                    const int at = t + (k - kEarKernel / 2) * block.dilation;
                    if (at < 0 || at >= frames)
                        continue;
                    const float *in = y.data() + (std::ptrdiff_t) at * width, *w = block.time.data() + (std::ptrdiff_t) k * width;
                    for (int c = 0; c < width; ++c)
                        now[(std::size_t) c] += w[c] * in[c];
                }
                Network::multiply (now.data(), width, block.up, block.upBias, wide.data(), 2 * net.inner);
                for (int c = 0; c < net.inner; ++c)
                    wide[(std::size_t) c] /= 1.0f + std::exp (-wide[(std::size_t) (net.inner + c)]);
                Network::multiply (wide.data(), net.inner, block.down, block.downBias, back.data(), width);
                float* out = x.data() + (std::ptrdiff_t) t * width;
                for (int c = 0; c < width; ++c)
                    out[c] += block.gain[(std::size_t) c] * back[(std::size_t) c];
            }
        });
    }
    rows ([&] (int from, int to) {
        std::vector<float> out ((std::size_t) (kBands * pace));
        for (int t = from; t < to; ++t)
        {
            Network::multiply (x.data() + (std::ptrdiff_t) t * width, width, net.leave, net.leaveBias, out.data(), kBands * pace);
            for (int p = 0; p < pace && t * pace + p < e.frames; ++p)
                for (int b = 0; b < kBands; ++b)
                    share[(std::size_t) ((t * pace + p) * kBands + b)] = 1.0f / (1.0f + std::exp (-out[(std::size_t) (b * pace + p)]));
        }
    });
    return share;
}
} // namespace zygote::reverb::space
