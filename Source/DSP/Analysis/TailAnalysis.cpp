#include "DSP/Analysis/TailAnalysis.h"

#include "DSP/Core/Fft.h"
#include "DSP/Core/MathUtils.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <numeric>

namespace zygote::reverb
{
namespace
{
    constexpr double kMixingTimeS = 0.080;      // skip the direct sound and the early field
    constexpr double kRangeDb = 60.0;           // analyse while within 60 dB of the first frame
    constexpr double kStandOutDb = 6.0;         // persistence threshold
    constexpr double kNeighbourRatio = 1.12246204830937298; // 2^(1/6): +-1/6 octave
    constexpr int kCoreBins = 2;                // bins either side of a peak left out of its reference
    constexpr int kMinHalfWindow = 4;           // reference bins either side of the core, at least
    constexpr double kEdrFitDb = -25.0;         // decay fit from 0 to -25 dB of the energy decay relief
    constexpr double kFloorBelowFrameDb = 100.0;

    struct Window
    {
        int lo = 0, hi = 0, coreLo = 0, coreHi = 0;
    };

    Window neighbourhood (int k, int bins)
    {
        Window w;
        w.coreLo = std::max (1, k - kCoreBins);
        w.coreHi = std::min (bins - 2, k + kCoreBins);
        w.lo = std::max (1, std::min ((int) std::floor (k / kNeighbourRatio), w.coreLo - kMinHalfWindow));
        w.hi = std::min (bins - 2, std::max ((int) std::ceil (k * kNeighbourRatio), w.coreHi + kMinHalfWindow));
        return w;
    }

    double median (std::vector<double> v)
    {
        if (v.empty())
            return 0.0;
        const auto mid = v.begin() + (std::ptrdiff_t) (v.size() / 2);
        std::nth_element (v.begin(), mid, v.end());
        return *mid;
    }

