#include "DSP/Analysis/Space/SpaceSignal.h"

#include "DSP/Convolution/IrTools.h"
#include "DSP/Core/MathUtils.h"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace zygote::reverb::space
{
namespace
{
    std::vector<float> hann (int n)
    {
        std::vector<float> w ((std::size_t) n);
        for (int i = 0; i < n; ++i)
            w[(std::size_t) i] = (float) (0.5 - 0.5 * std::cos (kTwoPi * i / n));
        return w;
    }

    /** First sample of the stretch of `length` samples to listen to. */
    std::size_t startOf (const std::vector<std::vector<float>>& x, std::size_t length, double fs)
    {
        const std::size_t n = x[0].size(), step = std::max<std::size_t> (1, (std::size_t) (0.02 * fs));
        if (n <= length)
            return 0;
        std::vector<double> level;
        for (std::size_t a = 0; a + step <= n; a += step)
        {
            double e = 1.0e-12;
            for (const auto& c : x)
                for (std::size_t i = a; i < a + step; ++i)
                    e += (double) c[i] * c[i];
            level.push_back (10.0 * std::log10 (e / (double) step));
        }
        return bestStretch (level, length / step) * step;
    }
} // namespace

std::size_t bestStretch (const std::vector<double>& level, std::size_t length)
{
    if (level.size() <= length)
        return 0;
    const double loudest = *std::max_element (level.begin(), level.end());
    std::vector<double> sum (level.size() + 1, 0.0);
    for (std::size_t k = 0; k < level.size(); ++k)
    {
        const double later = level[std::min (k + 10, level.size() - 1)]; // 0.2 s on
        const double fall = level[k] > loudest - 40.0 ? std::clamp (level[k] - std::max (later, loudest - 60.0), 0.0, 30.0) : 0.0;
        sum[k + 1] = sum[k] + fall;
    }
    std::size_t best = 0;
    for (std::size_t k = 0; k + length <= level.size(); ++k)
        if (sum[k + length] - sum[k] > sum[best + length] - sum[best] + 1.0e-9)
            best = k;
    return best;
}

std::vector<char> cutsOf (const std::vector<double>& energy, int overlap)
{
    const int n = (int) energy.size();
    std::vector<char> cut (energy.size(), 0);
    if (n == 0)
        return cut;
    const double loudest = *std::max_element (energy.begin(), energy.end());
    auto silent = [&] (int t) { return energy[(std::size_t) t] <= 1.0e-14 * loudest; };
    for (int a = 0, b = 0; a < n; a = b)
    {
        for (b = a + 1; b < n && silent (b) == silent (a); ++b) {}
        if (! silent (a))
            continue;
        double before = 0.0; // of the last moments that hold nothing of the silence yet
        for (int t = std::max (0, a - overlap - 2); t <= a - overlap; ++t)
            before = std::max (before, energy[(std::size_t) t]);
        if (a > 0 && b < n && before < 1.0e-6 * loudest)
            continue; // it has died away by itself
        // (The moments that hold a part of it seem to die away in no time.)
        std::fill (cut.begin() + std::max (0, a - overlap + 1), cut.begin() + b, (char) 1);
    }
    return cut;
}

Recording Recording::from (const std::vector<std::vector<float>>& channels, double fs, double mostSeconds)
{
    const ScopedFlushDenormals quick;
    Recording r;
    if (channels.empty() || channels[0].empty() || fs <= 0.0)
        return r;
    const std::size_t length = std::min (channels[0].size(), (std::size_t) (mostSeconds * fs)), start = startOf (channels, length, fs);
    const int count = std::min<int> (2, (int) channels.size());
    forEach (count, 2, [&] (int c) {
        const auto& x = channels[(std::size_t) c];
        std::vector<float> part (x.begin() + (std::ptrdiff_t) std::min (start, x.size()), x.begin() + (std::ptrdiff_t) std::min (start + length, x.size()));
        part.resize (length, 0.0f);
        for (float& v : part)
            if (! std::isfinite (v))
                v = 0.0f;
        r.channel[c] = resampleOffline (part, fs, kRate);
    });
    if (count == 2)
    {
        r.channel[1].resize (r.channel[0].size(), 0.0f);
        double left = 0.0, right = 0.0, cross = 0.0;
        for (std::size_t i = 0; i < r.channel[0].size(); ++i)
        {
            const double a = r.channel[0][i], b = r.channel[1][i];
            left += a * a;
            right += b * b;
            cross += a * b;
        }
        // One sound at two levels has no sides: a mono recording, panned or not, or with one channel silent or upside down. The louder one tells all.
        r.stereo = left * right - cross * cross > 1.0e-6 * (left + right) * (left + right);
        if (! r.stereo && right > left)
            std::swap (r.channel[0], r.channel[1]);
    }
    if (! r.stereo)
        r.channel[1].clear();
    double e = 0.0;
    for (const auto& c : r.channel)
        for (const float v : c)
            e += (double) v * v;
    const double g = e > 0.0 ? 0.1 / std::sqrt (e / ((double) r.length() * r.numChannels())) : 1.0;
    for (auto& c : r.channel)
        for (float& v : c)
            v = (float) (g * v);
    return r;
}

void Spectra::analyse (const std::vector<float>& x, double lag)
{
    const int size = 1 << log2Size, whole = (int) std::floor (lag);
    frames = std::max (0, ((int) x.size() - size) / hop + 1);
    value.assign ((std::size_t) frames * (std::size_t) bins, {});
    const auto window = hann (size);
    std::vector<std::complex<float>> turn ((std::size_t) bins);
    for (int k = 0; k < bins; ++k)
        turn[(std::size_t) k] = std::polar (1.0f, (float) (-kTwoPi * (first + k) * (lag - whole) / size));
    const int parts = 8;
    forEach (parts, kThreads, [&] (int part) {
        RealFft<float> fft;
        fft.prepare (log2Size);
        std::vector<float> in ((std::size_t) size);
        std::vector<std::complex<float>> out ((std::size_t) (size / 2 + 1));
        for (int t = part * frames / parts; t < (part + 1) * frames / parts; ++t)
        {
            const std::ptrdiff_t from = (std::ptrdiff_t) t * hop - whole;
            for (int i = 0; i < size; ++i)
            {
                const std::ptrdiff_t at = from + i;
                in[(std::size_t) i] = at >= 0 && at < (std::ptrdiff_t) x.size() ? window[(std::size_t) i] * x[(std::size_t) at] : 0.0f;
            }
            fft.forward (in.data(), out.data());
            auto* v = value.data() + (std::ptrdiff_t) t * bins;
            for (int k = 0; k < bins; ++k)
                v[k] = out[(std::size_t) (first + k)] * turn[(std::size_t) k];
        }
    });
}

Recording whitened (const Recording& x)
{
    const ScopedFlushDenormals quick;
    constexpr int kOrder = 11, kSize = 1 << kOrder, kHop = kSize / 4, kBins = kSize / 2 + 1, kAround = 12;
    const int channels = x.numChannels(), n = x.length(), frames = (n + kSize) / kHop + 1;
    const auto window = hann (kSize);
    std::vector<std::vector<std::complex<float>>> spectra ((std::size_t) channels);
    forEach (channels, 2, [&] (int c) {
        auto& s = spectra[(std::size_t) c];
        s.resize ((std::size_t) frames * kBins);
        RealFft<float> fft;
        fft.prepare (kOrder);
        std::vector<float> in (kSize);
        for (int t = 0; t < frames; ++t)
        {
            const int from = t * kHop - kSize / 2;
            for (int i = 0; i < kSize; ++i)
                in[(std::size_t) i] = from + i >= 0 && from + i < n ? window[(std::size_t) i] * x.channel[c][(std::size_t) (from + i)] : 0.0f;
            fft.forward (in.data(), s.data() + (std::ptrdiff_t) t * kBins);
        }
    });
    // The level of each bin over +- 12 frames, never less than 50 dB below its mean over the recording.
    std::vector<double> mean (kBins, 0.0);
    double highest = 0.0;
    for (const auto& s : spectra)
        for (int t = 0; t < frames; ++t)
            for (int k = 0; k < kBins; ++k)
            {
                const double p = std::norm (s[(std::size_t) (t * kBins + k)]);
                mean[(std::size_t) k] += p / frames;
                highest = std::max (highest, p);
            }
    std::vector<double> sum (kBins, 0.0), floor (kBins);
    for (int k = 0; k < kBins; ++k)
    {
        double e = 0.0;
        for (int j = k - 8; j <= k + 8; ++j)
            e += mean[(std::size_t) std::clamp (j, 0, kBins - 1)] / 17.0;
        floor[(std::size_t) k] = 1.0e-5 * e + 1.0e-12 * highest + 1.0e-30;
    }
    auto add = [&] (int t, double sign) {
        t = std::clamp (t, 0, frames - 1);
        for (const auto& s : spectra)
            for (int k = 0; k < kBins; ++k)
                sum[(std::size_t) k] += sign * std::norm (s[(std::size_t) (t * kBins + k)]);
    };
    for (int t = -kAround; t <= kAround; ++t)
        add (t, 1.0);
    std::vector<float> gain ((std::size_t) frames * kBins);
    for (int t = 0; t < frames; ++t)
    {
        for (int k = 0; k < kBins; ++k)
            gain[(std::size_t) (t * kBins + k)] = (float) (1.0 / std::sqrt (std::max (sum[(std::size_t) k], 0.0) / (2 * kAround + 1) + floor[(std::size_t) k]));
        add (t + kAround + 1, 1.0);
        add (t - kAround, -1.0);
    }
    Recording y;
    y.stereo = x.stereo;
    forEach (channels, 2, [&] (int c) {
        auto& s = spectra[(std::size_t) c];
        y.channel[c].assign ((std::size_t) n, 0.0f);
        RealFft<float> fft;
        fft.prepare (kOrder);
        std::vector<float> out (kSize);
        for (int t = 0; t < frames; ++t)
        {
            auto* bin = s.data() + (std::ptrdiff_t) t * kBins;
            for (int k = 0; k < kBins; ++k)
                bin[k] *= gain[(std::size_t) (t * kBins + k)];
            fft.inverse (bin, out.data());
            const int from = t * kHop - kSize / 2;
            for (int i = std::max (0, -from); i < std::min (kSize, n - from); ++i)
                y.channel[c][(std::size_t) (from + i)] += out[(std::size_t) i] * window[(std::size_t) i] / 1.5f; // sum of the squared windows
        }
    });
    return y;
}

void Complexity::add (const std::complex<float>* left, const std::complex<float>* right, const float* floorLeft, const float* floorRight) noexcept
{
    double *a = sum.data(), *b = a + bins + 1, *c = b + bins + 1, *d = c + bins + 1;
    a[0] = b[0] = c[0] = d[0] = 0.0;
    for (int k = 0; k < bins; ++k)
        a[k + 1] = a[k] + (double) std::norm (left[k]);
    if (right != nullptr)
        for (int k = 0; k < bins; ++k)
        {
            const auto l = left[k], r = right[k];
            b[k + 1] = b[k] + (double) std::norm (r);
            c[k + 1] = c[k] + (double) (l.real() * r.real() + l.imag() * r.imag());
            d[k + 1] = d[k] + (double) (l.imag() * r.real() - l.real() * r.imag());
        }
    for (int k = 0; k < bins; ++k)
    {
        const int from = std::max (0, k - reach), to = std::min (bins, k + reach + 1);
        const double unit = 1.0 / (to - from), l = (a[to] - a[from]) * unit + floorLeft[k];
        if (right == nullptr)
        {
            row[(std::size_t) k] = (float) l;
            continue;
        }
        const double r = (b[to] - b[from]) * unit + floorRight[k], x = (c[to] - c[from]) * unit, y = (d[to] - d[from]) * unit;
        row[(std::size_t) k] = (float) std::max (l * r - x * x - y * y, (double) floorLeft[k] * floorRight[k]);
    }
    LogSum logs;
    logs.add (row.data(), bins);
    total += right == nullptr ? logs.get() : 0.5 * logs.get();
    count += bins;
}

std::vector<double> minimise (const std::vector<double>& start, const std::vector<double>& step, int evaluations,
                              const std::function<double (const std::vector<double>&)>& f, double* least)
{
    const std::size_t n = start.size();
    std::vector<std::vector<double>> p (n + 1, start);
    std::vector<double> v (n + 1);
    for (std::size_t i = 0; i < n; ++i)
        p[i + 1][i] += step[i];
    for (std::size_t i = 0; i <= n; ++i)
        v[i] = f (p[i]);
    int used = (int) n + 1;
    std::vector<std::size_t> order (n + 1);
    while (used < evaluations)
    {
        std::iota (order.begin(), order.end(), std::size_t { 0 });
        std::sort (order.begin(), order.end(), [&] (std::size_t a, std::size_t b) { return v[a] < v[b]; });
        const std::size_t best = order[0], worst = order[n], second = order[n - 1];
        if (std::abs (v[worst] - v[best]) < 1.0e-9 * (1.0 + std::abs (v[best])))
            break;
        std::vector<double> centre (n, 0.0);
        for (std::size_t i = 0; i <= n; ++i)
            if (i != worst)
                for (std::size_t k = 0; k < n; ++k)
                    centre[k] += p[i][k] / (double) n;
        auto along = [&] (double t) {
            std::vector<double> q (n);
            for (std::size_t k = 0; k < n; ++k)
                q[k] = centre[k] + t * (centre[k] - p[worst][k]);
            return q;
        };
        auto a = along (1.0);
        const double va = f (a);
        ++used;
        if (va < v[best])
        {
            auto b = along (2.0);
            const double vb = f (b);
            ++used;
            p[worst] = vb < va ? b : a;
            v[worst] = std::min (va, vb);
        }
        else if (va < v[second])
        {
            p[worst] = a;
            v[worst] = va;
        }
        else
        {
            auto b = along (va < v[worst] ? 0.5 : -0.5);
            const double vb = f (b);
            ++used;
            if (vb < std::min (va, v[worst]))
            {
                p[worst] = b;
                v[worst] = vb;
            }
            else
                for (std::size_t i = 0; i <= n; ++i)
                    if (i != best)
                    {
                        for (std::size_t k = 0; k < n; ++k)
                            p[i][k] = 0.5 * (p[i][k] + p[best][k]);
                        v[i] = f (p[i]);
                        ++used;
                    }
        }
    }
    const auto at = (std::size_t) (std::min_element (v.begin(), v.end()) - v.begin());
    if (least != nullptr)
        *least = v[at];
    return p[at];
}
} // namespace zygote::reverb::space
