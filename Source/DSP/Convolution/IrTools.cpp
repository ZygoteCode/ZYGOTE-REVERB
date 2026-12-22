#include "DSP/Convolution/IrTools.h"

#include "DSP/Core/MathUtils.h"
#include "DSP/Core/ParallelFor.h"
#include "DSP/Filters/Biquad.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <numeric>

namespace zygote::reverb
{
namespace
{
    double besselI0 (double x) noexcept
    {
        double sum = 1.0, term = 1.0;
        for (int k = 1; k < 50; ++k)
        {
            term *= (x / (2.0 * k)) * (x / (2.0 * k));
            sum += term;
            if (term < 1.0e-12 * sum)
                break;
        }
        return sum;
    }

    double decayFit (const std::vector<double>& edc, double fs, double from, double to) noexcept
    {
        double sx = 0, sy = 0, sxx = 0, sxy = 0;
        int n = 0;
        for (std::size_t i = 0; i < edc.size(); ++i)
            if (edc[i] <= from && edc[i] >= to)
            {
                const double t = (double) i / fs;
                sx += t; sy += edc[i]; sxx += t * t; sxy += t * edc[i];
                ++n;
            }
        if (n < 8)
            return 0.0;
        const double slope = (n * sxy - sx * sy) / (n * sxx - sx * sx);
        return slope < 0.0 ? -60.0 / slope : 0.0;
    }

    double decayTime (const std::vector<double>& edc, double fs) noexcept
    {
        const double minDb = edc.empty() ? 0.0 : edc.back();
        if (minDb < -36.0)
            return decayFit (edc, fs, -5.0, -35.0);   // T30
        if (minDb < -26.0)
            return decayFit (edc, fs, -5.0, -25.0);   // T20
        return decayFit (edc, fs, -1.0, std::max (minDb + 1.0, -20.0));
    }

    std::vector<float> mono (const IrData& ir)
    {
        std::vector<float> m ((std::size_t) ir.length(), 0.0f);
        for (const auto& c : ir.channels)
            for (std::size_t i = 0; i < m.size() && i < c.size(); ++i)
                m[i] += c[i];
        return m;
    }

    // Q values of the two biquad sections of a 4th-order Butterworth filter.
    constexpr double kButterQ4[2] = { 0.54119610014619698, 1.30656296487637652 };

    void butterworth4 (std::vector<float>& x, bool highPass, double cutoffHz, double fs, bool backward)
    {
        Biquad section[2];
        for (int i = 0; i < 2; ++i)
            section[i].setCoefficients (designBiquad (highPass ? FilterType::HighPass : FilterType::LowPass, cutoffHz, kButterQ4[i], 0.0, fs));
        auto run = [&section] (float& v) { v = (float) section[1].process (section[0].process (v)); };
        if (backward)
            for (auto it = x.rbegin(); it != x.rend(); ++it)
                run (*it);
        else
            for (auto& v : x)
                run (v);
    }

