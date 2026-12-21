#pragma once

#include <complex>
#include <vector>

namespace zygote::reverb
{
/** Radix-2 complex FFT, iterative decimation in time, in place. Twiddle factors (contiguous per
    stage) and the bit-reversal permutation are tabulated in prepare() (the only allocation);
    forward/inverse are allocation-free. Convention: forward X[k] = sum x[n] e^{-2 pi i k n / N};
    inverse is unscaled (the caller applies 1/N). Sizes 2^1 .. 2^20. The single-precision version
    runs on the vector kernels (Core/VectorKernels.h). */
template <typename T>
class ComplexFft
{
public:
    void prepare (int log2Size);
    void forward (std::complex<T>* data) const noexcept;
    void inverse (std::complex<T>* data) const noexcept;
    [[nodiscard]] int size() const noexcept { return n; }

private:
    template <typename> friend class RealFft;
    friend class SlicedRealFft;

    /** The stages are done two at a time (radix 4) with a single one at the end for odd powers of
        two. A pass starting at half-size `half` has units() equal parts; run [begin, end) of them,
        then go on with next (half). */
    void pass (std::complex<T>* data, int half, int begin, int end) const noexcept;
    [[nodiscard]] int units (int half) const noexcept { return 2 * half < n ? n / 4 : n / 2; }
    [[nodiscard]] int next (int half) const noexcept { return 2 * half < n ? 4 * half : 2 * half; }

    int n = 0;
    std::vector<std::complex<T>> twiddles; // stage with half-size h: e^{-pi i j / h}, j < h, at offset h - 1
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
    friend class SlicedRealFft;

    void split (const std::complex<T>* z, std::complex<T>* out, int begin, int end) const noexcept;
    void merge (const std::complex<T>* in, std::complex<T>* z, int begin, int end) const noexcept;

    int n = 0;
    ComplexFft<T> half;
    std::vector<std::complex<T>> splitTwiddles; // -i W^k / 2, k = 0 .. N/2
    std::vector<std::complex<T>> work;          // N/2 complex scratch
};

/** One transform of a RealFft<float> done in small steps, for long partitions on the audio thread:
    begin...() stores the task, every advance() does a bounded amount of work. Same arithmetic, hence
    the same result as the direct calls. Uses the tables of `plan`, which must outlive it. */
class SlicedRealFft
{
public:
    void prepare (const RealFft<float>& plan);

    /** The N samples in[(start + i) & mask], i < N, into N/2 + 1 bins. The input must stay in the
        ring until the first quarter of the work is done. */
    void beginForward (const float* in, int mask, int start, std::complex<float>* out) noexcept;
    /** N/2 + 1 bins into the second half of the N real samples (the valid half of overlap-save). */
    void beginInverse (const std::complex<float>* in, float* secondHalf) noexcept;
    /** Work units of a whole transform (one unit is about one radix-4 butterfly). */
    [[nodiscard]] int workUnits() const noexcept;
    /** Does up to `units` of work. True once the transform is complete (also when idle). */
    bool advance (int units) noexcept;
    [[nodiscard]] bool isBusy() const noexcept { return phase != Phase::Idle; }

private:
    enum class Phase { Idle, Load, Passes, Store };

    const RealFft<float>* plan = nullptr;
    std::vector<std::complex<float>> work;
    Phase phase = Phase::Idle;
    bool inverse = false;
    const float* ring = nullptr;
    int ringMask = 0, ringStart = 0;
    const std::complex<float>* bins = nullptr;
    std::complex<float>* outBins = nullptr;
    float* outSamples = nullptr;
    int position = 0, halfSize = 1;
};

extern template class ComplexFft<float>;
extern template class ComplexFft<double>;
extern template class RealFft<float>;
extern template class RealFft<double>;

} // namespace zygote::reverb
