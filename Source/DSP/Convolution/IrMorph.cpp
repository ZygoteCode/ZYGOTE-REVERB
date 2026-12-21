#include "DSP/Convolution/IrMorph.h"

#include "DSP/Core/Fft.h"
#include "DSP/Core/MathUtils.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <vector>

namespace zygote::reverb
{
namespace
{
    constexpr int kBands = 10;
    constexpr double kLowest = 31.25; // octave centres 31.25 Hz .. 16 kHz

    /** Weight of band k at f: 1 at its centre, a raised cosine down to 0 at the neighbours' centres
        (the outer bands extend to DC and Nyquist). The weights of all bands add up to 1. */
    double bandWeight (int k, double f) noexcept
    {
        const double p = std::clamp (std::log2 (std::max (f, 1.0) / kLowest), 0.0, (double) (kBands - 1));
        const double d = std::abs (p - k);
        return d >= 1.0 ? 0.0 : 0.5 + 0.5 * std::cos (kPi * d);
    }

    std::vector<std::vector<float>> withChannels (const IrData& ir, int channels, int length)
    {
        std::vector<std::vector<float>> out ((std::size_t) channels, std::vector<float> ((std::size_t) length, 0.0f));
        auto copy = [&] (std::size_t from, std::size_t to) { std::copy (ir.channels[from].begin(), ir.channels[from].end(), out[to].begin()); };
        const std::size_t have = ir.channels.size();
        if (have >= 4 && channels == 4)
            for (std::size_t c = 0; c < 4; ++c)
                copy (c, c);
        else
        {
            copy (0, 0); // left (or mono) and right; the cross paths of a true-stereo pair stay silent
            copy (have >= 2 ? 1 : 0, channels == 4 ? 3 : 1);
        }
        return out;
    }

    /** Smoothed energy envelope (all channels together), continued with its own decay after `end`. */
    std::vector<double> envelope (const std::vector<std::vector<float>>& x, int end, int halfWindow)
    {
        const int n = (int) x[0].size();
        std::vector<double> sum ((std::size_t) n + 1, 0.0), e ((std::size_t) n);
        for (int i = 0; i < n; ++i)
        {
            double p = 0.0;
            for (const auto& c : x)
                p += (double) c[(std::size_t) i] * c[(std::size_t) i];
            sum[(std::size_t) i + 1] = sum[(std::size_t) i] + p;
        }
        for (int i = 0; i < n; ++i)
        {
            const int lo = std::max (0, i - halfWindow), hi = std::min (n, i + halfWindow + 1);
            e[(std::size_t) i] = std::sqrt (std::max (0.0, sum[(std::size_t) hi] - sum[(std::size_t) lo]) / (hi - lo));
        }
        // Decay rate between 40 % and 85 % of the response (dB per sample, at least 6 dB per second
        // of a 48 kHz response), from the energies of two windows.
        const int a = (int) (0.40 * end), b = (int) (0.85 * end), w = std::max (1, end / 10);
        const double ea = sum[(std::size_t) std::min (n, a + w)] - sum[(std::size_t) a], eb = sum[(std::size_t) std::min (n, b + w)] - sum[(std::size_t) b];
        double step = ea > 0.0 && eb > 0.0 ? std::log (eb / ea) / (2.0 * std::max (1, b - a)) : -1.0e-3;
        step = std::min (step, -1.5e-5);
        const int from = std::clamp ((int) (0.9 * end), 0, n - 1);
        double level = e[(std::size_t) from];
        for (int i = from + 1; i < n; ++i)
        {
            level *= std::exp (step);
            e[(std::size_t) i] = level;
        }
        return e;
    }
} // namespace

IrData morphImpulseResponses (const IrData& a, const IrData& b, double amount)
{
    const double m = clamp01 (amount);
    if (m <= 0.0 || b.length() == 0)
        return a;
    if (m >= 1.0 || a.length() == 0)
        return b;

    const int length = std::max (a.length(), b.length());
    const int channels = std::max (a.channels.size(), b.channels.size()) >= 4 ? 4 : 2;
    const double fs = a.sampleRate;
    int order = 8;
    while ((1 << order) < length + (int) (0.1 * fs) && order < 21) // room for the filters' tails
        ++order;
    const int n = 1 << order, bins = n / 2 + 1;
    const int kept = std::min (length, n);
    RealFft<float> fft;
    fft.prepare (order);

    using Spectrum = std::vector<std::complex<float>>;
    std::vector<float> frame ((std::size_t) n);
    std::vector<std::vector<Spectrum>> spectra (2);
    for (int s = 0; s < 2; ++s)
        for (const auto& c : withChannels (s == 0 ? a : b, channels, length))
        {
            std::fill (frame.begin(), frame.end(), 0.0f);
            std::copy (c.begin(), c.begin() + kept, frame.begin());
            spectra[(std::size_t) s].emplace_back ((std::size_t) bins);
            fft.forward (frame.data(), spectra[(std::size_t) s].back().data());
        }

    IrData out;
    out.sampleRate = fs;
    out.channels.assign ((std::size_t) channels, std::vector<float> ((std::size_t) length, 0.0f));
    const double ca = std::cos (0.5 * kPi * m), cb = std::sin (0.5 * kPi * m);
    std::vector<float> weight ((std::size_t) bins);
    Spectrum filtered ((std::size_t) bins);
    for (int k = 0; k < kBands; ++k)
    {
        const double centre = kLowest * std::exp2 (k);
        if (centre * 0.5 > 0.5 * fs)
            break;
        for (int i = 0; i < bins; ++i)
            weight[(std::size_t) i] = (float) bandWeight (k, i * fs / n);
        const int halfWindow = (int) (std::max (0.004, 2.0 / centre) * fs);
        std::vector<std::vector<float>> band[2];
        std::vector<double> e[2];
        for (std::size_t s = 0; s < 2; ++s)
        {
            for (const auto& X : spectra[s])
            {
                for (std::size_t i = 0; i < (std::size_t) bins; ++i)
                    filtered[i] = X[i] * weight[i];
                fft.inverse (filtered.data(), frame.data());
                band[s].emplace_back (frame.begin(), frame.begin() + kept);
            }
            e[s] = envelope (band[s], std::min (kept, (s == 0 ? a : b).length()), halfWindow);
        }
        for (int i = 0; i < kept; ++i)
        {
            const auto t = (std::size_t) i;
            const double ea = std::max (e[0][t], 1.0e-12), eb = std::max (e[1][t], 1.0e-12);
            // A response that has ended has no fine structure to offer: the other one fills in.
            const double pa = i < a.length() ? ca * ca : 0.0, pb = i < b.length() ? cb * cb : 0.0;
            const double level = std::exp ((1.0 - m) * std::log (ea) + m * std::log (eb)) / std::sqrt (std::max (pa + pb, 1.0e-6));
            const double ga = pa > 0.0 ? ca / ea : 0.0, gb = pb > 0.0 ? cb / eb : 0.0;
            for (std::size_t c = 0; c < (std::size_t) channels; ++c)
                out.channels[c][t] += (float) (level * (ga * band[0][c][t] + gb * band[1][c][t]));
        }
    }
    return out;
}

} // namespace zygote::reverb
