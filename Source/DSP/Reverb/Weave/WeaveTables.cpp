// Shared tables of the woven tail: the designed sequence, its partition spectra and the bands of its beginnings.
#include "DSP/Reverb/Weave/WeaveTables.h"

#include "DSP/Core/MathUtils.h"
#include "DSP/Core/Random.h"

#include <cstring>
#include <map>
#include <mutex>

namespace zygote::reverb::weave
{
namespace
{
    int scaleForRate (double fs) noexcept { return fs < 60000.0 ? 1 : (fs < 120000.0 ? 2 : 4); }

    std::size_t wrap (std::ptrdiff_t i, std::size_t n) noexcept
    {
        const auto m = i % (std::ptrdiff_t) n;
        return (std::size_t) (m < 0 ? m + (std::ptrdiff_t) n : m);
    }

    /** Twice the rate: the sequence below the old limit of 0.5, noise that continues it above (nobody hears it, but what
        follows the reverb may expect a full band). */
    std::vector<Complex> doubled (const std::vector<Complex>& x)
    {
        constexpr int kHalf = 48; // half-band low-pass, windowed sinc
        double tap[kHalf];
        double sum = 0.0;
        for (int k = 0; k < kHalf; ++k)
        {
            const double t = k + 0.5, w = 0.42 + 0.5 * std::cos (kPi * t / kHalf) + 0.08 * std::cos (2.0 * kPi * t / kHalf);
            tap[k] = w * std::sin (0.5 * kPi * 2.0 * t) / (kPi * t);
            sum += 2.0 * tap[k];
        }
        const std::size_t n = x.size();
        auto between = [&] (const std::vector<Complex>& v, std::size_t i) { // value halfway between v[i] and v[i + 1]
            std::complex<double> y = 0.0;
            for (int k = 0; k < kHalf; ++k)
                y += tap[k] / sum * (std::complex<double> (v[wrap ((std::ptrdiff_t) i - k, n)]) + std::complex<double> (v[wrap ((std::ptrdiff_t) i + 1 + k, n)]));
            return y;
        };
        std::vector<Complex> out (2 * n), noise (n);
        Random rng (0x57454156u);
        for (auto& v : noise)
            v = { (float) rng.nextGaussian(), (float) rng.nextGaussian() };
        const double low = std::sqrt (0.5), high = std::sqrt (0.5); // half of the power each, white over the new band
        for (std::size_t i = 0; i < n; ++i)
        {
            // (a low-pass signal turned up by half the new rate is a high-pass one)
            const std::complex<double> a = x[i], b = between (x, i), c = noise[i], d = between (noise, i);
            out[2 * i] = Complex (low * 1.0 * a + high * c);
            out[2 * i + 1] = Complex (low * b - high * d);
        }
        return out;
    }

    /** Smooth bands on a logarithmic frequency axis, for bins 0 .. m / 2; they add up to one. */
    std::vector<std::vector<float>> bandWeights (int m, double fs, const std::array<double, Tables::kHeadBands>& centre)
    {
        constexpr int kBands = Tables::kHeadBands;
        std::vector<std::vector<float>> w ((std::size_t) kBands, std::vector<float> ((std::size_t) (m / 2 + 1), 0.0f));
        int band = 0;
        for (int k = 0; k <= m / 2; ++k)
        {
            const double hz = k * fs / m;
            while (band < kBands - 1 && hz >= centre[(std::size_t) band + 1])
                ++band;
            if (hz <= centre[0] || band == kBands - 1)
            {
                w[(std::size_t) band][(std::size_t) k] = 1.0f;
                continue;
            }
            const double lo = centre[(std::size_t) band], hi = centre[(std::size_t) band + 1];
            const double up = 0.5 - 0.5 * std::cos (kPi * std::log (hz / lo) / std::log (hi / lo));
            w[(std::size_t) band][(std::size_t) k] = (float) (1.0 - up);
            w[(std::size_t) band + 1][(std::size_t) k] = (float) up;
        }
        return w;
    }

