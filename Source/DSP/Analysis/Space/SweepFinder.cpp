#include "DSP/Analysis/Space/SweepFinder.h"

#include "DSP/Convolution/IrTools.h"
#include "DSP/Core/MathUtils.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <mutex>

namespace zygote::reverb::space
{
namespace
{
    constexpr int kPiece = 576, kHop = 480, kMost = 2160, kBefore = 96; // 12 ms every 10 ms; lags from -2 to 45 ms
    constexpr int kFine = 8, kLags = kMost / kFine;                      // the map has one column per 1/6 ms
    constexpr double kColumn = kFine / kRate, kRow = kHop / kRate, kBlur = 0.0003;
    constexpr int kPhases = 32, kOrders = kPhases / 2 - 1, kWide = 512;
    constexpr double kWorthwhile = 0.003;

    struct Map
    {
        int rows = 0;
        std::vector<float> z; // [row][lag]: zero mean, unit scatter, over the root of the number of rows that sound
    };

    /** Energy of the correlation of short pieces of `a` with `b` some lag earlier. */
    Map mapOf (const std::vector<float>& a, const std::vector<float>& b)
    {
        constexpr int kOrder = 12, kSize = 1 << kOrder;
        Map m;
        m.rows = std::max (0, ((int) a.size() - kPiece - kBefore) / kHop);
        m.z.assign ((std::size_t) m.rows * kLags, 0.0f);
        std::vector<float> energy ((std::size_t) m.rows, 0.0f), window (kPiece), shape (kSize / 2 + 1);
        for (int i = 0; i < kPiece; ++i)
            window[(std::size_t) i] = (float) (0.5 - 0.5 * std::cos (kTwoPi * i / kPiece));
        for (int k = 0; k <= kSize / 2; ++k)
        {
            const double hz = k * kRate / kSize;
            shape[(std::size_t) k] = (float) (clamp01 ((hz - 250.0) / 100.0) * clamp01 ((5000.0 - hz) / 1000.0));
        }
        const int parts = 8;
        forEach (parts, kThreads, [&] (int part) {
            RealFft<float> fft;
            ComplexFft<float> whole;
            fft.prepare (kOrder);
            whole.prepare (kOrder);
            std::vector<float> in (kSize);
            std::vector<std::complex<float>> now (kSize / 2 + 1), past (kSize / 2 + 1), r (kSize);
            for (int t = part * m.rows / parts; t < (part + 1) * m.rows / parts; ++t)
            {
                const int at = t * kHop;
                double e = 0.0;
                std::fill (in.begin(), in.end(), 0.0f);
                for (int i = 0; i < kPiece; ++i)
                {
                    in[(std::size_t) i] = window[(std::size_t) i] * a[(std::size_t) (at + i)];
                    e += (double) in[(std::size_t) i] * in[(std::size_t) i];
                }
                energy[(std::size_t) t] = (float) e;
                if (e <= 0.0)
                    continue;
                fft.forward (in.data(), now.data());
                std::fill (in.begin(), in.end(), 0.0f);
                for (int i = std::max (0, kMost - at); i < kMost + kPiece + kBefore; ++i)
                    in[(std::size_t) i] = b[(std::size_t) (at - kMost + i)];
                fft.forward (in.data(), past.data());
                std::fill (r.begin(), r.end(), std::complex<float>());
                for (int k = 1; k < kSize / 2; ++k)
                    r[(std::size_t) k] = std::conj (now[(std::size_t) k]) * past[(std::size_t) k] * shape[(std::size_t) k];
                whole.inverse (r.data()); // analytic: |r| is the envelope; r[i] belongs to the lag kMost - i
                double mean = 1.0e-30;
                for (int i = 0; i <= kMost + kBefore; ++i)
                    mean += std::norm (r[(std::size_t) i]) / (kMost + kBefore + 1);
                float* row = m.z.data() + (std::ptrdiff_t) t * kLags;
                for (int j = 0; j < kLags; ++j)
                    for (int i = 0; i < kFine; i += 2)
                        row[j] += (float) (std::norm (r[(std::size_t) (kMost - j * kFine - i)]) / mean * (2.0 / kFine));
            }
        });
        // Only what moves: the mean of each lag over a second either way goes, and every lag gets the same scatter.
        std::vector<float> sorted = energy;
        if (m.rows < 20)
        {
            m.rows = 0;
            return m;
        }
        std::nth_element (sorted.begin(), sorted.begin() + (std::ptrdiff_t) (0.95 * m.rows), sorted.end());
        const float quiet = 1.0e-3f * sorted[(std::size_t) (0.95 * m.rows)];
        std::vector<int> sounding ((std::size_t) m.rows + 1, 0);
        for (int t = 0; t < m.rows; ++t)
            sounding[(std::size_t) t + 1] = sounding[(std::size_t) t] + (energy[(std::size_t) t] > quiet ? 1 : 0);
        const int count = std::max (sounding[(std::size_t) m.rows], 1), around = (int) (1.0 / kRow);
        std::vector<double> scatter (kLags, 0.0);
        forEach (kLags, kThreads, [&] (int j) {
            std::vector<double> sum ((std::size_t) m.rows + 1, 0.0);
            auto cell = [&] (int t) -> float& { return m.z[(std::size_t) t * kLags + (std::size_t) j]; };
            auto sounds = [&] (int t) { return sounding[(std::size_t) t + 1] > sounding[(std::size_t) t]; };
            for (int t = 0; t < m.rows; ++t)
                sum[(std::size_t) t + 1] = sum[(std::size_t) t] + (sounds (t) ? cell (t) : 0.0f);
            for (int t = 0; t < m.rows; ++t)
            {
                const int from = std::max (0, t - around), to = std::min (m.rows, t + around + 1);
                cell (t) = sounds (t) ? (float) (cell (t) - (sum[(std::size_t) to] - sum[(std::size_t) from]) / std::max (1, sounding[(std::size_t) to] - sounding[(std::size_t) from])) : 0.0f;
                scatter[(std::size_t) j] += (double) cell (t) * cell (t) / count;
            }
        });
        const double root = 1.0 / std::sqrt ((double) count);
        for (int j = 0; j < kLags; ++j)
        {
            double s = 0.0;
            for (int i = j - 12; i <= j + 12; ++i)
                s += std::sqrt (scatter[(std::size_t) std::clamp (i, 0, kLags - 1)]) / 25.0;
            for (int t = 0; t < m.rows; ++t)
            {
                float& v = m.z[(std::size_t) t * kLags + (std::size_t) j];
                v = (float) (std::clamp (v / (s + 1.0e-12), -4.0, 4.0) * root);
            }
        }
        return m;
    }