    /** Octave band through 12th-order Butterworth filters: 36 dB down at the centre of the next octave (the
        4th order of octaveBand(): 12 dB). */
    constexpr int kSteepOrder = 12;
    std::vector<float> steepOctaveBand (const std::vector<float>& x, double centreHz, double fs)
    {
        Biquad section[kSteepOrder];
        for (int i = 0; i < kSteepOrder / 2; ++i)
        {
            const double q = 0.5 / std::cos (kPi * (2 * i + 1) / (2.0 * kSteepOrder));
            section[2 * i].setCoefficients (designBiquad (FilterType::HighPass, centreHz / std::numbers::sqrt2, q, 0.0, fs));
            section[2 * i + 1].setCoefficients (designBiquad (FilterType::LowPass, std::min (centreHz * std::numbers::sqrt2, 0.45 * fs), q, 0.0, fs));
        }
        auto y = x;
        for (auto& v : y)
        {
            double s = v;
            for (auto& f : section)
                s = f.process (s);
            v = (float) s;
        }
        return y;
    }
} // namespace

void zeroPhaseButterworth4 (std::vector<float>& x, bool highPass, double cutoffHz, double sampleRate)
{
    const double fc = std::clamp (cutoffHz, 1.0, 0.45 * sampleRate);
    butterworth4 (x, highPass, fc, sampleRate, false);
    butterworth4 (x, highPass, fc, sampleRate, true);
}

std::vector<float> octaveBand (const std::vector<float>& x, double centreHz, double sampleRate)
{
    auto y = x;
    butterworth4 (y, true, std::clamp (centreHz / std::sqrt (2.0), 1.0, 0.45 * sampleRate), sampleRate, false);
    butterworth4 (y, false, std::clamp (centreHz * std::sqrt (2.0), 1.0, 0.45 * sampleRate), sampleRate, false);
    return y;
}

std::vector<float> resampleOffline (const std::vector<float>& x, double fromRate, double toRate)
{
    if (x.empty() || ! (fromRate > 0.0) || ! (toRate > 0.0) || std::abs (fromRate - toRate) < 1.0e-9)
        return x;
    const double ratio = fromRate / toRate;             // input samples per output sample
    const double fc = std::min (1.0, toRate / fromRate); // normalised cutoff
    const int zeroCrossings = 32;
    const double halfWidth = zeroCrossings / fc;         // in input samples
    const double beta = 9.0, i0Beta = besselI0 (beta);

    // Tabulated kernel (fc sinc(fc d) * Kaiser(d / halfWidth)), 512 points per input sample,
    // linearly interpolated: accurate to ~1e-6 and fast enough for 10 s IRs.
    constexpr int kResolution = 512;
    const int tableSize = (int) std::ceil (2.0 * halfWidth * kResolution) + 2;
    std::vector<double> table ((std::size_t) tableSize);
    for (int i = 0; i < tableSize; ++i)
    {
        const double d = (double) i / kResolution - halfWidth;
        const double arg = kPi * fc * d;
        const double sinc = (std::abs (arg) < 1.0e-12) ? 1.0 : std::sin (arg) / arg;
        const double r = d / halfWidth;
        const double w = (std::abs (r) >= 1.0) ? 0.0 : besselI0 (beta * std::sqrt (1.0 - r * r)) / i0Beta;
        table[(std::size_t) i] = fc * sinc * w;
    }
    auto kernel = [&] (double d) {
        const double pos = (d + halfWidth) * kResolution;
        const int i = (int) pos;
        if (i < 0 || i + 1 >= tableSize)
            return 0.0;
        const double f = pos - i;
        return table[(std::size_t) i] + f * (table[(std::size_t) i + 1] - table[(std::size_t) i]);
    };

    const auto outLength = (std::size_t) std::ceil ((double) x.size() / ratio);
    std::vector<float> y (outLength);
    for (std::size_t n = 0; n < outLength; ++n)
    {
        const double p = (double) n * ratio;
        const long k0 = (long) std::ceil (p - halfWidth), k1 = (long) std::floor (p + halfWidth);
        double acc = 0.0;
        for (long k = std::max (k0, 0L); k <= std::min (k1, (long) x.size() - 1); ++k)
            acc += (double) x[(std::size_t) k] * kernel (p - (double) k);
        y[n] = (float) acc;
    }
    return y;
}

IrData processImpulseResponse (const IrData& in, const IrProcessOptions& o)
{
    IrData out;
    out.sampleRate = in.sampleRate;
    if (in.channels.empty() || in.length() == 0)
        return out;
    const int length = in.length();

    // Onset: first sample within 40 dB of the absolute peak (over all channels), minus 1 ms.
    float peak = 0.0f;
    for (const auto& c : in.channels)
        for (float v : c)
            peak = std::max (peak, std::abs (v));
    int start = 0;
    if (o.trimOnset && peak > 0.0f)
    {
        const float threshold = peak * 0.01f;
        int first = length;
        for (const auto& c : in.channels)
            for (int i = 0; i < (int) c.size(); ++i)
                if (std::abs (c[(std::size_t) i]) >= threshold)
                {
                    first = std::min (first, i);
                    break;
                }
        start = std::max (0, first - (int) std::lround (0.001 * in.sampleRate));
    }
    start = std::min (length - 1, start + (int) std::lround (std::max (o.startMs, 0.0) * 1.0e-3 * in.sampleRate));
    const int remaining = length - start;
    const int keep = std::max (1, (int) std::lround (remaining * std::clamp (o.lengthFraction, 0.001, 1.0)));

    out.channels.resize (in.channels.size());
    for (std::size_t c = 0; c < in.channels.size(); ++c)
    {
        auto& dst = out.channels[c];
        dst.assign ((std::size_t) keep, 0.0f);
        for (int i = 0; i < keep && start + i < (int) in.channels[c].size(); ++i)
            dst[(std::size_t) i] = in.channels[c][(std::size_t) (start + i)];
        const int fade = std::min (keep, (int) std::lround (std::max (o.fadeOutMs, 0.0) * 1.0e-3 * in.sampleRate));
        for (int i = 0; i < fade; ++i)
            dst[(std::size_t) (keep - fade + i)] *= (float) (0.5 + 0.5 * std::cos (kPi * (i + 1) / (double) fade));
        if (o.reverse)
            std::reverse (dst.begin(), dst.end());
    }

    if (std::abs (o.targetRate - in.sampleRate) > 1.0e-6)
    {
        for (auto& c : out.channels)
            c = resampleOffline (c, in.sampleRate, o.targetRate);
        out.sampleRate = o.targetRate;
    }

    double gain = dbToAmplitude (o.gainDb);
    if (o.normalize)
    {
        double maxEnergy = 0.0;
        for (const auto& c : out.channels)
        {
            double e = 0.0;
            for (float v : c)
                e += (double) v * v;
            maxEnergy = std::max (maxEnergy, e);
        }
        if (maxEnergy > 1.0e-20)
            gain /= std::sqrt (maxEnergy);
    }
    for (auto& c : out.channels)
        for (auto& v : c)
            v = (float) (v * gain);
    return out;
}

std::vector<double> energyDecayCurveDb (const std::vector<float>& h)
{
    std::vector<double> edc (h.size());
    double acc = 0.0;
    for (std::size_t i = h.size(); i-- > 0;)
    {
        acc += (double) h[i] * h[i];
        edc[i] = acc;
    }
    const double total = std::max (acc, 1.0e-300);
    for (auto& v : edc)
        v = 10.0 * std::log10 (std::max (v / total, 1.0e-30));
    return edc;
}

double measureDecayTime (const std::vector<float>& h, double fs) { return h.size() < 64 ? 0.0 : decayTime (energyDecayCurveDb (h), fs); }

NoiseFloor findNoiseFloor (const std::vector<float>& h, double fs)
{
    NoiseFloor out;
    const int n = (int) h.size();
    if (n < 64 || ! (fs > 0.0))
        return out;
    int start = 0;
    double peak = 0.0;
    for (int i = 0; i < n; ++i)
        if (std::abs ((double) h[(std::size_t) i]) > peak)
        {
            peak = std::abs ((double) h[(std::size_t) i]);
            start = i;
        }
    if (peak <= 0.0)
        return out;
    const int length = n - start;
    if (length < (int) (0.1 * fs))
        return out;
    // Mean energy per sample over [a, b) as dB.
    auto meanDb = [&] (int a, int b) {
        double e = 0.0;
        for (int i = std::max (a, start); i < std::min (b, n); ++i)
            e += (double) h[(std::size_t) i] * h[(std::size_t) i];
        return 10.0 * std::log10 (std::max (e / std::max (1, std::min (b, n) - std::max (a, start)), 1.0e-300));
    };
    // Envelope in intervals of `width` samples from the peak: (centre time in s, level in dB).
    auto envelope = [&] (int width, std::vector<double>& tt, std::vector<double>& db) {
        tt.clear();
        db.clear();
        for (int a = start; a + width <= n; a += width)
        {
            tt.push_back ((a - start + 0.5 * width) / fs);
            db.push_back (meanDb (a, a + width));
        }
    };
    // Line through (t, db) where db lies in [lo, hi] and t < tMax: level = a + b t.
    auto fit = [] (const std::vector<double>& tt, const std::vector<double>& db, double lo, double hi, double tMax, double& a, double& b) {
        double sx = 0, sy = 0, sxx = 0, sxy = 0;
        int k = 0;
        for (std::size_t i = 0; i < tt.size(); ++i)
            if (db[i] <= hi && db[i] >= lo && tt[i] < tMax)
            {
                sx += tt[i]; sy += db[i]; sxx += tt[i] * tt[i]; sxy += tt[i] * db[i];
                ++k;
            }
        if (k < 3 || k * sxx - sx * sx <= 0.0)
            return false;
        b = (k * sxy - sx * sy) / (k * sxx - sx * sx);
        a = (sy - b * sx) / k;
        return b < 0.0;
    };

    const double endS = length / fs;
    std::vector<double> tt, db;
    envelope (std::max (1, (int) std::lround (0.010 * fs)), tt, db);
    double noise = meanDb (n - std::max (1, length / 10), n);
    const double top = db.empty() ? noise : *std::max_element (db.begin(), db.end());
    if (top - noise < 20.0)
        return out; // too little dynamic range to tell a decay from a floor
    // First regression: from the start down to 10 dB above the noise (before the first interval there).
    double firstBelow = endS;
    for (std::size_t i = 0; i < db.size(); ++i)
        if (db[i] <= noise + 10.0)
        {
            firstBelow = tt[i];
            break;
        }
    double a = 0.0, b = 0.0;
    if (! fit (tt, db, noise + 10.0, top + 1.0, firstBelow, a, b))
        return out;
    {
        // A floor is flat: if the last tenth still falls at more than half the main rate, the response
        // decays into its end and there is nothing to cut.
        double la = 0.0, lb = 0.0;
        std::vector<double> lt, ld;
        for (std::size_t i = 0; i < tt.size(); ++i)
            if (tt[i] >= 0.9 * endS)
            {
                lt.push_back (tt[i]);
                ld.push_back (db[i]);
            }
        if (fit (lt, ld, -1.0e9, 1.0e9, 1.0e9, la, lb) && lb < 0.5 * b)
            return out;
    }
    double cross = (noise - a) / b;
    for (int iteration = 0; iteration < 5; ++iteration)
    {
        // About five intervals per 10 dB of decay.
        const int width = std::clamp ((int) std::lround (10.0 / (5.0 * -b) * fs), (int) (0.001 * fs) + 1, (int) (0.050 * fs));
        envelope (width, tt, db);
        // Noise: from 7.5 dB of decay past the crossing, but at least the last 10 %.
        const double from = std::min (cross + 7.5 / -b, endS - 0.1 * endS);
        noise = meanDb (start + (int) std::lround (std::max (0.0, from) * fs), n);
        double na = 0.0, nb = 0.0;
        if (! fit (tt, db, noise + 5.0, noise + 25.0, cross, na, nb) && ! fit (tt, db, noise + 5.0, noise + 15.0, endS, na, nb))
            break;
        const double next = (noise - na) / nb;
        a = na;
        b = nb;
        const bool settled = std::abs (next - cross) < width / fs;
        cross = next;
        if (settled)
            break;
    }
    if (! (cross > 0.0) || cross >= 0.95 * endS)
        return out; // the decay reaches the end before any floor
    out.noisy = true;
    out.crossing = start + (int) std::lround (cross * fs);
    out.noiseDb = noise;
    // Energy of the fitted decay after the crossing: E(t) = 10^((a + b t)/10) per sample.
    const double perSample = std::pow (10.0, (a + b * cross) / 10.0), k = -b * std::log (10.0) / 10.0; // 1/s
    out.compensation = perSample * fs / k;
    return out;
}

std::vector<double> energyDecayCurveDbCompensated (const std::vector<float>& h, double fs)
{
    const auto floor = findNoiseFloor (h, fs);
    if (! floor.noisy)
        return energyDecayCurveDb (h);
    const int c = std::clamp (floor.crossing, 1, (int) h.size());
    std::vector<double> edc ((std::size_t) c);
    double acc = floor.compensation;
    for (int i = c; i-- > 0;)
    {
        acc += (double) h[(std::size_t) i] * h[(std::size_t) i];
        edc[(std::size_t) i] = acc;
    }
    const double total = std::max (acc, 1.0e-300);
    for (auto& v : edc)
        v = 10.0 * std::log10 (std::max (v / total, 1.0e-30));
    return edc;
}

double measureDecayTimeCompensated (const std::vector<float>& h, double fs)
{
    return h.size() < 64 ? 0.0 : decayTime (energyDecayCurveDbCompensated (h, fs), fs);
}

namespace
{
    using Octaves = std::array<double, 10>;

