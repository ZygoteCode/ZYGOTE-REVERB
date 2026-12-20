#include "DSP/Eq/GraphicEq.h"

#include "DSP/Eq/ParametricEq.h"

#include <algorithm>
#include <cmath>

namespace zygote::reverb
{
namespace
{
    constexpr double kReferenceGainDb = 17.0;
    constexpr double kMidpointWeight = 0.25;
    constexpr double kTikhonov = 1.0e-4;
    constexpr double kMaxBellDb = 48.0; // alternating +-12 dB sliders need ~37 dB bells (31 bands, Q 2)
    constexpr int kControlInterval = 16;
    constexpr double kSmoothS = 0.020;
    constexpr int kGridPoints = 200;
} // namespace

// ------------------------------------------------------------------------------------------------

double GeqDesigner::bellDb (double x, double q, double gainDb) noexcept
{
    // |H|^2 of (s^2 + (A/q) s + 1) / (s^2 + s/(A q) + 1) at s = j x.
    return 10.0 * std::log10 (bellPower (x, q, std::pow (10.0, gainDb / 40.0)));
}

void GeqDesigner::prepare (const double* centres, const double* q, int bands, double sampleRate)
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
    weight.resize ((std::size_t) m);
    for (int j = 0; j < m; ++j)
    {
        const double f = (j % 2 == 0) ? fc[(std::size_t) (j / 2)] : std::sqrt (fc[(std::size_t) (j / 2)] * fc[(std::size_t) (j / 2 + 1)]);
        pointTan[(std::size_t) j] = std::tan (kPi * std::min (f, 0.4999 * fs) / fs);
        weight[(std::size_t) j] = (j % 2 == 0) ? 1.0 : kMidpointWeight;
    }
    basis.resize ((std::size_t) (m * n));
    for (int j = 0; j < m; ++j)
        for (int k = 0; k < n; ++k)
            basis[(std::size_t) (j * n + k)] = bellDb (pointTan[(std::size_t) j] / warpedCentre[(std::size_t) k], qs[(std::size_t) k], kReferenceGainDb)
                                                / kReferenceGainDb;
    work.resize ((std::size_t) (m * n));
    normal.resize ((std::size_t) (n * n));
    rhs.resize ((std::size_t) n);
    target.resize ((std::size_t) m);