    struct Track
    {
        double sum = 0.0, rate = 0.0, depth = 0.0, centre = 0.0, phase = 0.0, offset = 0.0; // Hz, s, s, cycles
        bool pair = false, triangle = false;
    };

    /** The best tracks of the map; `pair`: two of the same rate, depth and centre, a phase apart (left and right). */
    std::vector<Track> tracksOf (const Map& m, bool pair, int most, Cancel cancel)
    {
        std::vector<Track> found;
        if (m.rows == 0)
            return found;
        // The map's spectrum over lag (q) and time.
        int order = 0;
        while ((1 << order) < 4 * m.rows)
            ++order;
        const int length = 1 << order;
        const double perQ = kTwoPi / (kWide * kColumn);
        const int waves = std::min (kWide / 2, (int) (2.6 / kBlur / perQ));
        std::vector<std::vector<std::complex<float>>> spectrum ((std::size_t) waves, std::vector<std::complex<float>> ((std::size_t) length));
        {
            RealFft<float> fft;
            fft.prepare (9);
            std::vector<float> row (kWide, 0.0f);
            std::vector<std::complex<float>> out (kWide / 2 + 1);
            for (int t = 0; t < m.rows; ++t)
            {
                std::copy_n (m.z.data() + (std::ptrdiff_t) t * kLags, kLags, row.begin());
                fft.forward (row.data(), out.data());
                for (int q = 0; q < waves; ++q)
                    spectrum[(std::size_t) q][(std::size_t) t] = out[(std::size_t) q] * (float) std::exp (-0.5 * std::pow (q * perQ * kBlur, 2.0));
            }
        }
        ComplexFft<float> time;
        time.prepare (order);
        forEach (waves, kThreads, [&] (int q) { time.forward (spectrum[(std::size_t) q].data()); });

        const double seconds = m.rows * kRow;
        static constexpr double kDepths[] = { 0.0003, 0.0006, 0.001, 0.0015, 0.0021, 0.0029, 0.004, 0.0055 };
        struct Job
        {
            double depth, rate;
        };
        std::vector<Job> jobs;
        for (const double depth : kDepths)
        {
            const double fastest = std::min (7.0, 0.045 / (kTwoPi * depth)), step = std::min (0.02, 1.0 * kBlur / (kPi * depth * seconds)); // (more wobbles by 75 cents)
            for (double r = std::max (0.06, 0.9 / seconds); r < fastest; r += step)
                jobs.push_back ({ depth, r });
        }
        std::mutex adding;
        const int parts = 64;
        forEach (parts, kThreads, [&] (int part) {
            if (cancelled (cancel))
                return;
            RealFft<float> back;
            ComplexFft<float> phases;
            back.prepare (9);
            phases.prepare (5);
            std::vector<float> bessel ((std::size_t) ((2 * kOrders + 1) * waves)), lags (kWide);
            std::vector<std::complex<float>> grid ((std::size_t) (kPhases * (kWide / 2 + 1))), column (kPhases);
            std::vector<float> sums ((std::size_t) (kPhases * kLags));
            std::vector<Track> own;
            double depthReady = -1.0;
            for (std::size_t i = (std::size_t) part; i < jobs.size(); i += parts)
            {
                const auto& job = jobs[i];
                if (job.depth != depthReady)
                {
                    depthReady = job.depth;
                    for (int q = 0; q < waves; ++q)
                        for (int n = 0; n <= kOrders; ++n)
                        {
                            const auto j = (float) std::cyl_bessel_j ((double) n, q * perQ * job.depth);
                            bessel[(std::size_t) ((kOrders + n) * waves + q)] = j;
                            bessel[(std::size_t) ((kOrders - n) * waves + q)] = (n & 1) != 0 ? -j : j;
                        }
                }
                int bin[2 * kOrders + 1];
                for (int n = -kOrders; n <= kOrders; ++n)
                    bin[n + kOrders] = (int) (((std::int64_t) std::llround (-n * job.rate * kRow * length)) & (length - 1));
                for (int q = 0; q < waves; ++q)
                {
                    std::fill (column.begin(), column.end(), std::complex<float>());
                    for (int n = -kOrders; n <= kOrders; ++n)
                        column[(std::size_t) (n & (kPhases - 1))] = spectrum[(std::size_t) q][(std::size_t) bin[n + kOrders]] * bessel[(std::size_t) ((n + kOrders) * waves + q)];
                    phases.inverse (column.data()); // sum_n e^{+ i n p}
                    for (int p = 0; p < kPhases; ++p)
                        grid[(std::size_t) (p * (kWide / 2 + 1) + q)] = column[(std::size_t) p];
                }
                for (int p = 0; p < kPhases; ++p)
                {
                    back.inverse (grid.data() + (std::ptrdiff_t) p * (kWide / 2 + 1), lags.data());
                    std::copy_n (lags.data(), kLags, sums.data() + (std::ptrdiff_t) p * kLags);
                }
                const int least = (int) std::ceil ((job.depth + 0.0004) / kColumn);
                Track best;
                auto offer = [&] (double v, int j, int p, int o) {
                    if (v > best.sum)
                        best = { v, job.rate, job.depth, (j + 0.375) * kColumn, (double) p / kPhases, (double) o / kPhases, pair };
                };
                for (int p = 0; p < kPhases; ++p)
                {
                    const float* a = sums.data() + (std::ptrdiff_t) p * kLags;
                    if (! pair)
                        for (int j = least; j < kLags; ++j)
                            offer (a[j], j, p, 0);
                    else
                        for (int o = 3; o <= kPhases / 2; ++o)
                        {
                            const float* b = sums.data() + (std::ptrdiff_t) ((p + o) % kPhases) * kLags;
                            for (int j = least; j < kLags; ++j)
                                offer ((a[j] + b[j]) * 0.70710678, j, p, o);
                        }
                }
                own.push_back (best);
            }
            const std::lock_guard<std::mutex> lock (adding);
            found.insert (found.end(), own.begin(), own.end());
        });
        std::sort (found.begin(), found.end(), [] (auto& a, auto& b) { return a.sum > b.sum; });
        std::vector<Track> distinct;
        for (const auto& f : found)
        {
            const bool known = std::any_of (distinct.begin(), distinct.end(), [&] (auto& d) {
                return std::abs (f.rate - d.rate) < std::max (0.03, 0.04 * d.rate) && std::abs (f.centre - d.centre) < 0.0015;
            });
            if (! known)
                distinct.push_back (f);
            if ((int) distinct.size() == most)
                break;
        }
        return distinct;
    }

