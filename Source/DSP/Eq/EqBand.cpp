#include "DSP/Eq/EqBand.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace zygote::reverb
{
namespace
{
    constexpr double kButterQ4[2] = { 0.54119610014619698, 1.30656296487637652 };

    SvfCoefficients base (double g, double k) noexcept
    {
        SvfCoefficients c;
        c.g = g;
        c.k = k;
        c.a1 = 1.0 / (1.0 + g * (g + k));
        c.a2 = g * c.a1;
        c.a3 = g * c.a2;
        return c;
    }

    double warp (double freqHz, double fs) noexcept
    {
        return std::tan (kPi * std::clamp (freqHz, 10.0, 0.45 * fs) / fs);
    }

    double clampQ (double q) noexcept { return std::clamp (q, 0.1, 40.0); }

    //------------------------------------------------------------------------------ matched designs

    /** Analogue prototype H(s) = (n2 s^2 + n1 s + n0) / (d2 s^2 + d1 s + d0), s relative to f0. */
    struct Prototype
    {
        double n2, n1, n0, d2, d1, d0;

        [[nodiscard]] double powerAt (double u) const noexcept // u = (f / f0)^2
        {
            const double n = n0 - n2 * u, d = d0 - d2 * u;
            return (n * n + n1 * n1 * u) / (d * d + d1 * d1 * u);
        }
    };

    /** Second-order section as numerator b and denominator 1, a1, a2. */
    struct Section
    {
        double b0, b1, b2, a1, a2;
        bool usable = true; // false: the bilinear design is the better or the only stable one

        [[nodiscard]] Section inverted() const noexcept { return { 1.0 / b0, a1 / b0, a2 / b0, b1 / b0, b2 / b0, usable }; }

        /** The same transfer function as a TPT state-variable stage. */
        [[nodiscard]] SvfCoefficients toSvf (double trim = 1.0) const noexcept
        {
            const double dc = 1.0 + a1 + a2, nyquist = 1.0 - a1 + a2;
            auto c = base (std::sqrt (dc / nyquist), 2.0 * (1.0 - a2) / std::sqrt (dc * nyquist));
            const double m0 = (b0 - b1 + b2) / nyquist;
            c.m0 = trim * m0;
            c.m1 = trim * (b0 - b2 - m0 * (1.0 - a2)) * 2.0 / (nyquist * c.g);
            c.m2 = trim * ((b0 + b1 + b2) / dc - m0);
            return c;
        }
    };

    /** Magnitude form of a denominator (or numerator) in phi1 = sin^2(w/2), phi0 = 1 - phi1,
        phi2 = 4 phi0 phi1: |A|^2 = A0 phi0 + A1 phi1 + A2 phi2. */
    struct Phi
    {
        double p0, p1, p2;
        explicit Phi (double w) noexcept
        {
            const double s = std::sin (0.5 * w);
            p1 = s * s;
            p0 = 1.0 - p1;
            p2 = 4.0 * p0 * p1;
        }
    };

    /** Minimum-phase numerator with the magnitude B0 phi0 + B1 phi1 + B2 phi2. Its zeros lie inside
        the unit circle only where that magnitude is positive at every frequency. Shelves of high Q
        close to Nyquist can miss that, and a cut would turn those zeros into poles. */
    void minimumPhase (double B0, double B1, double B2, Section& s) noexcept
    {
        const double r0 = std::sqrt (std::max (B0, 0.0)), r1 = std::sqrt (std::max (B1, 0.0));
        const double W = 0.5 * (r0 + r1);
        s.usable = B0 > 0.0 && B1 > 0.0 && W * W + B2 > 0.0 && std::isfinite (B1) && std::isfinite (B2);
        s.b0 = 0.5 * (W + std::sqrt (std::max (W * W + B2, 0.0)));
        s.b1 = 0.5 * (r0 - r1);
        s.b2 = s.b0 > 0.0 ? -B2 / (4.0 * s.b0) : 0.0;
    }

    enum class Shape { Bell, LowShelf, HighShelf, LowPass, HighPass, BandPass, Notch };

    /** `boost` is the linear peak gain of the bell and the shelves (>= 1). */
    Section matchedSection (Shape shape, double f0, double q, double boost, double fs) noexcept
    {
        const double A = std::sqrt (boost), sqrtA = std::sqrt (A);
        Prototype p {};
        switch (shape)
        {
            case Shape::Bell:      p = { 1.0, A / q, 1.0, 1.0, 1.0 / (A * q), 1.0 }; break;
            case Shape::LowShelf:  p = { A, A * sqrtA / q, A * A, A, sqrtA / q, 1.0 }; break;
            case Shape::HighShelf: p = { A * A, A * sqrtA / q, A, 1.0, sqrtA / q, A }; break;
            case Shape::LowPass:   p = { 0.0, 0.0, 1.0, 1.0, 1.0 / q, 1.0 }; break;
            case Shape::HighPass:  p = { 1.0, 0.0, 0.0, 1.0, 1.0 / q, 1.0 }; break;
            case Shape::BandPass:  p = { 0.0, 1.0 / q, 0.0, 1.0, 1.0 / q, 1.0 }; break;
            case Shape::Notch:     p = { 1.0, 0.0, 1.0, 1.0, 1.0 / q, 1.0 }; break;
        }
        const double w0 = kTwoPi * f0 / fs;
        // Poles: matched z-transform of the prototype's.
        const double wp = w0 * std::sqrt (p.d0 / p.d2), damping = 0.5 * p.d1 / std::sqrt (p.d0 * p.d2);
        Section s {};
        const double decay = std::exp (-damping * wp);
        s.a1 = -2.0 * decay * (damping <= 1.0 ? std::cos (std::min (std::sqrt (1.0 - damping * damping) * wp, kPi))
                                              : std::cosh (std::sqrt (damping * damping - 1.0) * wp));
        s.a2 = decay * decay;
        const double dc = 1.0 + s.a1 + s.a2, nyquist = 1.0 - s.a1 + s.a2;
        const double A0 = dc * dc, A1 = nyquist * nyquist, A2 = -4.0 * s.a2;
        auto denominator = [&] (const Phi& x) { return A0 * x.p0 + A1 * x.p1 + A2 * x.p2; };

        const Phi centre (w0);
        if (shape == Shape::Bell)
        {
            // Unity at DC, the peak gain at the centre and a horizontal tangent there.
            const double power = boost * boost, r1 = denominator (centre) * power;
            const double r2 = (-A0 + A1 + 4.0 * (centre.p0 - centre.p1) * A2) * power;
            const double B2 = (r1 - r2 * centre.p1 - A0) / (4.0 * centre.p1 * centre.p1);
            minimumPhase (A0, r2 + A0 + 4.0 * (centre.p1 - centre.p0) * B2, B2, s);
            return s;
        }
        if (shape == Shape::HighPass)
        {
            s.b0 = s.b2 = q * std::sqrt (std::max (denominator (centre), 0.0)) / (4.0 * centre.p1);
            s.b1 = -2.0 * s.b0;
            return s;
        }
        if (shape == Shape::Notch)
        {
            s.b0 = s.b2 = dc / (4.0 * centre.p1); // zeros on the unit circle at w0, unity at DC
            s.b1 = -2.0 * std::cos (w0) * s.b0;
            return s;
        }
        // DC exact; B1 and B2 by least squares of the relative magnitude error up to Nyquist.
        const double B0 = A0 * p.powerAt (0.0);
        constexpr int kFit = 12;
        const double lo = std::max (20.0, f0 / 8.0), hi = std::min (0.5 * fs, 22000.0);
        const double ratio = std::pow (hi / lo, 1.0 / (kFit - 1));
        double f = lo, m11 = 0.0, m12 = 0.0, m22 = 0.0, y1 = 0.0, y2 = 0.0;
        struct Point
        {
            Phi x { 0.0 };
            double wanted = 0.0;
        } points[kFit + 3];
        for (int i = 0; i < kFit; ++i, f *= ratio)
        {
            const Phi x (kTwoPi * f / fs);
            const double wanted = p.powerAt ((f / f0) * (f / f0));
            points[i] = { x, wanted };
            const double weight = 1.0 / std::max (wanted * denominator (x), 1.0e-60);
            const double u = x.p1 * weight, v = x.p2 * weight, y = 1.0 - B0 * x.p0 * weight;
            m11 += u * u;
            m12 += u * v;
            m22 += v * v;
            y1 += u * y;
            y2 += v * y;
        }
        const double det = m11 * m22 - m12 * m12;
        const double B1 = (y1 * m22 - y2 * m12) / det, B2 = (y2 * m11 - y1 * m12) / det;
        minimumPhase (B0, B1, B2, s);
        if (shape != Shape::LowShelf && shape != Shape::HighShelf)
        {
            s.usable = true; // never inverted: a zero on or beyond the unit circle does no harm
            return s;
        }
        if (q > 1.0)
        {
            // Twelve points do not always catch a narrow resonance. Two alternatives: zeros by the matched
            // z-transform as well (resonances exactly where they belong, less exact in between) and the
            // bilinear design, which is the prototype itself at the warped frequency. The one that stays
            // closest to the prototype wins.
            int count = kFit;
            for (const double r : { 1.0 / sqrtA, 1.0, sqrtA })
                if (f0 * r < hi)
                    points[count++] = { Phi (w0 * r), p.powerAt (r * r) };
            auto farthest = [] (double worst, double power, double wanted) { return std::max ({ worst, power / wanted, wanted / power }); };
            auto errorOf = [&] (double n0, double n1, double n2) {
                auto at = [&] (const Phi& x) { return (n0 * x.p0 + n1 * x.p1 + n2 * x.p2) / denominator (x); };
                double worst = 1.0;
                for (int i = 0; i < count; ++i)
                    worst = farthest (worst, at (points[i].x), points[i].wanted);
                // Where the numerator is smallest or largest: a zero close to the unit circle, a narrow
                // resonance once inverted, can hide between all the other points.
                if (const double x = (n1 - n0 + 4.0 * n2) / (8.0 * n2); x > 0.0 && x < 1.0)
                {
                    const double w = 2.0 * std::asin (std::sqrt (x));
                    worst = farthest (worst, at (Phi (w)), p.powerAt ((w / w0) * (w / w0)));
                }
                return worst;
            };
            double worstBilinear = 1.0;
            for (int i = 0; i < count; ++i)
            {
                const auto& x = points[i].x;
                worstBilinear = farthest (worstBilinear, p.powerAt (x.p1 * centre.p0 / (x.p0 * centre.p1)), points[i].wanted);
            }
            const double worstFit = s.usable ? errorOf (B0, B1, B2) : std::numeric_limits<double>::infinity();
            const double wz = w0 * std::sqrt (p.n0 / p.n2), zeta = 0.5 * p.n1 / std::sqrt (p.n0 * p.n2), shrink = std::exp (-zeta * wz);
            const double z1 = -2.0 * shrink * (zeta <= 1.0 ? std::cos (std::min (std::sqrt (1.0 - zeta * zeta) * wz, kPi))
                                                           : std::cosh (std::sqrt (zeta * zeta - 1.0) * wz));
            const double z2 = shrink * shrink, k = std::sqrt (B0) / (1.0 + z1 + z2);
            const double worstZeros = errorOf (B0, k * k * (1.0 - z1 + z2) * (1.0 - z1 + z2), -4.0 * k * k * z2);
            // A sharp resonance at Nyquist meets its mirror image there and comes out twice as high; the
            // bilinear design keeps it below.
            const bool atNyquist = q > 2.0 && std::max (wp, wz) > 0.9 * kPi;
            s.usable = ! atNyquist && std::min (worstFit, worstZeros) <= worstBilinear;
            if (worstZeros < worstFit)
            {
                s.b0 = k;
                s.b1 = k * z1;
                s.b2 = k * z2;
            }
        }
        return s;
    }

    /** v0.5 high cut of 24 dB/octave fitted as one cascade: both sections keep the poles of the
        matched z-transform and DC exact, and their numerators (B1, B2 of each) are fitted together,
        by alternating least squares, so that the cascade follows the product of the two Butterworth
        prototypes up to Nyquist (each section fitted alone misses it by up to 1.6 dB at 44.1 kHz).
        Two fits: plain least squares and one reweighted towards the largest errors; the one with the
        smaller worst error on a dense check wins (within 0.5 dB at every corner and rate). */
    bool fittedHighCut24 (double f0, double q1, double q2, double fs, Section& first, Section& second) noexcept
    {
        constexpr int kPoints = 24, kCheck = 96;
        const Prototype proto[2] = { { 0.0, 0.0, 1.0, 1.0, 1.0 / q1, 1.0 }, { 0.0, 0.0, 1.0, 1.0, 1.0 / q2, 1.0 } };
        const double w0 = kTwoPi * f0 / fs;
        Section sec[2] {};
        double A[2][3]; // denominator power of each section in phi form
        for (int k = 0; k < 2; ++k)
        {
            const double damping = 0.5 * proto[k].d1, decay = std::exp (-damping * w0);
            sec[k].a1 = -2.0 * decay * (damping <= 1.0 ? std::cos (std::min (std::sqrt (1.0 - damping * damping) * w0, kPi))
                                                       : std::cosh (std::sqrt (damping * damping - 1.0) * w0));
            sec[k].a2 = decay * decay;
            const double dc = 1.0 + sec[k].a1 + sec[k].a2, nyquist = 1.0 - sec[k].a1 + sec[k].a2;
            A[k][0] = dc * dc;
            A[k][1] = nyquist * nyquist;
            A[k][2] = -4.0 * sec[k].a2;
        }
        const double lo = std::max (20.0, f0 / 8.0), hi = std::min (0.5 * fs, 22000.0) * 0.999;
        struct PhiPoint
        {
            double p0 = 0.0, p1 = 0.0, p2 = 0.0;
        } x[kPoints];
        double wanted[kPoints] {}, den[2][kPoints] {};
        for (int i = 0; i < kPoints; ++i)
        {
            const double f = lo * std::pow (hi / lo, (double) i / (kPoints - 1));
            const Phi ph (kTwoPi * f / fs);
            x[i] = { ph.p0, ph.p1, ph.p2 };
            const double u2 = (f / f0) * (f / f0);
            wanted[i] = proto[0].powerAt (u2) * proto[1].powerAt (u2);
            for (int k = 0; k < 2; ++k)
                den[k][i] = A[k][0] * x[i].p0 + A[k][1] * x[i].p1 + A[k][2] * x[i].p2;
        }
        auto numerator = [&] (const double (&B)[3], int i) { return B[0] * x[i].p0 + B[1] * x[i].p1 + B[2] * x[i].p2; };
        // B[k][1], B[k][2] minimising sum w (cascade / wanted - 1)^2 with the other section fixed.
        auto fit = [&] (int k, const double (&other)[3], const double* weights, double (&out)[3]) {
            const int o = 1 - k;
            double m11 = 0.0, m12 = 0.0, m22 = 0.0, y1 = 0.0, y2 = 0.0;
            for (int i = 0; i < kPoints; ++i)
            {
                const double scale = numerator (other, i) / (den[o][i] * den[k][i] * wanted[i]);
                const double u = x[i].p1 * scale, v = x[i].p2 * scale, y = 1.0 - out[0] * x[i].p0 * scale, w = weights[i];
                m11 += w * u * u;
                m12 += w * u * v;
                m22 += w * v * v;
                y1 += w * u * y;
                y2 += w * v * y;
            }
            const double det = m11 * m22 - m12 * m12;
            if (std::abs (det) < 1.0e-300)
                return;
            out[1] = (y1 * m22 - y2 * m12) / det;
            out[2] = (y2 * m11 - y1 * m12) / det;
        };
        auto worstOf = [&] (const double (&B0)[3], const double (&B1)[3]) {
            double worst = 0.0;
            for (int i = 0; i < kCheck; ++i)
            {
                const double f = 20.0 * std::pow (std::min (0.4999 * fs, 20000.0) / 20.0, (double) i / (kCheck - 1));
                const Phi p (kTwoPi * f / fs);
                const double u2 = (f / f0) * (f / f0), want = proto[0].powerAt (u2) * proto[1].powerAt (u2);
                if (want < 1.0e-3) // below -30 dB
                    continue;
                const double n0 = B0[0] * p.p0 + B0[1] * p.p1 + B0[2] * p.p2, n1 = B1[0] * p.p0 + B1[1] * p.p1 + B1[2] * p.p2;
                const double d0 = A[0][0] * p.p0 + A[0][1] * p.p1 + A[0][2] * p.p2, d1 = A[1][0] * p.p0 + A[1][1] * p.p1 + A[1][2] * p.p2;
                if (n0 <= 0.0 || n1 <= 0.0)
                    return std::numeric_limits<double>::infinity(); // a zero on the unit circle: not usable
                worst = std::max (worst, std::abs (10.0 * std::log10 (n0 * n1 / (d0 * d1 * want))));
            }
            return worst;
        };
        double best[2][3] {}, bestWorst = std::numeric_limits<double>::infinity();
        for (const double reweight : { 0.0, 2.0 })
        {
            double B[2][3] = { { A[0][0], 0.0, 0.0 }, { A[1][0], 0.0, 0.0 } }; // DC exact: B0 = A0
            double weights[kPoints];
            std::fill (weights, weights + kPoints, 1.0);
            // Start: section 0 fitted alone against its own prototype (the "other" section then has
            // unit power: numerator p0 + p1 = 1, and the target is divided by its denominator), section 1
            // against what section 0 leaves; then alternate.
            {
                const double unity[3] = { 1.0, 1.0, 0.0 };
                double saved[kPoints];
                for (int i = 0; i < kPoints; ++i)
                {
                    saved[i] = wanted[i];
                    const double f = lo * std::pow (hi / lo, (double) i / (kPoints - 1)), u2 = (f / f0) * (f / f0);
                    wanted[i] = proto[0].powerAt (u2) / den[1][i];
                }
                fit (0, unity, weights, B[0]);
                for (int i = 0; i < kPoints; ++i)
                    wanted[i] = saved[i];
            }
            fit (1, B[0], weights, B[1]);
            for (int round = 0; round < 10; ++round)
            {
                fit (0, B[1], weights, B[0]);
                fit (1, B[0], weights, B[1]);
                if (reweight > 0.0)
                {
                    double mean = 0.0;
                    for (int i = 0; i < kPoints; ++i)
                    {
                        const double model = numerator (B[0], i) * numerator (B[1], i) / (den[0][i] * den[1][i]);
                        const double error = std::abs (10.0 * std::log10 (std::max (model, 1.0e-300) / wanted[i]));
                        weights[i] *= std::pow (1.0 + error, reweight);
                        mean += weights[i] / kPoints;
                    }
                    for (int i = 0; i < kPoints; ++i)
                        weights[i] /= mean;
                }
            }
            const double worst = worstOf (B[0], B[1]);
            if (worst < bestWorst)
            {
                bestWorst = worst;
                for (int k = 0; k < 2; ++k)
                    for (int j = 0; j < 3; ++j)
                        best[k][j] = B[k][j];
            }
        }
        if (! std::isfinite (bestWorst))
            return false;
        for (int k = 0; k < 2; ++k)
        {
            minimumPhase (best[k][0], best[k][1], best[k][2], sec[k]);
            if (! (std::isfinite (sec[k].b0) && std::isfinite (sec[k].b1) && std::isfinite (sec[k].b2)))
                return false;
        }
        first = sec[0];
        second = sec[1];
        return true;
    }

    SvfCoefficients bilinear (Shape shape, double f, double q, double gainDb, double fs) noexcept
    {
        switch (shape)
        {
            case Shape::Bell:      return svfBell (f, q, gainDb, fs);
            case Shape::LowShelf:  return svfLowShelf (f, q, gainDb, fs);
            case Shape::HighShelf: return svfHighShelf (f, q, gainDb, fs);
            case Shape::LowPass:   return svfLowPass (f, q, fs);
            case Shape::HighPass:  return svfHighPass (f, q, fs);
            case Shape::BandPass:  return svfBandPass (f, q, fs);
            case Shape::Notch:     return svfNotch (f, q, fs);
        }
        return {};
    }

    SvfCoefficients matched (Shape shape, double freqHz, double q, double gainDb, double fs, double trim = 1.0) noexcept
    {
        const bool gains = shape == Shape::Bell || shape == Shape::LowShelf || shape == Shape::HighShelf;
        const double f = std::clamp (freqHz, 10.0, 0.45 * fs);
        if (gains && gainDb == 0.0)
        {
            // Exactly transparent (m1 = m2 = 0), but with the band's own tuning: its state stays that
            // of the band, so a gain that starts to move from 0 dB starts without a transient (v0.5;
            // the output is the input either way).
            auto c = base (warp (f, fs), 1.0 / clampQ (q));
            c.m0 = trim;
            c.m1 = c.m2 = 0.0;
            return c;
        }
        const auto s = matchedSection (shape, f, clampQ (q), gains ? std::pow (10.0, std::abs (gainDb) / 20.0) : 1.0, fs);
        if (! s.usable)
        {
            auto c = bilinear (shape, f, q, gainDb, fs);
            c.m0 *= trim;
            c.m1 *= trim;
            c.m2 *= trim;
            return c;
        }
        return (gains && gainDb < 0.0 ? s.inverted() : s).toSvf (trim);
    }
} // namespace

SvfCoefficients svfBell (double f, double q, double gainDb, double fs) noexcept
{
    const double A = std::pow (10.0, gainDb / 40.0);
    auto c = base (warp (f, fs), 1.0 / (clampQ (q) * A));
    c.m0 = 1.0;
    c.m1 = c.k * (A * A - 1.0);
    c.m2 = 0.0;
    return c;
}

SvfCoefficients svfLowShelf (double f, double q, double gainDb, double fs) noexcept
{
    const double A = std::pow (10.0, gainDb / 40.0);
    auto c = base (warp (f, fs) / std::sqrt (A), 1.0 / clampQ (q));
    c.m0 = 1.0;
    c.m1 = c.k * (A - 1.0);
    c.m2 = A * A - 1.0;
    return c;
}

SvfCoefficients svfHighShelf (double f, double q, double gainDb, double fs) noexcept
{
    const double A = std::pow (10.0, gainDb / 40.0);
    auto c = base (warp (f, fs) * std::sqrt (A), 1.0 / clampQ (q));
    c.m0 = A * A;
    c.m1 = c.k * (1.0 - A) * A;
    c.m2 = 1.0 - A * A;
    return c;
}

SvfCoefficients svfHighPass (double f, double q, double fs) noexcept
{
    auto c = base (warp (f, fs), 1.0 / clampQ (q));
    c.m0 = 1.0;
    c.m1 = -c.k;
    c.m2 = -1.0;
    return c;
}

SvfCoefficients svfLowPass (double f, double q, double fs) noexcept
{
    auto c = base (warp (f, fs), 1.0 / clampQ (q));
    c.m0 = 0.0;
    c.m1 = 0.0;
    c.m2 = 1.0;
    return c;
}

SvfCoefficients svfNotch (double f, double q, double fs) noexcept
{
    auto c = base (warp (f, fs), 1.0 / clampQ (q));
    c.m0 = 1.0;
    c.m1 = -c.k;
    c.m2 = 0.0;
    return c;
}

SvfCoefficients svfBandPass (double f, double q, double fs) noexcept
{
    auto c = base (warp (f, fs), 1.0 / clampQ (q));
    c.m0 = 0.0;
    c.m1 = c.k; // k * BP(s) = 1 at the centre: 0 dB peak
    c.m2 = 0.0;
    return c;
}

SvfCoefficients svfTilt (double f, double q, double gainDb, double fs) noexcept
{
    // High shelf of +gain followed by a broadband -gain/2: lows -gain/2, highs +gain/2.
    auto c = svfHighShelf (f, q, gainDb, fs);
    const double trim = std::pow (10.0, -gainDb / 40.0);
    c.m0 *= trim;
    c.m1 *= trim;
    c.m2 *= trim;
    return c;
}

EqBandDesign designEqBand (EqBandType type, double f, double q, double gainDb, double fs, EqMatching matching) noexcept
{
    EqBandDesign d;
    if (matching == EqMatching::MatchedFit && type == EqBandType::HighCut24)
    {
        const double fc = std::clamp (f, 10.0, 0.45 * fs);
        const double q4 = kButterQ4[1] * clampQ (q) / 0.70710678118654752440;
        Section first {}, second {};
        if (fittedHighCut24 (fc, kButterQ4[0], clampQ (q4), fs, first, second))
        {
            d.stage[0] = first.toSvf();
            d.stage[1] = second.toSvf();
            d.stages = 2;
            return d;
        }
    }
    if (matching == EqMatching::Matched || matching == EqMatching::MatchedFit)
    {
        const double q4 = kButterQ4[1] * clampQ (q) / 0.70710678118654752440;
        switch (type)
        {
            case EqBandType::Bell:      d.stage[0] = matched (Shape::Bell, f, q, gainDb, fs); break;
            case EqBandType::LowShelf:  d.stage[0] = matched (Shape::LowShelf, f, q, gainDb, fs); break;
            case EqBandType::HighShelf: d.stage[0] = matched (Shape::HighShelf, f, q, gainDb, fs); break;
            case EqBandType::Tilt:      d.stage[0] = matched (Shape::HighShelf, f, q, gainDb, fs, std::pow (10.0, -gainDb / 40.0)); break;
            case EqBandType::LowCut12:  d.stage[0] = matched (Shape::HighPass, f, q, 0.0, fs); break;
            case EqBandType::HighCut12: d.stage[0] = matched (Shape::LowPass, f, q, 0.0, fs); break;
            case EqBandType::Notch:     d.stage[0] = matched (Shape::Notch, f, q, 0.0, fs); break;
            case EqBandType::BandPass:  d.stage[0] = matched (Shape::BandPass, f, q, 0.0, fs); break;
            case EqBandType::LowCut24:
            case EqBandType::HighCut24:
            {
                const auto shape = type == EqBandType::LowCut24 ? Shape::HighPass : Shape::LowPass;
                d.stage[0] = matched (shape, f, kButterQ4[0], 0.0, fs);
                d.stage[1] = matched (shape, f, q4, 0.0, fs);
                d.stages = 2;
                break;
            }
            case EqBandType::Count: break;
        }
        return d;
    }
    switch (type)
    {
        case EqBandType::Bell:      d.stage[0] = svfBell (f, q, gainDb, fs); break;
        case EqBandType::LowShelf:  d.stage[0] = svfLowShelf (f, q, gainDb, fs); break;
        case EqBandType::HighShelf: d.stage[0] = svfHighShelf (f, q, gainDb, fs); break;
        case EqBandType::LowCut12:  d.stage[0] = svfHighPass (f, q, fs); break;
        case EqBandType::HighCut12: d.stage[0] = svfLowPass (f, q, fs); break;
        case EqBandType::LowCut24:
            d.stage[0] = svfHighPass (f, kButterQ4[0], fs);
            d.stage[1] = svfHighPass (f, kButterQ4[1] * clampQ (q) / 0.70710678118654752440, fs);
            d.stages = 2;
            break;
        case EqBandType::HighCut24:
            d.stage[0] = svfLowPass (f, kButterQ4[0], fs);
            d.stage[1] = svfLowPass (f, kButterQ4[1] * clampQ (q) / 0.70710678118654752440, fs);
            d.stages = 2;
            break;
        case EqBandType::Notch:     d.stage[0] = svfNotch (f, q, fs); break;
        case EqBandType::BandPass:  d.stage[0] = svfBandPass (f, q, fs); break;
        case EqBandType::Tilt:      d.stage[0] = svfTilt (f, q, gainDb, fs); break;
        case EqBandType::Count:     break;
    }
    return d;
}

BiquadCoefficients designCut (CutType type, double freqHz, double fs, EqMatching matching) noexcept
{
    constexpr double q = 0.70710678118654752440;
    if (matching == EqMatching::Matched || matching == EqMatching::MatchedFit)
        if (const auto s = matchedSection (type == CutType::LowCut ? Shape::HighPass : Shape::LowPass, std::clamp (freqHz, 10.0, 0.45 * fs), q, 1.0, fs); s.usable)
            return { s.b0, s.b1, s.b2, s.a1, s.a2 };
    return designBiquad (type == CutType::LowCut ? FilterType::HighPass : FilterType::LowPass, freqHz, q, 0.0, fs);
}

} // namespace zygote::reverb
