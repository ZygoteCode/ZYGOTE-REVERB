#include "DSP/Convolution/ConvolutionNode.h"

#include "DSP/Core/Fft.h"
#include "DSP/Core/MathUtils.h"
#include "DSP/Reverb/ReverbSetup.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <numeric>

namespace zygote::reverb
{
namespace
{
    constexpr double kSplitMinS = 0.040, kSplitMaxS = 0.500, kFadeMaxS = 0.030;
    // v0.5 hybrid hand-over: the window closes at the latest between these times after the tail's
    // input arrives (its energy has risen in about 25 ms).
    constexpr double kCloseFromS = 0.060, kTailReachS = 0.090;
    constexpr double kBandCentres[3] = { 125.0, 1000.0, 8000.0 };
    constexpr double kButterQ = 0.70710678118654752440;
    constexpr double kShelfLowHz = 250.0, kShelfHighHz = 4000.0;
    constexpr int kMaxFftOrder = 21; // RealFft limit

    struct StereoSignal
    {
        std::vector<float> l, r;
    };

    /** Outputs of the kernel for the same impulse on both inputs (mono excitation). */
    StereoSignal monoExcitation (const std::vector<std::vector<float>>& ch, TrueStereoOrder order)
    {
        StereoSignal y;
        if (ch.empty())
            return y;
        if (ch.size() >= 4)
        {
            const bool lrFirst = order == TrueStereoOrder::LL_LR_RL_RR;
            const auto& aL = ch[0];
            const auto& bL = lrFirst ? ch[2] : ch[1];
            const auto& aR = lrFirst ? ch[1] : ch[2];
            const auto& bR = ch[3];
            const std::size_t n = std::max ({ aL.size(), bL.size(), aR.size(), bR.size() });
            y.l.assign (n, 0.0f);
            y.r.assign (n, 0.0f);
            for (std::size_t i = 0; i < n; ++i)
            {
                y.l[i] = (i < aL.size() ? aL[i] : 0.0f) + (i < bL.size() ? bL[i] : 0.0f);
                y.r[i] = (i < aR.size() ? aR[i] : 0.0f) + (i < bR.size() ? bR[i] : 0.0f);
            }
        }
        else if (ch.size() >= 2)
        {
            y.l = ch[0];
            y.r = ch[1];
        }
        else
        {
            y.l = ch[0];
            y.r = ch[0];
        }
        return y;
    }

    double energy (const std::vector<float>& x) noexcept
    {
        double e = 0.0;
        for (float v : x)
            e += (double) v * v;
        return e;
    }

    std::vector<float> envelopeDb (const std::vector<float>& l, const std::vector<float>& r, double fs, int offset, int bins)
    {
        const int bin = std::max (1, (int) std::lround (0.001 * fs));
        std::vector<float> env ((std::size_t) bins, -150.0f);
        const std::size_t n = std::max (l.size(), r.size());
        for (std::size_t i = 0; i < n; ++i)
        {
            const int b = (offset + (int) i) / bin;
            if (b >= bins)
                break;
            const double v = std::max (i < l.size() ? std::abs (l[i]) : 0.0f, i < r.size() ? std::abs (r[i]) : 0.0f);
            env[(std::size_t) b] = std::max (env[(std::size_t) b], (float) amplitudeToDb (v));
        }
        return env;
    }

    void shelve (const std::vector<float>& in, std::vector<float>& out, double lowDb, double highDb, double fs)
    {
        Biquad lo, hi;
        lo.setCoefficients (designBiquad (FilterType::LowShelf, kShelfLowHz, kButterQ, lowDb, fs));
        hi.setCoefficients (designBiquad (FilterType::HighShelf, kShelfHighHz, kButterQ, highDb, fs));
        out.resize (in.size());
        for (std::size_t i = 0; i < in.size(); ++i)
            out[i] = (float) hi.process (lo.process (in[i]));
    }

    void bandEnergies (const std::vector<float>& l, const std::vector<float>& r, double fs, double (&e)[3])
    {
        for (int b = 0; b < 3; ++b)
            e[b] = energy (octaveBand (l, kBandCentres[b], fs)) + energy (octaveBand (r, kBandCentres[b], fs));
    }