    double course (bool triangle, double cycles) noexcept
    {
        const double p = cycles - std::floor (cycles);
        return triangle ? 1.0 - 4.0 * std::abs (p - 0.5) : std::sin (kTwoPi * p);
    }

    /** The map along a track, `reach` columns to either side. */
    double along (const Map& m, const Track& t, double reach) noexcept
    {
        double sum = 0.0;
        for (int side = 0; side < (t.pair ? 2 : 1); ++side)
            for (int r = 0; r < m.rows; ++r)
            {
                const double j = (t.centre + t.depth * course (t.triangle, t.rate * r * kRow + t.phase + side * t.offset)) / kColumn - 0.375;
                const int from = std::max (0, (int) std::ceil (j - reach)), to = std::min (kLags - 1, (int) std::floor (j + reach));
                const float* row = m.z.data() + (std::ptrdiff_t) r * kLags;
                for (int k = from; k <= to; ++k)
                    sum += (1.0 - std::abs (k - j) / reach) * row[k];
            }
        return sum / (std::sqrt (reach * 0.6667) * (t.pair ? 1.4142135623730951 : 1.0)); // (as much scatter for every reach)
    }

    /** The track moved until it lies best on the map, as a sine and as a triangle: both, if the map cannot tell them apart. */
    std::vector<Track> polished (const Map& m, const Track& start)
    {
        std::vector<Track> both;
        const double seconds = std::max (1.0, m.rows * kRow);
        for (const bool triangle : { false, true })
        {
            Track best = start;
            best.triangle = triangle;
            if (triangle) // a little deeper, its phase counted from the bottom
            {
                best.depth *= 1.2;
                best.phase += 0.25;
            }
            for (const double reach : { 3.0, 1.5 })
            {
                auto unpack = [&best, seconds] (const std::vector<double>& p) {
                    Track t = best;
                    t.centre = 1.0e-3 * std::max (p[0], 0.1);
                    t.depth = 1.0e-3 * std::clamp (p[1], 0.1, std::max (p[0], 0.1));
                    t.rate = std::clamp (p[2], 0.03, 12.0);
                    t.phase = p[3] - 0.5 * (p[2] - best.rate) * seconds;
                    if (t.pair)
                        t.offset = p[4];
                    return t;
                };
                std::vector<double> p { 1000.0 * best.centre, 1000.0 * best.depth, best.rate, best.phase }, step { 0.1 * reach, std::max (0.1 * reach, 150.0 * best.depth), 0.05 * reach / seconds, 0.015 * reach };
                if (best.pair)
                {
                    p.push_back (best.offset);
                    step.push_back (0.015 * reach);
                }
                best = unpack (minimise (p, step, 140, [&] (const std::vector<double>& q) { return -along (m, unpack (q), reach); }));
            }
            best.sum = along (m, best, 1.5);
            both.push_back (best);
        }
        if (both[0].sum < both[1].sum)
            std::swap (both[0], both[1]);
        if (both[1].sum < 0.9 * both[0].sum)
            both.pop_back();
        return both;
    }