    /** The true decay times behind the times `measured` in octave bands (docs/CONVOLUTION_ENGINE.md section 6). */
    Octaves withoutLeakage (const Octaves& measured, const Octaves& energy, double fs)
    {
        constexpr int kBands = 10, kPerOctave = 8, kPoints = (kBands + 2) * kPerOctave + 1, kTimes = 400;
        const double total = std::accumulate (energy.begin(), energy.end(), 0.0);
        if (! (total > 0.0))
            return measured;
        // Power gains of the octave filters at the points of the model, one octave beyond the bands on either side.
        std::array<double, kPoints> width {};
        std::array<std::array<double, kPoints>, kBands> through {};
        auto tangent = [fs] (double f) { return std::tan (kPi * std::min (f, 0.499 * fs) / fs); };
        for (int p = 0; p < kPoints; ++p)
        {
            const double f = 31.25 * std::exp2 ((double) p / kPerOctave - 1.0);
            width[(std::size_t) p] = f < 0.499 * fs ? f : 0.0; // (points at equal distances on a logarithmic axis)
            for (int k = 0; k < kBands; ++k)
            {
                const double low = tangent (31.25 * (1 << k) / std::sqrt (2.0)), high = tangent (std::min (31.25 * (1 << k) * std::sqrt (2.0), 0.45 * fs));
                through[(std::size_t) k][(std::size_t) p] = 1.0 / ((1.0 + std::pow (low / tangent (f), 2.0 * kSteepOrder)) * (1.0 + std::pow (tangent (f) / high, 2.0 * kSteepOrder)));
            }
        }
        auto at = [] (const Octaves& v, int p) { // logarithmic interpolation between the centres
            const double place = std::clamp ((double) p / kPerOctave - 1.0, 0.0, kBands - 1.0);
            const int k = std::min (kBands - 2, (int) place);
            return std::exp (std::lerp (std::log (v[(std::size_t) k]), std::log (v[(std::size_t) k + 1]), place - k));
        };
        Octaves t = measured, density {};
        for (int k = 0; k < kBands; ++k)
            density[(std::size_t) k] = std::max (energy[(std::size_t) k], 1.0e-9 * total) / (31.25 * (1 << k) * t[(std::size_t) k]);
        const double span = 1.2 * *std::max_element (measured.begin(), measured.end()), rate = kTimes / span;
        for (int round = 0; round < 24; ++round)
        {
            std::array<double, kPoints> time {}, power {};
            for (int p = 0; p < kPoints; ++p)
            {
                time[(std::size_t) p] = at (t, p);
                power[(std::size_t) p] = at (density, p) * width[(std::size_t) p] * time[(std::size_t) p]; // energy
            }
            auto improved = t;
            for (int k = 0; k < kBands; ++k)
            {
                // What the octave filter lets through, as an energy decay curve, and the time it reads.
                std::array<double, kPoints> part {}, fall {};
                double sum = 0.0;
                for (int p = 0; p < kPoints; ++p)
                {
                    part[(std::size_t) p] = power[(std::size_t) p] * through[(std::size_t) k][(std::size_t) p];
                    fall[(std::size_t) p] = std::pow (10.0, -6.0 / (time[(std::size_t) p] * rate));
                    sum += part[(std::size_t) p];
                }
                std::vector<double> edc ((std::size_t) kTimes);
                for (auto& level : edc)
                {
                    double left = 0.0;
                    for (int p = 0; p < kPoints; ++p)
                    {
                        left += part[(std::size_t) p];
                        part[(std::size_t) p] *= fall[(std::size_t) p];
                    }
                    level = 10.0 * std::log10 (std::max (left / sum, 1.0e-30));
                }
                const double got = decayTime (edc, rate);
                const auto i = (std::size_t) k;
                // Never far from the reading: an octave with next to no energy of its own would drift away.
                if (got > 0.0)
                    improved[i] = std::clamp (t[i] * std::clamp (measured[i] / got, 0.7, 1.4), 0.25 * measured[i], 1.25 * measured[i]);
                density[i] *= std::clamp (std::max (energy[i], 1.0e-9 * total) / (sum * std::numbers::ln2 / kPerOctave), 0.25, 4.0);
            }
            t = improved;
        }
        return t;
    }
} // namespace

DecayMatch matchDecay (const IrAnalysis& a)
{
    DecayMatch m;
    auto t60 = a.steepT60;
    for (double& t : t60)
        if (t > 3.0 * a.lengthS) // (a few echoes and nothing else: no decay to speak of)
            t = 0.0;
    double middle = t60[5] > 0.0 ? t60[5] : a.t30Compensated;
    if (! a.valid || ! (middle > 0.0))
        return m;
    double previous = middle;
    for (int k = 5; k >= 0; --k)
        previous = t60[(std::size_t) k] = t60[(std::size_t) k] > 0.0 ? t60[(std::size_t) k] : previous;
    previous = middle;
    for (int k = 6; k < 10; ++k)
        previous = t60[(std::size_t) k] = t60[(std::size_t) k] > 0.0 ? t60[(std::size_t) k] : previous;
    t60 = withoutLeakage (t60, a.steepEnergy, a.sampleRate);
    middle = t60[5];
    // The decay is the one at 1 kHz. If octaves then leave the range of the decay EQ (a quarter to four times),
    // it moves to where they are missed by least, the outer octaves counting less; at a draw, as little as possible.
    constexpr double kWeight[10] = { 0.1, 0.4, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 0.4, 0.1 };
    auto missed = [&t60, &kWeight] (double decay) {
        double sum = 0.0;
        for (std::size_t k = 0; k < t60.size(); ++k)
            sum += kWeight[k] * std::pow (std::log (t60[k] / (decay * std::clamp (t60[k] / decay, 0.25, 4.0))), 2.0);
        return sum;
    };
    double best = missed (middle);
    m.decayS = middle;
    for (int step = 1; step <= 200 && best > 1.0e-9; ++step)
        for (double decay : { middle * std::exp2 (step / 50.0), middle * std::exp2 (-step / 50.0) }) // up to four octaves away
            if (const double sum = missed (decay); sum < best - 1.0e-9)
            {
                best = sum;
                m.decayS = decay;
            }
    m.decayS = std::clamp (m.decayS, 0.1, 30.0);
    for (std::size_t k = 0; k < t60.size(); ++k)
        m.scale[k] = std::clamp (t60[k] / m.decayS, 0.25, 4.0);
    return m;
}

IrAnalysis analyseImpulseResponse (const IrData& ir)
{
    IrAnalysis a;
    if (ir.channels.empty() || ir.length() < 64)
        return a;
    const double fs = ir.sampleRate;
    a.channels = (int) ir.channels.size();
    a.lengthS = ir.length() / fs;
    const auto m = mono (ir);
    double peak = 0.0, energy = 0.0;
    for (float v : m)
    {
        peak = std::max (peak, (double) std::abs (v));
        energy += (double) v * v;
    }
    a.peakDb = amplitudeToDb (peak);
    a.energyDb = powerToDb (energy);

    const auto edc = energyDecayCurveDb (m);
    a.t30 = decayTime (edc, fs);
    a.edt = decayFit (edc, fs, 0.0, -10.0);
    a.t30Low = decayTime (energyDecayCurveDb (octaveBand (m, 125.0, fs)), fs);
    a.t30Mid = decayTime (energyDecayCurveDb (octaveBand (m, 1000.0, fs)), fs);
    a.t30High = decayTime (energyDecayCurveDb (octaveBand (m, 8000.0, fs)), fs);
    // v0.5: the same with the noise floor cut off (Lundeby); without a floor the values are equal.
    {
        const auto compensated = energyDecayCurveDbCompensated (m, fs);
        a.t30Compensated = decayTime (compensated, fs);
        a.edtCompensated = decayFit (compensated, fs, 0.0, -10.0);
        parallelFor ((int) a.octaveT60.size(), 4, [&] (int k) {
            if (const double f = 31.25 * (1 << k); f * 1.42 < 0.5 * fs)
            {
                a.octaveT60[(std::size_t) k] = measureDecayTimeCompensated (octaveBand (m, f, fs), fs);
                const auto band = steepOctaveBand (m, f, fs);
                a.steepT60[(std::size_t) k] = measureDecayTimeCompensated (band, fs);
                for (float v : band)
                    a.steepEnergy[(std::size_t) k] += (double) v * v;
            }
        });
        a.sampleRate = fs;
        a.t30LowCompensated = a.octaveT60[2];
        a.t30MidCompensated = a.octaveT60[5];
        a.t30HighCompensated = a.octaveT60[8];
        if (const auto floor = findNoiseFloor (m, fs); floor.noisy)
        {
            a.noiseFloorDb = floor.noiseDb - powerToDb (peak * peak);
            a.noiseFloorS = floor.crossing / fs;
        }
    }

    // Mixing time: normalised echo density >= 0.9 (20 ms Hann window), searched in the first 400 ms.
    {
        const int win = std::max (3, (int) std::lround (0.020 * fs) | 1);
        const int half = win / 2;
        std::vector<double> w ((std::size_t) win);
        double wsum = 0.0;
        for (int i = 0; i < win; ++i)
        {
            w[(std::size_t) i] = 0.5 - 0.5 * std::cos (kTwoPi * (i + 1) / (win + 1));
            wsum += w[(std::size_t) i];
        }
        for (auto& v : w)
            v /= wsum;
        const double erfcNorm = 0.31731050786291404; // erfc(1/sqrt 2)
        int onset = 0;
        for (int i = 0; i < (int) m.size(); ++i)
            if (std::abs (m[(std::size_t) i]) >= 0.1 * peak)
            {
                onset = i;
                break;
            }
        const int stop = std::min ((int) m.size() - half, onset + (int) std::lround (0.4 * fs));
        a.mixingTimeS = 0.0;
        for (int t = onset + half; t < stop; t += std::max (1, (int) (0.001 * fs)))
        {
            double var = 0.0;
            for (int k = -half; k <= half; ++k)
                var += w[(std::size_t) (k + half)] * (double) m[(std::size_t) (t + k)] * m[(std::size_t) (t + k)];
            const double sigma = std::sqrt (var);
            double above = 0.0;
            for (int k = -half; k <= half; ++k)
                if (std::abs (m[(std::size_t) (t + k)]) > sigma)
                    above += w[(std::size_t) (k + half)];
            if (above / erfcNorm >= 0.9)
            {
                a.mixingTimeS = (t - onset) / fs;
                a.mixingReached = true;
                break;
            }
        }
    }

    if (ir.channels.size() >= 2)
    {
        const auto& l = ir.channels[0];
        const auto& r = ir.channels[ir.channels.size() >= 4 ? 3 : 1];
        const auto from = (std::size_t) std::lround ((a.mixingReached ? a.mixingTimeS : 0.050) * fs);
        double sll = 0, srr = 0, slr = 0;
        for (std::size_t i = from; i < std::min (l.size(), r.size()); ++i)
        {
            sll += (double) l[i] * l[i];
            srr += (double) r[i] * r[i];
            slr += (double) l[i] * r[i];
        }
        a.correlation = (sll > 0 && srr > 0) ? slr / std::sqrt (sll * srr) : 1.0;
    }
    a.valid = a.t30 > 0.0;
    return a;
}

} // namespace zygote::reverb
