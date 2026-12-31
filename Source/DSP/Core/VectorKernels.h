#pragma once

namespace zygote::reverb
{
/** A cascade of two-channel TPT state-variable stages in the layout of the vector kernels
    (docs/EQ.md section 3.1): coefficients and state of stage s are the pairs [s][left, right]. A stage
    that must not touch a channel has the identity there (m0 = 1, everything else 0). */
struct SvfCascade
{
    static constexpr int kMaxStages = 32; // the 31 bands of the largest graphic EQ, rounded up (the fine one chains two)

    alignas (32) double a1[kMaxStages][2], a2[kMaxStages][2], a3[kMaxStages][2];
    alignas (32) double m0[kMaxStages][2], m1[kMaxStages][2], m2[kMaxStages][2];
    alignas (32) double ic1[kMaxStages][2], ic2[kMaxStages][2];
};

/** Vector kernels shared by the EQs and the convolution, in the version the CPU supports. The rules
    of Core/Simd.h apply: every version gives the same samples. */
struct VectorKernels
{
    /** Runs stages [first, first + stages) over n samples of l and r in place (both even; `first`
        even). The stages of a group work on
        consecutive samples at the same time (stage j on sample i - j), so the long dependency chain
        of a serial cascade is only paid once per group. */
    void (*svfCascade) (SvfCascade& c, int first, int stages, double* l, double* r, int n) noexcept;
    /** acc[k] += x[k] h[k] for n interleaved complex numbers. */
    void (*complexMultiplyAdd) (float* acc, const float* x, const float* h, int n) noexcept;
    /** Radix-2 butterflies on n interleaved complex numbers: (a, b) <- (a + w b, a - w b). */
    void (*butterflies) (float* a, float* b, const float* w, int n) noexcept;
    /** The first two stages of a radix-2 FFT together (no twiddles): groups [begin, end) of four
        consecutive complex numbers. */
    void (*fftFirstPass) (float* data, int begin, int end) noexcept;
    /** Two stages together, half-sizes h and 2 h (h >= 4): butterflies [begin, end) of the n / 4,
        w1 and w2 the h and 2 h twiddles of the two stages. */
    void (*fftPass) (float* data, const float* w1, const float* w2, int h, int begin, int end) noexcept;
    /** Bins [begin, end), 0 < begin, end <= m, of a real transform from the complex one of half its
        size (RealFft); w[k] = -i e^{-pi i k / m} / 2. */
    void (*realSplit) (const float* z, const float* w, float* out, int m, int begin, int end) noexcept;
    /** The way back: real and imaginary parts swapped, scaled; out[0] is index `begin`. */
    void (*realMerge) (const float* bins, const float* w, float* out, int m, int begin, int end, float scale) noexcept;
    /** y[k] += gain x[k]. */
    void (*addScaled) (double* y, const double* x, double gain, int n) noexcept;
    /** sum_k h[k] x[k], accumulated in double precision (n a multiple of 8). */
    double (*dotProduct) (const float* h, const float* x, int n) noexcept;
    /** Two signals through one set of taps w = a + t (b - a): out[0] = sum_k w[k] x[k], out[1] =
        sum_k w[k] y[k] (n a multiple of 8, single precision). */
    void (*tapPair) (const float* a, const float* b, float t, const float* x, const float* y, int n, float* out) noexcept;
    /** v0.7, the spectral memory of the woven tail. Real weights stand twice per complex number (g, g).
        x[k] <- g[k] x[k], then acc[k] += x[k] h[k], for n interleaved complex numbers. */
    void (*fadeMultiplyAdd) (float* x, const float* g, const float* h, float* acc, int n) noexcept;
    /** y[i] += sum_u c[u] x[i + u], u < taps (a multiple of 4), for n outputs: a complex FIR with its taps reversed. */
    void (*complexFir) (float* y, const float* x, const float* c, int taps, int n) noexcept;
    /** out[k] = a[k] g[k] + b[k] h[k], n complex numbers a and b with real weights g and h. */
    void (*blendWeighted) (float* out, const float* a, const float* g, const float* b, const float* h, int n) noexcept;
    const char* name;
};

const VectorKernels& vectorKernels() noexcept;          // best version for this CPU
const VectorKernels& vectorKernelsBaseline() noexcept;  // SSE2 on x64, scalar elsewhere
const VectorKernels* vectorKernelsAvx2() noexcept;      // nullptr when not built or not supported

} // namespace zygote::reverb
