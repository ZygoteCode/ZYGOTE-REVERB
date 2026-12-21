#pragma once

// Four-lane double vectors (and interleaved complex floats) for the hot loops (docs/ARCHITECTURE.md section 2.3). The kernels are
// templates on the vector type and are compiled twice: with the x64 baseline (SSE2, two registers
// per vector) and, in separate translation units built for it, with AVX2. The CPU is asked once
// at run time (Core/CpuFeatures). Only additions, subtractions and multiplications are used, never
// fused multiply-add: every operation is correctly rounded, so both versions produce exactly the
// same samples as the scalar code, on every machine.
//
// This header deliberately uses no standard-library function: an inline function shared between an
// AVX2 unit and the baseline ones could be linked in its AVX2 form everywhere.

#if defined(_M_X64) || defined(__x86_64__)
 #define ZYGOTE_SIMD_X64 1
 #include <immintrin.h>
#endif

namespace zygote::reverb::simd
{
#if defined(ZYGOTE_SIMD_X64)
struct Vec4Sse
{
    __m128d lo, hi;

    static Vec4Sse load (const double* p) noexcept { return { _mm_loadu_pd (p), _mm_loadu_pd (p + 2) }; }
    static Vec4Sse set (double x) noexcept { return { _mm_set1_pd (x), _mm_set1_pd (x) }; }
    void store (double* p) const noexcept
    {
        _mm_storeu_pd (p, lo);
        _mm_storeu_pd (p + 2, hi);
    }
    friend Vec4Sse operator+ (Vec4Sse a, Vec4Sse b) noexcept { return { _mm_add_pd (a.lo, b.lo), _mm_add_pd (a.hi, b.hi) }; }
    friend Vec4Sse operator- (Vec4Sse a, Vec4Sse b) noexcept { return { _mm_sub_pd (a.lo, b.lo), _mm_sub_pd (a.hi, b.hi) }; }
    friend Vec4Sse operator* (Vec4Sse a, Vec4Sse b) noexcept { return { _mm_mul_pd (a.lo, b.lo), _mm_mul_pd (a.hi, b.hi) }; }

    /** Truncates each lane towards zero; the truncated values are also returned as doubles. */
    static Vec4Sse truncate (Vec4Sse x, int (&i)[4]) noexcept
    {
        const __m128i a = _mm_cvttpd_epi32 (x.lo), b = _mm_cvttpd_epi32 (x.hi);
        _mm_storeu_si128 (reinterpret_cast<__m128i*> (i), _mm_unpacklo_epi64 (a, b));
        return { _mm_cvtepi32_pd (a), _mm_cvtepi32_pd (b) };
    }
    static void transpose (Vec4Sse& a, Vec4Sse& b, Vec4Sse& c, Vec4Sse& d) noexcept
    {
        const Vec4Sse r0 { _mm_unpacklo_pd (a.lo, b.lo), _mm_unpacklo_pd (c.lo, d.lo) };
        const Vec4Sse r1 { _mm_unpackhi_pd (a.lo, b.lo), _mm_unpackhi_pd (c.lo, d.lo) };
        const Vec4Sse r2 { _mm_unpacklo_pd (a.hi, b.hi), _mm_unpacklo_pd (c.hi, d.hi) };
        const Vec4Sse r3 { _mm_unpackhi_pd (a.hi, b.hi), _mm_unpackhi_pd (c.hi, d.hi) };
        a = r0;
        b = r1;
        c = r2;
        d = r3;
    }
    /** [a2, a3, b0, b1] */
    static Vec4Sse joinPairs (Vec4Sse a, Vec4Sse b) noexcept { return { a.hi, b.lo }; }
    static Vec4Sse loadFloat (const float* p) noexcept
    {
        const __m128 f = _mm_loadu_ps (p);
        return { _mm_cvtps_pd (f), _mm_cvtps_pd (_mm_movehl_ps (f, f)) };
    }
};

/** Four floats: two interleaved complex numbers. */
struct FloatSse
{
    static constexpr int kComplex = 2;
    __m128 v;