    /** Hybrid tail matching (docs/CONVOLUTION_ENGINE.md section 8). */
    void matchTail (PreparedConvolution& p, const StereoSignal& y, const std::vector<double>& window, double fs,
                    const HybridTailMatch& timing)
    {
        auto& m = p.tail;
        m = timing;
        auto pick = [&p] (double band) {
            const double t = band > 0.0 ? band : (p.analysis.t30 > 0.0 ? p.analysis.t30 : 1.0);
            return std::clamp (t, 0.1, 30.0);
        };
        m.decay.t60Low = pick (p.analysis.t30Low);
        m.decay.t60Mid = pick (p.analysis.t30Mid);
        m.decay.t60High = pick (p.analysis.t30High);
        m.decay.lowCrossoverHz = kShelfLowHz;
        m.decay.highCrossoverHz = kShelfHighHz;

        // Target: the energy the early window leaves out, sum_n (1 - w^2) y_b^2, per octave band.
        double target[3] {};
        for (int b = 0; b < 3; ++b)
        {
            const auto lb = octaveBand (y.l, kBandCentres[b], fs), rb = octaveBand (y.r, kBandCentres[b], fs);
            for (std::size_t i = 0; i < lb.size(); ++i)
            {
                const double w = i < window.size() ? window[i] : 0.0;
                target[b] += (1.0 - w * w) * ((double) lb[i] * lb[i] + (double) rb[i] * rb[i]);
            }
        }
        if (target[1] < 1.0e-20)
        {
            m.gain = 0.0;
            return;
        }

        // Render the tail as the node runs it (same structure, decay from the analysis).
        LateNetwork fdn;
        AllpassDiffuser dif[2];
        fdn.prepare (fs, HybridTailStructure::kMaxLineS);
        for (auto& d : dif)
            d.prepare (fs, 0.03);
        (void) fdn.use (false);
        HybridTailStructure::configure (fdn, dif, fs, HybridTailStructure::Kind::V3);
        fdn.setDecay (m.decay);
        fdn.reset();
        const double longest = std::max ({ m.decay.t60Low, m.decay.t60Mid, m.decay.t60High });
        const int n = std::min (ConvolutionPlan::maxIrSamples (fs), (int) std::ceil ((1.2 * longest + 0.1) * fs));
        StereoSignal r;
        r.l.resize ((std::size_t) n);
        r.r.resize ((std::size_t) n);
        for (int i = 0; i < n; ++i)
        {
            const double x = (i == 0) ? 1.0 : 0.0;
            double oL = 0.0, oR = 0.0;
            fdn.process (dif[0].process (x), dif[1].process (x), oL, oR);
            r.l[(std::size_t) i] = (float) oL;
            r.r[(std::size_t) i] = (float) oR;
        }

        // Broadband gain + 250 Hz / 4 kHz shelves, refined on the shaped render.
        double g = 1.0, lowDb = 0.0, highDb = 0.0, e[3] {};
        StereoSignal s;
        for (int iteration = 0; iteration < 5; ++iteration)
        {
            shelve (r.l, s.l, lowDb, highDb, fs);
            shelve (r.r, s.r, lowDb, highDb, fs);
            bandEnergies (s.l, s.r, fs, e);
            double ratio[3];
            for (int b = 0; b < 3; ++b)
                ratio[b] = target[b] / std::max (g * g * e[b], 1.0e-30);
            g *= std::sqrt (ratio[1]);
            lowDb = std::clamp (lowDb + 10.0 * std::log10 (std::max (ratio[0], 1.0e-12) / ratio[1]), -24.0, 24.0);
            highDb = std::clamp (highDb + 10.0 * std::log10 (std::max (ratio[2], 1.0e-12) / ratio[1]), -24.0, 24.0);
        }
        shelve (r.l, s.l, lowDb, highDb, fs);
        shelve (r.r, s.r, lowDb, highDb, fs);
        bandEnergies (s.l, s.r, fs, e);
        for (int b = 0; b < 3; ++b)
            m.matchErrorDb[b] = 10.0 * std::log10 (std::max (target[b], 1.0e-30) / std::max (g * g * e[b], 1.0e-30));
        m.gain = g;
        m.lowShelfDb = lowDb;
        m.highShelfDb = highDb;

        for (auto& v : s.l)
            v = (float) (v * g);
        for (auto& v : s.r)
            v = (float) (v * g);
        const int delay = (int) std::lround (m.delayS * fs);
        p.tailEnvelopeDb = envelopeDb (s.l, s.r, fs, delay, (int) p.envelopeDb.size());
    }

    using BandValues = std::array<double, HybridTailMatch::kBands>;

    /** Energies of a stereo signal in the ten octave bands (|B|^2 of octaveBand(): fourth-order
        Butterworth edges at fc / sqrt 2 and fc sqrt 2), optionally behind an equaliser. */
    class OctaveEnergies
    {
    public:
        OctaveEnergies (const std::vector<float>& l, const std::vector<float>& r, double sampleRate) : fs (sampleRate)
        {
            const int length = (int) std::max (l.size(), r.size());
            int order = 10;
            while ((1 << order) < length && order < kMaxFftOrder)
                ++order;
            const int n = 1 << order;
            RealFft<float> fft;
            fft.prepare (order);
            std::vector<float> frame ((std::size_t) n);
            std::vector<std::complex<float>> spectrum ((std::size_t) (n / 2 + 1));
            // Averaged into 1/24-octave cells: the equaliser and the bands are smooth over them.
            cells.assign ((std::size_t) kCells, 0.0);
            for (const auto* x : { &l, &r })
            {
                std::fill (frame.begin(), frame.end(), 0.0f);
                std::copy (x->begin(), x->begin() + std::min (n, (int) x->size()), frame.begin());
                fft.forward (frame.data(), spectrum.data());
                for (int i = 1; i < n / 2; ++i)
                {
                    const int c = (int) std::floor (24.0 * std::log2 (i * fs / n / kFrom));
                    if (c >= 0 && c < kCells)
                        cells[(std::size_t) c] += 2.0 * std::norm (std::complex<double> (spectrum[(std::size_t) i])) / n;
                }
            }
        }

        [[nodiscard]] BandValues bands (const GraphicEq* eq = nullptr) const
        {
            BandValues e {};
            for (int c = 0; c < kCells; ++c)
            {
                const double f = kFrom * std::exp2 ((c + 0.5) / 24.0);
                if (f >= 0.49 * fs)
                    break;
                const double p = cells[(std::size_t) c] * (eq != nullptr ? std::norm (eq->response (f)) : 1.0);
                for (int k = 0; k < HybridTailMatch::kBands; ++k)
                {
                    const double lo = DecaySpec::kGraphicCentres[k] / std::sqrt (2.0), hi = lo * 2.0;
                    e[(std::size_t) k] += p / ((1.0 + std::pow (lo / f, 8.0)) * (1.0 + std::pow (f / hi, 8.0)));
                }
            }
            return e;
        }

    private:
        static constexpr int kCells = 240; // 20 Hz .. 20 kHz
        static constexpr double kFrom = 20.0;
        double fs;
        std::vector<double> cells;
    };

