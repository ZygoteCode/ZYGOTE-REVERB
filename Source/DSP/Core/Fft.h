#pragma once

#include <complex>
#include <vector>

namespace zygote::reverb
{
/** Radix-2 complex FFT, iterative decimation in time, in place. Twiddle factors and the bit-reversal
    permutation are tabulated in prepare() (the only allocation); forward/inverse are
    allocation-free. Convention: forward X[k] = sum x[n] e^{-2 pi i k n / N}; inverse is unscaled
    (the caller applies 1/N). Sizes 2^1 .. 2^20. */
template <typename T>
class ComplexFft
{
public:
    void prepare (int log2Size);
    void forward (std::complex<T>* data) const noexcept { transform (data, false); }
    void inverse (std::complex<T>* data) const noexcept { transform (data, true); }
    [[nodiscard]] int size() const noexcept { return n; }

private:
    void transform (std::complex<T>* data, bool inverse) const noexcept;

    int n = 0;
    std::vector<std::complex<T>> twiddles; // e^{-2 pi i k / n}, k < n / 2
    std::vector<int> bitReverse;
};

/** Real FFT of size N via one complex FFT of size N/2 and a split step (docs/CONVOLUTION_ENGINE.md
    section 2): z[k] = x[2k] + i x[2k+1], Z = FFT(z),
        E[k] = (Z[k] + conj Z[N/2-k]) / 2,  O[k] = (Z[k] - conj Z[N/2-k]) / (2i),
        X[k] = E[k] + W^k O[k],  W = e^{-2 pi i / N},  k = 0 .. N/2.
    forward() produces the N/2 + 1 non-redundant bins of an unscaled DFT; inverse() takes them back
    to N real samples including the 1/N factor, so inverse(forward(x)) = x. */
template <typename T>
class RealFft
{
public:
    void prepare (int log2Size);

    /** in: N real samples. out: N/2 + 1 bins. */
    void forward (const T* in, std::complex<T>* out) noexcept;
    /** in: N/2 + 1 bins (not modified). out: N real samples. */
    void inverse (const std::complex<T>* in, T* out) noexcept;

    [[nodiscard]] int size() const noexcept { return n; }
    [[nodiscard]] int numBins() const noexcept { return n / 2 + 1; }

private:
    int n = 0;
    ComplexFft<T> half;
    std::vector<std::complex<T>> splitTwiddles; // W^k, k = 0 .. N/2
    std::vector<std::complex<T>> work;          // N/2 complex scratch
};

extern template class ComplexFft<float>;
extern template class ComplexFft<double>;
extern template class RealFft<float>;
extern template class RealFft<double>;

} // namespace zygote::reverb