    // --------------------------------------------------------------------------------------- undoing a moving delay

    /** x = y - mix v, v = (x + feedback v)(t - d(t)) for one channel at any rate. */
    void undo (const std::vector<float>& y, std::vector<float>& x, const Sweep& s, double offset, double fs)
    {
        const int n = (int) y.size();
        constexpr int kStep = 16;
        x.resize (y.size());
        std::vector<float> line (y.size() + (std::size_t) 4, 0.0f);
        const double centre = 1.0e-3 * s.centreMs * fs, depth = 1.0e-3 * s.depthMs * fs, mix = s.mix, back = s.feedback;
        double d = centre + depth * course (s.triangle, s.phase + offset);
        for (int at = 0; at < n; at += kStep)
        {
            const double next = centre + depth * course (s.triangle, s.rateHz * (at + kStep) / fs + s.phase + offset), step = (next - d) / kStep;
            for (int i = at; i < std::min (n, at + kStep); ++i, d += step)
            {
                const double p = i - std::max (d, 1.0) - 1.0e-9;
                const int k = p >= 1.0 ? (int) p : 0;
                double v = 0.0;
                if (k >= 1)
                {
                    const double t = p - k, a = line[(std::size_t) (k - 1)], b = line[(std::size_t) k], c = line[(std::size_t) (k + 1)], e = k + 2 < i ? line[(std::size_t) (k + 2)] : c;
                    const double c1 = 0.5 * (c - a), c2 = a - 2.5 * b + 2.0 * c - 0.5 * e, c3 = 0.5 * (e - a) + 1.5 * (b - c);
                    v = ((c3 * t + c2) * t + c1) * t + b;
                }
                const double dry = y[(std::size_t) i] - mix * v;
                x[(std::size_t) i] = (float) dry;
                line[(std::size_t) i] = (float) (dry + back * v);
            }
            d = next;
        }
    }

    constexpr double kShare = 0.5; // of the correction by trueMix(), in decibels

    double hermite (const std::vector<float>& line, int i, double d) noexcept // the line d samples before i
    {
        const double p = i - std::max (d, 1.0) - 1.0e-9;
        if (p < 1.0)
            return 0.0;
        const int k = (int) p;
        const double t = p - k, a = line[(std::size_t) (k - 1)], b = line[(std::size_t) k], c = line[(std::size_t) (k + 1)], e = k + 2 < i ? line[(std::size_t) (k + 2)] : c;
        const double c1 = 0.5 * (c - a), c2 = a - 2.5 * b + 2.0 * c - 0.5 * e, c3 = 0.5 * (e - a) + 1.5 * (b - c);
        return ((c3 * t + c2) * t + c1) * t + b;
    }

    /** Both sides less a sweep of what is in the middle of the result: x_s = y_s - mix v_s, v_s = (x_middle + feedback v_s)(t - d_s(t)). */
    void undoCentral (const std::vector<float> (&y)[2], std::vector<float> (&x)[2], const Sweep& s, double fs)
    {
        const int n = (int) y[0].size();
        constexpr int kStep = 16;
        std::vector<float> line[2];
        double d[2], step[2] {};
        const double centre = 1.0e-3 * s.centreMs * fs, depth = 1.0e-3 * s.depthMs * fs;
        auto at = [&] (int i, int c) { return centre + depth * course (s.triangle, s.rateHz * i / fs + s.phase + c * s.stereoPhase); };
        for (int c = 0; c < 2; ++c)
        {
            x[c].resize (y[c].size());
            line[c].assign (y[c].size() + (std::size_t) 4, 0.0f);
            d[c] = at (0, c);
        }
        for (int i = 0; i < n; ++i)
        {
            if (i % kStep == 0)
                for (int c = 0; c < 2; ++c)
                {
                    d[c] = at (i, c);
                    step[c] = (at (i + kStep, c) - d[c]) / kStep;
                }
            double v[2], middle = 0.0;
            for (int c = 0; c < 2; ++c)
            {
                v[c] = hermite (line[c], i, d[c]);
                const double dry = y[c][(std::size_t) i] - s.mix * v[c];
                x[c][(std::size_t) i] = (float) dry;
                middle += 0.5 * dry;
                d[c] += step[c];
            }
            for (int c = 0; c < 2; ++c)
                line[c][(std::size_t) i] = (float) (middle + s.feedback * v[c]);
        }
    }

