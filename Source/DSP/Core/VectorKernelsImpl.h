#pragma once

// Templates of the shared vector kernels, compiled for the baseline and for AVX2 (Core/Simd.h: no
// standard-library functions here, no fused multiply-add).
#include "DSP/Core/Simd.h"
#include "DSP/Core/VectorKernels.h"

namespace zygote::reverb::kernel
{
/** One complex number, as a type of its own per instruction set: code shared between a baseline and
    an AVX2 unit could be linked in its AVX2 form everywhere (see Core/Simd.h). */
template <class F>
struct Single : simd::FloatScalar
{
    Single (simd::FloatScalar x) noexcept : simd::FloatScalar (x) {}
    static Single load (const float* p) noexcept { return simd::FloatScalar { p[0], p[1] }; }
    static Single set (float x) noexcept { return simd::FloatScalar { x, x }; }
    void store (float* p) const noexcept
    {
        p[0] = re;
        p[1] = im;
    }
    friend Single operator+ (Single a, Single b) noexcept { return simd::FloatScalar { a.re + b.re, a.im + b.im }; }
    friend Single operator- (Single a, Single b) noexcept { return simd::FloatScalar { a.re - b.re, a.im - b.im }; }
    static Single complexProduct (Single x, Single h) noexcept { return simd::FloatScalar { x.re * h.re - x.im * h.im, x.im * h.re + x.re * h.im }; }
    [[nodiscard]] Single scaled (Single g) const noexcept { return simd::FloatScalar { re * g.re, im * g.im }; }
    [[nodiscard]] Single reversed() const noexcept { return *this; }
    [[nodiscard]] Single conjugate() const noexcept { return simd::FloatScalar { re, -im }; }
    [[nodiscard]] Single swapped() const noexcept { return simd::FloatScalar { im, re }; }
};

/** One stage on one channel, one sample (ends of a block). */
template <class V>
inline double svfStep (SvfCascade& c, int s, int channel, double v0) noexcept
{
    double& ic1 = c.ic1[s][channel];
    double& ic2 = c.ic2[s][channel];
    const double v3 = v0 - ic2;
    const double v1 = c.a1[s][channel] * ic1 + c.a2[s][channel] * v3;
    const double v2 = ic2 + c.a2[s][channel] * ic1 + c.a3[s][channel] * v3;
    ic1 = 2.0 * v1 - ic1;
    ic2 = 2.0 * v2 - ic2;
    return c.m0[s][channel] * v0 + c.m1[s][channel] * v1 + c.m2[s][channel] * v2;
}

/** Stages [first, first + 2 Q) with Q vectors: lane pair j holds stage first + j on sample i - j. */
template <class V, int Q>
inline void svfGroup (SvfCascade& c, int first, double* l, double* r, int n) noexcept
{
    constexpr int W = 2 * Q;
    double* const x[2] = { l, r };
    if (n < W)
    {
        for (int j = 0; j < W; ++j)
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < n; ++i)
                    x[ch][i] = svfStep<V> (c, first + j, ch, x[ch][i]);
        return;
    }
    // Beginning: stage j runs alone on samples 0 .. W - 2 - j.
    double out[W + 1][2]; // out[j + 1]: last output of stage j; out[0]: the next input
    {
        double head[2][W];
        for (int ch = 0; ch < 2; ++ch)
        {
            for (int i = 0; i < W - 1; ++i)
                head[ch][i] = x[ch][i];
            for (int j = 0; j < W - 1; ++j)
            {
                for (int i = 0; i < W - 1 - j; ++i)
                    head[ch][i] = svfStep<V> (c, first + j, ch, head[ch][i]);
                out[j + 1][ch] = head[ch][W - 2 - j];
            }
            out[W][ch] = 0.0;
        }
    }
    V ic1[Q], ic2[Q], a1[Q], a2[Q], a3[Q], m0[Q], m1[Q], m2[Q], y[Q];
    for (int q = 0; q < Q; ++q)
    {
        const int s = first + 2 * q;
        ic1[q] = V::load (c.ic1[s]);
        ic2[q] = V::load (c.ic2[s]);
        a1[q] = V::load (c.a1[s]);
        a2[q] = V::load (c.a2[s]);
        a3[q] = V::load (c.a3[s]);
        m0[q] = V::load (c.m0[s]);
        m1[q] = V::load (c.m1[s]);
        m2[q] = V::load (c.m2[s]);
        y[q] = V::load (out[2 * q + 1]);
    }
    const V two = V::set (2.0);
    for (int i = W - 1; i < n; ++i)
    {
        const double next[4] = { 0.0, 0.0, l[i], r[i] };
        V before = V::load (next);
        for (int q = 0; q < Q; ++q)
        {
            const V v0 = V::joinPairs (before, y[q]); // [output of the stage before, output of the first stage of the pair]
            before = y[q];
            const V v3 = v0 - ic2[q];
            const V v1 = a1[q] * ic1[q] + a2[q] * v3;
            const V v2 = ic2[q] + a2[q] * ic1[q] + a3[q] * v3;
            ic1[q] = two * v1 - ic1[q];
            ic2[q] = two * v2 - ic2[q];
            y[q] = m0[q] * v0 + m1[q] * v1 + m2[q] * v2;
        }
        double last[4];
        y[Q - 1].store (last);
        l[i - W + 1] = last[2];
        r[i - W + 1] = last[3];
    }
    for (int q = 0; q < Q; ++q)
    {
        ic1[q].store (c.ic1[first + 2 * q]);
        ic2[q].store (c.ic2[first + 2 * q]);
        y[q].store (out[2 * q + 1]);
    }
    // End: stage j still has samples n - j .. n - 1 to do.
    for (int ch = 0; ch < 2; ++ch)
    {
        double* tail = x[ch] + (n - (W - 1)); // samples n - W + 1 .. n - 1, being overwritten in place
        for (int j = 1; j < W; ++j)
        {
            tail[W - 1 - j] = out[j][ch];
            for (int i = W - 1 - j; i < W - 1; ++i)
                tail[i] = svfStep<V> (c, first + j, ch, tail[i]);
        }
    }
}

