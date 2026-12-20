#include "DSP/Core/Fft.h"

#include <cassert>
#include <cmath>
#include <numbers>
#include <utility>

namespace zygote::reverb
{
template <typename T>
void ComplexFft<T>::prepare (int log2Size)
{
    assert (log2Size >= 1 && log2Size <= 20);
    n = 1 << log2Size;
    twiddles.resize ((std::size_t) (n / 2));
    for (int k = 0; k < n / 2; ++k)
    {
        const double phase = -2.0 * std::numbers::pi * k / n; // computed in double for accuracy
        twiddles[(std::size_t) k] = { (T) std::cos (phase), (T) std::sin (phase) };
    }
    bitReverse.resize ((std::size_t) n);
    for (int i = 0; i < n; ++i)
    {
        int r = 0;
        for (int b = 0; b < log2Size; ++b)
            r |= ((i >> b) & 1) << (log2Size - 1 - b);
        bitReverse[(std::size_t) i] = r;
    }
}

template <typename T>
void ComplexFft<T>::transform (std::complex<T>* a, bool inverse) const noexcept
{
    for (int i = 0; i < n; ++i)
    {
        const int r = bitReverse[(std::size_t) i];
        if (r > i)
            std::swap (a[i], a[r]);
    }
    for (int len = 2; len <= n; len <<= 1)
    {
        const int half = len >> 1;
        const int stride = n / len;
        for (int start = 0; start < n; start += len)
        {
            for (int j = 0; j < half; ++j)
            {
                std::complex<T> w = twiddles[(std::size_t) (j * stride)];
                if (inverse)
                    w = std::conj (w);
                const std::complex<T> u = a[start + j];
                const std::complex<T> v = a[start + j + half] * w;
                a[start + j] = u + v;
                a[start + j + half] = u - v;
            }
        }
    }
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
        splitTwiddles[(std::size_t) k] = { (T) std::cos (phase), (T) std::sin (phase) };
    }
    work.resize ((std::size_t) (n / 2));
}

template <typename T>
void RealFft<T>::forward (const T* in, std::complex<T>* out) noexcept
{
    const int m = n / 2;
    for (int k = 0; k < m; ++k)
        work[(std::size_t) k] = { in[2 * k], in[2 * k + 1] };
    half.forward (work.data());

    const std::complex<T> minusHalfI (0, T (-0.5));
    for (int k = 0; k <= m; ++k)
    {
        const std::complex<T> zk = work[(std::size_t) (k % m)];
        const std::complex<T> zc = std::conj (work[(std::size_t) ((m - k) % m)]);
        const std::complex<T> e = T (0.5) * (zk + zc);
        const std::complex<T> o = minusHalfI * (zk - zc); // (zk - zc) / (2i)
        out[k] = e + splitTwiddles[(std::size_t) k] * o;
    }
}

template <typename T>
void RealFft<T>::inverse (const std::complex<T>* in, T* out) noexcept
{
    const int m = n / 2;
    const std::complex<T> i1 (0, 1);
    for (int k = 0; k < m; ++k)
    {
        const std::complex<T> xk = in[k];
        const std::complex<T> xc = std::conj (in[m - k]);
        const std::complex<T> e = T (0.5) * (xk + xc);
        const std::complex<T> o = T (0.5) * (xk - xc) * std::conj (splitTwiddles[(std::size_t) k]);
        work[(std::size_t) k] = e + i1 * o;
    }
    half.inverse (work.data());
    const T scale = T (1) / (T) m;
    for (int k = 0; k < m; ++k)
    {
        out[2 * k] = work[(std::size_t) k].real() * scale;
        out[2 * k + 1] = work[(std::size_t) k].imag() * scale;
    }
}

template class ComplexFft<float>;
template class ComplexFft<double>;
template class RealFft<float>;
template class RealFft<double>;

} // namespace zygote::reverb
