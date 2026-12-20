#pragma once

#include <cmath>

namespace zygote::reverb
{
enum class FeedbackMatrixType
{
    Hadamard,    // dense: every entry +-1/sqrt(N); maximal mixing per pass
    Householder, // I - (2/N) 1 1^T: cheap, weaker mixing for large N
};

/** Orthogonal feedback matrices applied in place, without storing the matrix
    (docs/FDN_THEORY.md section 2). Both preserve the Euclidean norm exactly in exact arithmetic
    (||A x|| = ||x||), which is the lossless condition that makes the network's decay depend only on
    the attenuation filters.

    Hadamard (N = 2^k): fast Walsh-Hadamard butterflies, N log2 N additions, scaled by 1/sqrt(N).
    Householder: x - (2/N) (sum x) 1, 2N operations. */
inline void applyHadamard (double* x, int n) noexcept
{
    for (int len = 1; len < n; len <<= 1)
        for (int i = 0; i < n; i += len << 1)
            for (int j = i; j < i + len; ++j)
            {
                const double a = x[j], b = x[j + len];
                x[j] = a + b;
                x[j + len] = a - b;
            }
    const double scale = 1.0 / std::sqrt ((double) n);
    for (int i = 0; i < n; ++i)
        x[i] *= scale;
}

inline void applyHouseholder (double* x, int n) noexcept
{
    double sum = 0.0;
    for (int i = 0; i < n; ++i)
        sum += x[i];
    const double s = 2.0 * sum / n;
    for (int i = 0; i < n; ++i)
        x[i] -= s;
}

inline void applyFeedbackMatrix (FeedbackMatrixType type, double* x, int n) noexcept
{
    if (type == FeedbackMatrixType::Hadamard)
        applyHadamard (x, n);
    else
        applyHouseholder (x, n);
}

/** Entry (row, column) of the normalised N x N Sylvester-Hadamard matrix: (-1)^popcount(row & col) / sqrt(N).
    Rows are mutually orthogonal; used for input and output gain vectors so that the left and right
    outputs are uncorrelated in the diffuse field. */
inline double hadamardEntry (int row, int col, int n) noexcept
{
    int v = row & col, parity = 0;
    while (v != 0)
    {
        parity ^= (v & 1);
        v >>= 1;
    }
    return (parity ? -1.0 : 1.0) / std::sqrt ((double) n);
}

} // namespace zygote::reverb