    std::shared_ptr<const Tables> build (const Layout& layout, double fs)
    {
        auto t = std::make_shared<Tables>();
        t->layout = layout;
        const int n = layout.size, hop = layout.hop, scale = layout.unit / 256;
        int order = 0;
        while ((1 << order) < n)
            ++order;
        t->fft.prepare (order);
        const auto c = sequence (scale);

        t->window.assign ((std::size_t) (hop + layout.ramp), 1.0f);
        for (int i = 0; i < layout.ramp; ++i)
        {
            const double up = softStep ((i + 0.5) / layout.ramp);
            t->window[(std::size_t) i] = (float) up;
            t->window[(std::size_t) (hop + i)] = (float) (1.0 - up);
        }

        // Partitions: hop samples of the sequence, behind the guard.
        t->flat.assign ((std::size_t) Layout::kPartitions * (std::size_t) n, {});
        t->slope.assign (t->flat.size(), {});
        t->flatPeak.assign ((std::size_t) Layout::kPartitions * Tables::kPeakBands, 0.0f);
        for (int p = 0; p < Layout::kPartitions; ++p)
        {
            Complex* a = t->flat.data() + (std::ptrdiff_t) p * n;
            Complex* b = t->slope.data() + (std::ptrdiff_t) p * n;
            for (int i = 0; i < hop; ++i)
            {
                const Complex v = c[(std::size_t) (layout.head + p * hop + i)];
                a[layout.guard + i] = v;
                b[layout.guard + i] = v * (float) (2.0 * (i + 0.5) / hop - 1.0);
            }
            t->fft.forward (a);
            t->fft.forward (b);
            for (int k = 0; k < n; ++k)
            {
                const int bin = std::min (k, n - k); // (both halves of the spectrum share their weights)
                auto& peak = t->flatPeak[(std::size_t) (p * Tables::kPeakBands + std::min (Tables::kPeakBands - 1, bin * Tables::kPeakBands / (n / 2)))];
                peak = std::max (peak, std::abs (a[k]));
            }
        }

        // The beginning, divided into bands that can decay on their own.
        for (int k = 0; k < Tables::kHeadBands; ++k)
            t->headCentre[(std::size_t) k] = 31.5 * std::pow (2.0, 0.8 * k); // 31.5 Hz .. 14 kHz
        const int m = 4 * layout.head, before = m / 2 - layout.head; // samples kept around it for the filters
        ComplexFft<float> wide;
        wide.prepare (order + 2);
        const auto weights = bandWeights (m, fs, t->headCentre);
        std::vector<Complex> part ((std::size_t) m), spectrum ((std::size_t) m);
        t->headBands.assign ((std::size_t) Tables::kHeadBands * (std::size_t) layout.head, {});
        for (int i = 0; i < m; ++i)
            spectrum[(std::size_t) i] = c[wrap (i - before, c.size())];
        wide.forward (spectrum.data());
        for (int band = 0; band < Tables::kHeadBands; ++band)
        {
            const auto& w = weights[(std::size_t) band];
            for (int k = 0; k < m; ++k)
                part[(std::size_t) k] = spectrum[(std::size_t) k] * (w[(std::size_t) std::min (k, m - k)] / (float) m);
            wide.inverse (part.data());
            std::copy_n (part.data() + before, layout.head, t->headBands.data() + (std::ptrdiff_t) band * layout.head);
        }
        return t;
    }
} // namespace

Layout Layout::forRate (double fs) noexcept
{
    const int scale = scaleForRate (fs);
    Layout l;
    l.unit *= scale;
    l.size *= scale;
    l.hop *= scale;
    l.ramp *= scale;
    l.guard *= scale;
    l.head *= scale;
    return l;
}

std::vector<Complex> sequence (int scale)
{
    std::vector<Complex> c ((std::size_t) kSequenceLength);
    const auto* bytes = reinterpret_cast<const unsigned char*> (kSequenceData);
    for (int i = 0; i < kSequenceLength; ++i)
    {
        std::int16_t v[2];
        std::memcpy (&v[0], bytes + 2 * (std::size_t) i, 2);
        std::memcpy (&v[1], bytes + 2 * (std::size_t) (kSequenceLength + i), 2);
        c[(std::size_t) i] = { kSequenceStep * (float) v[0], kSequenceStep * (float) v[1] };
    }
    for (; scale > 1; scale /= 2)
        c = doubled (c);
    return c;
}

std::shared_ptr<const Tables> Tables::forRate (double sampleRate)
{
    static std::mutex mutex;
    static std::map<int, std::weak_ptr<const Tables>> known; // by sample rate: the bands of the beginnings are in hertz
    const std::lock_guard<std::mutex> lock (mutex);
    auto& slot = known[(int) std::lround (sampleRate)];
    auto t = slot.lock();
    if (t == nullptr)
        slot = t = build (Layout::forRate (sampleRate), sampleRate);
    return t;
}

} // namespace zygote::reverb::weave