    static FloatSse load (const float* p) noexcept { return { _mm_loadu_ps (p) }; }
    void store (float* p) const noexcept { _mm_storeu_ps (p, v); }
    friend FloatSse operator+ (FloatSse a, FloatSse b) noexcept { return { _mm_add_ps (a.v, b.v) }; }
    friend FloatSse operator- (FloatSse a, FloatSse b) noexcept { return { _mm_sub_ps (a.v, b.v) }; }
    static FloatSse complexProduct (FloatSse x, FloatSse h) noexcept
    {
        const __m128 p = _mm_mul_ps (x.v, _mm_shuffle_ps (h.v, h.v, _MM_SHUFFLE (2, 2, 0, 0)));
        const __m128 q = _mm_mul_ps (_mm_shuffle_ps (x.v, x.v, _MM_SHUFFLE (2, 3, 0, 1)), _mm_shuffle_ps (h.v, h.v, _MM_SHUFFLE (3, 3, 1, 1)));
        return { _mm_add_ps (p, _mm_xor_ps (q, _mm_set_ps (0.0f, -0.0f, 0.0f, -0.0f))) }; // real: p - q, imaginary: p + q
    }
    static FloatSse set (float x) noexcept { return { _mm_set1_ps (x) }; }
    [[nodiscard]] FloatSse scaled (FloatSse g) const noexcept { return { _mm_mul_ps (v, g.v) }; }
    /** Complex numbers in reverse order. */
    [[nodiscard]] FloatSse reversed() const noexcept { return { _mm_shuffle_ps (v, v, _MM_SHUFFLE (1, 0, 3, 2)) }; }
    [[nodiscard]] FloatSse conjugate() const noexcept { return { _mm_xor_ps (v, _mm_set_ps (-0.0f, 0.0f, -0.0f, 0.0f)) }; }
    [[nodiscard]] FloatSse swapped() const noexcept { return { _mm_shuffle_ps (v, v, _MM_SHUFFLE (2, 3, 0, 1)) }; }
    /** (re, im) -> (im, -re) */
    [[nodiscard]] FloatSse timesMinusI() const noexcept
    {
        return { _mm_xor_ps (_mm_shuffle_ps (v, v, _MM_SHUFFLE (2, 3, 0, 1)), _mm_set_ps (-0.0f, 0.0f, -0.0f, 0.0f)) };
    }
};
#endif

#if defined(ZYGOTE_SIMD_X64) && defined(__AVX2__)
struct Vec4Avx
{
    __m256d v;

    static Vec4Avx load (const double* p) noexcept { return { _mm256_loadu_pd (p) }; }
    static Vec4Avx set (double x) noexcept { return { _mm256_set1_pd (x) }; }
    void store (double* p) const noexcept { _mm256_storeu_pd (p, v); }
    friend Vec4Avx operator+ (Vec4Avx a, Vec4Avx b) noexcept { return { _mm256_add_pd (a.v, b.v) }; }
    friend Vec4Avx operator- (Vec4Avx a, Vec4Avx b) noexcept { return { _mm256_sub_pd (a.v, b.v) }; }
    friend Vec4Avx operator* (Vec4Avx a, Vec4Avx b) noexcept { return { _mm256_mul_pd (a.v, b.v) }; }

    static Vec4Avx truncate (Vec4Avx x, int (&i)[4]) noexcept
    {
        const __m128i t = _mm256_cvttpd_epi32 (x.v);
        _mm_storeu_si128 (reinterpret_cast<__m128i*> (i), t);
        return { _mm256_cvtepi32_pd (t) };
    }
    static void transpose (Vec4Avx& a, Vec4Avx& b, Vec4Avx& c, Vec4Avx& d) noexcept
    {
        const __m256d t0 = _mm256_unpacklo_pd (a.v, b.v), t1 = _mm256_unpackhi_pd (a.v, b.v);
        const __m256d t2 = _mm256_unpacklo_pd (c.v, d.v), t3 = _mm256_unpackhi_pd (c.v, d.v);
        a.v = _mm256_permute2f128_pd (t0, t2, 0x20);
        b.v = _mm256_permute2f128_pd (t1, t3, 0x20);
        c.v = _mm256_permute2f128_pd (t0, t2, 0x31);
        d.v = _mm256_permute2f128_pd (t1, t3, 0x31);
    }
    static Vec4Avx joinPairs (Vec4Avx a, Vec4Avx b) noexcept { return { _mm256_permute2f128_pd (a.v, b.v, 0x21) }; }
    static Vec4Avx loadFloat (const float* p) noexcept { return { _mm256_cvtps_pd (_mm_loadu_ps (p)) }; }
};

struct FloatAvx
{
    static constexpr int kComplex = 4;
    __m256 v;

