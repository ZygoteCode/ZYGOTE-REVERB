#include "DSP/Core/Fft.h"

#include "DSP/Core/VectorKernels.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <numbers>
#include <type_traits>
#include <utility>

namespace zygote::reverb
{
namespace
{
    template <typename T>
    std::complex<T> swapped (const std::complex<T>& x) noexcept { return { x.imag(), x.real() }; }
} // namespace

template <typename T>
void ComplexFft<T>::prepare (int log2Size)
{
    assert (log2Size >= 1 && log2Size <= 20);
    n = 1 << log2Size;
    twiddles.resize ((std::size_t) (n - 1));
    for (int half = 1; half < n; half <<= 1)
        for (int j = 0; j < half; ++j)
        {
            const double phase = -std::numbers::pi * j / half; // computed in double for accuracy
            twiddles[(std::size_t) (half - 1 + j)] = { (T) std::cos (phase), (T) std::sin (phase) };
        }
    bitReverse.resize ((std::size_t) n);
    for (int i = 0; i < n; ++i)
    {
        int r = 0;
        for (int b = 0; b < log2Size; ++b)
            r |= ((i >> b) & 1) << (log2Size - 1 - b);
        bitReverse[(std::size_t) i] = r;
    }
    if constexpr (std::is_same_v<T, float>)
        (void) vectorKernels(); // chosen here, not on the audio thread
}

template <typename T>
void ComplexFft<T>::pass (std::complex<T>* a, int half, int begin, int end) const noexcept
{
    const std::complex<T>* w = twiddles.data() + (half - 1);
    if constexpr (std::is_same_v<T, float>)
    {
        auto* x = reinterpret_cast<float*> (a);
        const auto* w1 = reinterpret_cast<const float*> (w);
        if (2 * half >= n)
        {
            vectorKernels().butterflies (x + 2 * begin, x + 2 * (half + begin), w1 + 2 * begin, end - begin);
            return;
        }
        if (half == 1)
        {
            vectorKernels().fftFirstPass (x, begin, end);
            return;
        }
        vectorKernels().fftPass (x, w1, w1 + 2 * half, half, begin, end);
    }
    else
    {
        if (2 * half >= n)
        {
            for (int k = begin; k < end; ++k)
            {
                const std::complex<T> x = a[k], v = a[k + half] * w[k];
                a[k] = x + v;
                a[k + half] = x - v;
            }
            return;
        }
        const std::complex<T>* w2 = w + half; // the 2 half twiddles of the next stage
        for (int p = begin; p < end; ++p)
        {
            const int j = p & (half - 1);
            std::complex<T>* x = a + 4 * (p - j) + j;
            const std::complex<T> b = x[half] * w[j], d = x[3 * half] * w[j];
            const std::complex<T> s = x[0] + b, t = x[0] - b;
            const std::complex<T> y = (x[2 * half] + d) * w2[j], g = (x[2 * half] - d) * w2[j];
            const std::complex<T> q { g.imag(), -g.real() };
            x[0] = s + y;
            x[half] = t + q;
            x[2 * half] = s - y;
            x[3 * half] = t - q;
        }
    }
}

template <typename T>
void ComplexFft<T>::forward (std::complex<T>* a) const noexcept
{
    for (int i = 0; i < n; ++i)
    {
        const int r = bitReverse[(std::size_t) i];
        if (r > i)
            std::swap (a[i], a[r]);
    }
    for (int half = 1; half < n; half = next (half))
        pass (a, half, 0, units (half));
}

template <typename T>
void ComplexFft<T>::inverse (std::complex<T>* a) const noexcept
{
    // Swapping real and imaginary parts before and after turns a forward transform into an inverse one.
    for (int i = 0; i < n; ++i)
        a[i] = swapped (a[i]);
    forward (a);
    for (int i = 0; i < n; ++i)
        a[i] = swapped (a[i]);
}

template <typename T>
void RealFft<T>::prepare (int log2Size)
{
    assert (log2Size >= 2 && log2Size <= 21);
    n = 1 << log2Size;
    half.prepare (log2Size - 1);
    splitTwiddles.resize ((std::size_t) (n / 2 + 1));
    for (int k = 0; k <= n / 2; ++k)
    {
        const double phase = -2.0 * std::numbers::pi * k / n;
        splitTwiddles[(std::size_t) k] = { (T) (0.5 * std::sin (phase)), (T) (-0.5 * std::cos (phase)) }; // -i W^k / 2
    }
    work.resize ((std::size_t) (n / 2));
}

template <typename T>
void RealFft<T>::split (const std::complex<T>* z, std::complex<T>* out, int begin, int end) const noexcept
{
    // X = (z[k] + conj z[m - k]) / 2 + w (z[k] - conj z[m - k]),  w = -i W^k / 2.
    const int m = n / 2;
    if (begin == 0)
    {
        out[0] = { z[0].real() + z[0].imag(), T (0) };
        begin = 1;
    }
    if (end == m + 1)
    {
        out[m] = { z[0].real() - z[0].imag(), T (0) };
        end = m;
    }
    if constexpr (std::is_same_v<T, float>)
    {
        if (end > begin)
            vectorKernels().realSplit (reinterpret_cast<const float*> (z), reinterpret_cast<const float*> (splitTwiddles.data()),
                                       reinterpret_cast<float*> (out), m, begin, end);
    }
    else
    {
        for (int k = begin; k < end; ++k)
        {
            const std::complex<T> a = z[k], b = std::conj (z[m - k]);
            out[k] = T (0.5) * (a + b) + (a - b) * splitTwiddles[(std::size_t) k];
        }
    }
}

template <typename T>
void RealFft<T>::merge (const std::complex<T>* in, std::complex<T>* z, int begin, int end) const noexcept
{
    // z[k - begin] = (X[k] + conj X[m - k]) / 2 + conj w (X[k] - conj X[m - k]) with the parts
    // swapped (see inverse()) and scaled by 1 / m.
    const int m = n / 2;
    const T scale = T (1) / (T) m;
    if constexpr (std::is_same_v<T, float>)
    {
        vectorKernels().realMerge (reinterpret_cast<const float*> (in), reinterpret_cast<const float*> (splitTwiddles.data()),
                                   reinterpret_cast<float*> (z), m, begin, end, scale);
    }
    else
    {
        for (int k = begin; k < end; ++k)
        {
            const std::complex<T> a = in[k], b = std::conj (in[m - k]);
            z[k - begin] = scale * swapped (T (0.5) * (a + b) + (a - b) * std::conj (splitTwiddles[(std::size_t) k]));
        }
    }
}

template <typename T>
void RealFft<T>::forward (const T* in, std::complex<T>* out) noexcept
{
    const int m = n / 2;
    for (int k = 0; k < m; ++k)
        work[(std::size_t) half.bitReverse[(std::size_t) k]] = { in[2 * k], in[2 * k + 1] };
    for (int h = 1; h < m; h = half.next (h))
        half.pass (work.data(), h, 0, half.units (h));
    split (work.data(), out, 0, m + 1);
}

template <typename T>
void RealFft<T>::inverse (const std::complex<T>* in, T* out) noexcept
{
    const int m = n / 2;
    merge (in, work.data(), 0, m);
    half.forward (work.data());
    for (int k = 0; k < m; ++k)
    {
        out[2 * k] = work[(std::size_t) k].imag();
        out[2 * k + 1] = work[(std::size_t) k].real();
    }
}

// ----------------------------------------------------------------------------------- in slices

void SlicedRealFft::prepare (const RealFft<float>& p)
{
    plan = &p;
    work.assign ((std::size_t) (p.n / 2), {});
    phase = Phase::Idle;
}

int SlicedRealFft::workUnits() const noexcept
{
    const int m = plan->n / 2;
    int units = 2 * m; // load and store
    for (int h = 1; h < m; h = plan->half.next (h))
        units += plan->half.units (h);
    return units;
}

void SlicedRealFft::beginForward (const float* in, int mask, int start, std::complex<float>* out) noexcept
{
    inverse = false;
    ring = in;
    ringMask = mask;
    ringStart = start;
    outBins = out;
    phase = Phase::Load;
    position = 0;
    halfSize = 1;
}

void SlicedRealFft::beginInverse (const std::complex<float>* in, float* secondHalf) noexcept
{
    inverse = true;
    bins = in;
    outSamples = secondHalf;
    phase = Phase::Load;
    position = 0;
    halfSize = 1;
}

bool SlicedRealFft::advance (int units) noexcept
{
    if (phase == Phase::Idle)
        return true;
    const int m = plan->n / 2;
    const auto& fft = plan->half;
    while (units > 0)
    {
        if (phase == Phase::Load)
        {
            const int end = position + std::min (m - position, units);
            units -= end - position;
            if (inverse)
            {
                // merge() writes in natural order: a few numbers at a time, then permuted.
                constexpr int kRun = 64;
                std::complex<float> run[kRun];
                for (int k = position; k < end; k += kRun)
                {
                    const int stop = std::min (end, k + kRun);
                    plan->merge (bins, run, k, stop);
                    for (int i = k; i < stop; ++i)
                        work[(std::size_t) fft.bitReverse[(std::size_t) i]] = run[i - k];
                }
            }
            else
            {
                for (int k = position; k < end; ++k)
                    work[(std::size_t) fft.bitReverse[(std::size_t) k]] = { ring[(ringStart + 2 * k) & ringMask], ring[(ringStart + 2 * k + 1) & ringMask] };
            }
            position = end;
            if (position == m)
            {
                phase = Phase::Passes;
                position = 0;
            }
        }
        else if (phase == Phase::Passes)
        {
            const int all = fft.units (halfSize), end = position + std::min (all - position, units);
            fft.pass (work.data(), halfSize, position, end);
            units -= end - position;
            position = end;
            if (position == all)
            {
                position = 0;
                halfSize = fft.next (halfSize);
                if (halfSize >= m)
                    phase = Phase::Store;
            }
        }
        else
        {
            const int end = position + std::min (m - position, units);
            units -= end - position;
            if (inverse)
                for (int k = std::max (position, m / 2); k < end; ++k)
                {
                    outSamples[2 * k - m] = work[(std::size_t) k].imag();
                    outSamples[2 * k - m + 1] = work[(std::size_t) k].real();
                }
            else
                plan->split (work.data(), outBins, position, end == m ? m + 1 : end);
            position = end;
            if (position == m)
            {
                phase = Phase::Idle;
                return true;
            }
        }
    }
    return false;
}

void SlicedComplexFft::beginForward (const std::complex<float>* ring, int ringMask, std::int64_t from, const float* w, int numbers, std::complex<float>* out) noexcept
{
    inverse = false;
    source = ring;
    mask = ringMask;
    start = from;
    window = w;
    count = numbers;
    work = out;
    phase = Phase::Load;
    position = 0;
    halfSize = 1;
}

void SlicedComplexFft::beginInverse (const std::complex<float>* bins, std::complex<float>* scratch, std::complex<float>* ring, int ringMask, std::int64_t from,
                                     const float* fade, int edgeSize) noexcept
{
    inverse = true;
    window = fade;
    edge = fade != nullptr ? edgeSize : 0;
    source = bins;
    work = scratch;
    sum = ring;
    mask = ringMask;
    start = from;
    phase = Phase::Load;
    position = 0;
    halfSize = 1;
}

int SlicedComplexFft::workUnits() const noexcept
{
    int units = 2 * plan->n;
    for (int h = 1; h < plan->n; h = plan->next (h))
        units += plan->units (h);
    return units;
}

int SlicedComplexFft::advance (int units) noexcept
{
    const auto& fft = *plan;
    while (phase != Phase::Idle && units > 0)
    {
        if (phase == Phase::Load)
        {
            const int end = position + std::min (fft.n - position, units);
            units -= end - position;
            if (inverse)
                for (int k = position; k < end; ++k)
                    work[(std::size_t) fft.bitReverse[(std::size_t) k]] = swapped (source[k]);
            else
                for (int k = position; k < end; ++k)
                    work[(std::size_t) fft.bitReverse[(std::size_t) k]] = k < count ? window[k] * source[(std::size_t) ((start + k) & mask)] : std::complex<float>();
            position = end;
            if (position == fft.n)
            {
                phase = Phase::Passes;
                position = 0;
            }
        }
        else if (phase == Phase::Passes)
        {
            const int all = fft.units (halfSize), end = position + std::min (all - position, units);
            fft.pass (work, halfSize, position, end);
            units -= end - position;
            position = end;
            if (position == all)
            {
                position = 0;
                halfSize = fft.next (halfSize);
                if (halfSize >= fft.n)
                {
                    phase = inverse ? Phase::Store : Phase::Idle;
                    if (! inverse)
                        units = std::max (0, units - fft.n);
                }
            }
        }
        else
        {
            const int end = position + std::min (fft.n - position, units);
            units -= end - position;
            const float g = 1.0f / (float) fft.n;
            for (int k = position; k < end; ++k)
            {
                const float h = k < edge ? g * window[k] : (k >= fft.n - edge ? g * window[fft.n - 1 - k] : g);
                sum[(std::size_t) ((start + k) & mask)] += std::complex<float> (h * work[k].imag(), h * work[k].real());
            }
            position = end;
            if (position == fft.n)
                phase = Phase::Idle;
        }
    }
    return units;
}

template class ComplexFft<float>;
template class ComplexFft<double>;
template class RealFft<float>;
template class RealFft<double>;

} // namespace zygote::reverb
