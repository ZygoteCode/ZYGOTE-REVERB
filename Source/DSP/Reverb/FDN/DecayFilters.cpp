// Attenuation filters of the late networks: decay times and the decay EQ.
#include "DSP/Reverb/FDN/DecayFilters.h"

#include "DSP/Reverb/FDN/FractionalInterpolator.h"

namespace zygote::reverb
{
namespace
{
    constexpr double kShelfQ = 0.70710678118654752440;
} // namespace

double LineFilter::responseDb (double freqHz, double sampleRate) const noexcept
{
    const double t = std::tan (kPi * std::min (freqHz, 0.4999 * sampleRate) / sampleRate), p1 = t * t / (1.0 + t * t), p0 = 1.0 - p1, p2 = 4.0 * p0 * p1;
    double power = gain * gain * SquaredResponse (low).at (p0, p1, p2) * SquaredResponse (high).at (p0, p1, p2);
    for (int e = 0; e < stages; ++e)
        power *= std::norm (stage[(std::size_t) e].responseAtTan (t));
    return responseToDb (power);
}

void DecayFilterDesigner::prepare (double sampleRate)
{
    fs = sampleRate;
    double q[DecaySpec::kGraphicBands];
    GraphicEq::bandQs (DecaySpec::kGraphicCentres, DecaySpec::kGraphicBands, fs, q);
    octaves.prepare (DecaySpec::kGraphicCentres, q, DecaySpec::kGraphicBands, fs);
    auto gridPoint = [] (double t) {
        GridPoint p;
        p.p1 = t * t / (1.0 + t * t); // sin^2 (w/2)
        p.p0 = 1.0 - p.p1;
        p.p2 = 4.0 * p.p0 * p.p1;
        return p;
    };
    grid.clear();
    gridTan.clear();
    for (double f = 20.0; f < 0.5 * fs; f *= 1.05)
    {
        gridTan.push_back (std::tan (kPi * f / fs));
        grid.push_back (gridPoint (gridTan.back()));
    }
    gridPower.assign (grid.size(), 0.0);
    for (int j = 0; j < octaves.points(); ++j)
    {
        designPoint[(std::size_t) j] = gridPoint (octaves.pointTangent (j));
        designFrequency[(std::size_t) j] = std::atan (octaves.pointTangent (j)) / kPi; // cycles per sample
    }
}

template <typename BaseDb, typename RunningDb>
void DecayFilterDesigner::solveOctaves (const double* logScale, double* gains, bool compensate, const BaseDb& baseDb, const RunningDb* runningDb) const noexcept
{
    // What counts is the error of T60, i.e. the error of the loss relative to the loss that
    // remains: each point is weighted by 1 / loss^2. The points between the octave centres ask for
    // the mean loss of their neighbours and weigh less, unless the decay there would overshoot the
    // longer neighbour by more than 10 %: then they weigh more and the system is solved again.
    constexpr int M = 2 * DecaySpec::kGraphicBands - 1;
    double base[M], target[M], weight[M], wanted[M];
    for (int j = 0; j < M; j += 2)
    {
        base[j] = std::min (baseDb (designPoint[(std::size_t) j]), -1.0e-6);
        wanted[j] = base[j] * std::exp (-logScale[j / 2]);
    }
    for (int j = 1; j < M; j += 2)
    {
        base[j] = std::min (baseDb (designPoint[(std::size_t) j]), -1.0e-6);
        wanted[j] = 0.5 * base[j] * (std::exp (-logScale[j / 2]) + std::exp (-logScale[j / 2 + 1]));
    }
    for (int j = 0; j < M; ++j)
    {
        if (compensate) // the modulated reads already lose this much
            wanted[j] -= std::max (interpolator::averageLossDb (true, designFrequency[(std::size_t) j]), 0.9 * wanted[j]);
        target[j] = wanted[j] - (runningDb != nullptr ? (*runningDb) (designPoint[(std::size_t) j]) : base[j]);
        weight[j] = (j % 2 == 0 ? 1.0 : 0.25) / (wanted[j] * wanted[j]);
    }
    for (int attempt = 0; attempt < 4; ++attempt)
    {
        octaves.solveWeighted (target, weight, gains, 4);
        double residual[M];
        octaves.residual (target, gains, residual);
        bool again = false;
        for (int j = 1; j < M; j += 2)
            if (wanted[j] - residual[j] > 0.9 * std::max (wanted[j - 1], wanted[j + 1])) // losses are negative
            {
                weight[j] *= 3.0;
                again = true;
            }
        if (! again)
            return;
    }
}

void StoreDecay::setTimes (const DecaySpec& spec, double ratio) noexcept
{
    t60Low = std::max (spec.t60Low * ratio, 0.01);
    t60Mid = std::max (spec.t60Mid * ratio, 0.01);
    t60High = std::max (spec.t60High * ratio, 0.01);
    if (spec.hasDecayEq())
    {
        // Mean factor (in log) of the octave bands over three octaves. (The parametric bands are left to the filter
        // of the line: they are one bell each there.)
        auto factor = [&spec] (double a, double b, double c) {
            double sum = 0.0;
            for (const double f : { a, b, c })
                sum += std::log (spec.baseTime (f) / spec.withoutEq (f));
            return std::exp (sum / 3.0);
        };
        t60Low *= factor (45.0, 80.0, 140.0);
        t60Mid *= factor (600.0, 1000.0, 1700.0);
        t60High *= factor (6000.0, 9000.0, 13000.0);
        for (double* t : { &t60Low, &t60Mid, &t60High }) // (2.5 ms next to 40 ms would ask a shelf for 6750 dB: an infinite coefficient)
            *t = std::max (*t, 0.01);
    }
}

void StoreDecay::design (const DecaySpec& spec, double ratio, double delay, double pass, double fs) noexcept
{
    setTimes (spec, ratio);
    samples = delay;
    if (spec.hasDecayEq())
    {
        // The filter of the line can only take off, so the memory must leave it a part of every band's loss.
        double most = 1.0;
        const double low = std::max (spec.lowCrossoverHz, 1.0), high = std::max (spec.highCrossoverHz, 1.0);
        for (double f = 31.5; f < 20000.0; f *= 1.4142135623730951)
        {
            const double xl = f / low, xh = f / high;
            const double own = 1.0 / t60Mid + (1.0 / t60Low - 1.0 / t60Mid) / (1.0 + xl * xl) + (1.0 / t60High - 1.0 / t60Mid) * xh * xh / (1.0 + xh * xh);
            most = std::min (most, 0.7 * pass / (spec.time (f) * ratio) / std::max (delay * own, 1.0e-12));
        }
        samples *= std::max (most, 0.02);
    }
    gain = decayGainForT60 (samples, t60Mid, fs);
    lowDb = -60.0 * samples / fs * (1.0 / t60Low - 1.0 / t60Mid);
    highDb = -60.0 * samples / fs * (1.0 / t60High - 1.0 / t60Mid);
    tone = shelves (spec, lowDb, highDb, fs);
}

BiquadCoefficients StoreDecay::shelves (const DecaySpec& spec, double lowDb, double highDb, double fs) noexcept
{
    // (s + w sqrt G) / (s + w / sqrt G): G at DC, 1 above; (s sqrt G + w) / (s / sqrt G + w): 1 at DC, G above.
    const double lowRoot = std::pow (10.0, lowDb / 40.0), highRoot = std::pow (10.0, highDb / 40.0);
    const double wl = std::tan (kPi * std::clamp (spec.lowCrossoverHz, 10.0, 0.45 * fs) / fs), wh = std::tan (kPi * std::clamp (spec.highCrossoverHz, 10.0, 0.45 * fs) / fs);
    const double ln[2] = { 1.0 + wl * lowRoot, wl * lowRoot - 1.0 }, ld[2] = { 1.0 + wl / lowRoot, wl / lowRoot - 1.0 };
    const double hn[2] = { highRoot + wh, wh - highRoot }, hd[2] = { 1.0 / highRoot + wh, wh - 1.0 / highRoot };
    const double scale = 1.0 / (ld[0] * hd[0]);
    BiquadCoefficients c;
    c.b0 = scale * ln[0] * hn[0];
    c.b1 = scale * (ln[0] * hn[1] + ln[1] * hn[0]);
    c.b2 = scale * ln[1] * hn[1];
    c.a1 = scale * (ld[0] * hd[1] + ld[1] * hd[0]);
    c.a2 = scale * ld[1] * hd[1];
    return c;
}

double StoreDecay::lossDb (double freqHz, double fs) const noexcept
{
    const double t = std::tan (kPi * std::min (freqHz, 0.4999 * fs) / fs), p1 = t * t / (1.0 + t * t), p0 = 1.0 - p1;
    return responseToDb (gain * gain * SquaredResponse (tone).at (p0, p1, 4.0 * p0 * p1));
}

double StoreDecay::largestGain() const noexcept
{
    // The shelves are monotone, and a memory that is stretched at both ends still loses in between.
    double most = gain;
    for (const double z : { 1.0, -1.0 })
        most = std::max (most, gain * std::abs ((tone.b0 + tone.b1 * z + tone.b2) / (1.0 + tone.a1 * z + tone.a2)));
    return most;
}

void DecayFilterDesigner::design (const DecaySpec& spec, double length, double ratio, double extraGain, bool compensateReads, LineFilter& out, const StoreDecay* store) noexcept
{
    const double m = length;
    const double tMid = std::max (spec.t60Mid * ratio, 0.01);
    const double tLow = std::max (spec.t60Low * ratio, 0.01);
    const double tHigh = std::max (spec.t60High * ratio, 0.01);
    double gain = decayGainForT60 (m, tMid, fs);
    const double lowDb = -60.0 * m / fs * (1.0 / tLow - 1.0 / tMid);
    const double highDb = -60.0 * m / fs * (1.0 / tHigh - 1.0 / tMid);
    const auto low = designBiquad (FilterType::LowShelf, spec.lowCrossoverHz, kShelfQ, lowDb, fs);
    const auto high = designBiquad (FilterType::HighShelf, spec.highCrossoverHz, kShelfQ, highDb, fs);
    gain *= extraGain;
    // What the filter does before the bells. Behind a memory: the rest of the pass at the memory's three decay
    // times, which follow the EQ roughly, so the bells have little left to do and none of it above their range.
    const double perPass = -60.0 * m / fs;
    const auto ownLow = store != nullptr ? designBiquad (FilterType::LowShelf, spec.lowCrossoverHz, kShelfQ, perPass * (1.0 / store->t60Low - 1.0 / store->t60Mid) - store->lowDb, fs) : low;
    const auto ownHigh = store != nullptr ? designBiquad (FilterType::HighShelf, spec.highCrossoverHz, kShelfQ, perPass * (1.0 / store->t60High - 1.0 / store->t60Mid) - store->highDb, fs) : high;
    const double ownGain = store != nullptr ? decayGainForT60 (m, store->t60Mid, fs) * extraGain / store->gain : gain;

    const SquaredResponse lowPower (low), highPower (high), ownLowPower (ownLow), ownHighPower (ownHigh);
    const std::size_t points = grid.size();
    double* power = gridPower.data();
    for (std::size_t p = 0; p < points; ++p)
        power[p] = ownLowPower.at (grid[p].p0, grid[p].p1, grid[p].p2) * ownHighPower.at (grid[p].p0, grid[p].p1, grid[p].p2);

    int count = 0;
    struct Bell
    {
        double warped, q, power; // power: squared linear gain at the centre
    } bells[FdnBlock::kMaxStages];
    if (spec.hasDecayEq())
    {
        constexpr int G = DecaySpec::kGraphicBands;
        const double gainPower = gain * gain;
        auto bell = [&] (int kind, double warped, double q, double db) {
            const double A = std::exp (0.5 * db * kDbToNeper), k = 1.0 / (q * A);
            SvfCoefficients c;
            c.g = warped;
            c.k = k;
            c.a1 = 1.0 / (1.0 + warped * (warped + k));
            c.a2 = warped * c.a1;
            c.a3 = warped * c.a2;
            c.m0 = 1.0;
            c.m1 = k * (A * A - 1.0);
            c.m2 = 0.0;
            bells[count] = { warped, q, A * A };
            out.kind[(std::size_t) count] = kind;
            out.stage[(std::size_t) count++] = c;
            const double a2 = A * A, inverse = 1.0 / a2, iw = 1.0 / warped, iq = 1.0 / q;
            for (std::size_t p = 0; p < points; ++p)
            {
                const double x = gridTan[p] * iw, u = 1.0 - x * x, v = x * iq;
                power[p] *= (u * u + v * v * a2) / (u * u + v * v * inverse);
            }
        };
        double logScale[G];
        bool graphic = false;
        for (int k = 0; k < G; ++k)
        {
            const double s = std::clamp (spec.graphicScale[(std::size_t) k], 0.05, 20.0);
            logScale[k] = std::log (s);
            graphic = graphic || s != 1.0;
        }
        if (graphic)
        {
            double gains[G];
            // With a memory that takes a share: the bells also make up for what the two do not share exactly.
            auto running = [&] (const GridPoint& g) {
                return responseToDb (ownGain * ownGain * ownLowPower.at (g.p0, g.p1, g.p2) * ownHighPower.at (g.p0, g.p1, g.p2)
                             * store->gain * store->gain * SquaredResponse (store->tone).at (g.p0, g.p1, g.p2));
            };
            solveOctaves (logScale, gains, compensateReads,
                          [&] (const GridPoint& g) { return responseToDb (gainPower * lowPower.at (g.p0, g.p1, g.p2) * highPower.at (g.p0, g.p1, g.p2)); },
                          store != nullptr ? &running : nullptr);
            for (int k = 0; k < G; ++k)
                bell (k, octaves.warped (k), octaves.quality (k), gains[k]);
        }
        int kind = G - 1;
        for (const auto& b : { spec.bands[0], spec.bands[1], spec.adaptive })
        {
            ++kind;
            if (! b.on || b.scale == 1.0)
                continue;
            const double f = std::clamp (b.freqHz, 20.0, 0.45 * fs);
            const double t = std::tan (kPi * f / fs), p1 = t * t / (1.0 + t * t), p0 = 1.0 - p1, p2 = 4.0 * p0 * p1;
            const double base = responseToDb (gainPower * lowPower.at (p0, p1, p2) * highPower.at (p0, p1, p2));
            const double place = std::log2 (std::clamp (f, DecaySpec::kGraphicCentres[0], DecaySpec::kGraphicCentres[G - 1]) / DecaySpec::kGraphicCentres[0]);
            const int k = std::min (G - 2, (int) place);
            const double r = place - k;
            const double withGraphic = base * std::exp (-((1.0 - r) * logScale[k] + r * logScale[k + 1]));
            bell (kind, t, std::clamp (b.q, 0.2, 20.0), withGraphic * (1.0 / std::clamp (b.scale, 0.05, 20.0) - 1.0));
        }
    }
    double worst = 0.0;
    std::size_t peak = 0;
    for (std::size_t p = 0; p < points; ++p)
        if (power[p] > worst)
        {
            worst = power[p];
            peak = p;
        }
    if (count > 0)
    {
        // The parametric bands can be much narrower than the grid: climb from its best point and from
        // their centres to the true maximum.
        auto powerAt = [&] (double t) {
            const double p1 = t * t / (1.0 + t * t), p0 = 1.0 - p1, p2 = 4.0 * p0 * p1;
            double value = ownLowPower.at (p0, p1, p2) * ownHighPower.at (p0, p1, p2);
            for (int e = 0; e < count; ++e)
            {
                const double x = t / bells[e].warped, u = 1.0 - x * x, w = x / bells[e].q;
                value *= (u * u + w * w * bells[e].power) / (u * u + w * w / bells[e].power);
            }
            return value;
        };
        auto climb = [&] (double t, double ratio) {
            double value = powerAt (t);
            for (int step = 0; step < 40 && ratio > 1.0001; ++step)
            {
                const double below = powerAt (t / ratio), above = powerAt (t * ratio);
                if (below <= value && above <= value)
                {
                    ratio = std::pow (ratio, 0.3);
                    continue;
                }
                t = above > below ? t * ratio : t / ratio;
                value = std::max (below, above);
            }
            worst = std::max (worst, value);
        };
        climb (gridTan[peak], 1.02);
        for (int e = 0; e < count; ++e)
            if (bells[e].power > 1.0 && bells[e].q > 2.0)
                climb (bells[e].warped, 1.0 + 0.3 / (bells[e].q * std::sqrt (bells[e].power)));
    }
    out.gain = ownGain;
    out.low = ownLow;
    out.high = ownHigh;
    out.stages = count;
    out.peak = std::sqrt (worst);
}

} // namespace zygote::reverb