template <class V>
void svfCascade (SvfCascade& c, int first, int stages, double* l, double* r, int n) noexcept
{
    int s = first;
    const int end = first + stages;
    for (; s + 8 <= end; s += 8)
        svfGroup<V, 4> (c, s, l, r, n);
    if (s + 4 <= end)
    {
        svfGroup<V, 2> (c, s, l, r, n);
        s += 4;
    }
    for (; s < end; s += 2)
        svfGroup<V, 1> (c, s, l, r, n);
}

template <class F>
void complexMultiplyAdd (float* acc, const float* x, const float* h, int n) noexcept
{
    constexpr int step = F::kComplex;
    int k = 0;
    for (; k + step <= n; k += step)
        (F::load (acc + 2 * k) + F::complexProduct (F::load (x + 2 * k), F::load (h + 2 * k))).store (acc + 2 * k);
    for (; k < n; ++k)
    {
        const float xr = x[2 * k], xi = x[2 * k + 1], hr = h[2 * k], hi = h[2 * k + 1];
        acc[2 * k] += xr * hr - xi * hi;
        acc[2 * k + 1] += xi * hr + xr * hi;
    }
}

template <class F>
void butterflies (float* a, float* b, const float* w, int n) noexcept
{
    constexpr int step = F::kComplex;
    int k = 0;
    for (; k + step <= n; k += step)
    {
        const F u = F::load (a + 2 * k), v = F::complexProduct (F::load (b + 2 * k), F::load (w + 2 * k));
        (u + v).store (a + 2 * k);
        (u - v).store (b + 2 * k);
    }
    for (; k < n; ++k)
    {
        const float br = b[2 * k], bi = b[2 * k + 1], wr = w[2 * k], wi = w[2 * k + 1];
        const float vr = br * wr - bi * wi, vi = bi * wr + br * wi;
        const float ur = a[2 * k], ui = a[2 * k + 1];
        a[2 * k] = ur + vr;
        a[2 * k + 1] = ui + vi;
        b[2 * k] = ur - vr;
        b[2 * k + 1] = ui - vi;
    }
}

template <class F>
void fftFirstPass (float* data, int begin, int end) noexcept
{
    for (int g = begin; g < end; ++g)
    {
        float* x = data + 8 * g;
        const float ar = x[0] + x[2], ai = x[1] + x[3], br = x[0] - x[2], bi = x[1] - x[3];
        const float cr = x[4] + x[6], ci = x[5] + x[7], dr = x[4] - x[6], di = x[5] - x[7];
        x[0] = ar + cr;
        x[1] = ai + ci;
        x[2] = br + di; // b - i d
        x[3] = bi - dr;
        x[4] = ar - cr;
        x[5] = ai - ci;
        x[6] = br - di;
        x[7] = bi + dr;
    }
}