    // First-pass operator F = (B^T W B + lambda I)^-1 B^T W, one column per point.
    firstPass.assign ((std::size_t) (n * m), 0.0);
    for (int a = 0; a < n; ++a)
        for (int b = 0; b < n; ++b)
        {
            double s = (a == b) ? kTikhonov : 0.0;
            for (int j = 0; j < m; ++j)
                s += basis[(std::size_t) (j * n + a)] * weight[(std::size_t) j] * basis[(std::size_t) (j * n + b)];
            normal[(std::size_t) (a * n + b)] = s;
        }
    const auto normalCopy = normal;
    for (int j = 0; j < m; ++j)
    {
        normal = normalCopy;
        for (int a = 0; a < n; ++a)
            rhs[(std::size_t) a] = basis[(std::size_t) (j * n + a)] * weight[(std::size_t) j];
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

void GeqDesigner::solve (const double* targetDb, double* gainsDb, int refinements) noexcept
{
    if (n == 0)
        return;
    for (int j = 0; j < m; ++j)
        target[(std::size_t) j] = (j % 2 == 0) ? targetDb[j / 2] : 0.5 * (targetDb[j / 2] + targetDb[j / 2 + 1]);
    for (int a = 0; a < n; ++a)
    {
        double s = 0.0;
        for (int j = 0; j < m; ++j)
            s += firstPass[(std::size_t) (a * m + j)] * target[(std::size_t) j];
        gainsDb[a] = std::clamp (s, -kMaxBellDb, kMaxBellDb);
    }
    for (int pass = 0; pass < refinements; ++pass)
    {
        // Interaction matrix rebuilt at the current gains (normalised by each gain).
        for (int k = 0; k < n; ++k)
            rhs[(std::size_t) k] = std::pow (10.0, gainsDb[k] / 40.0); // A_k (rhs reused as scratch)
        for (int j = 0; j < m; ++j)
            for (int k = 0; k < n; ++k)
            {
                const double g = gainsDb[k];
                work[(std::size_t) (j * n + k)] =
                    (std::abs (g) > 0.05)
                        ? 10.0 * std::log10 (bellPower (pointTan[(std::size_t) j] / warpedCentre[(std::size_t) k], qs[(std::size_t) k], rhs[(std::size_t) k])) / g
                        : basis[(std::size_t) (j * n + k)];
            }
        for (int a = 0; a < n; ++a)
        {
            double r = 0.0;
            for (int j = 0; j < m; ++j)
                r += work[(std::size_t) (j * n + a)] * weight[(std::size_t) j] * target[(std::size_t) j];
            rhs[(std::size_t) a] = r;
            for (int b = 0; b <= a; ++b)
            {
                double s = (a == b) ? kTikhonov : 0.0;
                for (int j = 0; j < m; ++j)
                    s += work[(std::size_t) (j * n + a)] * weight[(std::size_t) j] * work[(std::size_t) (j * n + b)];
                normal[(std::size_t) (a * n + b)] = normal[(std::size_t) (b * n + a)] = s;
            }
        }
        if (! choleskySolve (n))
            return;
        for (int a = 0; a < n; ++a)
            gainsDb[a] = std::clamp (rhs[(std::size_t) a], -kMaxBellDb, kMaxBellDb);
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

double GraphicEq::bandQ (int bands, double fs) noexcept
{
    // Tuned for the weighted two-pass design: worst centre error over random +-12 dB settings
    // 0.17 .. 0.61 dB (docs/EQ.md section 3). Rates between the classes use the nearest one.
    const int rateClass = fs < 46000.0 ? 0 : fs < 72000.0 ? 1 : fs < 144000.0 ? 2 : 3;
    static constexpr double q10[4] = { 0.8, 0.8, 1.0, 1.0 };
    static constexpr double q15[4] = { 1.1, 1.1, 1.4, 1.5 };
    static constexpr double q31[4] = { 3.0, 2.0, 2.7, 3.0 };
    return bands == 10 ? q10[rateClass] : bands == 15 ? q15[rateClass] : q31[rateClass];
}

int GraphicEq::configOf (int bands) noexcept
{
    return bands == 10 ? 0 : bands == 15 ? 1 : bands == 31 ? 2 : -1;
}

void GraphicEq::prepare (double sampleRate)
{
    fs = sampleRate;
    for (int c = 0; c < 3; ++c)
    {
        double centres[kSlots], q[kSlots];
        int count = 0;
        for (int s = 0; s < kSlots; ++s)
            if (slotUsed (kSizes[c], s))
            {
                centres[count] = isoCentres()[(std::size_t) s];
                q[count] = bandQ (kSizes[c], fs);
                ++count;
            }
        designers[(std::size_t) c].prepare (centres, q, count, fs);
    }
    mixStep = 1.0 / (kSmoothS * fs);
    aControl = 1.0 - std::exp (-(double) kControlInterval / (kSmoothS * fs));
    config = configOf (settings.bands);
    pendingConfig = config;
    design();
    gains = gainsTarget;
    applyCoefficients();
    reset();
}

void GraphicEq::reset() noexcept
{
    for (auto& band : state)
        for (auto& st : band)
            st.reset();
    config = pendingConfig;
    gains = gainsTarget;
    applyCoefficients();
    mixTarget = (config >= 0) ? 1.0 : 0.0;
    mix = mixTarget;
    gliding = false;
    counter = 0;
}

void GraphicEq::design() noexcept
{
    const int c = configOf (settings.bands);
    gainsTarget.fill (0.0);
    if (c < 0)
    {
        cachedMaxGain = 1.0;
        return;
    }
    double targets[kSlots];
    int count = 0;
    for (int s = 0; s < kSlots; ++s)
        if (slotUsed (kSizes[c], s))
            targets[count++] = std::clamp (settings.sliders[(std::size_t) s], -1.0, 1.0) * std::clamp (settings.rangeDb, 0.0, 24.0);
    designers[(std::size_t) c].solve (targets, gainsTarget.data(), 2);

    // Gain bound of the unit: max over frequency of the processed component (>= 1 when one part
    // of the stereo signal passes unchanged).
    const auto& d = designers[(std::size_t) c];
    double A[kSlots];
    for (int k = 0; k < d.size(); ++k)
        A[k] = std::pow (10.0, gainsTarget[(std::size_t) k] / 40.0);
    double worstPower = 0.0;
    const double lo = std::log (10.0), hi = std::log (0.4999 * fs);
    for (int p = 0; p < kGridPoints; ++p)
    {
        const double x = std::tan (kPi * std::exp (lo + (hi - lo) * p / (kGridPoints - 1)) / fs);
        double power = 1.0;
        for (int k = 0; k < d.size(); ++k)
            power *= GeqDesigner::bellPower (x / d.warped (k), d.quality (k), A[k]);
        worstPower = std::max (worstPower, power);
    }
    const double processed = std::sqrt (worstPower) * dbToAmplitude (0.25);
    cachedMaxGain = (settings.stereo == EqStereoMode::Stereo) ? processed : std::max (1.0, processed);
}

void GraphicEq::applyCoefficients() noexcept
{
    if (config < 0)
        return;
    const auto& d = designers[(std::size_t) config];
    for (int k = 0; k < d.size(); ++k)
        coeffs[(std::size_t) k] = svfBell (d.centre (k), d.quality (k), gains[(std::size_t) k], fs);
}

void GraphicEq::setSettings (const GraphicEqSettings& s) noexcept
{
    if (s == settings)
        return;
    const int newConfig = configOf (s.bands);
    const bool stereoChanged = s.stereo != settings.stereo;
    settings = s;
    design();
    if (newConfig != config || stereoChanged)
    {
        pendingConfig = newConfig;
        mixTarget = 0.0; // fade out; switch size or stereo mode at silence; fade back in
    }
    else
    {
        gliding = true;
        mixTarget = (config >= 0) ? 1.0 : 0.0;
    }
}

void GraphicEq::process (double& l, double& r) noexcept
{
    if (mix <= 0.0 && mixTarget <= 0.0)
    {
        if (pendingConfig != config)
        {
            config = pendingConfig;
            for (auto& band : state)
                for (auto& st : band)
                    st.reset();
            gains = gainsTarget;
            applyCoefficients();
            mixTarget = (config >= 0) ? 1.0 : 0.0;
        }
        if (mixTarget <= 0.0)
            return;
    }
    if (++counter >= kControlInterval)
    {
        counter = 0;
        if (gliding && config >= 0)
        {
            bool done = true;
            for (int k = 0; k < kSizes[config]; ++k)
            {
                double& g = gains[(std::size_t) k];
                g += aControl * (gainsTarget[(std::size_t) k] - g);
                if (std::abs (gainsTarget[(std::size_t) k] - g) > 1.0e-4)
                    done = false;
                else
                    g = gainsTarget[(std::size_t) k];
            }
            gliding = ! done;
            applyCoefficients();
        }
    }
    if (mix != mixTarget)
        mix = (mix < mixTarget) ? std::min (mixTarget, mix + mixStep) : std::max (mixTarget, mix - mixStep);
    if (config < 0)
        return;
    const int bands = kSizes[config];
    auto run = [this, bands] (int slot, double x) {
        double y = x;
        for (int k = 0; k < bands; ++k)
            y = state[(std::size_t) k][(std::size_t) slot].process (coeffs[(std::size_t) k], y);
        return x + mix * (y - x);
    };
    switch (settings.stereo)
    {
        case EqStereoMode::Stereo:
            l = run (0, l);
            r = run (1, r);
            break;
        case EqStereoMode::Left:  l = run (0, l); break;
        case EqStereoMode::Right: r = run (1, r); break;
        case EqStereoMode::Mid:
        {
            const double s = 0.5 * (l - r);
            const double mid = run (0, 0.5 * (l + r));
            l = mid + s;
            r = mid - s;
            break;
        }
        case EqStereoMode::Side:
        {
            const double mid = 0.5 * (l + r);
            const double s = run (0, 0.5 * (l - r));
            l = mid + s;
            r = mid - s;
            break;
        }
        case EqStereoMode::Count: break;
    }
}

std::complex<double> GraphicEq::response (double freqHz) const noexcept
{
    const int c = configOf (settings.bands);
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
