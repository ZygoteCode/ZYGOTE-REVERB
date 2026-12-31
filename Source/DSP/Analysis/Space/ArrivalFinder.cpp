#include "DSP/Analysis/Space/ArrivalFinder.h"

#include "DSP/Core/MathUtils.h"

#include <algorithm>
#include <cmath>

namespace zygote::reverb::space
{
namespace
{
    constexpr int kReach = Arrival::kSteps, kAround = 5; // steps either way; frames either way for the level of the moment
    constexpr int kLanes = 8;

    /** sum of w conj (a) b over n frames, real and imaginary parts apart. */
    void correlate (const float* ar, const float* ai, const float* br, const float* bi, int n, double& re, double& im) noexcept
    {
        float r[kLanes] {}, i[kLanes] {};
        int t = 0;
        for (; t + kLanes <= n; t += kLanes)
            for (int k = 0; k < kLanes; ++k)
            {
                r[k] += ar[t + k] * br[t + k] + ai[t + k] * bi[t + k];
                i[k] += ar[t + k] * bi[t + k] - ai[t + k] * br[t + k];
            }
        for (; t < n; ++t)
        {
            r[0] += ar[t] * br[t] + ai[t] * bi[t];
            i[0] += ar[t] * bi[t] - ai[t] * br[t];
        }
        re = im = 0.0;
        for (int k = 0; k < kLanes; ++k)
        {
            re += r[k];
            im += i[k];
        }
    }

    /** Solves H g = b, H Hermitian and positive (its lower half is given), by Cholesky's decomposition. */
    void solve (std::vector<std::complex<double>>& h, std::vector<std::complex<double>>& b, int n)
    {
        for (int j = 0; j < n; ++j)
        {
            auto* row = h.data() + (std::ptrdiff_t) j * n;
            double d = row[j].real();
            for (int k = 0; k < j; ++k)
                d -= std::norm (row[k]);
            const double root = std::sqrt (std::max (d, 1.0e-300));
            row[j] = root;
            for (int i = j + 1; i < n; ++i)
            {
                auto* below = h.data() + (std::ptrdiff_t) i * n;
                double re = below[j].real(), im = below[j].imag();
                for (int k = 0; k < j; ++k) // below[k] conj (row[k])
                {
                    re -= below[k].real() * row[k].real() + below[k].imag() * row[k].imag();
                    im -= below[k].imag() * row[k].real() - below[k].real() * row[k].imag();
                }
                below[j] = { re / root, im / root };
            }
        }
        for (int i = 0; i < n; ++i)
        {
            const auto* row = h.data() + (std::ptrdiff_t) i * n;
            auto v = b[(std::size_t) i];
            for (int k = 0; k < i; ++k)
                v -= row[k] * b[(std::size_t) k];
            b[(std::size_t) i] = v / row[i].real();
        }
        for (int i = n - 1; i >= 0; --i)
        {
            auto v = b[(std::size_t) i];
            for (int k = i + 1; k < n; ++k)
                v -= std::conj (h[(std::size_t) (k * n + i)]) * b[(std::size_t) k];
            b[(std::size_t) i] = v / h[(std::size_t) (i * n + i)].real();
        }
    }

