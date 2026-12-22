#include "DSP/Eq/GraphicEq.h"

#include "DSP/Eq/ParametricEq.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace zygote::reverb
{
namespace
{
    constexpr double kReferenceGainDb = 17.0;
    constexpr double kWidthExponent = 0.7;
    constexpr double kTikhonov = 1.0e-4;
    constexpr double kMaxBellDb = 48.0; // alternating +-12 dB sliders need ~37 dB bells (31 bands, Q 2)
    constexpr int kControlInterval = 16;
    constexpr double kSmoothS = 0.020;
    constexpr int kGridPoints = 200;
    constexpr double kFineBetweenWeight = 0.2; // fine design: weight of the points between centre and midpoint
} // namespace

// ------------------------------------------------------------------------------------------------

double GeqDesigner::bellDb (double x, double q, double gainDb) noexcept
{
    // |H|^2 of (s^2 + (A/q) s + 1) / (s^2 + s/(A q) + 1) at s = j x.
    return 10.0 * std::log10 (bellPower (x, q, std::pow (10.0, gainDb / 40.0)));
}

void GeqDesigner::prepare (const double* centres, const double* q, int bands, double sampleRate, const double* pointWeights)
{
    n = bands;
    m = 2 * n - 1;
    fs = sampleRate;
    fc.assign (centres, centres + n);
    qs.assign (q, q + n);
    warpedCentre.resize ((std::size_t) n);
    for (int k = 0; k < n; ++k)
        warpedCentre[(std::size_t) k] = std::tan (kPi * std::min (fc[(std::size_t) k], 0.45 * fs) / fs);
    pointTan.resize ((std::size_t) m);
    for (int j = 0; j < m; ++j)
    {
        const double f = (j % 2 == 0) ? fc[(std::size_t) (j / 2)] : std::sqrt (fc[(std::size_t) (j / 2)] * fc[(std::size_t) (j / 2 + 1)]);
        pointTan[(std::size_t) j] = std::tan (kPi * std::min (f, 0.4999 * fs) / fs);
    }
    basis.resize ((std::size_t) (m * n));
    for (int j = 0; j < m; ++j)
        for (int k = 0; k < n; ++k)
            basis[(std::size_t) (j * n + k)] = bellDb (pointTan[(std::size_t) j] / warpedCentre[(std::size_t) k], qs[(std::size_t) k], kReferenceGainDb)
                                                / kReferenceGainDb;
    normal.resize ((std::size_t) (n * n));
    rhs.resize ((std::size_t) n);
    alpha.resize ((std::size_t) (m * n));
    beta.resize ((std::size_t) (m * n));
    for (int j = 0; j < m; ++j)
        for (int k = 0; k < n; ++k)
        {
            const double x = pointTan[(std::size_t) j] / warpedCentre[(std::size_t) k], u = 1.0 - x * x, v = x / qs[(std::size_t) k];
            alpha[(std::size_t) (j * n + k)] = u * u / (u * u + v * v);
            beta[(std::size_t) (j * n + k)] = v * v / (u * u + v * v);
        }

    // Least-squares operator F = (B^T W B + lambda I)^-1 B^T W, one column per point (W = I unless
    // weights are given; lambda scaled by their mean).
    auto weight = [pointWeights] (int j) { return pointWeights != nullptr ? pointWeights[j] : 1.0; };
    double meanWeight = 0.0;
    for (int j = 0; j < m; ++j)
        meanWeight += weight (j) / m;
    firstPass.assign ((std::size_t) (n * m), 0.0);
    for (int a = 0; a < n; ++a)
        for (int b = 0; b < n; ++b)
        {
            double s = (a == b) ? kTikhonov * (pointWeights != nullptr ? meanWeight : 1.0) : 0.0;
            for (int j = 0; j < m; ++j)
                s += basis[(std::size_t) (j * n + a)] * (pointWeights != nullptr ? weight (j) * basis[(std::size_t) (j * n + b)]
                                                                                  : basis[(std::size_t) (j * n + b)]);
            normal[(std::size_t) (a * n + b)] = s;
        }
    const auto normalCopy = normal;
    for (int j = 0; j < m; ++j)
    {
        normal = normalCopy;
        for (int a = 0; a < n; ++a)
            rhs[(std::size_t) a] = basis[(std::size_t) (j * n + a)] * weight (j);
        choleskySolve (n);
        for (int a = 0; a < n; ++a)
            firstPass[(std::size_t) (a * m + j)] = rhs[(std::size_t) a];
    }
}

bool GeqDesigner::choleskySolve (int size) noexcept
{
    // In place: normal (size x size, SPD) -> L; rhs -> solution.
    auto& A = normal;
    for (int i = 0; i < size; ++i)
    {
        for (int j = 0; j <= i; ++j)
        {
            double s = A[(std::size_t) (i * size + j)];
            for (int k = 0; k < j; ++k)
                s -= A[(std::size_t) (i * size + k)] * A[(std::size_t) (j * size + k)];
            if (i == j)
            {
                if (s <= 0.0)
                    return false;
                A[(std::size_t) (i * size + i)] = std::sqrt (s);
            }
            else
            {
                A[(std::size_t) (i * size + j)] = s / A[(std::size_t) (j * size + j)];
            }
        }
    }
    for (int i = 0; i < size; ++i)
    {
        double s = rhs[(std::size_t) i];
        for (int k = 0; k < i; ++k)
            s -= A[(std::size_t) (i * size + k)] * rhs[(std::size_t) k];
        rhs[(std::size_t) i] = s / A[(std::size_t) (i * size + i)];
    }
    for (int i = size - 1; i >= 0; --i)
    {
        double s = rhs[(std::size_t) i];
        for (int k = i + 1; k < size; ++k)
            s -= A[(std::size_t) (k * size + i)] * rhs[(std::size_t) k];
        rhs[(std::size_t) i] = s / A[(std::size_t) (i * size + i)];
    }
    return true;
}

void GeqDesigner::solve (const double* targetDb, double* gainsDb, int iterations) const noexcept
{
    double target[2 * kMaxBands];
    for (int j = 0; j < m; ++j)
        target[j] = (j % 2 == 0) ? targetDb[j / 2] : 0.5 * (targetDb[j / 2] + targetDb[j / 2 + 1]);
    solvePoints (target, gainsDb, iterations);
}

void GeqDesigner::residual (const double* target, const double* gainsDb, double* out) const noexcept
{
    // True response of the cascade: |H_k|^2 = (alpha + beta A^2) / (alpha + beta / A^2).
    double a2[kMaxBands], inverse[kMaxBands];
    for (int k = 0; k < n; ++k)
    {
        a2[k] = std::exp (gainsDb[k] * kDbToNeper);
        inverse[k] = 1.0 / a2[k];
    }
    for (int j = 0; j < m; ++j)
    {
        const double* al = alpha.data() + (std::size_t) (j * n);
        const double* be = beta.data() + (std::size_t) (j * n);
        double num = 1.0, den = 1.0;
        for (int k = 0; k < n; ++k)
        {
            num *= al[k] + be[k] * a2[k];
            den *= al[k] + be[k] * inverse[k];
        }
        out[j] = target[j] - 10.0 * std::log10 (num / den);
    }
}

void GeqDesigner::solvePoints (const double* target, double* gainsDb, int iterations) const noexcept
{
    double r[2 * kMaxBands];
    std::copy (target, target + m, r);
    std::fill (gainsDb, gainsDb + n, 0.0);
    for (int pass = 0;; ++pass)
    {
        for (int k = 0; k < n; ++k)
        {
            const double* f = firstPass.data() + (std::size_t) (k * m);
            double s = 0.0;
            for (int j = 0; j < m; ++j)
                s += f[j] * r[j];
            gainsDb[k] = std::clamp (gainsDb[k] + s, -kMaxBellDb, kMaxBellDb);
        }
        if (pass >= iterations)
            return;
        residual (target, gainsDb, r);
    }
}

void GeqDesigner::solveWeighted (const double* target, const double* weights, double* gainsDb, int iterations) const noexcept
{
    // Normal matrix B^T W B + lambda I = L L^T, factorised once; then the same iteration.
    double L[kMaxBands][kMaxBands], r[2 * kMaxBands], v[kMaxBands];
    double mean = 0.0;
    for (int j = 0; j < m; ++j)
        mean += weights[j] / m;
    for (int a = 0; a < n; ++a)
        for (int b = 0; b <= a; ++b)
        {
            double s = (a == b) ? kTikhonov * mean : 0.0;
            for (int j = 0; j < m; ++j)
                s += basis[(std::size_t) (j * n + a)] * weights[j] * basis[(std::size_t) (j * n + b)];
            for (int k = 0; k < b; ++k)
                s -= L[a][k] * L[b][k];
            L[a][b] = (a == b) ? std::sqrt (std::max (s, 1.0e-12 * mean)) : s / L[b][b];
        }
    std::copy (target, target + m, r);
    std::fill (gainsDb, gainsDb + n, 0.0);
    for (int pass = 0;; ++pass)
    {
        for (int a = 0; a < n; ++a)
        {
            double s = 0.0;
            for (int j = 0; j < m; ++j)
                s += basis[(std::size_t) (j * n + a)] * weights[j] * r[j];
            for (int k = 0; k < a; ++k)
                s -= L[a][k] * v[k];
            v[a] = s / L[a][a];
        }
        for (int a = n - 1; a >= 0; --a)
        {
            for (int k = a + 1; k < n; ++k)
                v[a] -= L[k][a] * v[k];
            v[a] /= L[a][a];
            gainsDb[a] = std::clamp (gainsDb[a] + v[a], -kMaxBellDb, kMaxBellDb);
        }
        if (pass >= iterations)
            return;
        residual (target, gainsDb, r);
    }
}

// ------------------------------------------------------------------------------------------------

const std::array<double, GraphicEq::kSlots>& GraphicEq::isoCentres() noexcept
{
    static const std::array<double, kSlots> c { 20.0,   25.0,   31.5,   40.0,   50.0,   63.0,   80.0,   100.0,  125.0,  160.0, 200.0,
                                                250.0,  315.0,  400.0,  500.0,  630.0,  800.0,  1000.0, 1250.0, 1600.0, 2000.0, 2500.0,
                                                3150.0, 4000.0, 5000.0, 6300.0, 8000.0, 10000.0, 12500.0, 16000.0, 20000.0 };
    return c;
}

bool GraphicEq::slotUsed (int bands, int slot) noexcept
{
    switch (bands)
    {
        case 10: return slot % 3 == 2;
        case 15: return slot % 2 == 1 && slot < 30;
        case 31: return true;
        default: return false;
    }
}

void GraphicEq::bandQs (const double* centres, int bands, double fs, double* q) noexcept
{
    auto warped = [fs] (double f) { return std::tan (kPi * std::min (f, 0.45 * fs) / fs); };
    for (int m = 0; m < bands; ++m)
    {
        double rho = (m > 0) ? warped (centres[m]) / warped (centres[m - 1]) : warped (centres[1]) / warped (centres[0]);
        rho = std::pow (std::max (rho, 1.0001), kWidthExponent);
        q[m] = 1.0 / (rho - 1.0 / rho);
    }
}

int GraphicEq::configOf (int bands, bool fine) noexcept
{
    const int c = bands == 10 ? 0 : bands == 15 ? 1 : bands == 31 ? 2 : -1;
    return (c >= 0 && fine) ? c + 3 : c;
}

void GraphicEq::prepare (double sampleRate)
{
    fs = sampleRate;
    upper.resize (1); // the fine design's second cascade (bells 33 .. 64)
    for (int c = 0; c < 3; ++c)
    {
        double centres[kSlots], q[kSlots];
        int count = 0;
        for (int s = 0; s < kSlots; ++s)
            if (slotUsed (kSizes[c], s))
                centres[count++] = isoCentres()[(std::size_t) s];
        bandQs (centres, count, fs, q);
        designers[(std::size_t) c].prepare (centres, q, count, fs);

        // Fine (v0.5, +-18 dB): a bell at every centre and at every geometric midpoint, Q from the
        // same rule on the halved spacing. The fit counts at the centres and midpoints (weight 1)
        // and a little at the points between them (0.2), where the target is the straight line.
        double fineCentres[kMaxBells], fineQ[kMaxBells], weights[2 * kMaxBells];
        const int fine = 2 * count - 1;
        for (int k = 0; k < count; ++k)
        {
            fineCentres[2 * k] = centres[k];
            if (k + 1 < count)
                fineCentres[2 * k + 1] = std::sqrt (centres[k] * centres[k + 1]);
        }
        bandQs (fineCentres, fine, fs, fineQ);
        for (int j = 0; j < 2 * fine - 1; ++j)
            weights[j] = (j % 2 == 0) ? 1.0 : kFineBetweenWeight;
        designers[(std::size_t) c + 3].prepare (fineCentres, fineQ, fine, fs, weights);
    }
    mixStep = 1.0 / (kSmoothS * fs);
    aControl = 1.0 - std::exp (-(double) kControlInterval / (kSmoothS * fs));
    config = configOf (settings.bands, settings.fine);
    pendingConfig = config;
    design();
    gains = gainsTarget;
    applyCoefficients();
    reset();
}

void GraphicEq::reset() noexcept
{
    clearState();
    config = pendingConfig;
    stereo = settings.stereo;
    gains = gainsTarget;
    applyCoefficients();
    mixTarget = (config >= 0) ? 1.0 : 0.0;
    mix = mixTarget;
    gliding = false;
    counter = 0;
}

void GraphicEq::design() noexcept
{
    const int c = configOf (settings.bands, settings.fine);
    gainsTarget.fill (0.0);
    if (c < 0)
    {
        cachedMaxGain = 1.0;
        return;
    }
    double targets[kSlots];
    int count = 0;
    for (int s = 0; s < kSlots; ++s)
        if (slotUsed (kSizes[c % 3], s))
            targets[count++] = std::clamp (settings.sliders[(std::size_t) s], -1.0, 1.0) * std::clamp (settings.rangeDb, 0.0, 24.0);
    if (c < 3)
    {
        designers[(std::size_t) c].solve (targets, gainsTarget.data());
    }
    else
    {
        // Fine: the designer's centres are the slider centres and their midpoints (mean of the two
        // sliders), its own midpoints lie halfway in between (straight line in dB over log f).
        double centreTarget[kMaxBells], pointTarget[2 * kMaxBells];
        const int bells = 2 * count - 1;
        for (int k = 0; k < count; ++k)
        {
            centreTarget[2 * k] = targets[k];
            if (k + 1 < count)
                centreTarget[2 * k + 1] = 0.5 * (targets[k] + targets[k + 1]);
        }
        for (int j = 0; j < 2 * bells - 1; ++j)
            pointTarget[j] = (j % 2 == 0) ? centreTarget[j / 2] : 0.5 * (centreTarget[j / 2] + centreTarget[j / 2 + 1]);
        designers[(std::size_t) c].solvePoints (pointTarget, gainsTarget.data(), 6);
    }

    // Gain bound of the unit: max over frequency of the processed component (>= 1 when one part
    // of the stereo signal passes unchanged).
    const auto& d = designers[(std::size_t) c];
    double A[kMaxBells];
    for (int k = 0; k < d.size(); ++k)
        A[k] = std::pow (10.0, gainsTarget[(std::size_t) k] / 40.0);
    double worstPower = 0.0;
    const double lo = std::log (10.0), hi = std::log (0.4999 * fs);
    auto powerAt = [&] (double logF) {
        const double x = std::tan (kPi * std::exp (logF) / fs);
        double power = 1.0;
        for (int k = 0; k < d.size(); ++k)
            power *= GeqDesigner::bellPower (x / d.warped (k), d.quality (k), A[k]);
        return power;
    };
    int best = 0;
    for (int p = 0; p < kGridPoints; ++p)
    {
        const double power = powerAt (lo + (hi - lo) * p / (kGridPoints - 1));
        if (power > worstPower)
        {
            worstPower = power;
            best = p;
        }
    }
    if (c >= 3)
    {
        // The fine bells are narrower than the grid: the bell centres, and a search around the best
        // grid point, find the peak between grid points.
        for (int k = 0; k < d.size(); ++k)
            worstPower = std::max (worstPower, powerAt (std::log (d.centre (k))));
        double a = lo + (hi - lo) * std::max (0, best - 1) / (kGridPoints - 1), b = lo + (hi - lo) * std::min (kGridPoints - 1, best + 1) / (kGridPoints - 1);
        for (int it = 0; it < 30; ++it) // golden-section search for the maximum
        {
            const double u = b - 0.618 * (b - a), v = a + 0.618 * (b - a);
            if (powerAt (u) > powerAt (v))
                b = v;
            else
                a = u;
        }
        worstPower = std::max (worstPower, powerAt (0.5 * (a + b)));
    }
    const double processed = std::sqrt (worstPower) * dbToAmplitude (0.25);
    cachedMaxGain = (settings.stereo == EqStereoMode::Stereo) ? processed : std::max (1.0, processed);
}

void GraphicEq::clearState() noexcept
{
    std::memset (cascade.ic1, 0, sizeof cascade.ic1);
    std::memset (cascade.ic2, 0, sizeof cascade.ic2);
    for (auto& u : upper)
    {
        std::memset (u.ic1, 0, sizeof u.ic1);
        std::memset (u.ic2, 0, sizeof u.ic2);
    }
}

void GraphicEq::applyCoefficients() noexcept
{
    if (config < 0)
        return;
    const auto& d = designers[(std::size_t) config];
    // Channel 0 is left or mid, channel 1 right or side; the one that is not processed gets identities.
    const bool on[2] = { stereo != EqStereoMode::Right && stereo != EqStereoMode::Side,
                         stereo != EqStereoMode::Left && stereo != EqStereoMode::Mid };
    const int stages = (d.size() + 7) & ~7; // whole groups of the kernel
    for (int k = 0; k < std::min (stages, 2 * SvfCascade::kMaxStages); ++k)
    {
        const auto c = k < d.size() ? svfBell (d.centre (k), d.quality (k), gains[(std::size_t) k], fs) : SvfCoefficients {};
        bell[(std::size_t) k] = c;
        for (int ch = 0; ch < 2; ++ch)
            if (k < SvfCascade::kMaxStages || ! upper.empty())
                setCascadeStage (k < SvfCascade::kMaxStages ? cascade : upper[0], k % SvfCascade::kMaxStages, ch, k < d.size() && on[ch] ? c : SvfCoefficients {});
    }
}

void GraphicEq::setSettings (const GraphicEqSettings& s) noexcept
{
    if (s == settings)
        return;
    const int newConfig = configOf (s.bands, s.fine);
    settings = s;
    design();
    pendingConfig = newConfig;
    if (newConfig != config || s.stereo != stereo)
    {
        mixTarget = 0.0; // fade out; switch size or stereo mode at silence; fade back in
    }
    else
    {
        gliding = true;
        mixTarget = (config >= 0) ? 1.0 : 0.0;
    }
}

void GraphicEq::runGliding (double* l, double* r, int n, int first) noexcept
{
    // The coefficients move on straight lines from the last set to the newest, sample by sample: in steps of
    // 16 samples ten bands that move together were a click (the tone correction, when a decay time jumps).
    const bool on[2] = { stereo != EqStereoMode::Right && stereo != EqStereoMode::Side,
                         stereo != EqStereoMode::Left && stereo != EqStereoMode::Mid };
    for (int k = 0; k < kBells[config] && (k < SvfCascade::kMaxStages || ! upper.empty()); ++k)
    {
        const auto& p = bellBefore[(std::size_t) k];
        const auto& q = bell[(std::size_t) k];
        auto& bank = k < SvfCascade::kMaxStages ? cascade : upper[0];
        const int stage = k % SvfCascade::kMaxStages;
        for (int i = 0; i < n; ++i)
        {
            const double t = (double) (first + i + 1) / kControlInterval;
            SvfCoefficients c;
            c.g = p.g + t * (q.g - p.g);
            c.k = p.k + t * (q.k - p.k);
            c.a1 = 1.0 / (1.0 + c.g * (c.g + c.k));
            c.a2 = c.g * c.a1;
            c.a3 = c.g * c.a2;
            c.m0 = p.m0 + t * (q.m0 - p.m0);
            c.m1 = p.m1 + t * (q.m1 - p.m1);
            c.m2 = p.m2 + t * (q.m2 - p.m2);
            for (int ch = 0; ch < 2; ++ch)
                setCascadeStage (bank, stage, ch, on[ch] ? c : SvfCoefficients {});
            l[i] = processCascadeStage (bank, stage, 0, l[i]);
            r[i] = processCascadeStage (bank, stage, 1, r[i]);
        }
    }
}

void GraphicEq::run (double* l, double* r, int n, int first) noexcept
{
    const int stages = std::min ((kBells[config] + 7) & ~7, 2 * SvfCascade::kMaxStages);
    const bool midSide = stereo == EqStereoMode::Mid || stereo == EqStereoMode::Side;
    if (midSide)
        for (int i = 0; i < n; ++i)
        {
            const double m = 0.5 * (l[i] + r[i]), s = 0.5 * (l[i] - r[i]);
            l[i] = m;
            r[i] = s;
        }
    if (first >= 0)
    {
        runGliding (l, r, n, first);
    }
    else
    {
        vectorKernels().svfCascade (cascade, 0, std::min (stages, SvfCascade::kMaxStages), l, r, n);
        if (stages > SvfCascade::kMaxStages && ! upper.empty())
            vectorKernels().svfCascade (upper[0], 0, stages - SvfCascade::kMaxStages, l, r, n);
    }
    if (midSide)
        for (int i = 0; i < n; ++i)
        {
            const double m = l[i], s = r[i];
            l[i] = m + s;
            r[i] = m - s;
        }
}

void GraphicEq::process (double* l, double* r, int numSamples) noexcept
{
    constexpr int kChunk = 64;
    for (int done = 0; done < numSamples;)
    {
        if (mix <= 0.0 && mixTarget <= 0.0)
        {
            if (pendingConfig != config || stereo != settings.stereo)
            {
                config = pendingConfig;
                stereo = settings.stereo;
                clearState();
                gains = gainsTarget;
                applyCoefficients();
                mixTarget = (config >= 0) ? 1.0 : 0.0;
            }
            if (mixTarget <= 0.0)
                return;
        }
        if (counter == 0 && gliding && config >= 0)
        {
            bool finished = true;
            for (int k = 0; k < kBells[config]; ++k)
            {
                double& g = gains[(std::size_t) k];
                g += aControl * (gainsTarget[(std::size_t) k] - g);
                if (std::abs (gainsTarget[(std::size_t) k] - g) > 1.0e-4)
                    finished = false;
                else
                    g = gainsTarget[(std::size_t) k];
            }
            gliding = ! finished;
            bellBefore = bell;
            applyCoefficients();
        }
        // While the gains glide there is a new set of coefficients every 16 samples, reached in a straight line.
        // A fade ends at the end of a piece, so what follows does not depend on the block size.
        int n = std::min (numSamples - done, gliding ? kControlInterval - counter : kChunk);
        if (mix != mixTarget)
        {
            int left = 0;
            for (double m = mix; left < n && m != mixTarget; ++left)
                m = nextMix (m);
            n = left;
        }
        const int first = gliding ? counter : -1;
        counter = gliding ? (counter + n) % kControlInterval : 0;
        double* const x = l + done;
        double* const y = r + done;
        if (mix >= 1.0 && mixTarget >= 1.0)
        {
            run (x, y, n, first);
        }
        else if (config >= 0)
        {
            double dryL[kChunk], dryR[kChunk];
            std::copy (x, x + n, dryL);
            std::copy (y, y + n, dryR);
            run (x, y, n, first);
            for (int i = 0; i < n; ++i)
            {
                mix = nextMix (mix);
                x[i] = dryL[i] + mix * (x[i] - dryL[i]);
                y[i] = dryR[i] + mix * (y[i] - dryR[i]);
            }
        }
        else
        {
            mix = 0.0;
        }
        done += n;
    }
}

std::complex<double> GraphicEq::response (double freqHz) const noexcept
{
    const int c = configOf (settings.bands, settings.fine);
    if (c < 0)
        return 1.0;
    const auto& d = designers[(std::size_t) c];
    const double w = kTwoPi * std::clamp (freqHz, 1.0, 0.4999 * fs) / fs;
    std::complex<double> h = 1.0;
    for (int k = 0; k < d.size(); ++k)
        h *= svfBell (d.centre (k), d.quality (k), gainsTarget[(std::size_t) k], fs).response (w);
    return h;
}

} // namespace zygote::reverb