    static FloatAvx load (const float* p) noexcept { return { _mm256_loadu_ps (p) }; }
    void store (float* p) const noexcept { _mm256_storeu_ps (p, v); }
    friend FloatAvx operator+ (FloatAvx a, FloatAvx b) noexcept { return { _mm256_add_ps (a.v, b.v) }; }
    friend FloatAvx operator- (FloatAvx a, FloatAvx b) noexcept { return { _mm256_sub_ps (a.v, b.v) }; }
    static FloatAvx complexProduct (FloatAvx x, FloatAvx h) noexcept
    {
        const __m256 p = _mm256_mul_ps (x.v, _mm256_moveldup_ps (h.v));
        const __m256 q = _mm256_mul_ps (_mm256_permute_ps (x.v, _MM_SHUFFLE (2, 3, 0, 1)), _mm256_movehdup_ps (h.v));
        return { _mm256_addsub_ps (p, q) };
    }
    static FloatAvx set (float x) noexcept { return { _mm256_set1_ps (x) }; }
    [[nodiscard]] FloatAvx scaled (FloatAvx g) const noexcept { return { _mm256_mul_ps (v, g.v) }; }
    [[nodiscard]] FloatAvx reversed() const noexcept { return { _mm256_castpd_ps (_mm256_permute4x64_pd (_mm256_castps_pd (v), _MM_SHUFFLE (0, 1, 2, 3))) }; }
    [[nodiscard]] FloatAvx conjugate() const noexcept { return { _mm256_xor_ps (v, _mm256_set_ps (-0.0f, 0.0f, -0.0f, 0.0f, -0.0f, 0.0f, -0.0f, 0.0f)) }; }
    [[nodiscard]] FloatAvx swapped() const noexcept { return { _mm256_permute_ps (v, _MM_SHUFFLE (2, 3, 0, 1)) }; }
    [[nodiscard]] FloatAvx timesMinusI() const noexcept
    {
        return { _mm256_xor_ps (_mm256_permute_ps (v, _MM_SHUFFLE (2, 3, 0, 1)), _mm256_set_ps (-0.0f, 0.0f, -0.0f, 0.0f, -0.0f, 0.0f, -0.0f, 0.0f)) };
    }
};
#endif

/** Portable fallback (and the reference of the tests). */
struct Vec4Scalar
{
    double v[4];

    static Vec4Scalar load (const double* p) noexcept { return { { p[0], p[1], p[2], p[3] } }; }
    static Vec4Scalar set (double x) noexcept { return { { x, x, x, x } }; }
    void store (double* p) const noexcept
    {
        for (int k = 0; k < 4; ++k)
            p[k] = v[k];
    }
    friend Vec4Scalar operator+ (Vec4Scalar a, Vec4Scalar b) noexcept
    {
        return { { a.v[0] + b.v[0], a.v[1] + b.v[1], a.v[2] + b.v[2], a.v[3] + b.v[3] } };
    }
    friend Vec4Scalar operator- (Vec4Scalar a, Vec4Scalar b) noexcept
    {
        return { { a.v[0] - b.v[0], a.v[1] - b.v[1], a.v[2] - b.v[2], a.v[3] - b.v[3] } };
    }
    friend Vec4Scalar operator* (Vec4Scalar a, Vec4Scalar b) noexcept
    {
        return { { a.v[0] * b.v[0], a.v[1] * b.v[1], a.v[2] * b.v[2], a.v[3] * b.v[3] } };
    }
    static Vec4Scalar truncate (Vec4Scalar x, int (&i)[4]) noexcept
    {
        Vec4Scalar r {};
        for (int k = 0; k < 4; ++k)
        {
            i[k] = (int) x.v[k];
            r.v[k] = (double) i[k];
        }
        return r;
    }
    static void transpose (Vec4Scalar& a, Vec4Scalar& b, Vec4Scalar& c, Vec4Scalar& d) noexcept
    {
        Vec4Scalar* r[4] = { &a, &b, &c, &d };
        for (int i = 0; i < 4; ++i)
            for (int j = i + 1; j < 4; ++j)
            {
                const double t = r[i]->v[j];
                r[i]->v[j] = r[j]->v[i];
                r[j]->v[i] = t;
            }
    }
    static Vec4Scalar joinPairs (Vec4Scalar a, Vec4Scalar b) noexcept { return { { a.v[2], a.v[3], b.v[0], b.v[1] } }; }
    static Vec4Scalar loadFloat (const float* p) noexcept { return { { (double) p[0], (double) p[1], (double) p[2], (double) p[3] } }; }
};

struct FloatScalar // (also finishes the last elements of the vector loops)
{
    static constexpr int kComplex = 1;
    float re, im;

    static FloatScalar load (const float* p) noexcept { return { p[0], p[1] }; }
    void store (float* p) const noexcept
    {
        p[0] = re;
        p[1] = im;
    }
    friend FloatScalar operator+ (FloatScalar a, FloatScalar b) noexcept { return { a.re + b.re, a.im + b.im }; }
    friend FloatScalar operator- (FloatScalar a, FloatScalar b) noexcept { return { a.re - b.re, a.im - b.im }; }
    static FloatScalar complexProduct (FloatScalar x, FloatScalar h) noexcept
    {
        return { x.re * h.re - x.im * h.im, x.re * h.im + x.im * h.re };
    }
    static FloatScalar set (float x) noexcept { return { x, x }; }
    [[nodiscard]] FloatScalar scaled (FloatScalar g) const noexcept { return { re * g.re, im * g.im }; }
    [[nodiscard]] FloatScalar reversed() const noexcept { return *this; }
    [[nodiscard]] FloatScalar conjugate() const noexcept { return { re, -im }; }
    [[nodiscard]] FloatScalar swapped() const noexcept { return { im, re }; }
    [[nodiscard]] FloatScalar timesMinusI() const noexcept { return { im, -re }; }
};
} // namespace zygote::reverb::simd