    void undoAll (const std::vector<float> (&y)[2], std::vector<float> (&x)[2], int channels, const Sweep& s, double fs)
    {
        if (s.central && channels == 2)
            return undoCentral (y, x, s, fs);
        for (int c = 0; c < channels; ++c)
            undo (y[c], x[c], s, c * s.stereoPhase, fs);
    }

    /** Complexity of the undone recording, below a frequency, at a lower sample rate. */
    class Judge
    {
    public:
        Judge (const Recording& x, double rate, double highest, double seconds) : fs (rate), channels (x.numChannels())
        {
            const auto keep = (std::size_t) std::min ((double) x.length(), seconds * kRate);
            for (int c = 0; c < channels; ++c)
                y[c] = resampleOffline (std::vector<float> (x.channel[c].begin(), x.channel[c].begin() + (std::ptrdiff_t) keep), kRate, fs);
            order = fs > 10000.0 ? (fs > 14000.0 ? 9 : 8) : 7; // 21 to 28 ms
            first = std::max (1, (int) std::lround (150.0 * (1 << order) / fs));
            bins = (int) std::lround (highest * (1 << order) / fs) - first;
            window.resize (std::size_t { 1 } << order);
            for (std::size_t i = 0; i < window.size(); ++i)
                window[i] = (float) (0.5 - 0.5 * std::cos (kTwoPi * (double) i / (double) window.size()));
            for (int c = 0; c < channels; ++c)
            {
                std::vector<double> mean ((std::size_t) bins, 0.0);
                int frames = 0;
                double all = 0.0;
                std::vector<std::complex<float>> v;
                RealFft<float> fft;
                fft.prepare (order);
                for (int at = 0; spectrum (y[c], at, fft, v); at += hop(), ++frames)
                    for (int k = 0; k < bins; ++k)
                        mean[(std::size_t) k] += std::norm (v[(std::size_t) (first + k)]);
                for (double& m : mean)
                    all += (m /= std::max (1, frames)) / bins;
                floor[c].resize ((std::size_t) bins);
                for (int k = 0; k < bins; ++k)
                    floor[c][(std::size_t) k] = (float) (1.0e-3 * (mean[(std::size_t) k] + 1.0e-3 * all) + 1.0e-12);
            }
        }

        /** How much simpler the recording is without the sweep. */
        [[nodiscard]] double gain (const Sweep& s) const
        {
            const int reach = reachFor (s);
            std::vector<float> x[2];
            undoAll (y, x, channels, s, fs);
            const double m = measure (x, reach);
            return std::isfinite (m) ? measure (y, reach) - m : -1.0e9;
        }

        /** The same in `parts` equal stretches of the recording, those that sound only. */
        [[nodiscard]] std::vector<double> gains (const Sweep& s, int parts) const
        {
            const int reach = reachFor (s);
            std::vector<float> x[2];
            undoAll (y, x, channels, s, fs);
            std::vector<double> gains;
            const std::size_t length = y[0].size() / (std::size_t) parts;
            double all = 0.0;
            for (const float v : y[0])
                all += (double) v * v / (double) y[0].size();
            for (int k = 0; k < parts; ++k)
            {
                std::vector<float> before[2], after[2];
                double level = 0.0;
                for (int c = 0; c < channels; ++c)
                {
                    const auto from = (std::ptrdiff_t) ((std::size_t) k * length);
                    before[c].assign (y[c].begin() + from, y[c].begin() + from + (std::ptrdiff_t) length);
                    after[c].assign (x[c].begin() + from, x[c].begin() + from + (std::ptrdiff_t) length);
                }
                for (const float v : before[0])
                    level += (double) v * v / (double) length;
                if (level > 0.02 * all)
                    gains.push_back (measure (before, reach) - measure (after, reach));
            }
            return gains;
        }

