#include "DSP/Analysis/DecayFit.h"

#include "DSP/Core/MathUtils.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace zygote::reverb
{
namespace
{
    constexpr double kShortest = 0.05, kLongest = 60.0;

    struct Problem // relative least squares: minimise sum_i (sum_k a_k phi_k(t_i) / E_i - 1)^2
    {
        std::vector<double> t, inverse; // times and 1 / E
        double anchor = 0.0;            // level of the first point

        [[nodiscard]] std::vector<double> column (double t60) const
        {
            std::vector<double> c (t.size());
            for (std::size_t i = 0; i < t.size(); ++i)
                c[i] = std::pow (10.0, -6.0 * t[i] / t60) * inverse[i];
            return c;
        }
    };

    double dot (const std::vector<double>& a, const std::vector<double>& b)
    {
        double s = 0.0;
        for (std::size_t i = 0; i < a.size(); ++i)
            s += a[i] * b[i];
        return s;
    }

    /** Solves the n x n normal equations (n <= 3); false when singular or an amplitude is negative. */
    bool solve (const double (&g)[3][3], const double (&b)[3], int n, double (&a)[3])
    {
        double m[3][4];
        for (int i = 0; i < n; ++i)
        {
            for (int j = 0; j < n; ++j)
                m[i][j] = g[i][j];
            m[i][n] = b[i];
        }
        for (int p = 0; p < n; ++p)
        {
            int best = p;
            for (int i = p + 1; i < n; ++i)
                if (std::abs (m[i][p]) > std::abs (m[best][p]))
                    best = i;
            if (std::abs (m[best][p]) < 1.0e-12 * (1.0 + g[p][p]))
                return false;
            std::swap (m[p], m[best]);
            for (int i = p + 1; i < n; ++i)
            {
                const double f = m[i][p] / m[p][p];
                for (int j = p; j <= n; ++j)
                    m[i][j] -= f * m[p][j];
            }
        }
        for (int i = n - 1; i >= 0; --i)
        {
            double s = m[i][n];
            for (int j = i + 1; j < n; ++j)
                s -= m[i][j] * a[j];
            a[i] = s / m[i][i];
        }
        for (int i = 0; i < n; ++i)
            if (! (a[i] > 0.0))
                return false;
        return true;
    }

    /** Best amplitudes for given decay times: the residual (infinite when not feasible). */
    double evaluate (const Problem& p, const double* t60, int n, double (&a)[3])
    {
        std::array<std::vector<double>, 3> c;
        for (int k = 0; k < n; ++k)
            c[(std::size_t) k] = p.column (t60[k]);
        const std::vector<double> ones (p.t.size(), 1.0);
        double g[3][3] {}, b[3] {};
        for (int i = 0; i < n; ++i)
        {
            b[i] = dot (c[(std::size_t) i], ones);
            for (int j = 0; j < n; ++j)
                g[i][j] = dot (c[(std::size_t) i], c[(std::size_t) j]);
        }
        if (! solve (g, b, n, a))
            return 1.0e300;
        double r = (double) p.t.size();
        for (int i = 0; i < n; ++i)
            r -= a[i] * b[i];
        return std::max (r, 0.0);
    }

    DecaySlopes toSlopes (const double* t60, const double* a, int n)
    {
        std::array<int, 3> order { 0, 1, 2 };
        std::sort (order.begin(), order.begin() + n, [a] (int x, int y) { return a[x] > a[y]; });
        DecaySlopes d;
        d.count = n;
        for (int k = 0; k < n; ++k)
        {
            const int i = order[(std::size_t) k];
            d.t60[k] = t60[i];
            d.levelDb[k] = 10.0 * std::log10 (a[i] / a[order[0]]);
        }
        return d;
    }
} // namespace

double DecaySlopes::at (double seconds) const noexcept
{
    double e = 0.0, start = 0.0;
    for (int k = 0; k < count; ++k)
    {
        const double a = std::pow (10.0, 0.1 * levelDb[k]);
        start += a;
        e += a * std::pow (10.0, -6.0 * seconds / std::max (t60[k], 1.0e-3));
    }
    return 10.0 * std::log10 (std::max (e / start, 1.0e-30));
}

double decayDistanceDb (const DecaySlopes& d, const std::vector<double>& seconds, const std::vector<double>& levelDb)
{
    double mean = 0.0, sum = 0.0;
    const auto n = std::min (seconds.size(), levelDb.size());
    if (n == 0)
        return 0.0;
    std::vector<double> e (n);
    for (std::size_t i = 0; i < n; ++i)
    {
        e[i] = d.at (seconds[i]) - levelDb[i];
        mean += e[i] / (double) n;
    }
    for (double v : e)
        sum += (v - mean) * (v - mean);
    return std::sqrt (sum / (double) n);
}

DecaySlopes fitDecaySlopes (const std::vector<double>& seconds, const std::vector<double>& levelDb, int maxSlopes)
{
    Problem p;
    for (std::size_t i = 0; i < std::min (seconds.size(), levelDb.size()); ++i)
    {
        p.t.push_back (seconds[i]);
        p.inverse.push_back (std::pow (10.0, -0.1 * std::max (levelDb[i] - levelDb[0], -90.0)));
    }
    DecaySlopes best;
    if (p.t.size() < 3)
        return best;

    // Grid of decay times with every product tabulated once.
    constexpr int G = 40;
    std::array<double, G> grid {};
    std::vector<std::vector<double>> columns;
    std::array<std::array<double, G>, G> gram {};
    std::array<double, G> rhs {};
    const std::vector<double> ones (p.t.size(), 1.0);
    for (int i = 0; i < G; ++i)
    {
        grid[(std::size_t) i] = kShortest * std::pow (kLongest / kShortest, (double) i / (G - 1));
        columns.push_back (p.column (grid[(std::size_t) i]));
        rhs[(std::size_t) i] = dot (columns.back(), ones);
    }
    for (std::size_t i = 0; i < G; ++i)
        for (std::size_t j = 0; j <= i; ++j)
            gram[i][j] = gram[j][i] = dot (columns[i], columns[j]);

    double bestDistance = 1.0e300;
    for (int n = 1; n <= std::clamp (maxSlopes, 1, 3); ++n)
    {
        int index[3] = { 0, 1, 2 }, winner[3] = { -1, -1, -1 };
        double least = 1.0e300;
        const int j1 = n >= 2 ? G : 1, k1 = n >= 3 ? G : 1;
        for (index[0] = 0; index[0] < G; ++index[0])
            for (index[1] = n >= 2 ? index[0] + 1 : 0; index[1] < j1; ++index[1])
                for (index[2] = n >= 3 ? index[1] + 1 : 0; index[2] < k1; ++index[2])
                {
                    double g[3][3] {}, b[3] {}, a[3] {};
                    for (int i = 0; i < n; ++i)
                    {
                        b[i] = rhs[(std::size_t) index[i]];
                        for (int j = 0; j < n; ++j)
                            g[i][j] = gram[(std::size_t) index[i]][(std::size_t) index[j]];
                    }
                    if (! solve (g, b, n, a))
                        continue;
                    double r = (double) p.t.size();
                    for (int i = 0; i < n; ++i)
                        r -= a[i] * b[i];
                    if (r < least)
                    {
                        least = r;
                        std::copy (index, index + 3, winner);
                    }
                }
        if (winner[0] < 0)
            continue;
        double t60[3] {}, a[3] {};
        for (int i = 0; i < n; ++i)
            t60[i] = grid[(std::size_t) winner[i]];
        least = evaluate (p, t60, n, a);
        for (double step = 1.09; step > 1.002; step = std::sqrt (step)) // coordinate search between the grid points
            for (int round = 0; round < 6; ++round)
                for (int i = 0; i < n; ++i)
                    for (double f : { step, 1.0 / step })
                    {
                        double trial[3] = { t60[0], t60[1], t60[2] }, amplitudes[3] {};
                        trial[i] = std::clamp (trial[i] * f, kShortest, kLongest);
                        if (const double r = evaluate (p, trial, n, amplitudes); r < least)
                        {
                            least = r;
                            std::copy (trial, trial + 3, t60);
                            std::copy (amplitudes, amplitudes + 3, a);
                        }
                    }
        const auto candidate = toSlopes (t60, a, n);
        const double distance = decayDistanceDb (candidate, seconds, levelDb);
        if (distance < bestDistance - 0.3 && distance < 0.85 * bestDistance)
        {
            best = candidate;
            bestDistance = distance;
        }
    }
    return best;
}

} // namespace zygote::reverb