template <class F>
void fftPass (float* data, const float* w1, const float* w2, int h, int begin, int end) noexcept
{
    constexpr int step = F::kComplex;
    for (int p = begin; p < end;)
    {
        const int j = p & (h - 1), run = (h - j < end - p) ? h - j : end - p;
        float* x0 = data + 2 * (4 * (p - j) + j);
        float* x1 = x0 + 2 * h;
        float* x2 = x1 + 2 * h;
        float* x3 = x2 + 2 * h;
        const float* u = w1 + 2 * j;
        const float* v = w2 + 2 * j;
        int k = 0;
        for (; k + step <= run; k += step)
        {
            const F w = F::load (u + 2 * k), z = F::load (v + 2 * k);
            const F a = F::load (x0 + 2 * k), b = F::complexProduct (F::load (x1 + 2 * k), w);
            const F c = F::load (x2 + 2 * k), d = F::complexProduct (F::load (x3 + 2 * k), w);
            const F s = a + b, t = a - b;
            const F y = F::complexProduct (c + d, z), q = F::complexProduct (c - d, z).timesMinusI();
            (s + y).store (x0 + 2 * k);
            (t + q).store (x1 + 2 * k);
            (s - y).store (x2 + 2 * k);
            (t - q).store (x3 + 2 * k);
        }
        for (; k < run; ++k)
        {
            const int r = 2 * k, i = r + 1;
            const float wr = u[r], wi = u[i], zr = v[r], zi = v[i];
            const float br = x1[r] * wr - x1[i] * wi, bi = x1[i] * wr + x1[r] * wi;
            const float dr = x3[r] * wr - x3[i] * wi, di = x3[i] * wr + x3[r] * wi;
            const float sr = x0[r] + br, si = x0[i] + bi, tr = x0[r] - br, ti = x0[i] - bi;
            const float er = x2[r] + dr, ei = x2[i] + di, fr = x2[r] - dr, fi = x2[i] - di;
            const float yr = er * zr - ei * zi, yi = ei * zr + er * zi;
            const float gr = fr * zr - fi * zi, gi = fi * zr + fr * zi; // q = -i g
            x0[r] = sr + yr;
            x0[i] = si + yi;
            x1[r] = tr + gi;
            x1[i] = ti - gr;
            x2[r] = sr - yr;
            x2[i] = si - yi;
            x3[r] = tr - gi;
            x3[i] = ti + gr;
        }
        p += run;
    }
}

/** One vector of a split / merge step at index k (see RealFft), w = -i W^k / 2. */
template <class F>
inline void splitStep (const float* z, const float* w, float* out, int m, int k) noexcept
{
    const F a = F::load (z + 2 * k), b = F::load (z + 2 * (m - k - F::kComplex + 1)).reversed().conjugate();
    ((a + b).scaled (F::set (0.5f)) + F::complexProduct (a - b, F::load (w + 2 * k))).store (out + 2 * k);
}

template <class F>
inline void mergeStep (const float* in, const float* w, float* out, int m, int k, float scale) noexcept
{
    const F a = F::load (in + 2 * k), b = F::load (in + 2 * (m - k - F::kComplex + 1)).reversed().conjugate();
    const F z = (a + b).scaled (F::set (0.5f)) + F::complexProduct (a - b, F::load (w + 2 * k).conjugate());
    z.swapped().scaled (F::set (scale)).store (out);
}

template <class F>
void realSplit (const float* z, const float* w, float* out, int m, int begin, int end) noexcept
{
    int k = begin;
    for (; k + F::kComplex <= end; k += F::kComplex)
        splitStep<F> (z, w, out, m, k);
    for (; k < end; ++k)
        splitStep<Single<F>> (z, w, out, m, k);
}

template <class F>
void realMerge (const float* in, const float* w, float* out, int m, int begin, int end, float scale) noexcept
{
    int k = begin;
    for (; k + F::kComplex <= end; k += F::kComplex)
        mergeStep<F> (in, w, out + 2 * (k - begin), m, k, scale);
    for (; k < end; ++k)
        mergeStep<Single<F>> (in, w, out + 2 * (k - begin), m, k, scale);
}

template <class V>
void addScaled (double* y, const double* x, double gain, int n) noexcept
{
    const V g = V::set (gain);
    int k = 0;
    for (; k + 4 <= n; k += 4)
        (V::load (y + k) + g * V::load (x + k)).store (y + k);
    for (; k < n; ++k)
        y[k] += gain * x[k];
}