    private:
        [[nodiscard]] int hop() const noexcept { return 1 << (order - 1); }
        /** Local: wider than the teeth of the comb. */
        [[nodiscard]] int reachFor (const Sweep& s) const noexcept
        {
            const double perBin = fs / (1 << order);
            return std::clamp ((int) std::lround (0.75 / (1.0e-3 * std::max (s.centreMs - s.depthMs, 0.4) * perBin)), 2, bins);
        }
        bool spectrum (const std::vector<float>& x, int at, RealFft<float>& fft, std::vector<std::complex<float>>& out) const
        {
            const int size = 1 << order;
            if (at + size > (int) x.size())
                return false;
            thread_local std::vector<float> in;
            in.resize ((std::size_t) size);
            out.resize ((std::size_t) (size / 2 + 1));
            for (int i = 0; i < size; ++i)
                in[(std::size_t) i] = window[(std::size_t) i] * x[(std::size_t) (at + i)];
            fft.forward (in.data(), out.data());
            return true;
        }
        double measure (const std::vector<float> (&x)[2], int reach) const
        {
            Complexity sum (bins, reach);
            RealFft<float> fft;
            fft.prepare (order);
            std::vector<std::complex<float>> a, b;
            for (int at = 0; spectrum (x[0], at, fft, a) && (channels == 1 || spectrum (x[1], at, fft, b)); at += hop())
                sum.add (a.data() + first, channels == 2 ? b.data() + first : nullptr, floor[0].data(), channels == 2 ? floor[1].data() : nullptr);
            return sum.get();
        }

        double fs;
        int channels, order = 8, first = 1, bins = 1;
        std::vector<float> y[2], floor[2], window;
    };