    /** Hybrid hand-over and matching since v0.4 (docs/CONVOLUTION_ENGINE.md section 8). Returns the
        window of the IR's early part (from its first sample until it closes). */
    std::vector<double> matchTailInOctaves (PreparedConvolution& p, const StereoSignal& y, double fs, double splitS, bool smooth, bool ring,
                                            const std::function<bool()>& cancelled)
    {
        constexpr int B = HybridTailMatch::kBands;
        auto& m = p.tail;
        m = {};
        m.classic = false;
        m.smooth = smooth;
        m.ring = smooth && ring;
        m.splitS = splitS;
        m.fadeS = std::min (0.5 * splitS, kFadeMaxS);

        // Decay times of the IR per octave; bands without a usable decay take their neighbour's.
        std::vector<float> mono (y.l.size());
        for (std::size_t i = 0; i < mono.size(); ++i)
            mono[i] = 0.5f * (y.l[i] + y.r[i]);
        BandValues t60 {};
        for (int k = 0; k < B; ++k)
            if (DecaySpec::kGraphicCentres[k] * 1.42 < 0.5 * fs)
            {
                // v0.5: a noise floor in the IR no longer lengthens the tail (Lundeby truncation).
                const auto band = octaveBand (mono, DecaySpec::kGraphicCentres[k], fs);
                t60[(std::size_t) k] = smooth ? measureDecayTimeCompensated (band, fs) : measureDecayTime (band, fs);
            }
        const double middle = t60[5] > 0.0 ? t60[5] : (p.analysis.t30 > 0.0 ? p.analysis.t30 : 1.0);
        const double base = std::clamp (middle, 0.1, 30.0);
        double previous = base;
        for (int k = 5; k >= 0; --k)
            previous = t60[(std::size_t) k] = t60[(std::size_t) k] > 0.0 ? std::clamp (t60[(std::size_t) k], 0.05, 30.0) : previous;
        previous = base;
        for (int k = 6; k < B; ++k)
            previous = t60[(std::size_t) k] = t60[(std::size_t) k] > 0.0 ? std::clamp (t60[(std::size_t) k], 0.05, 30.0) : previous;
        m.decay.t60Low = m.decay.t60Mid = m.decay.t60High = base;
        for (int k = 0; k < B; ++k)
            m.decay.graphicScale[(std::size_t) k] = std::clamp (t60[(std::size_t) k] / base, 0.1, 8.0);

        // Render the tail as the node runs it.
        LateNetwork fdn;
        AllpassDiffuser dif[2];
        fdn.prepare (fs, HybridTailStructure::kMaxLineS);
        for (auto& d : dif)
            d.prepare (fs, 0.03);
        const auto kind = HybridTailStructure::kindOf (m);
        (void) fdn.use (m.ring);
        HybridTailStructure::configure (fdn, dif, fs, kind);
        const double longest = *std::max_element (t60.begin(), t60.end());
        const int n = std::min (ConvolutionPlan::maxIrSamples (fs), (int) std::ceil ((1.2 * longest + 0.2) * fs));
        StereoSignal r;
        r.l.resize ((std::size_t) n);
        r.r.resize ((std::size_t) n);
        std::vector<float> both ((std::size_t) n);
        const int passes = 3; // (more corrections do not converge better: the octaves pull on each other)
        constexpr double kMostCorrection = 1.35;
        for (int pass = 0; pass < passes; ++pass)
        {
            fdn.setDecay (m.decay);
            fdn.reset();
            HybridTailStructure::configureDiffusers (dif, fs, kind, m.decay.t60Mid);
            for (auto& d : dif)
                d.reset();
            constexpr int kBlock = 256;
            for (int i = 0; i < n; i += kBlock)
            {
                if ((i & 0xFFFF) == 0 && cancelled && cancelled())
                    return {};
                double u[2][kBlock] {};
                u[0][0] = u[1][0] = (i == 0) ? 1.0 : 0.0;
                dif[0].process (u[0], kBlock);
                dif[1].process (u[1], kBlock);
                fdn.process (u[0], u[1], u[0], u[1], kBlock);
                for (int k = i; k < std::min (n, i + kBlock); ++k)
                {
                    r.l[(std::size_t) k] = (float) u[0][k - i];
                    r.r[(std::size_t) k] = (float) u[1][k - i];
                    both[(std::size_t) k] = 0.5f * (r.l[(std::size_t) k] + r.r[(std::size_t) k]);
                }
            }
            if (pass == passes - 1)
                break;
            // The slow edge of an octave dominates its late decay, in the IR and in the tail alike:
            // the times are adjusted until both measure the same with the same method.
            for (int k = 0; k < B; ++k)
                if (DecaySpec::kGraphicCentres[k] * 1.42 < 0.5 * fs)
                    if (const double got = measureDecayTime (octaveBand (both, DecaySpec::kGraphicCentres[k], fs), fs); got > 0.0)
                    {
                        double& scale = m.decay.graphicScale[(std::size_t) k];
                        scale = std::clamp (scale * std::clamp (t60[(std::size_t) k] / got, 0.6, 1.6), 0.05, 8.0);
                        if (m.ring) // (a middle that dies faster does not hide the slow edge of an octave)
                            scale = std::clamp (scale, t60[(std::size_t) k] / base / kMostCorrection, t60[(std::size_t) k] / base * kMostCorrection);
                    }
        }

        // Build-up of the tail: its energy in 1 ms steps against the exponential it settles into,
        // made monotone without changing its integral (isotonic regression).
        const int step = std::max (1, (int) std::lround (0.001 * fs));
        std::vector<double> build;
        {
            std::vector<double> e;
            for (int i = 0; i + step <= n && i < (int) (0.6 * fs); i += step)
            {
                double sum = 0.0;
                for (int j = i; j < i + step; ++j)
                    sum += (double) r.l[(std::size_t) j] * r.l[(std::size_t) j] + (double) r.r[(std::size_t) j] * r.r[(std::size_t) j];
                e.push_back (sum);
            }
            // Line through the logarithm between 80 ms and the end of the piece (or 45 dB down).
            const double rate = -13.8155 / (base * fs) * step; // expected slope per step of ln(energy)
            const int from = std::min ((int) e.size() / 2, (int) (0.080 * fs / step));
            double level = 0.0;
            int count = 0;
            for (int i = from; i < (int) e.size() && rate * i > -10.0; ++i, ++count)
                level += std::log (std::max (e[(std::size_t) i], 1.0e-300)) - rate * i;
            level = std::exp (level / std::max (1, count));
            struct Pool
            {
                double energy, weight; // of the tail and of the exponential
                int steps;
            };
            std::vector<Pool> pools;
            for (int i = 0; i < (int) e.size() && i * step < (int) (0.080 * fs); ++i)
            {
                pools.push_back ({ e[(std::size_t) i], level * std::exp (rate * i), 1 });
                while (pools.size() > 1 && pools[pools.size() - 2].energy * pools.back().weight >= pools.back().energy * pools[pools.size() - 2].weight)
                {
                    const auto last = pools.back();
                    pools.pop_back();
                    pools.back().energy += last.energy;
                    pools.back().weight += last.weight;
                    pools.back().steps += last.steps;
                }
            }
            for (const auto& q : pools)
                build.insert (build.end(), (std::size_t) q.steps, std::min (1.0, q.energy / std::max (q.weight, 1.0e-300)));
        }
        auto buildUp = [&] (double sample) { // 0 .. 1 at a sample of the rendered tail
            const auto i = (std::size_t) std::max (0.0, sample / step);
            return i < build.size() ? build[i] : 1.0;
        };
        int first = 0;
        while (first < (int) build.size() && build[(std::size_t) first] < 0.02)
            ++first;
        m.delayS = std::max (0.0, m.splitS - m.fadeS - first * step / fs);

        // The window closes as the tail takes over.
        const double start = m.delayS * fs;
        std::vector<double> window;
        for (int i = 0; i < (int) y.l.size(); ++i)
        {
            const double left = i < start ? 1.0 : 1.0 - buildUp (i - start);
            if (left <= 1.0e-4)
                break;
            window.push_back (std::sqrt (left));
        }
        // The steps of the window become 2 ms ramps. A response that ends before the window closes leaves it open
        // (v0.5): there is nothing for the tail to take over.
        const double beyond = smooth && ! window.empty() && window.size() == y.l.size() ? window.back() : 0.0;
        auto rampSteps = [&] (std::vector<double>& w) {
            const int half = std::max (1, (int) std::lround (0.001 * fs));
            const auto raw = w;
            double sum = 0.0;
            auto at = [&raw, beyond] (int i) { return i < 0 ? 1.0 : (i < (int) raw.size() ? raw[(std::size_t) i] : beyond); };
            w.resize (std::min (raw.size() + (std::size_t) half, y.l.size()));
            for (int i = -half; i <= half; ++i)
                sum += at (i);
            for (int i = 0; i < (int) w.size(); ++i)
            {
                w[(std::size_t) i] = sum / (2 * half + 1);
                sum += at (i + half + 1) - at (i - half);
            }
        };
        rampSteps (window);

        // Levels: the energy the window leaves out against the energy of the tail, per octave.
        const OctaveEnergies tail (r.l, r.r, fs);
        GraphicEq eq;
        eq.prepare (fs);
        BandValues target {}, e {};
        double total = 0.0;
        const int bandsUsed = (int) std::count_if (std::begin (DecaySpec::kGraphicCentres), std::end (DecaySpec::kGraphicCentres),
                                                  [fs] (double f) { return f * 1.42 < 0.5 * fs; });
        // `from` > 0 (v0.5): only the energy after that sample counts, where the window is closed and
        // the tail plays alone; the tail is compared over the same span of time.
        std::unique_ptr<OctaveEnergies> tailAfter;
        auto matchLevels = [&] (bool first, int from) {
            StereoSignal rest;
            for (const auto* c : { &y.l, &y.r })
            {
                auto& out = c == &y.l ? rest.l : rest.r;
                out.assign (c->begin() + std::min ((std::size_t) from, c->size()), c->end());
                for (std::size_t i = 0; i < out.size() && i + (std::size_t) from < window.size(); ++i)
                {
                    const double w = window[i + (std::size_t) from];
                    out[i] = (float) (out[i] * std::sqrt (std::max (0.0, 1.0 - w * w)));
                }
            }
            target = OctaveEnergies (rest.l, rest.r, fs).bands();
            total = std::accumulate (target.begin(), target.end(), 0.0);
            if (total < 1.0e-20)
                return false;
            const int skip = std::clamp (from - (int) std::lround (m.delayS * fs), 0, n);
            if (from > 0)
                tailAfter = std::make_unique<OctaveEnergies> (std::vector<float> (r.l.begin() + skip, r.l.end()),
                                                              std::vector<float> (r.r.begin() + skip, r.r.end()), fs);
            const OctaveEnergies& source = from > 0 ? *tailAfter : tail;
            if (first)
            {
                e = source.bands();
                m.gain = std::sqrt (total / std::max (std::accumulate (e.begin(), e.end(), 0.0), 1.0e-30));
            }
            else
            {
                e = source.bands (&eq); // (the equaliser holds the levels found so far)
            }
            for (int iteration = 0; iteration < 6; ++iteration)
            {
                for (int k = 0; k < bandsUsed; ++k)
                {
                    const auto i = (std::size_t) k;
                    const double wanted = 10.0 * std::log10 (std::max (target[i], 1.0e-9 * total) / std::max (m.gain * m.gain * e[i], 1.0e-30));
                    m.bandDb[i] = std::clamp (m.bandDb[i] + 0.8 * wanted, -24.0, 24.0);
                }
                for (int k = bandsUsed; k < B; ++k)
                    m.bandDb[(std::size_t) k] = m.bandDb[(std::size_t) bandsUsed - 1];
                eq.setSettings (HybridTailStructure::equaliser (m));
                e = source.bands (&eq);
            }
            return true;
        };
        if (! matchLevels (true, 0))
        {
            m.gain = 0.0;
            return window;
        }

        // v0.5: the window keeps the share of the IR's energy that the matched tail does not carry
        // yet, w^2 = 1 - E_tail / E_IR (5 ms means; the ratio made non-decreasing without changing
        // its sums, at most 1), and the levels are matched again after it. The tail's energy is
        // compared with the IR's own envelope, not with the tail's late exponential: early on, the
        // high octaves (which die first) lift the broadband level of both, and the v0.4 window
        // closed when the tail had reached about half of the IR (a dip of 1 to 4 dB).
        if (smooth)
        {
            const int delay = (int) std::lround (m.delayS * fs);
            const int bins = std::min ((int) y.l.size() / step, (delay + (int) std::lround (kTailReachS * fs)) / step + 3);
            for (int round = 0; round < 3 && bins > delay / step + 1; ++round)
            {
                if (cancelled && cancelled())
                    return {};
                // The matched tail as the node plays it, on the IR's time axis.
                const int length = std::clamp (bins * step - delay, 0, n);
                std::vector<double> tl ((std::size_t) length), tr ((std::size_t) length);
                for (int i = 0; i < length; ++i)
                {
                    tl[(std::size_t) i] = r.l[(std::size_t) i];
                    tr[(std::size_t) i] = r.r[(std::size_t) i];
                }
                GraphicEq played;
                played.prepare (fs);
                played.setSettings (HybridTailStructure::equaliser (m));
                played.reset();
                played.process (tl.data(), tr.data(), length);
                std::vector<double> et ((std::size_t) bins, 0.0), ey ((std::size_t) bins, 0.0);
                for (int i = 0; i < length; ++i)
                {
                    const auto j = (std::size_t) ((delay + i) / step);
                    if (j < et.size())
                        et[j] += m.gain * m.gain * (tl[(std::size_t) i] * tl[(std::size_t) i] + tr[(std::size_t) i] * tr[(std::size_t) i]);
                }
                for (int i = 0; i < bins * step && i < (int) y.l.size(); ++i)
                    ey[(std::size_t) (i / step)] += (double) y.l[(std::size_t) i] * y.l[(std::size_t) i] + (double) y.r[(std::size_t) i] * y.r[(std::size_t) i];
                auto mean5 = [] (const std::vector<double>& x) {
                    std::vector<double> s (x.size(), 0.0);
                    for (std::size_t j = 0; j < x.size(); ++j)
                    {
                        double sum = 0.0;
                        int count = 0;
                        for (std::size_t q = j >= 2 ? j - 2 : 0; q <= std::min (x.size() - 1, j + 2); ++q, ++count)
                            sum += x[q];
                        s[j] = sum / count;
                    }
                    return s;
                };
                const auto st = mean5 (et), sy = mean5 (ey);
                struct Pool
                {
                    double tail, ir;
                    int bins;
                };
                std::vector<Pool> pools;
                const int from = delay / step;
                for (int j = from; j < bins; ++j)
                {
                    pools.push_back ({ st[(std::size_t) j], sy[(std::size_t) j], 1 });
                    while (pools.size() > 1 && pools[pools.size() - 2].tail * pools.back().ir >= pools.back().tail * pools[pools.size() - 2].ir)
                    {
                        const auto last = pools.back();
                        pools.pop_back();
                        pools.back().tail += last.tail;
                        pools.back().ir += last.ir;
                        pools.back().bins += last.bins;
                    }
                }
                std::vector<double> carried ((std::size_t) bins, 0.0); // share of the IR's energy the tail carries
                int j = from;
                for (const auto& q : pools)
                    for (int k = 0; k < q.bins; ++k, ++j)
                        carried[(std::size_t) j] = q.ir > 0.0 ? std::min (1.0, q.tail / q.ir) : 1.0;
                // Whatever the IR does, the window is closed kTailReachS after the tail starts.
                for (int q = from; q < bins; ++q)
                {
                    const double after = (q * step - delay) / fs, closing = std::clamp ((after - kCloseFromS) / (kTailReachS - kCloseFromS), 0.0, 1.0);
                    carried[(std::size_t) q] = std::max (carried[(std::size_t) q], closing);
                }
                window.clear();
                for (int i = 0; i < (int) y.l.size(); ++i)
                {
                    const int q = i / step;
                    const double left = q < from ? 1.0 : (q < bins ? 1.0 - carried[(std::size_t) q] : 0.0);
                    if (left <= 1.0e-4)
                        break;
                    window.push_back (std::sqrt (left));
                }
                rampSteps (window);
                // The levels are matched where the tail plays alone: early on, the tail's octaves
                // decay a little faster than the IR's (the shape of the decay EQ within an octave), and
                // a match of the whole energy left the following hundreds of ms up to 1 dB short.
                if (! matchLevels (false, (int) window.size()) && ! matchLevels (false, 0))
                {
                    m.gain = 0.0;
                    return window;
                }
            }
        }
        for (int b = 0; b < 3; ++b)
        {
            const auto i = (std::size_t) (b == 0 ? 2 : (b == 1 ? 5 : 8)); // 125 Hz, 1 kHz, 8 kHz
            m.matchErrorDb[b] = 10.0 * std::log10 (std::max (target[i], 1.0e-30) / std::max (m.gain * m.gain * e[i], 1.0e-30));
        }

        eq.reset();
        std::vector<double> dl (r.l.begin(), r.l.end()), dr (r.r.begin(), r.r.end());
        eq.process (dl.data(), dr.data(), n);
        for (int i = 0; i < n; ++i)
        {
            r.l[(std::size_t) i] = (float) (m.gain * dl[(std::size_t) i]);
            r.r[(std::size_t) i] = (float) (m.gain * dr[(std::size_t) i]);
        }
        p.tailEnvelopeDb = envelopeDb (r.l, r.r, fs, (int) std::lround (m.delayS * fs), (int) p.envelopeDb.size());
        return window;
    }
} // namespace

// ----------------------------------------------------------------------------------------------

double estimateKernelGainBound (const std::vector<std::vector<float>>& channels, TrueStereoOrder /*order*/, int maxLength)
{
    if (channels.empty())
        return 0.0;
    const bool trueStereo = channels.size() >= 4;
    const int used = trueStereo ? 4 : std::min (2, (int) channels.size());
    int n = 0;
    for (int c = 0; c < used; ++c)
        n = std::max (n, (int) channels[(std::size_t) c].size());
    n = std::min (n, maxLength);
    if (n <= 0)
        return 0.0;

    // Grid of >= 4x the segment length; IRs longer than a quarter of the largest FFT are split in
    // segments and bounded per frequency with the triangle inequality |H| <= sum_s |H_s|.
    const int m = std::min (1 << kMaxFftOrder, std::max (64, nextPowerOfTwo (4 * n)));
    const int segment = m / 4;
    const int segments = (n + segment - 1) / segment;
    RealFft<float> fft;
    fft.prepare ((int) std::lround (std::log2 ((double) m)));
    std::vector<float> frame ((std::size_t) m);
    std::vector<std::complex<float>> spectrum ((std::size_t) (m / 2 + 1));
    std::vector<std::vector<float>> amplitude ((std::size_t) used, std::vector<float> ((std::size_t) (m / 2 + 1), 0.0f));
    for (int c = 0; c < used; ++c)
    {
        const auto& h = channels[(std::size_t) c];
        for (int sgm = 0; sgm < segments; ++sgm)
        {
            std::fill (frame.begin(), frame.end(), 0.0f);
            const int begin = sgm * segment;
            for (int i = 0; i < segment && begin + i < n && begin + i < (int) h.size(); ++i)
                frame[(std::size_t) i] = h[(std::size_t) (begin + i)];
            fft.forward (frame.data(), spectrum.data());
            auto& a = amplitude[(std::size_t) c];
            for (std::size_t k = 0; k < spectrum.size(); ++k)
                a[k] += std::abs (spectrum[k]);
        }
    }
    double peak = 0.0;
    for (std::size_t k = 0; k < (std::size_t) (m / 2 + 1); ++k)
    {
        double v = 0.0;
        if (trueStereo)
        {
            for (int c = 0; c < 4; ++c)
                v += (double) amplitude[(std::size_t) c][k] * amplitude[(std::size_t) c][k];
            v = std::sqrt (v); // Frobenius norm >= largest singular value
        }
        else
        {
            for (int c = 0; c < used; ++c)
                v = std::max (v, (double) amplitude[(std::size_t) c][k]);
        }
        peak = std::max (peak, v);
    }
    return peak * dbToAmplitude (1.0);
}

GraphicEqSettings HybridTailStructure::equaliser (const HybridTailMatch& m) noexcept
{
    GraphicEqSettings g;
    g.bands = 10;
    g.rangeDb = 24.0;
    for (int k = 0; k < HybridTailMatch::kBands; ++k)
        g.sliders[(std::size_t) (3 * k + 2)] = m.bandDb[(std::size_t) k] / g.rangeDb; // octave slots
    return g;
}

void HybridTailStructure::configureDiffusers (AllpassDiffuser (&diffusers)[2], double fs, Kind kind, double t60) noexcept
{
    const bool ring = kind == Kind::Ring;
    const double scale = kind == Kind::V3 ? 1.0 : (kind == Kind::V4 ? kDiffuserScaleV4 : kDiffuserScaleSmooth);
    for (int c = 0; c < 2; ++c)
        setup::configureDiffuser (diffusers[c], c, ring ? kRingDiffuserStages : kDiffuserStages, ring ? kRingDiffuserSizeMs : scale * kDiffuserSizeMs,
                                  kDiffuserCoefficient, fs, ring ? t60 : 0.0);
}

void HybridTailStructure::configure (LateNetwork& fdn, AllpassDiffuser (&diffusers)[2], double fs, Kind kind) noexcept
{
    const bool ring = kind == Kind::Ring;
    FdnStructure structure;
    if (ring)
    {
        structure.ring = structure.polyphase = true;
        structure.storeMinMs = kRingMinMs;
        structure.storeMaxMs = kRingMaxMs;
    }
    else if (kind != Kind::V3)
    {
        structure.polyphase = true;
        structure.scatterMs = kScatterMs;
        structure.outputTaps = FdnStructure::kMaxTaps;
        structure.lengthWeightedInput = structure.seededStart = kind == Kind::V5;
    }
    fdn.setStructure (structure);
    setup::configureFdnLines (fdn, kLines, ring ? kRingMinMs : kMinDelayMs, ring ? kRingMaxMs : kMaxDelayMs, kSeed, fs);
    fdn.setMatrixType (FeedbackMatrixType::Hadamard);
    fdn.setModulation (kModDepthMs * 1.0e-3 * fs, kModRateHz);
    fdn.setDecay (DecaySpec {});
    configureDiffusers (diffusers, fs, kind, DecaySpec {}.t60Mid);
}

std::unique_ptr<PreparedConvolution> prepareConvolution (const IrData& ir, const ConvolutionBuildSpec& spec, double fs, const std::function<bool()>& cancelled)
{
    if (ir.channels.empty() || ir.length() == 0 || ! (fs > 0.0))
        return nullptr;
    auto options = spec.processing;
    options.targetRate = fs;
    IrData processed = processImpulseResponse (ir, options);
    const int maxLength = ConvolutionPlan::maxIrSamples (fs);
    if (processed.length() > maxLength)
    {
        // Longer than 10 s: cut with a 20 ms fade.
        const int fade = std::min (maxLength, (int) std::lround (0.020 * fs));
        for (auto& c : processed.channels)
        {
            c.resize ((std::size_t) maxLength);
            for (int i = 0; i < fade; ++i)
                c[(std::size_t) (maxLength - fade + i)] *= (float) (0.5 + 0.5 * std::cos (kPi * (i + 1) / (double) fade));
        }
    }
    if (processed.length() == 0)
        return nullptr;

    auto p = std::make_unique<PreparedConvolution>();
    p->mode = spec.mode;
    p->sampleRate = fs;
    p->irLengthS = processed.length() / fs;
    p->analysis = analyseImpulseResponse (processed);
    const auto y = monoExcitation (processed.channels, spec.order);
    const int bins = (int) std::ceil (processed.length() / std::max (1.0, std::round (0.001 * fs))) + 1;
    p->envelopeDb = envelopeDb (y.l, y.r, fs, 0, bins);

    if (spec.mode == ConvolutionMode::Convolution)
    {
        p->kernel = buildConvolutionKernel (processed.channels, spec.order, fs);
        p->kernelGainBound = estimateKernelGainBound (processed.channels, spec.order, maxLength);
        return p;
    }

    // Hybrid: early part of the IR, closing where the tail takes over.
    const double splitS = std::clamp (spec.splitS, kSplitMinS, kSplitMaxS);
    std::vector<double> window;
    HybridTailMatch timing;
    if (spec.classic)
    {
        // v0.3: a raised-cosine fade that ends at the split time.
        timing.splitS = splitS;
        timing.fadeS = std::min (0.5 * timing.splitS, kFadeMaxS);
        timing.delayS = std::max (0.0, timing.splitS - timing.fadeS - HybridTailStructure::kMinDelayMs * 1.0e-3);
        const int splitN = std::min (processed.length(), (int) std::lround (timing.splitS * fs));
        const int fadeN = std::max (1, (int) std::lround (timing.fadeS * fs));
        const int fadeStart = std::max (0, splitN - fadeN);
        window.assign ((std::size_t) splitN, 1.0);
        for (int i = fadeStart; i < splitN; ++i)
            window[(std::size_t) i] = 0.5 + 0.5 * std::cos (kPi * (i - fadeStart + 0.5) / fadeN);
    }
    else
    {
        window = matchTailInOctaves (*p, y, fs, splitS, spec.smooth, spec.ring, cancelled);
    }
    if (cancelled && cancelled())
        return nullptr;
    const int kept = std::min (processed.length(), (int) window.size());
    std::vector<std::vector<float>> early (processed.channels.size());
    for (std::size_t c = 0; c < early.size(); ++c)
    {
        early[c].resize ((std::size_t) std::max (1, kept));
        for (int i = 0; i < kept; ++i)
            early[c][(std::size_t) i] = (float) (processed.channels[c][(std::size_t) i] * window[(std::size_t) i]);
    }
    p->kernel = buildConvolutionKernel (early, spec.order, fs);
    p->kernelGainBound = estimateKernelGainBound (early, spec.order, maxLength);
    if (spec.classic)
        matchTail (*p, y, window, fs, timing);
    return p;
}

// ----------------------------------------------------------------------------------------------

void ConvolutionNode::prepare (double sampleRate)
{
    fs = sampleRate;
    engine.prepare (fs);
    for (int c = 0; c < 2; ++c)
    {
        preDelay[c].prepare ((int) std::ceil (kMaxPreDelayS * fs) + 4);
        tailDelay[c].prepare ((int) std::ceil (kSplitMaxS * fs) + 4);
        tailDiffuser[c].prepare (fs, 0.03);
        lowCut[c].prepare (fs);
        highCut[c].prepare (fs);
    }
    tail.prepare (fs, HybridTailStructure::kMaxLineS);
    (void) tail.use (tailKind == HybridTailStructure::Kind::Ring);
    HybridTailStructure::configure (tail, tailDiffuser, fs, tailKind);
    tailEq.prepare (fs);
    preDelaySamples.prepare (fs);
    tailDelaySamples.prepare (fs);
    for (SoftSmoother* s : { &level, &widthSmoothed, &tailGain })
        s->setTimeConstant (0.020, fs);
    // Node data is built for one sample rate: a new rate needs a rebuild by the owner.
    prepared = nullptr;
    preparedAtomic.store (nullptr);
    tailActive = false;
    tailGainTarget = 0.0;
    tailGain.snap (0.0);

    setCuts();
    level.setTarget (dbToAmplitude (settings.levelDb));
    widthSmoothed.setTarget (std::clamp (settings.width, 0.0, 2.0));
    preDelaySamples.setTarget (std::clamp (settings.preDelayS, 0.0, kMaxPreDelayS) * fs);
    reset();
}

void ConvolutionNode::resetTail (bool clearMemory) noexcept
{
    for (int c = 0; c < 2; ++c)
    {
        tailDelay[c].reset (clearMemory);
        tailDiffuser[c].reset (clearMemory);
        tailLowShelf[c].reset();
        tailHighShelf[c].reset();
    }
    tail.reset (clearMemory);
    tailEq.reset();
    tailDirty = false;
    tailCleared = 0;
}

void ConvolutionNode::reset (bool clearMemory) noexcept
{
    engine.reset (clearMemory);
    for (int c = 0; c < 2; ++c)
    {
        preDelay[c].reset (clearMemory);
        lowCut[c].reset();
        highCut[c].reset();
    }
    resetTail (clearMemory);
    arrive();
    running = false;
}

void ConvolutionNode::arrive() noexcept
{
    preDelaySamples.snapToTarget();
    tailDelaySamples.snapToTarget();
    for (SoftSmoother* s : { &level, &widthSmoothed, &tailGain })
        s->snapToTarget();
    tailActive = tailGainTarget > 0.0;
}

void ConvolutionNode::setCuts() noexcept
{
    for (auto& f : lowCut)
        f.set (designCut (CutType::LowCut, std::max (settings.lowCutHz, 10.0), fs, settings.matching), settings.lowCutHz > 20.5);
    for (auto& f : highCut)
        f.set (designCut (CutType::HighCut, std::min (settings.highCutHz, 0.45 * fs), fs, settings.matching), settings.highCutHz < 19999.0);
}

void ConvolutionNode::setSettings (const ConvolutionSettings& s) noexcept
{
    const bool cutsChanged = s.lowCutHz != settings.lowCutHz || s.highCutHz != settings.highCutHz || s.matching != settings.matching;
    const bool tailChanged = s.tailDecayScale != settings.tailDecayScale || s.tailLevelDb != settings.tailLevelDb;
    settings = s;
    level.setTarget (dbToAmplitude (s.levelDb));
    widthSmoothed.setTarget (std::clamp (s.width, 0.0, 2.0));
    preDelaySamples.setTarget (std::clamp (s.preDelayS, 0.0, kMaxPreDelayS) * fs);
    if (cutsChanged)
        setCuts();
    if (tailChanged && ! tailWaiting) // (takeNetwork() applies the newest ones)
        applyTail();
    if (! running)
        arrive(); // nothing has been played yet: nothing to glide or to fade from
}

void ConvolutionNode::applyTail() noexcept
{
    tailWaiting = false;
    if (prepared != nullptr && prepared->mode == ConvolutionMode::Hybrid && prepared->tail.gain > 0.0)
    {
        const auto& m = prepared->tail;
        if (const auto kind = HybridTailStructure::kindOf (m); kind != tailKind)
        {
            if (! tail.use (kind == HybridTailStructure::Kind::Ring) && tail.waiting())
            {
                tailWaiting = true; // the network it needs is still being cleared: takeNetwork() comes back here
                return;
            }
            tailKind = kind;
            HybridTailStructure::configure (tail, tailDiffuser, fs, tailKind);
        }
        DecaySpec d = m.decay;
        const double k = std::clamp (settings.tailDecayScale, 0.1, 10.0);
        d.t60Low = std::clamp (d.t60Low * k, 0.1, 60.0);
        d.t60Mid = std::clamp (d.t60Mid * k, 0.1, 60.0);
        d.t60High = std::clamp (d.t60High * k, 0.1, 60.0);
        tail.setDecay (d);
        if (tailKind == HybridTailStructure::Kind::Ring)
            HybridTailStructure::configureDiffusers (tailDiffuser, fs, tailKind, d.t60Mid);
        if (tailKind == HybridTailStructure::Kind::V3)
        {
            for (int c = 0; c < 2; ++c)
            {
                tailLowShelf[c].setCoefficients (designBiquad (FilterType::LowShelf, kShelfLowHz, kButterQ, m.lowShelfDb, fs));
                tailHighShelf[c].setCoefficients (designBiquad (FilterType::HighShelf, kShelfHighHz, kButterQ, m.highShelfDb, fs));
            }
            tailShelfMax = std::max ({ 1.0, dbToAmplitude (m.lowShelfDb), dbToAmplitude (m.highShelfDb) });
        }
        else
        {
            tailEq.setSettings (HybridTailStructure::equaliser (m));
            if (! tailActive)
                tailEq.reset();
            tailShelfMax = tailEq.maxGain();
        }
        tailGainTarget = m.gain * dbToAmplitude (settings.tailLevelDb);
        tailDelaySamples.setTarget (m.delayS * fs);
        if (! tailActive && ! tailDirty) // (process() comes back here once the tail is clean)
        {
            tailDelaySamples.snapToTarget();
            tailGain.snap (0.0);
            tailActive = true;
        }
    }
    else
    {
        tailGainTarget = 0.0;
    }
    tailGain.setTarget (tailGainTarget);
}

void ConvolutionNode::setPrepared (const PreparedConvolution* p) noexcept
{
    if (p == prepared)
        return;
    if (p != nullptr && std::abs (p->sampleRate - fs) > 0.5)
        return; // built for another sample rate: ignored (the owner rebuilds for this one)
    boundBefore = std::max (engine.isSwitching() ? boundBefore : 0.0, prepared != nullptr ? prepared->kernelGainBound : 0.0);
    prepared = p;
    preparedAtomic.store (p);
    engine.setKernel (p != nullptr ? p->kernel.get() : nullptr);
    applyTail();
}

bool ConvolutionNode::isInUse (const PreparedConvolution* p) const noexcept
{
    return p != nullptr && (preparedAtomic.load() == p || engine.isInUse (p->kernel.get()));
}

double ConvolutionNode::gainBound() const noexcept
{
    double g = (prepared != nullptr) ? prepared->kernelGainBound : 0.0;
    if (engine.isSwitching())
        g = std::max (g, boundBefore); // the old kernel still plays
    if (tailActive || tailGainTarget > 0.0)
        g += std::max (tailGainTarget, tailGain.value()) * tailShelfMax * tail.gainBound (1.0e-6);
    // Butterworth cuts have |H| <= 1; the M/S width matrix has singular values 1 and w.
    return g * dbToAmplitude (settings.levelDb) * std::max (1.0, std::clamp (settings.width, 0.0, 2.0));
}

void ConvolutionNode::process (const double* inL, const double* inR, double* outL, double* outR, int n) noexcept
{
    running = true;
    if (tailDirty)
    {
        std::size_t budget = kClearBytesPerSample * (std::size_t) n;
        if (clearSlice (tailCleared, budget, [this] (auto&& f) { forEachTailBuffer (f); }))
        {
            resetTail (false);
            applyTail(); // a hybrid IR may be waiting for it
        }
    }
    double u[2][kMaxBlock], y[2][kMaxBlock];
    for (int i = 0; i < n; ++i)
    {
        preDelay[0].push (inL[i]);
        preDelay[1].push (inR[i]);
        preDelaySamples.next();
        u[0][i] = preDelaySamples ([&] (double d) { return preDelay[0].readLinear (d); });
        u[1][i] = preDelaySamples ([&] (double d) { return preDelay[1].readLinear (d); });
    }
    engine.process (u[0], u[1], y[0], y[1], n);

    if (tailActive)
    {
        for (int i = 0; i < n; ++i)
        {
            tailDelay[0].push (u[0][i]);
            tailDelay[1].push (u[1][i]);
            tailDelaySamples.next();
            u[0][i] = tailDelaySamples ([&] (double d) { return tailDelay[0].readLinear (d); });
            u[1][i] = tailDelaySamples ([&] (double d) { return tailDelay[1].readLinear (d); });
        }
        for (int c = 0; c < 2; ++c)
            tailDiffuser[c].process (u[c], n);
        tail.process (u[0], u[1], u[0], u[1], n);
        if (tailKind == HybridTailStructure::Kind::V3)
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < n; ++i)
                    u[c][i] = tailHighShelf[c].process (tailLowShelf[c].process (u[c][i]));
        else
            tailEq.process (u[0], u[1], n);
        bool fadedOut = false;
        for (int i = 0; i < n; ++i)
        {
            const double g = tailGain.next();
            for (int c = 0; c < 2; ++c)
                y[c][i] += g * u[c][i];
            fadedOut = tailGainTarget == 0.0 && g < 1.0e-7;
        }
        if (fadedOut)
        {
            // Faded out: stop and clear in slices, so a later hybrid IR starts from silence.
            tailActive = false;
            tailDirty = true;
            tailCleared = 0;
        }
    }

    for (int c = 0; c < 2; ++c)
    {
        lowCut[c].process (y[c], n);
        highCut[c].process (y[c], n);
    }
    for (int i = 0; i < n; ++i)
    {
        const double yL = y[0][i], yR = y[1][i];
        const double w = widthSmoothed.next();
        const double mid = 0.5 * (yL + yR), side = 0.5 * (yL - yR) * w;
        const double g = level.next();
        outL[i] = g * (mid + side);
        outR[i] = g * (mid - side);
    }
}

} // namespace zygote::reverb
