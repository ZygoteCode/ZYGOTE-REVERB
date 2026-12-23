#pragma once

// Vector kernels of the feedback delay network, as templates on the vector type (Core/Simd.h).
// Included by exactly one baseline and one AVX2 translation unit; no standard-library calls.

#include "DSP/Core/Simd.h"
#include "DSP/Reverb/FDN/FdnKernel.h"

namespace zygote::reverb::kernel
{
/** Four-point Hermite read of lines g .. g+3 at sample n (same arithmetic as DelayLine::readHermite). */
template <class V>
inline V readHermite (const FdnBlock& b, const double* position, int g, int n) noexcept
{
    int i[4];
    const V m = V::load (position + g);
    const V f = m - V::truncate (m, i);
    const int newest = b.write + n;
    V x2 = V::load (b.buffer[g] + ((newest - i[0] - 2) & b.mask)), x1 = V::load (b.buffer[g + 1] + ((newest - i[1] - 2) & b.mask));
    V x0 = V::load (b.buffer[g + 2] + ((newest - i[2] - 2) & b.mask)), xm1 = V::load (b.buffer[g + 3] + ((newest - i[3] - 2) & b.mask));
    V::transpose (x2, x1, x0, xm1); // columns: x[i+2], x[i+1], x[i], x[i-1]
    const V half = V::set (0.5);
    const V c1 = half * (x1 - xm1);
    const V c2 = xm1 - V::set (2.5) * x0 + V::set (2.0) * x1 - half * x2;
    const V c3 = half * (x2 - xm1) + V::set (1.5) * (x0 - x1);
    return ((c3 * f + c2) * f + c1) * f + x0;
}

/** Twelve-tap polyphase read (coefficients interpolated linearly between table rows). */
template <class V>
inline V readPolyphase (const FdnBlock& b, const double* position, int g, int n) noexcept
{
    int i[4], p[4];
    const V m = V::load (position + g);
    const V phase = (m - V::truncate (m, i)) * V::set ((double) FdnBlock::kPhases);
    const V r = phase - V::truncate (phase, p);
    double fraction[4];
    r.store (fraction);
    const int newest = b.write + n;
    V acc[4];
    for (int k = 0; k < 4; ++k)
    {
        const double* x = b.buffer[g + k] + ((newest - i[k] - FdnBlock::kTaps / 2) & b.mask);
        const double* t = b.table + p[k] * FdnBlock::kTaps;
        const double* u = t + FdnBlock::kTaps; // next phase
        const V w = V::set (fraction[k]);
        const V a0 = V::load (t), a1 = V::load (t + 4), a2 = V::load (t + 8);
        acc[k] = (a0 + w * (V::load (u) - a0)) * V::load (x) + (a1 + w * (V::load (u + 4) - a1)) * V::load (x + 4)
                 + (a2 + w * (V::load (u + 8) - a2)) * V::load (x + 8);
    }
    V::transpose (acc[0], acc[1], acc[2], acc[3]);
    return (acc[0] + acc[1]) + (acc[2] + acc[3]);
}

template <class V>
inline V shelf (const FdnBlock::Shelf& c, int g, V x, V& s1, V& s2) noexcept
{
    const V y = V::load (c.b0 + g) * x + s1;
    s1 = V::load (c.b1 + g) * x - V::load (c.a1 + g) * y + s2;
    s2 = V::load (c.b2 + g) * x - V::load (c.a2 + g) * y;
    return y;
}

template <class V, bool Polyphase>
inline void readAndFilterAs (FdnBlock& b) noexcept
{
    constexpr int N = FdnBlock::kSamples;
    const V two = V::set (2.0);
    for (int g = 0; g < b.lines; g += 4)
    {
        V l1 = V::load (b.low.s1 + g), l2 = V::load (b.low.s2 + g);
        V h1 = V::load (b.high.s1 + g), h2 = V::load (b.high.s2 + g);
        V ic1[FdnBlock::kMaxStages], ic2[FdnBlock::kMaxStages];
        for (int e = 0; e < b.stages; ++e)
        {
            ic1[e] = V::load (b.stage[e].ic1 + g);
            ic2[e] = V::load (b.stage[e].ic2 + g);
        }
        const V gain = V::load (b.gain + g), holdGain = V::load (b.holdGain + g);
        for (int n0 = 0; n0 < N; n0 += 4)
        {
            V out[4];
            for (int k = 0; k < 4; ++k)
            {
                const int n = n0 + k;
                V d = Polyphase ? readPolyphase<V> (b, b.position[n], g, n) : readHermite<V> (b, b.position[n], g, n);
                if (b.crossfading)
                {
                    const V e = Polyphase ? readPolyphase<V> (b, b.positionB[n], g, n) : readHermite<V> (b, b.positionB[n], g, n);
                    d = d + V::set (b.fade[n]) * (e - d);
                }
                V y = gain * shelf (b.high, g, shelf (b.low, g, d, l1, l2), h1, h2);
                for (int e = 0; e < b.stages; ++e)
                {
                    const auto& c = b.stage[e];
                    const V a2 = V::load (c.a2 + g);
                    const V v3 = y - ic2[e];
                    const V v1 = V::load (c.a1 + g) * ic1[e] + a2 * v3;
                    const V v2 = ic2[e] + a2 * ic1[e] + V::load (c.a3 + g) * v3;
                    ic1[e] = two * v1 - ic1[e];
                    ic2[e] = two * v2 - ic2[e];
                    y = V::load (c.m0 + g) * y + V::load (c.m1 + g) * v1 + V::load (c.m2 + g) * v2;
                }
                if (b.holding)
                    y = y + V::set (b.hold[n]) * (holdGain * d - y);
                out[k] = y;
            }
            V::transpose (out[0], out[1], out[2], out[3]);
            for (int k = 0; k < 4; ++k)
                out[k].store (b.y[g + k] + n0);
        }
        l1.store (b.low.s1 + g);
        l2.store (b.low.s2 + g);
        h1.store (b.high.s1 + g);
        h2.store (b.high.s2 + g);
        for (int e = 0; e < b.stages; ++e)
        {
            ic1[e].store (b.stage[e].ic1 + g);
            ic2[e].store (b.stage[e].ic2 + g);
        }
    }
}

template <class V>
void readAndFilter (FdnBlock& b) noexcept
{
    if (b.polyphase)
        readAndFilterAs<V, true> (b);
    else
        readAndFilterAs<V, false> (b);
}

template <class V>
void hadamard (double (*x)[FdnBlock::kSamples], int first, int size, double scale) noexcept
{
    constexpr int N = FdnBlock::kSamples;
    for (int len = 1; len < size; len <<= 1)
        for (int i = first; i < first + size; i += len << 1)
            for (int j = i; j < i + len; ++j)
                for (int n = 0; n < N; n += 4)
                {
                    const V a = V::load (x[j] + n), c = V::load (x[j + len] + n);
                    (a + c).store (x[j] + n);
                    (a - c).store (x[j + len] + n);
                }
    const V s = V::set (scale);
    for (int i = first; i < first + size; ++i)
        for (int n = 0; n < N; n += 4)
            (V::load (x[i] + n) * s).store (x[i] + n);
}

template <class V>
void addTap (const double* x, double gain, double step, const double* sign, double* const* out) noexcept
{
    const V left = V::set (sign[0]), right = V::set (sign[1]), advance = V::set (4.0 * step);
    const double start[4] = { gain, gain + step, gain + 2.0 * step, gain + 3.0 * step };
    V g = V::load (start);
    for (int n = 0; n < FdnBlock::kSamples; n += 4)
    {
        const V s = g * V::load (x + n);
        (V::load (out[0] + n) + left * s).store (out[0] + n);
        (V::load (out[1] + n) + right * s).store (out[1] + n);
        g = g + advance;
    }
}

template <class V>
void mixDown (const double (*x)[FdnBlock::kSamples], const double* gains, int lines, double* out) noexcept
{
    constexpr int N = FdnBlock::kSamples;
    V acc[N / 4];
    for (auto& a : acc)
        a = V::set (0.0);
    for (int i = 0; i < lines; ++i)
    {
        const V g = V::set (gains[i]);
        for (int k = 0; k < N / 4; ++k)
            acc[k] = acc[k] + g * V::load (x[i] + 4 * k);
    }
    for (int k = 0; k < N / 4; ++k)
        acc[k].store (out + 4 * k);
}

template <class V>
void runChain (const double (*x)[FdnBlock::kSamples], ChainBlock& c) noexcept
{
    constexpr int N = FdnBlock::kSamples;
    const V half = V::set (0.70710678118654752440);
    for (int g = 0; g < c.lines; g += 4)
    {
        V s1 = V::load (c.tone.s1 + g), s2 = V::load (c.tone.s2 + g);
        const V gain = V::load (c.gain + g), through = V::load (c.through + g), stored = V::load (c.stored + g);
        const V keep = V::load (c.keep + g), back = V::load (c.back + g);
        for (int n = 0; n < N; n += 4)
        {
            V r[4], in[4], z[4], next[4];
            for (int k = 0; k < 4; ++k)
            {
                r[k] = V::load (c.read[g + k] + n);
                in[k] = V::load (x[g + k] + n);
            }
            V::transpose (r[0], r[1], r[2], r[3]); // four lines of one sample
            V::transpose (in[0], in[1], in[2], in[3]);
            for (int k = 0; k < 4; ++k)
            {
                V s = shelf (c.tone, g, gain * r[k], s1, s2);
                if (c.holding)
                    s = s + V::set (c.hold[n + k]) * (r[k] - s);
                z[k] = through * in[k] + stored * s;
                next[k] = keep * in[k] + back * s;
            }
            V::transpose (z[0], z[1], z[2], z[3]);
            V::transpose (next[0], next[1], next[2], next[3]);
            for (int k = 0; k < 4; ++k)
                next[k].store (c.next[g + k] + n);
            (half * (z[0] + z[1])).store (c.out[g] + n);
            (half * (z[0] - z[1])).store (c.out[g + 1] + n);
            (half * (z[2] + z[3])).store (c.out[g + 2] + n);
            (half * (z[2] - z[3])).store (c.out[g + 3] + n);
        }
        s1.store (c.tone.s1 + g);
        s2.store (c.tone.s2 + g);
    }
}
} // namespace zygote::reverb::kernel