    /** Refines a sweep: centre, depth, rate, phases, mix and feedback. `scale`: size of the first steps. */
    double refine (Sweep& s, const Judge& judge, double seconds, bool pair, double scale, int evaluations)
    {
        const double mixUnit = 1.25;
        auto unpack = [&] (const std::vector<double>& p) {
            Sweep t = s;
            t.centreMs = std::clamp (p[0], 0.08, 45.0);
            t.depthMs = std::clamp (p[1], std::min (0.1, 0.5 * t.centreMs), 0.98 * t.centreMs); // (it moves, or it is not a sweep)
            t.rateHz = std::clamp (p[2], 0.02, 12.0);
            t.phase = p[3] - 0.5 * (p[2] - s.rateHz) * seconds; // (turned about the middle of the recording: rate and phase apart)
            t.mix = mixUnit * std::tanh (p[4]);
            t.feedback = 0.9 * std::tanh (p[5]);
            if (pair)
                t.stereoPhase = p[6];
            return t;
        };
        std::vector<double> p { s.centreMs, s.depthMs, s.rateHz, s.phase, std::atanh (s.mix / mixUnit), std::atanh (s.feedback / 0.9) };
        std::vector<double> step { 0.08 * scale, std::max (0.05, 0.12 * s.depthMs) * scale, 0.12 / seconds * scale, 0.03 * scale, 0.2, 0.2 };
        if (pair)
        {
            p.push_back (s.stereoPhase);
            step.push_back (0.03 * scale);
        }
        double least = 0.0;
        const auto best = minimise (p, step, evaluations, [&] (const std::vector<double>& q) { return -judge.gain (unpack (q)); }, &least);
        s = unpack (best);
        s.phase -= std::floor (s.phase);
        s.stereoPhase -= std::round (s.stereoPhase);
        // A comb that stands still may flatter a tonal sound as well: only what the movement adds counts.
        Sweep still = s;
        still.depthMs = 0.0;
        s.simpler = -least - std::max (0.0, judge.gain (still));
        return s.simpler;
    }
} // namespace

namespace
{
    /** Likeness of a recording to itself so many seconds earlier: 1, it comes round exactly; about 0, nothing to do with it. Correlation of the
        logarithms of its spectra, each bin less its mean. */
    double comesRound (const Recording& x, double seconds)
    {
        Spectra s;
        s.log2Size = 11;
        s.hop = 512;
        s.first = 6;
        s.bins = 220;
        s.analyse (x.channel[0]);
        const auto bins = (std::size_t) s.bins, frames = (std::size_t) s.frames;
        std::vector<float> v (bins * frames);
        double loudest = 0.0;
        for (std::size_t i = 0; i < v.size(); ++i)
            loudest = std::max (loudest, (double) std::norm (s.value[i]));
        for (std::size_t i = 0; i < v.size(); ++i)
            v[i] = (float) std::log (std::norm (s.value[i]) + 1.0e-7 * loudest + 1.0e-30);
        for (std::size_t k = 0; k < bins; ++k)
        {
            double mean = 0.0;
            for (std::size_t t = 0; t < frames; ++t)
                mean += v[t * bins + k] / (double) frames;
            for (std::size_t t = 0; t < frames; ++t)
                v[t * bins + k] -= (float) mean;
        }
        double best = 0.0;
        const int about = (int) std::lround (seconds * kRate / s.hop);
        for (int lag = std::max (1, about - 3); lag <= about + 3 && (std::size_t) (2 * lag) < frames; ++lag)
        {
            double cross = 0.0, now = 1.0e-9, then = 1.0e-9;
            for (std::size_t i = (std::size_t) lag * bins; i < v.size(); ++i)
            {
                const double a = v[i], b = v[i - (std::size_t) lag * bins];
                cross += a * b;
                now += a * a;
                then += b * b;
            }
            best = std::max (best, cross / std::sqrt (now * then));
        }
        return best;
    }
} // namespace

Sweep findSweep (const Recording& x, const Recording& white, Cancel cancel)
{
    const ScopedFlushDenormals quick;
    Sweep none;
    if (x.length() < (int) (3.0 * kRate))
        return none;
    std::vector<float> middle = white.channel[0], sides;
    if (white.stereo)
    {
        sides.resize (middle.size());
        for (std::size_t i = 0; i < middle.size(); ++i)
        {
            const float a = white.channel[0][i], b = white.channel[1][i];
            middle[i] = 0.5f * (a + b);
            sides[i] = 0.5f * (a - b);
        }
    }
    std::vector<Track> tracks;
    for (const bool pair : { true, false })
        if (white.stereo || ! pair)
        {
            const auto map = mapOf (pair ? sides : middle, middle);
            const auto rough = tracksOf (map, pair, pair ? 5 : 6, cancel);
            std::vector<std::vector<Track>> fine (rough.size());
            forEach ((int) rough.size(), kThreads, [&] (int i) { fine[(std::size_t) i] = polished (map, rough[(std::size_t) i]); });
            for (const auto& f : fine)
                tracks.insert (tracks.end(), f.begin(), f.end());
        }
    if (tracks.empty() || cancelled (cancel))
        return none;
    // The clearest tracks only: that of an effect stands out, those of pitch and chance are many and alike.
    std::sort (tracks.begin(), tracks.end(), [] (auto& a, auto& b) { return a.sum > b.sum; });
    if (tracks[0].sum < 8.0) // (without an effect speech and struck strings stay below, with one it was 9 at least)
        return none;
    const auto all = tracks;
    for (std::size_t i = 2; i < tracks.size(); ++i)
        if (i >= 6 || tracks[i].sum < 0.62 * tracks[0].sum)
        {
            tracks.resize (i);
            break;
        }

    const double seconds = std::min (x.length() / kRate, 14.0);
    const Judge low (x, 6000.0, 1500.0, seconds), middleRate (x, 12000.0, 5000.0, seconds), high (x, 18000.0, 8500.0, seconds);
    struct Try
    {
        bool pair;
        Sweep s;
    };
    std::vector<Try> tries;
    for (const auto& t : tracks)
        for (const double sign : { 1.0, -1.0 })
        {
            Try a { t.pair, {} };
            a.s.present = true;
            a.s.triangle = t.triangle;
            a.s.centreMs = 1000.0 * t.centre;
            a.s.depthMs = 1000.0 * t.depth;
            a.s.rateHz = t.rate;
            a.s.phase = t.phase;
            a.s.stereoPhase = t.offset;
            a.s.mix = 0.3 * sign;
            a.s.clearness = t.sum;
            tries.push_back (a);
        }
    // Each a little, the best ones more, then the very best with everything.
    auto simplest = [] (const Try& a, const Try& b) { return a.s.simpler > b.s.simpler; };
    auto round = [&] (std::size_t keep, const Judge& judge, double scale, int evaluations) {
        std::sort (tries.begin(), tries.end(), simplest);
        tries.resize (std::min (tries.size(), keep));
        forEach ((int) tries.size(), kThreads, [&] (int i) {
            auto& t = tries[(std::size_t) i];
            if (! cancelled (cancel))
                refine (t.s, judge, seconds, t.pair, scale, evaluations);
        });
        std::sort (tries.begin(), tries.end(), simplest);
        return tries[0].s.simpler;
    };
    round (tries.size(), low, 0.4, 36);
    if (cancelled (cancel))
        return none;
    // Below 1.5 kHz a melody may pass for a comb. The clearest tracks of the map stay in the race whatever they gain there, and the
    // upper octaves decide.
    std::vector<Try> outstanding = tries;
    std::sort (outstanding.begin(), outstanding.end(), [] (const Try& a, const Try& b) { return a.s.clearness > b.s.clearness; });
    tries.resize (std::min<std::size_t> (tries.size(), 4));
    for (std::size_t i = 0; i < std::min<std::size_t> (outstanding.size(), 4); ++i)
        if (std::none_of (tries.begin(), tries.end(), [&] (const Try& t) { return t.s.centreMs == outstanding[i].s.centreMs && t.s.mix == outstanding[i].s.mix; }))
            tries.push_back (outstanding[i]);
    if (round (tries.size(), middleRate, 0.25, 50) < kWorthwhile || cancelled (cancel))
        return none;
    // The same movement with the other sign, and in stereo that with the sides exchanged: the same difference of the channels.
    const Try first { x.stereo, tries[0].s };
    tries.clear();
    for (const int turned : { 0, 1, 2 })
        for (const bool triangle : { false, true })
        {
            Try t = first;
            if ((turned == 2 && ! x.stereo) || (turned > 0 && triangle != first.s.triangle))
                continue;
            if (triangle != first.s.triangle)
            {
                t.s.triangle = triangle;
                t.s.depthMs *= triangle ? 1.2 : 1.0 / 1.2;
                t.s.phase += triangle ? 0.25 : -0.25;
            }
            if (turned > 0)
            {
                t.s.mix = -t.s.mix;
                t.s.feedback = -t.s.feedback;
            }
            if (turned == 2)
            {
                t.s.phase += t.s.stereoPhase;
                t.s.stereoPhase = -t.s.stereoPhase;
            }
            tries.push_back (t);
        }
    round (tries.size(), middleRate, 0.2, 60);
    round (1, high, 0.12, 80);
    if (cancelled (cancel) || tries[0].s.simpler < kWorthwhile)
        return none;
    // An LFO is there all the time. A melody that happens to follow its course for a while is not one: the comb of its pitch moves too.
    const auto& found = tries[0].s;
    auto each = middleRate.gains (found, 8);
    if (each.size() < 3)
        return none;
    std::sort (each.begin(), each.end());
    double mean = 0.0, other = 0.0;
    for (const double g : each)
        mean += g / (double) each.size();
    for (const auto& t : all) // the clearest track elsewhere on the map: what pitch and chance can do on this recording
        if (std::abs (1000.0 * t.centre - found.centreMs) > std::max (1.5, 0.25 * found.centreMs))
            other = std::max (other, t.sum);
    const bool apart = x.stereo && std::abs (found.stereoPhase) > 0.08; // the sides move apart: that no melody does
    const double typical = each[each.size() / 2], weak = each[each.size() / 4];
    // (Of 60 recordings without a sweep none came near any of the three; docs/SPACE.md section 4.)
    const bool strong = found.simpler > 0.06 && typical > 0.5 * mean && weak > (apart ? 0.0 : 0.25 * mean);
    const bool clear = found.simpler > 0.005 && found.clearness > 14.0 && found.clearness > 1.7 * other && typical > 0.6 * mean && weak > 0.25 * mean;
    const bool clearest = found.simpler > 0.01 && found.clearness > 25.0 && found.clearness > 1.75 * other && typical > 0.6 * mean;
    if (! (strong || clear || clearest) || (! apart && found.rateHz * seconds < 2.0))
        return none;
    // The partials of one held note with vibrato are a comb that moves, too, and one that never ends.
    if (std::abs (found.mix) > 1.12 || std::abs (found.feedback) > 0.86)
        return none;
    // Nor is a loop that comes round with the sweep: its melody takes the same way every time.
    if (std::max (comesRound (x, 1.0 / found.rateHz), comesRound (x, 2.0 / found.rateHz)) > 0.8)
        return none;
    // A copy that hardly moves is no chorus.
    if (found.depthMs < std::max (0.15, 0.015 * found.centreMs))
        return none;
    return found;
}

Sweep measuredSweep (const Recording& x, const Sweep& start)
{
    const ScopedFlushDenormals quick;
    if (! start.found())
        return start;
    const double seconds = std::min (x.length() / kRate, 14.0);
    Sweep s = start;
    const Judge middleRate (x, 12000.0, 5000.0, seconds);
    refine (s, middleRate, seconds, x.stereo, 0.15, 90);
    return s;
}

double trueMix (const Sweep& heard, const Recording& rest, const Recording& direct)
{
    const ScopedFlushDenormals quick;
    if (! heard.found() || heard.mix == 0.0)
        return heard.mix;
    // The same movement elsewhere: a quarter of a cycle later, around another delay (within the reach of the measure).
    Sweep known = heard;
    known.centreMs *= 1.27 * known.centreMs < 44.0 ? 1.27 : 1.0 / 1.27;
    known.depthMs = std::min (known.depthMs, 0.9 * known.centreMs);
    known.phase += 0.25;
    Recording y = rest;
    for (int c = 0; c < y.numChannels(); ++c)
    {
        const auto& dry = direct.channel[direct.stereo ? c : 0];
        std::vector<float> line (dry.size() + 4, 0.0f);
        for (int i = 0; i < (int) dry.size() && i < y.length(); ++i)
        {
            const double d = 1.0e-3 * kRate * (known.centreMs + known.depthMs * course (known.triangle, known.rateHz * i / kRate + known.phase + c * known.stereoPhase)), v = hermite (line, i, d);
            line[(std::size_t) i] = (float) (dry[(std::size_t) i] + known.feedback * v);
            y.channel[c][(std::size_t) i] += (float) (known.mix * v);
        }
    }
    const double again = measuredSweep (y, known).mix, shorter = again * known.mix > 0.0 ? std::clamp (known.mix / again, 1.0, 8.0) : 1.0;
    return std::clamp (heard.mix * std::pow (shorter, kShare), -1.0, 1.0);
}

Recording withoutSweep (const Recording& x, const Sweep& s)
{
    if (! s.found())
        return x;
    const ScopedFlushDenormals quick;
    // (What takes the copy away comes back by mix less feedback: at 1 that would never end. Of a copy as loud as the sound a tenth stays.)
    Sweep safe = s;
    safe.mix = std::clamp (s.mix, s.feedback - 0.9, s.feedback + 0.9);
    Recording y = x;
    undoAll (x.channel, y.channel, x.numChannels(), safe, kRate);
    return y;
}
} // namespace zygote::reverb::space