    /** Least-squares line through (x, y): slope and coefficient of determination. */
    void fitLine (const std::vector<double>& x, const std::vector<double>& y, double& slope, double& r2)
    {
        const double n = (double) x.size();
        const double mx = std::accumulate (x.begin(), x.end(), 0.0) / n, my = std::accumulate (y.begin(), y.end(), 0.0) / n;
        double sxx = 0.0, sxy = 0.0, syy = 0.0;
        for (std::size_t i = 0; i < x.size(); ++i)
        {
            sxx += (x[i] - mx) * (x[i] - mx);
            sxy += (x[i] - mx) * (y[i] - my);
            syy += (y[i] - my) * (y[i] - my);
        }
        slope = sxx > 0.0 ? sxy / sxx : 0.0;
        r2 = (sxx > 0.0 && syy > 0.0) ? (sxy * sxy) / (sxx * syy) : 0.0;
    }
} // namespace

TailAnalysis analyseTail (const std::vector<std::vector<float>>& channels, double fs)
{
    TailAnalysis out;
    out.tooShort = true;
    if (channels.empty() || channels[0].empty() || ! (fs > 0.0))
        return out;
    const int length = (int) channels[0].size();

    int log2N = 10;
    while ((double) (1 << log2N) < 0.085 * fs && log2N < 16)
        ++log2N;
    const int n = 1 << log2N, hop = n / 4, bins = n / 2 + 1;
    out.resolutionHz = fs / n;

    // Energy peak (sum over channels), then the first frame after the mixing time.
    int peak = 0;
    double peakEnergy = -1.0;
    for (int i = 0; i < length; ++i)
    {
        double e = 0.0;
        for (const auto& c : channels)
            if (i < (int) c.size())
                e += (double) c[(std::size_t) i] * c[(std::size_t) i];
        if (e > peakEnergy)
        {
            peakEnergy = e;
            peak = i;
        }
    }
    const int start = peak + (int) std::lround (kMixingTimeS * fs);
    const int available = (length - start - n) >= 0 ? (length - start - n) / hop + 1 : 0;
    if (available < TailAnalysis::kMinFrames)
        return out;

    // Power spectra (energies of all channels summed).
    RealFft<double> fft;
    fft.prepare (log2N);
    std::vector<double> window ((std::size_t) n), frame ((std::size_t) n);
    for (int i = 0; i < n; ++i)
        window[(std::size_t) i] = 0.5 - 0.5 * std::cos (kTwoPi * i / n);
    std::vector<std::complex<double>> spectrum ((std::size_t) bins);
    std::vector<std::vector<double>> power ((std::size_t) available, std::vector<double> ((std::size_t) bins, 0.0));
    for (int f = 0; f < available; ++f)
        for (const auto& c : channels)
        {
            for (int i = 0; i < n; ++i)
            {
                const int idx = start + f * hop + i;
                frame[(std::size_t) i] = idx < (int) c.size() ? (double) c[(std::size_t) idx] * window[(std::size_t) i] : 0.0;
            }
            fft.forward (frame.data(), spectrum.data());
            for (int k = 0; k < bins; ++k)
                power[(std::size_t) f][(std::size_t) k] += std::norm (spectrum[(std::size_t) k]);
        }

    // Usable frames: broadband energy within kRangeDb of the first frame.
    const double e0 = std::accumulate (power[0].begin(), power[0].end(), 0.0);
    if (! (e0 > 0.0))
        return out;
    int frames = 0;
    while (frames < available && std::accumulate (power[(std::size_t) frames].begin(), power[(std::size_t) frames].end(), 0.0)
                                     >= e0 * std::pow (10.0, -kRangeDb / 10.0))
        ++frames;
    if (frames < TailAnalysis::kMinFrames)
        return out;
    out.tooShort = false;
    out.frames = frames;
    out.fromS = (start - peak) / fs;
    out.toS = (start - peak + (frames - 1) * hop + n) / fs;
    const double frameS = hop / fs;

    // dB spectra with a floor 100 dB below each frame's maximum, and frame-by-frame prominence.
    std::vector<std::vector<double>> level ((std::size_t) frames, std::vector<double> ((std::size_t) bins));
    for (int f = 0; f < frames; ++f)
    {
        const auto& p = power[(std::size_t) f];
        const double maxP = *std::max_element (p.begin(), p.end());
        const double floorDb = 10.0 * std::log10 (std::max (maxP, 1.0e-300)) - kFloorBelowFrameDb;
        for (int k = 0; k < bins; ++k)
            level[(std::size_t) f][(std::size_t) k] = std::max (10.0 * std::log10 (std::max (p[(std::size_t) k], 1.0e-300)), floorDb);
    }
    const int kLow = std::max (2, (int) std::ceil (30.0 / out.resolutionHz));
    const int kHigh = std::min (bins - 3, (int) std::floor (std::min (0.45 * fs, 20000.0) / out.resolutionHz));
    if (kHigh <= kLow)
    {
        out.tooShort = true;
        return out;
    }
    std::vector<Window> windows ((std::size_t) bins);
    for (int k = kLow; k <= kHigh; ++k)
        windows[(std::size_t) k] = neighbourhood (k, bins);

    std::vector<double> medianProminence ((std::size_t) bins, 0.0), persistence ((std::size_t) bins, 0.0), averageLevel ((std::size_t) bins, 0.0);
    {
        std::vector<std::vector<double>> prominence ((std::size_t) bins);
        std::vector<double> prefix ((std::size_t) bins + 1);
        for (int f = 0; f < frames; ++f)
        {
            const auto& s = level[(std::size_t) f];
            prefix[0] = 0.0;
            for (int k = 0; k < bins; ++k)
                prefix[(std::size_t) k + 1] = prefix[(std::size_t) k] + s[(std::size_t) k];
            for (int k = kLow; k <= kHigh; ++k)
            {
                const auto& w = windows[(std::size_t) k];
                const double sum = (prefix[(std::size_t) w.hi + 1] - prefix[(std::size_t) w.lo])
                                   - (prefix[(std::size_t) w.coreHi + 1] - prefix[(std::size_t) w.coreLo]);
                const int count = (w.hi - w.lo + 1) - (w.coreHi - w.coreLo + 1);
                const double reference = count > 0 ? sum / count : s[(std::size_t) k];
                prominence[(std::size_t) k].push_back (s[(std::size_t) k] - reference);
                averageLevel[(std::size_t) k] += s[(std::size_t) k] / frames;
            }
        }
        for (int k = kLow; k <= kHigh; ++k)
        {
            const auto& p = prominence[(std::size_t) k];
            medianProminence[(std::size_t) k] = median (p);
            persistence[(std::size_t) k] = (double) std::count_if (p.begin(), p.end(), [] (double v) { return v >= kStandOutDb; }) / frames;
        }
    }

    // Decay time per bin from its energy decay relief (backward integration over the frames).
    std::vector<double> t60 ((std::size_t) bins, 0.0), fitQuality ((std::size_t) bins, 0.0);
    {
        std::vector<double> edr ((std::size_t) frames), x, y;
        for (int k = kLow; k <= kHigh; ++k)
        {
            double acc = 0.0;
            for (int f = frames - 1; f >= 0; --f)
                edr[(std::size_t) f] = (acc += power[(std::size_t) f][(std::size_t) k]);
            x.clear();
            y.clear();
            for (int f = 0; f < frames; ++f)
            {
                const double db = 10.0 * std::log10 (std::max (edr[(std::size_t) f], 1.0e-300) / std::max (edr[0], 1.0e-300));
                if (db < kEdrFitDb && x.size() >= 4)
                    break;
                x.push_back (f * frameS);
                y.push_back (db);
            }
            double slope = 0.0, r2 = 0.0;
            if (x.size() >= 3)
                fitLine (x, y, slope, r2);
            t60[(std::size_t) k] = slope < -1.0e-6 ? std::min (-60.0 / slope, 60.0) : 60.0;
            fitQuality[(std::size_t) k] = r2;
        }
    }

    // Candidates: local maxima of the median prominence that stand out persistently, or that
    // stand out a little and decay clearly slower than their neighbourhood.
    std::vector<TailResonance> candidates;
    std::vector<double> neighbours;
    for (int k = kLow; k <= kHigh; ++k)
    {
        const double prom = medianProminence[(std::size_t) k];
        bool isMax = true;
        for (int j = std::max (kLow, k - kCoreBins); j <= std::min (kHigh, k + kCoreBins); ++j)
            if (j != k && (medianProminence[(std::size_t) j] > prom || (medianProminence[(std::size_t) j] == prom && j < k)))
                isMax = false;
        if (! isMax || prom < 3.0)
            continue;
        const auto& w = windows[(std::size_t) k];
        neighbours.clear();
        for (int j = w.lo; j <= w.hi; ++j)
            if (j < w.coreLo || j > w.coreHi)
                neighbours.push_back (t60[(std::size_t) j]);
        const double neighbourT60 = std::max (median (neighbours), 1.0e-3);
        const double ratio = t60[(std::size_t) k] / neighbourT60;
        const double pers = persistence[(std::size_t) k];
        if (! ((prom >= kStandOutDb && pers >= 0.5) || (ratio >= 1.35 && pers >= 0.25)))
            continue;

        TailResonance r;
        const double a = averageLevel[(std::size_t) k - 1], b = averageLevel[(std::size_t) k], c = averageLevel[(std::size_t) k + 1];
        const double den = a - 2.0 * b + c;
        const double delta = std::abs (den) > 1.0e-12 ? std::clamp (0.5 * (a - c) / den, -0.5, 0.5) : 0.0;
        r.freqHz = (k + delta) * out.resolutionHz;
        int left = k, right = k;
        while (left > kLow && medianProminence[(std::size_t) left - 1] > prom - 3.0)
            --left;
        while (right < kHigh && medianProminence[(std::size_t) right + 1] > prom - 3.0)
            ++right;
        r.widthHz = std::max (right - left + 1, 2) * out.resolutionHz;
        r.intensityDb = prom;
        r.t60s = t60[(std::size_t) k];
        r.neighbourT60s = neighbourT60;
        r.persistence = pers;
        const double promTerm = std::clamp ((prom - 3.0) / 12.0, 0.0, 1.0);
        const double decayTerm = std::clamp ((ratio - 1.0) / 0.6, 0.0, 1.0);
        r.confidence = std::clamp (pers * (0.5 * promTerm + 0.3 * decayTerm + 0.2 * std::max (fitQuality[(std::size_t) k], 0.0)), 0.0, 1.0);
        candidates.push_back (r);
    }

    // Most confident first; one per +-1/6 octave.
    std::sort (candidates.begin(), candidates.end(), [] (const auto& p, const auto& q) { return p.confidence > q.confidence; });
    for (const auto& cand : candidates)
    {
        const bool close = std::any_of (out.resonances.begin(), out.resonances.end(), [&cand] (const auto& r) {
            return cand.freqHz < r.freqHz * kNeighbourRatio && cand.freqHz > r.freqHz / kNeighbourRatio;
        });
        if (! close)
            out.resonances.push_back (cand);
        if ((int) out.resonances.size() >= TailAnalysis::kMaxResonances)
            break;
    }
    return out;
}

} // namespace zygote::reverb
