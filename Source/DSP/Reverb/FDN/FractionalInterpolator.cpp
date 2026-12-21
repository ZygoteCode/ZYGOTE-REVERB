#include "DSP/Reverb/FDN/FractionalInterpolator.h"

#include "DSP/Core/MathUtils.h"
#include "DSP/Reverb/FDN/FdnKernel.h"

#include <array>
#include <complex>

namespace zygote::reverb::interpolator
{
namespace
{
    constexpr int T = FdnBlock::kTaps, P = FdnBlock::kPhases;
    constexpr double kBand = 0.65;      // flat band as a fraction of the Nyquist frequency
    constexpr int kLossPoints = 257;    // 0 .. Nyquist

    double sincIntegral (double tau) noexcept // integral of cos(w tau) over [0, kBand pi]
    {
        return std::abs (tau) < 1.0e-12 ? kBand * kPi : std::sin (kBand * kPi * tau) / tau;
    }

    /** Solves the (n x n) system in place by Gaussian elimination with partial pivoting. */
    template <int n>
    void solve (double (&a)[n][n + 1]) noexcept
    {
        for (int c = 0; c < n; ++c)
        {
            int best = c;
            for (int r = c + 1; r < n; ++r)
                if (std::abs (a[r][c]) > std::abs (a[best][c]))
                    best = r;
            for (int k = 0; k <= n; ++k)
                std::swap (a[c][k], a[best][k]);
            for (int r = 0; r < n; ++r)
                if (r != c)
                {
                    const double f = a[r][c] / a[c][c];
                    for (int k = c; k <= n; ++k)
                        a[r][k] -= f * a[c][k];
                }
        }
        for (int r = 0; r < n; ++r)
            a[r][n] /= a[r][r];
    }

    std::vector<double> build()
    {
        std::vector<double> t ((std::size_t) ((P + 1) * T));
        for (int p = 0; p <= P; ++p)
        {
            const double f = (double) p / P;
            // Tap j holds the sample T/2 - j older than the integer part: min ||H - e^{-jwf}|| on the
            // band, subject to sum c = 1 (Lagrange multiplier in the last row).
            double a[T + 1][T + 2] {};
            for (int j = 0; j < T; ++j)
            {
                for (int k = 0; k < T; ++k)
                    a[j][k] = sincIntegral ((double) (k - j)) + (j == k ? 1.0e-13 : 0.0);
                a[j][T] = a[T][j] = 1.0;
                a[j][T + 1] = sincIntegral (T / 2 - j - f);
            }
            a[T][T + 1] = 1.0;
            solve<T + 1> (a);
            double peak = 0.0;
            for (int w = 0; w < 1024; ++w)
            {
                std::complex<double> h = 0.0;
                for (int j = 0; j < T; ++j)
                    h += a[j][T + 1] * std::polar (1.0, -kPi * w / 1024.0 * (T / 2 - j));
                peak = std::max (peak, std::abs (h));
            }
            for (int j = 0; j < T; ++j)
                t[(std::size_t) (p * T + j)] = a[j][T + 1] / std::max (1.0, peak * (1.0 + 1.0e-7));
        }
        return t;
    }

    std::array<double, kLossPoints> lossCurve (bool polyphase)
    {
        std::array<double, kLossPoints> loss {};
        for (int k = 0; k < kLossPoints; ++k)
        {
            const double w = kPi * std::min (k, kLossPoints - 2) / (kLossPoints - 1);
            double sum = 0.0;
            constexpr int steps = 64;
            for (int s = 0; s < steps; ++s)
            {
                const double f = (double) s / steps;
                std::complex<double> h = 0.0;
                if (polyphase)
                {
                    const double* row = table().data() + (std::size_t) (s * P / steps * T);
                    for (int j = 0; j < T; ++j)
                        h += row[j] * std::polar (1.0, -w * (T / 2 - j));
                }
                else
                {
                    const double c[4] = { 0.5 * (f * f * f - f * f), 0.5 * (-3.0 * f * f * f + 4.0 * f * f + f),
                                          0.5 * (3.0 * f * f * f - 5.0 * f * f + 2.0), 0.5 * (-f * f * f + 2.0 * f * f - f) };
                    for (int j = 0; j < 4; ++j)
                        h += c[j] * std::polar (1.0, -w * (2 - j));
                }
                sum += 20.0 * std::log10 (std::max (std::abs (h), 1.0e-6));
            }
            loss[(std::size_t) k] = std::min (0.0, sum / steps);
        }
        return loss;
    }
} // namespace

const std::vector<double>& table()
{
    static const std::vector<double> t = build();
    return t;
}

double averageLossDb (bool polyphase, double frequency) noexcept
{
    static const std::array<double, kLossPoints> curves[2] = { lossCurve (false), lossCurve (true) };
    const double x = std::clamp (2.0 * frequency, 0.0, 1.0) * (kLossPoints - 1);
    const int i = std::min ((int) x, kLossPoints - 2);
    const auto& c = curves[polyphase ? 1 : 0];
    return c[(std::size_t) i] + (x - i) * (c[(std::size_t) i + 1] - c[(std::size_t) i]);
}
} // namespace zygote::reverb::interpolator