template <class V>
double dotProduct (const float* h, const float* x, int n) noexcept
{
    V a = V::set (0.0), b = V::set (0.0);
    for (int k = 0; k < n; k += 8)
    {
        a = a + V::loadFloat (h + k) * V::loadFloat (x + k);
        b = b + V::loadFloat (h + k + 4) * V::loadFloat (x + k + 4);
    }
    double s[4];
    (a + b).store (s);
    return (s[0] + s[1]) + (s[2] + s[3]);
}

template <class F>
void tapPair (const float* a, const float* b, float t, const float* x, const float* y, int n, float* out) noexcept
{
    // Always eight running sums, in as many registers as the version needs: the same samples everywhere.
    constexpr int kLanes = 2 * F::kComplex, kGroups = 8 / kLanes;
    const F share = F::set (t);
    F sx[kGroups], sy[kGroups];
    for (int g = 0; g < kGroups; ++g)
        sx[g] = sy[g] = F::set (0.0f);
    for (int k = 0; k < n; k += 8)
        for (int g = 0; g < kGroups; ++g)
        {
            const int i = k + g * kLanes;
            const F u = F::load (a + i);
            const F w = u + (F::load (b + i) - u).scaled (share);
            sx[g] = sx[g] + F::load (x + i).scaled (w);
            sy[g] = sy[g] + F::load (y + i).scaled (w);
        }
    float p[8], q[8];
    for (int g = 0; g < kGroups; ++g)
    {
        sx[g].store (p + g * kLanes);
        sy[g].store (q + g * kLanes);
    }
    out[0] = ((p[0] + p[4]) + (p[1] + p[5])) + ((p[2] + p[6]) + (p[3] + p[7]));
    out[1] = ((q[0] + q[4]) + (q[1] + q[5])) + ((q[2] + q[6]) + (q[3] + q[7]));
}

template <class F>
void fadeMultiplyAdd (float* x, const float* g, const float* h, float* acc, int n) noexcept
{
    constexpr int step = F::kComplex;
    int k = 0;
    for (; k + step <= n; k += step)
    {
        const F v = F::load (x + 2 * k).scaled (F::load (g + 2 * k));
        v.store (x + 2 * k);
        (F::load (acc + 2 * k) + F::complexProduct (v, F::load (h + 2 * k))).store (acc + 2 * k);
    }
    for (; k < n; ++k)
    {
        const float xr = x[2 * k] * g[2 * k], xi = x[2 * k + 1] * g[2 * k], hr = h[2 * k], hi = h[2 * k + 1];
        x[2 * k] = xr;
        x[2 * k + 1] = xi;
        acc[2 * k] += xr * hr - xi * hi;
        acc[2 * k + 1] += xi * hr + xr * hi;
    }
}

template <class F>
void complexFir (float* y, const float* x, const float* c, int taps, int n) noexcept
{
    // Always four running complex sums, in as many registers as the version needs: the same samples everywhere.
    constexpr int kGroups = 4 / F::kComplex;
    for (int i = 0; i < n; ++i)
    {
        F sum[kGroups];
        for (int g = 0; g < kGroups; ++g)
            sum[g] = F::set (0.0f);
        const float* from = x + 2 * i;
        for (int u = 0; u < taps; u += 4)
            for (int g = 0; g < kGroups; ++g)
            {
                const int at = 2 * (u + g * F::kComplex);
                sum[g] = sum[g] + F::complexProduct (F::load (from + at), F::load (c + at));
            }
        float s[8];
        for (int g = 0; g < kGroups; ++g)
            sum[g].store (s + 2 * g * F::kComplex);
        y[2 * i] += (s[0] + s[2]) + (s[4] + s[6]);
        y[2 * i + 1] += (s[1] + s[3]) + (s[5] + s[7]);
    }
}

template <class F>
void blendWeighted (float* out, const float* a, const float* g, const float* b, const float* h, int n) noexcept
{
    constexpr int step = F::kComplex;
    int k = 0;
    for (; k + step <= n; k += step)
        (F::load (a + 2 * k).scaled (F::load (g + 2 * k)) + F::load (b + 2 * k).scaled (F::load (h + 2 * k))).store (out + 2 * k);
    for (; k < n; ++k)
        for (int i = 2 * k; i < 2 * k + 2; ++i)
            out[i] = a[i] * g[i] + b[i] * h[i];
}
} // namespace zygote::reverb::kernel