    /** Mean of |z|^2 around each frame. */
    void level (const std::vector<float>& re, const std::vector<float>& im, int n, std::vector<float>& out)
    {
        std::vector<double> sum ((std::size_t) n + 1, 0.0);
        for (int t = 0; t < n; ++t)
            sum[(std::size_t) t + 1] = sum[(std::size_t) t] + (double) re[(std::size_t) t] * re[(std::size_t) t] + (double) im[(std::size_t) t] * im[(std::size_t) t];
        for (int t = 0; t < n; ++t)
            out[(std::size_t) t] = (float) ((sum[(std::size_t) std::min (n, t + kAround + 1)] - sum[(std::size_t) std::max (0, t - kAround)]) / (2 * kAround + 1));
    }
} // namespace

Arrival findArrival (const Recording& x, Cancel cancel)
{
    const ScopedFlushDenormals quick;
    Arrival a;
    Spectra m, s;
    for (auto* p : { &m, &s })
    {
        p->log2Size = 9;
        p->hop = 256;
        p->first = 4;
        p->bins = 57;
    }
    std::vector<float> middle (x.channel[0]);
    if (x.stereo)
    {
        std::vector<float> side (x.channel[0]);
        double all = 0.0, apart = 0.0;
        for (std::size_t i = 0; i < side.size(); ++i)
        {
            middle[i] = 0.5f * (x.channel[0][i] + x.channel[1][i]);
            side[i] = 0.5f * (x.channel[0][i] - x.channel[1][i]);
            all += (double) middle[i] * middle[i];
            apart += (double) side[i] * side[i];
        }
        a.fromSide = apart > 1.0e-5 * all;
        if (a.fromSide)
            s.analyse (side);
    }
    m.analyse (middle);
    const auto& target = a.fromSide ? s : m;
    const int frames = m.frames, n = frames - 2 * kReach;
    if (n < 4 * kReach || cancelled (cancel))
        return a;
    // Moments with a cut anywhere in sight say nothing: what they answer to is gone. Prefix sums of the cuts, then the rest.
    std::vector<int> cuts ((std::size_t) frames + 1, 0);
    {
        std::vector<double> all ((std::size_t) frames, 0.0);
        for (int t = 0; t < frames; ++t)
            for (int k = 0; k < m.bins; ++k)
                all[(std::size_t) t] += std::norm (m.value[(std::size_t) (t * m.bins + k)]) + (a.fromSide ? std::norm (s.value[(std::size_t) (t * m.bins + k)]) : 0.0f);
        const auto cut = cutsOf (all, (1 << m.log2Size) / m.hop);
        for (int t = 0; t < frames; ++t)
            cuts[(std::size_t) t + 1] = cuts[(std::size_t) t] + cut[(std::size_t) t];
    }
    std::vector<char> usable ((std::size_t) n);
    int left = 0;
    for (int t = 0; t < n; ++t)
        left += usable[(std::size_t) t] = cuts[(std::size_t) (t + 2 * kReach + 1)] == cuts[(std::size_t) t] ? 1 : 0;
    if (left < 4 * kReach) // (hardly anything between the cuts: at least not the silence itself)
        for (int t = 0; t < n; ++t)
            usable[(std::size_t) t] = cuts[(std::size_t) (t + kReach + 1)] == cuts[(std::size_t) (t + kReach)] ? 1 : 0;
    std::vector<int> lags;
    for (int l = -kReach; l <= kReach; ++l)
        if (l != 0 || a.fromSide)
            lags.push_back (l);
    const int unknown = (int) lags.size();
    constexpr int kEvery = 2; // (neighbouring bins see much the same)
    const int used = (m.bins + kEvery - 1) / kEvery;
    std::vector<double> logPast ((std::size_t) (used * kReach)), logFuture (logPast);
    forEach (used, kThreads, [&] (int which) {
        if (cancelled (cancel))
            return;
        const int bin = which * kEvery;
        const auto length = (std::size_t) n;
        std::vector<float> mr ((std::size_t) frames), mi (mr), zr (length), zi (length), power (length), er, ei, w (length);
        for (int t = 0; t < frames; ++t)
        {
            mr[(std::size_t) t] = m.value[(std::size_t) (t * m.bins + bin)].real();
            mi[(std::size_t) t] = m.value[(std::size_t) (t * m.bins + bin)].imag();
        }
        for (int t = 0; t < n; ++t)
        {
            zr[(std::size_t) t] = target.value[(std::size_t) ((t + kReach) * m.bins + bin)].real();
            zi[(std::size_t) t] = target.value[(std::size_t) ((t + kReach) * m.bins + bin)].imag();
        }
        level (zr, zi, n, power);
        std::vector<std::complex<double>> h ((std::size_t) (unknown * unknown)), g ((std::size_t) unknown);
        std::vector<float> ar ((std::size_t) (unknown * n)), ai (ar);
        for (int round = 0; round < 2; ++round)
        {
            double mean = 0.0;
            for (int t = 0; t < n; ++t)
                mean += usable[(std::size_t) t] != 0 ? power[(std::size_t) t] / (double) n : 0.0;
            const float quiet = (float) (1.0e-5 * mean + 1.0e-20);
            for (int t = 0; t < n; ++t)
                w[(std::size_t) t] = usable[(std::size_t) t] != 0 ? 1.0f / (power[(std::size_t) t] + quiet) : 0.0f;
            for (int i = 0; i < unknown; ++i)
            {
                const int from = kReach - lags[(std::size_t) i];
                float *p = ar.data() + (std::ptrdiff_t) i * n, *q = ai.data() + (std::ptrdiff_t) i * n;
                for (int t = 0; t < n; ++t)
                {
                    p[t] = w[(std::size_t) t] * mr[(std::size_t) (from + t)];
                    q[t] = w[(std::size_t) t] * mi[(std::size_t) (from + t)];
                }
            }
            double trace = 0.0;
            for (int i = 0; i < unknown; ++i)
            {
                double re = 0.0, im = 0.0;
                for (int j = 0; j <= i; ++j)
                {
                    const int from = kReach - lags[(std::size_t) j];
                    correlate (ar.data() + (std::ptrdiff_t) i * n, ai.data() + (std::ptrdiff_t) i * n, mr.data() + from, mi.data() + from, n, re, im);
                    h[(std::size_t) (i * unknown + j)] = { re, im };
                }
                trace += re;
                correlate (ar.data() + (std::ptrdiff_t) i * n, ai.data() + (std::ptrdiff_t) i * n, zr.data(), zi.data(), n, re, im);
                g[(std::size_t) i] = { re, im };
            }
            for (int i = 0; i < unknown; ++i)
                h[(std::size_t) (i * unknown + i)] += 1.0e-4 * trace / unknown + 1.0e-20;
            solve (h, g, unknown);
            if (round == 1)
                break;
            er = zr;
            ei = zi;
            for (int i = 0; i < unknown; ++i)
            {
                const float gr = (float) g[(std::size_t) i].real(), gi = (float) g[(std::size_t) i].imag();
                const float *p = mr.data() + kReach - lags[(std::size_t) i], *q = mi.data() + kReach - lags[(std::size_t) i];
                for (int t = 0; t < n; ++t)
                {
                    er[(std::size_t) t] -= gr * p[t] - gi * q[t];
                    ei[(std::size_t) t] -= gr * q[t] + gi * p[t];
                }
            }
            level (er, ei, n, power);
        }
        for (int i = 0; i < unknown; ++i)
            if (const int l = lags[(std::size_t) i]; l != 0)
                (l > 0 ? logPast : logFuture)[(std::size_t) (which * kReach + std::abs (l) - 1)] = std::log (std::norm (g[(std::size_t) i]) + 1.0e-9);
    });
    if (cancelled (cancel))
        return a;
    double past = 0.0, future = 0.0;
    for (int k = 0; k < kReach; ++k)
    {
        double p = 0.0, f = 0.0;
        for (int bin = 0; bin < used; ++bin)
        {
            p += logPast[(std::size_t) (bin * kReach + k)] / used;
            f += logFuture[(std::size_t) (bin * kReach + k)] / used;
        }
        p = std::exp (p);
        f = std::exp (f);
        past += p;
        future += f;
        a.energy[(std::size_t) k] = std::max (p - f, 0.0);
    }
    a.clearness = past / (future + 1.0e-12);
    return a;
}
} // namespace zygote::reverb::space
