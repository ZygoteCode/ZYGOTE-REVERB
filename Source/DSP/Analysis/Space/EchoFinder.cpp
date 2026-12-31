#include "DSP/Analysis/Space/EchoFinder.h"

#include "DSP/Core/MathUtils.h"
#include "DSP/Core/VectorKernels.h"
#include "DSP/Delay/DelayEngine.h"
#include "DSP/Delay/PingPongEngine.h"
#include "DSP/Filters/Svf.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>

namespace zygote::reverb::space
{
namespace
{
    using Complex = std::complex<double>;
    float* raw (std::complex<float>* x) noexcept { return reinterpret_cast<float*> (x); }
    const float* raw (const std::complex<float>* x) noexcept { return reinterpret_cast<const float*> (x); }
    constexpr int kMost = 96000;              // longest lag, samples
    constexpr int kLeast = (int) (0.045 * kRate); // shorter ones belong to choruses, flangers and walls
    constexpr int kSegment = 24000;
    constexpr double kLimit = 4.0;            // of one piece, in units of its noise
    constexpr int kTaps = 10;
    constexpr double kEndless = 0.92, kLongest = 45.0; // a feedback this high, or repeats that would last so many seconds: a sound that repeats itself, not an echo
    constexpr double kWorthwhile = 0.01, kSteady = 0.72; // below these it is chance, a loop or the walls of the room
    constexpr double kCentral = 1.15;    // how much simpler the middle alone has to leave the sound (a clear case: 1.2 .. 2.7, the other wiring: 0.7 .. 1.1)
    constexpr double kBackwards = 0.8;   // an echo explains a recording that runs backwards 0 .. 0.35 times as well (0.7 in a long hall), a rhythm 0.9 .. 1.1
    constexpr double kWide = 2.0e-2, kFloor = 1.0e-3; // of the mean power of a bin: how far down "simple" counts, in the wide search and at last

    struct Candidate
    {
        double lag = 0.0, height = 0.0;
        int now = 0, past = 0; // the channels in which it is steadiest
    };

    /** Steadiness of every lag from 0 to kMost, for each pair of channels: LL, RR, LR, RL. */
    std::vector<std::vector<double>> steadyLags (const Recording& white, double& perfect, Cancel cancel)
    {
        const int n = white.length(), count = n / kSegment, pairs = white.stereo ? 4 : 1;
        // (Fixed point: whatever piece is ready first, the sum is the same to the last bit.)
        constexpr double kUnit = 4294967296.0;
        std::vector<std::vector<std::int64_t>> total ((std::size_t) pairs, std::vector<std::int64_t> (kMost + 1, 0));
        std::vector<double> power ((std::size_t) std::max (count, 0), 0.0);
        double mean = 0.0;
        for (int s = 0; s < count; ++s)
        {
            for (int c = 0; c < white.numChannels(); ++c)
                for (int i = 0; i < kSegment; ++i)
                    power[(std::size_t) s] += (double) white.channel[c][(std::size_t) (s * kSegment + i)] * white.channel[c][(std::size_t) (s * kSegment + i)];
            mean += power[(std::size_t) s] / std::max (count, 1);
        }
        std::mutex adding;
        int alive = 0;
        forEach (count, kThreads, [&] (int s) {
            if (power[(std::size_t) s] < 1.0e-3 * mean || cancelled (cancel))
                return;
            constexpr int kOrder = 17, kSize = 1 << kOrder;
            thread_local std::unique_ptr<RealFft<float>> fft;
            if (fft == nullptr)
            {
                fft = std::make_unique<RealFft<float>>();
                fft->prepare (kOrder);
            }
            std::vector<float> buffer (kSize);
            std::vector<std::complex<float>> now[2], past[2], product (kSize / 2 + 1);
            for (int c = 0; c < white.numChannels(); ++c)
            {
                const auto& x = white.channel[c];
                now[c].resize (kSize / 2 + 1);
                past[c].resize (kSize / 2 + 1);
                std::fill (buffer.begin(), buffer.end(), 0.0f);
                std::copy_n (x.begin() + s * kSegment, kSegment, buffer.begin());
                fft->forward (buffer.data(), now[c].data());
                std::fill (buffer.begin(), buffer.end(), 0.0f);
                for (int i = std::max (0, kMost - s * kSegment); i < kMost + kSegment; ++i)
                    buffer[(std::size_t) i] = x[(std::size_t) (s * kSegment - kMost + i)];
                fft->forward (buffer.data(), past[c].data());
            }
            std::vector<std::vector<std::int64_t>> r ((std::size_t) pairs);
            for (int p = 0; p < pairs; ++p)
            {
                const auto &a = now[p & 1], &b = past[(p >> 1) ^ (p & 1)]; // LL, RR, LR, RL
                for (int k = 0; k <= kSize / 2; ++k)
                {
                    const double hz = k * kRate / kSize;
                    product[(std::size_t) k] = hz > 200.0 && hz < 12000.0 ? std::conj (a[(std::size_t) k]) * b[(std::size_t) k] : std::complex<float>();
                }
                fft->inverse (product.data(), buffer.data()); // buffer[i]: lag kMost - i
                std::vector<float> size ((std::size_t) (kMost - 960));
                for (std::size_t i = 0; i < size.size(); ++i)
                    size[i] = std::abs (buffer[i]);
                std::nth_element (size.begin(), size.begin() + (std::ptrdiff_t) (size.size() / 2), size.end());
                const double unit = 1.0 / (1.4826 * size[size.size() / 2] + 1.0e-20);
                auto& row = r[(std::size_t) p];
                row.resize (kMost + 1);
                for (int lag = 0; lag <= kMost; ++lag)
                {
                    // (Limited. Of neighbours that all stand at the limit the highest is the lag: a millionth of what lies above it tells.)
                    const double z = std::clamp (buffer[(std::size_t) (kMost - lag)] * unit, -1.0e6, 1.0e6);
                    row[(std::size_t) lag] = (std::int64_t) (kUnit * (std::clamp (z, -kLimit, kLimit) + 1.0e-6 * z));
                }
            }
            const std::lock_guard<std::mutex> lock (adding);
            ++alive;
            for (int p = 0; p < pairs; ++p)
                for (int lag = 0; lag <= kMost; ++lag)
                    total[(std::size_t) p][(std::size_t) lag] += r[(std::size_t) p][(std::size_t) lag];
        });
        perfect = kLimit * std::max (alive, 1);
        std::vector<std::vector<double>> sums;
        for (const auto& t : total)
        {
            sums.emplace_back (t.size());
            for (std::size_t i = 0; i < t.size(); ++i)
                sums.back()[i] = (double) t[i] / kUnit;
        }
        return sums;
    }

    std::vector<Candidate> highest (const std::vector<std::vector<double>>& pairs, double perfect, int count)
    {
        constexpr int kApart = 120;
        std::vector<double> z = pairs[0];
        for (std::size_t p = 1; p < pairs.size(); ++p)
            for (std::size_t i = 0; i < z.size(); ++i)
                z[i] = std::max (z[i], pairs[p][i]);
        std::vector<Candidate> peaks;
        for (int i = kLeast; i <= kMost - 1; ++i)
        {
            const double v = z[(std::size_t) i];
            if (v <= 0.0 || v < z[(std::size_t) (i - 1)] || v < z[(std::size_t) (i + 1)])
                continue;
            bool top = true;
            for (int j = std::max (0, i - kApart); j <= std::min (kMost, i + kApart) && top; ++j)
                top = z[(std::size_t) j] <= v;
            if (top)
            {
                int p = 0;
                while (pairs[(std::size_t) p][(std::size_t) i] < v)
                    ++p;
                peaks.push_back ({ (double) i, v / perfect, p & 1, (p >> 1) ^ (p & 1) });
            }
        }
        std::sort (peaks.begin(), peaks.end(), [] (auto& a, auto& b) { return a.height > b.height; });
        if ((int) peaks.size() > count)
            peaks.resize ((std::size_t) count);
        return peaks;
    }

    // ------------------------------------------------------------------------------------ undoing a delay in the spectrum

    /** Response of the loop's filters: a one-pole low-pass, less its part below the low cut (DelayEngine, PingPongEngine). */
    Complex loopFilter (double hz, double highCut, double lowCut)
    {
        const Complex z = std::polar (1.0, -kTwoPi * hz / kRate);
        auto low = [&] (double cut) {
            const double g = std::tan (kPi * std::clamp (cut, 1.0, 0.45 * kRate) / kRate), G = g / (1.0 + g);
            return G * (1.0 + z) / (1.0 - (1.0 - 2.0 * G) * z);
        };
        return low (highCut) * (1.0 - low (lowCut));
    }

    /** Spectra of a signal and of its copies k lags earlier. */
    struct Stack
    {
        std::vector<Spectra> tap;
        std::vector<float> mean; // power per bin

        void make (const std::vector<float>& x, double lag, int taps)
        {
            tap.resize ((std::size_t) taps + 1);
            for (int k = 0; k <= taps; ++k)
            {
                auto& s = tap[(std::size_t) k];
                s.first = 3;   // 140 Hz
                s.bins = 190;  // to 9 kHz
                s.analyse (x, k * lag);
            }
            const auto& s = tap[0];
            double all = 0.0;
            std::vector<double> sum ((std::size_t) s.bins, 0.0);
            for (int t = 0; t < s.frames; ++t)
                for (int k = 0; k < s.bins; ++k)
                    sum[(std::size_t) k] += std::norm (s.value[(std::size_t) (t * s.bins + k)]);
            for (double& m : sum)
                all += (m /= std::max (s.frames, 1)) / s.bins;
            mean.resize ((std::size_t) s.bins);
            for (int k = 0; k < s.bins; ++k)
                mean[(std::size_t) k] = (float) (sum[(std::size_t) k] + 1.0e-3 * all + 1.0e-17);
        }
    };

    /** One factor per copy and bin. */
    struct Weights
    {
        int taps = 0, bins = 0;
        std::vector<std::complex<float>> value; // [tap][bin], tap 0 unused

        Weights() = default;
        Weights (int numTaps, int numBins) : taps (numTaps), bins (numBins), value ((std::size_t) ((numTaps + 1) * numBins)) {}
        void set (int tap, int bin, Complex v) noexcept { value[(std::size_t) (tap * bins + bin)] = std::complex<float> (v); }
        /** Moves copy k by k `shift` samples. */
        void delay (double shift, const Spectra& s) noexcept
        {
            for (int k = 1; k <= taps; ++k)
                for (int i = 0; i < bins; ++i)
                    value[(std::size_t) (k * bins + i)] *= std::complex<float> (std::polar (1.0, -kTwoPi * s.hz (i) * k * shift / kRate));
        }
    };

    /** One channel as it is left when `weights` times the copies in `from` are added to it. */
    struct Undone
    {
        const Stack* own = nullptr;  // the channel itself
        const Stack* from = nullptr; // whose copies (null: nothing is added)
        Weights weights;
    };

    /** Complexity of what is left, over every `stride`-th frame; the floor is `down` times the mean power of each bin. */
    double complexity (const Undone* channel, int channels, double down, int stride, int threads)
    {
        constexpr int kReach = 2;
        const int bins = channel[0].own->tap[0].bins, frames = channel[0].own->tap[0].frames, parts = 4;
        const auto& kernels = vectorKernels();
        std::vector<float> floor[2];
        for (int c = 0; c < channels; ++c)
        {
            floor[c] = channel[c].own->mean;
            for (float& v : floor[c])
                v *= (float) down;
        }
        std::vector<Complexity> sums ((std::size_t) parts, Complexity (bins, kReach));
        forEach (parts, threads, [&] (int part) {
            std::vector<std::complex<float>> x[2] { std::vector<std::complex<float>> ((std::size_t) bins), std::vector<std::complex<float>> ((std::size_t) bins) };
            for (int t = part; t * stride < frames; t += parts)
            {
                const std::ptrdiff_t at = (std::ptrdiff_t) t * stride * bins;
                for (int c = 0; c < channels; ++c)
                {
                    const auto& u = channel[c];
                    std::copy_n (u.own->tap[0].value.data() + at, bins, x[c].data());
                    for (int k = 1; k <= u.weights.taps; ++k)
                        kernels.complexMultiplyAdd (raw (x[c].data()), raw (u.from->tap[(std::size_t) k].value.data() + at), raw (u.weights.value.data() + (std::ptrdiff_t) k * bins), bins);
                }
                sums[(std::size_t) part].add (x[0].data(), channels == 2 ? x[1].data() : nullptr, floor[0].data(), channels == 2 ? floor[1].data() : nullptr);
            }
        });
        for (int k = 1; k < parts; ++k)
            sums[0].merge (sums[(std::size_t) k]);
        return sums[0].get();
    }

    /** What undoes a delay: X = Y (1 - G z) / (1 + (m - G) z) as a series in z. */
    Weights undoDelay (double m, double g, double highCut, double lowCut, int taps, const Spectra& s)
    {
        Weights w (taps, s.bins);
        for (int i = 0; i < s.bins; ++i)
        {
            const Complex a = m - g * loopFilter (s.hz (i), highCut, lowCut);
            Complex c = -m;
            for (int k = 1; k <= taps; ++k, c *= -a)
                w.set (k, i, c);
        }
        return w;
    }

    struct Pans
    {
        double left[2], right[2]; // of the first and the second stage of the ping-pong
    };

    Pans pansFor (double width, bool rightFirst)
    {
        Pans p {};
        for (int stage = 0; stage < 2; ++stage)
        {
            const double side = (stage == 0) == rightFirst ? 1.0 : -1.0, angle = 0.25 * kPi * (side * width + 1.0);
            p.left[stage] = std::cos (angle);
            p.right[stage] = std::sin (angle);
        }
        return p;
    }

    /** The level the inverse of an echo goes by. What takes a repeat away comes back a repeat later; from a certain level on that would never
        end, first of all below the low cut, where no feedback stands against it. Of repeats as loud as the sound itself a little stays. */
    double levelToUndo (const Echo& e, bool bouncing) noexcept
    {
        constexpr double kMostGain = 0.95;
        if (! bouncing)
            return std::min (e.level, kMostGain);
        const auto p = pansFor (e.width, e.rightFirst);
        return std::min (e.level, 2.0 * kMostGain / (p.left[0] + p.right[0]));
    }

    /** What undoes a ping-pong, for one channel: to be applied to the copies of the middle signal. */
    Weights undoPingPong (double m, double g, double highCut, double lowCut, const Pans& p, bool rightChannel, int taps, const Spectra& s)
    {
        Weights w (taps, s.bins);
        const double first = 0.5 * (p.left[0] + p.right[0]), second = 0.5 * (p.left[1] + p.right[1]);
        const double own0 = rightChannel ? p.right[0] : p.left[0], own1 = rightChannel ? p.right[1] : p.left[1];
        for (int i = 0; i < s.bins; ++i)
        {
            const Complex G = g * loopFilter (s.hz (i), highCut, lowCut), b1 = m * first, b2 = m * second * G - G * G;
            Complex e1 = 1.0, e2 = 0.0; // of 1 / (1 + b1 z + b2 z^2): the terms of k - 1 and k - 2
            for (int k = 1; k <= taps; ++k)
            {
                w.set (k, i, -m * (own0 * e1 + own1 * G * e2));
                const Complex e = -b1 * e1 - b2 * e2;
                e2 = e1;
                e1 = e;
            }
        }
        return w;
    }

    /** The lag to a fraction of a sample: the slope of the phase of the cross spectrum of one pair of channels, every moment
        weighted by its inverse energy. */
    double refinedLag (const Recording& x, int a, int b, double lag)
    {
        Spectra now, past;
        now.first = past.first = 7; // 330 Hz to 9 kHz
        now.bins = past.bins = 186;
        now.analyse (x.channel[a]);
        for (int round = 0; round < 2; ++round)
        {
            past.analyse (x.channel[b], lag);
            const int bins = now.bins;
            std::vector<double> re ((std::size_t) bins, 0.0), im ((std::size_t) bins, 0.0);
            for (int t = 0; t < now.frames; ++t)
            {
                const auto *p = now.value.data() + (std::ptrdiff_t) t * bins, *q = past.value.data() + (std::ptrdiff_t) t * bins;
                float level = 1.0e-9f;
                for (int k = 0; k < bins; ++k)
                    level += std::norm (p[k]);
                level *= 0.1f / (float) bins;
                for (int k = 0; k < bins; ++k)
                {
                    const float w = 1.0f / (std::norm (p[k]) + level);
                    re[(std::size_t) k] += w * (p[k].real() * q[k].real() + p[k].imag() * q[k].imag());
                    im[(std::size_t) k] += w * (p[k].imag() * q[k].real() - p[k].real() * q[k].imag());
                }
            }
            double best = -1.0e300, shift = 0.0;
            for (double v = -3.0; v <= 3.0; v += 0.05)
            {
                const Complex step = std::polar (1.0, kTwoPi * v / (1 << now.log2Size));
                Complex turn = std::polar (1.0, kTwoPi * now.first * v / (1 << now.log2Size));
                double s = 0.0;
                for (int k = 0; k < bins; ++k, turn *= step)
                    s += re[(std::size_t) k] * turn.real() - im[(std::size_t) k] * turn.imag();
                if (s > best)
                {
                    best = s;
                    shift = v;
                }
            }
            lag += shift;
            if (std::abs (shift) < 0.06)
                break;
        }
        return lag;
    }

    double sigmoid (double x) noexcept { return 1.0 / (1.0 + std::exp (-x)); }
    double logit (double p) noexcept { return std::log (p / (1.0 - p)); }
    constexpr double kMostLevel = 1.6, kMostFeedback = 0.97;
    double lowCutOf (double x) noexcept { return std::clamp (std::exp (x), 10.0, 1500.0); }
    double highCutOf (double x) noexcept { return std::clamp (std::exp (x), 600.0, 20000.0); }

    std::vector<float> middleOf (const Recording& x)
    {
        std::vector<float> m;
        if (x.stereo)
        {
            m.resize (x.channel[0].size());
            for (std::size_t i = 0; i < m.size(); ++i)
                m[i] = 0.5f * (x.channel[0][i] + x.channel[1][i]);
        }
        return m;
    }

    /** All the settings of an echo, from a start that is roughly right (`wide`) or nearly so. */
    Echo refined (const Recording& x, const std::vector<float>& middle, Echo e, bool wide)
    {
        const int channels = x.numChannels();
        const bool bouncing = e.kind == Echo::Kind::PingPong, joint = bouncing || e.central; // (joint: one line, fed by the middle)
        const double lag[2] { 1.0e-3 * e.timeMs[0] * kRate + 1.0, 1.0e-3 * e.timeMs[1] * kRate + 1.0 };
        Stack stack[2], mid;
        for (int ch = 0; ch < channels; ++ch)
            stack[ch].make (x.channel[ch], lag[ch], joint ? 0 : kTaps);
        if (joint)
            mid.make (middle, lag[0], kTaps);
        const std::size_t shift = bouncing ? 5 : 4;
        auto cost = [&] (const std::vector<double>& p, double down, int stride) {
            Undone u[2];
            const double m = kMostLevel * sigmoid (p[0]), g = kMostFeedback * sigmoid (p[1]);
            const auto pans = bouncing ? pansFor (sigmoid (p[4]), e.rightFirst) : Pans {};
            for (int ch = 0; ch < channels; ++ch)
            {
                u[ch] = bouncing ? Undone { &stack[ch], &mid, undoPingPong (m, g, highCutOf (p[2]), lowCutOf (p[3]), pans, ch == 1, kTaps, mid.tap[0]) }
                                 : Undone { &stack[ch], joint ? &mid : &stack[ch], undoDelay (m, g, highCutOf (p[2]), lowCutOf (p[3]), kTaps, stack[ch].tap[0]) };
                u[ch].weights.delay (p[shift + (joint ? 0 : (std::size_t) ch)], stack[0].tap[0]);
            }
            return complexity (u, channels, down, stride, kThreads);
        };
        auto within = [] (double v, double most) { return std::clamp (v / most, 0.01, 0.99); };
        std::vector<double> p { logit (within (e.level, kMostLevel)), logit (within (e.feedback, kMostFeedback)), std::log (e.highCutHz), std::log (e.lowCutHz) };
        std::vector<double> large { 0.4, 0.4, 0.4, 0.8 }, small { 0.1, 0.1, 0.2, 0.5 };
        if (bouncing)
        {
            p.push_back (logit (std::clamp (e.width, 0.05, 0.95)));
            large.push_back (0.8);
            small.push_back (0.3);
        }
        for (int ch = 0; ch < (joint ? 1 : channels); ++ch) // the lag itself, in samples
        {
            p.push_back (0.0);
            large.push_back (0.3);
            small.push_back (0.1);
        }
        double least = 0.0;
        if (wide)
            p = minimise (p, large, 100, [&] (auto& q) { return cost (q, kWide, 3); });
        p = minimise (p, small, 130, [&] (auto& q) { return cost (q, kFloor, 1); }, &least);
        const Undone u[2] { { &stack[0], nullptr, {} }, { channels == 2 ? &stack[1] : nullptr, nullptr, {} } };
        e.simpler = complexity (u, channels, kFloor, 1, kThreads) - least;
        e.timeMs[0] += 1000.0 * p[shift] / kRate;
        e.timeMs[1] += 1000.0 * p[joint || channels == 1 ? shift : shift + 1] / kRate;
        e.level = kMostLevel * sigmoid (p[0]);
        e.feedback = kMostFeedback * sigmoid (p[1]);
        e.highCutHz = highCutOf (p[2]);
        e.lowCutHz = lowCutOf (p[3]);
        if (bouncing)
            e.width = sigmoid (p[4]);
        return e;
    }
} // namespace

Echo findEcho (const Recording& x, const Recording& white, Cancel cancel)
{
    const ScopedFlushDenormals quick;
    Echo best;
    if (x.length() < 4 * kSegment)
        return best;
    double perfect = 1.0;
    const auto steady = steadyLags (white, perfect, cancel);
    std::vector<Candidate> candidates;
    for (const auto& c : highest (steady, perfect, 12))
        if (c.height > 0.95 * kSteady && candidates.size() < 5 // (one that holds less often would be sent away at the end)
            && std::none_of (candidates.begin(), candidates.end(), [&] (auto& d) { return std::abs (d.lag - c.lag) < 6.0; }))
            candidates.push_back (c);
    forEach ((int) candidates.size(), kThreads, [&] (int i) {
        auto& c = candidates[(std::size_t) i];
        c.lag = refinedLag (x, c.now, c.past, c.lag);
    });
    if (candidates.empty() || cancelled (cancel))
        return best;
    const auto middle = middleOf (x);
    const int channels = x.numChannels();
    constexpr int kCoarse = 6, kStride = 3;

    // The wide search: every candidate as a delay of each side alone, then the pairs of sides, then every candidate as a ping-pong.
    struct Start
    {
        double gain = -1.0e9, m = 0.0, g = 0.0, width = 1.0;
        bool rightFirst = false;
        int candidate[2] { 0, 0 };
    };
    const int count = (int) candidates.size();
    std::vector<Stack> own[2], both;
    for (int ch = 0; ch < channels; ++ch)
        own[ch].resize ((std::size_t) count);
    for (int i = 0; i < count && ! cancelled (cancel); ++i)
        for (int ch = 0; ch < channels; ++ch)
            own[ch][(std::size_t) i].make (x.channel[ch], candidates[(std::size_t) i].lag, kCoarse);
    if (x.stereo)
    {
        both.resize ((std::size_t) count);
        for (int i = 0; i < count && ! cancelled (cancel); ++i)
            both[(std::size_t) i].make (middle, candidates[(std::size_t) i].lag, kCoarse);
    }
    if (cancelled (cancel))
        return best;
    auto plainOf = [&] (double down, int stride) {
        const Undone u[2] { { &own[0][0], nullptr, {} }, { channels == 2 ? &own[1][0] : nullptr, nullptr, {} } };
        return complexity (u, channels, down, stride, kThreads);
    };
    const double plainWide = plainOf (kWide, kStride);
    double plainSide[2] {};
    for (int ch = 0; ch < channels; ++ch)
    {
        const Undone u { &own[ch][0], nullptr, {} };
        plainSide[ch] = complexity (&u, 1, kWide, kStride, kThreads);
    }
    // (A lag that holds only now and then has to simplify more.)
    auto trust = [&] (int a, int b) { return std::min (candidates[(std::size_t) a].height, candidates[(std::size_t) b].height) / candidates[0].height; };
    std::vector<Start> sides[2];
    for (int ch = 0; ch < channels; ++ch)
    {
        for (int i = 0; i < count; ++i)
            for (const double m : { 0.06, 0.12, 0.22, 0.36, 0.56, 0.85 })
                for (const double g : { 0.0, 0.25, 0.5, 0.75 })
                    sides[ch].push_back ({ 0.0, m, g, 1.0, false, { i, i } });
        forEach ((int) sides[ch].size(), kThreads, [&] (int k) {
            auto& s = sides[ch][(std::size_t) k];
            const auto& stack = own[ch][(std::size_t) s.candidate[0]];
            const Undone u { &stack, &stack, undoDelay (s.m, s.g, 8000.0, 40.0, kCoarse, stack.tap[0]) };
            s.gain = (plainSide[ch] - complexity (&u, 1, kWide, kStride, 1)) * trust (s.candidate[0], s.candidate[0]);
        });
        std::sort (sides[ch].begin(), sides[ch].end(), [] (auto& a, auto& b) { return a.gain > b.gain; });
    }
    std::vector<Start> tries;
    if (channels == 1)
        tries.assign (sides[0].begin(), sides[0].begin() + 1);
    else
    {
        // The best settings of either side for each candidate, in every combination: left and right may have different times.
        std::vector<Start> few[2];
        for (int ch = 0; ch < 2; ++ch)
            for (const auto& s : sides[ch])
                if (std::none_of (few[ch].begin(), few[ch].end(), [&] (auto& f) { return f.candidate[0] == s.candidate[0]; }))
                    few[ch].push_back (s);
        for (const auto& a : few[0])
            for (const auto& b : few[1])
                for (const auto& s : { a, b })
                    tries.push_back ({ 0.0, s.m, s.g, 1.0, false, { a.candidate[0], b.candidate[0] } });
        const std::size_t delays = tries.size();
        for (int i = 0; i < count; ++i)
            for (const bool rightFirst : { false, true })
                for (const double width : { 0.9, 0.55 })
                    for (const double m : { 0.12, 0.22, 0.38, 0.6, 0.85, 1.15 })
                        for (const double g : { 0.2, 0.45, 0.7 })
                            tries.push_back ({ 0.0, m, g, width, rightFirst, { i, -1 } });
        forEach ((int) tries.size(), kThreads, [&] (int k) {
            auto& s = tries[(std::size_t) k];
            const auto a = (std::size_t) s.candidate[0];
            Undone u[2];
            if ((std::size_t) k < delays)
            {
                const auto b = (std::size_t) s.candidate[1];
                u[0] = { &own[0][a], &own[0][a], undoDelay (s.m, s.g, 8000.0, 40.0, kCoarse, own[0][a].tap[0]) };
                u[1] = { &own[1][b], &own[1][b], undoDelay (s.m, s.g, 8000.0, 40.0, kCoarse, own[1][b].tap[0]) };
                s.gain = (plainWide - complexity (u, 2, kWide, kStride, 1)) * trust (s.candidate[0], s.candidate[1]);
                return;
            }
            const auto pans = pansFor (s.width, s.rightFirst);
            for (int ch = 0; ch < 2; ++ch)
                u[ch] = { &own[ch][a], &both[a], undoPingPong (s.m, s.g, 8000.0, 40.0, pans, ch == 1, kCoarse, both[a].tap[0]) };
            s.gain = (plainWide - complexity (u, 2, kWide, kStride, 1)) * trust (s.candidate[0], s.candidate[0]);
        });
        // The best delay and the best ping-pong go on.
        const auto better = [] (auto& a, auto& b) { return a.gain < b.gain; };
        const Start delay = *std::max_element (tries.begin(), tries.begin() + (std::ptrdiff_t) delays, better), bounce = *std::max_element (tries.begin() + (std::ptrdiff_t) delays, tries.end(), better);
        tries = { delay, bounce };
    }
    for (auto& v : own)
        v.clear();
    both.clear();

    for (const auto& s : tries)
    {
        if (cancelled (cancel))
            return {};
        if (s.gain <= 0.0)
            continue;
        const bool bouncing = s.candidate[1] < 0;
        const Candidate a = candidates[(std::size_t) s.candidate[0]], b = bouncing ? a : candidates[(std::size_t) s.candidate[1]];
        Echo e;
        e.kind = bouncing ? Echo::Kind::PingPong : Echo::Kind::Delay;
        e.timeMs[0] = 1000.0 * (a.lag - 1.0) / kRate; // (a line of d samples is heard d + 1 later)
        e.timeMs[1] = 1000.0 * (b.lag - 1.0) / kRate;
        e.level = s.m;
        e.feedback = std::max (s.g, 0.05);
        e.highCutHz = 7000.0;
        e.lowCutHz = 60.0;
        e.width = bouncing ? s.width : 1.0;
        e.rightFirst = bouncing && s.rightFirst;
        e = refined (x, middle, e, true);
        e.steadiness = std::min (a.height, b.height);
        if (e.simpler > best.simpler + (bouncing ? 0.002 : 0.0) && ! (bouncing && e.width < 0.15)) // (one that does not bounce is a delay)
            best = e;
    }
    // Undone on the middle alone: simpler still where the echo repeats the dry sound and the room stands beside it.
    if (best.kind == Echo::Kind::Delay && x.stereo && std::abs (best.timeMs[0] - best.timeMs[1]) < 0.05 && ! cancelled (cancel))
    {
        Echo e = best;
        e.central = true;
        e.timeMs[0] = e.timeMs[1] = 0.5 * (best.timeMs[0] + best.timeMs[1]);
        if (e = refined (x, middle, e, true); e.simpler > kCentral * best.simpler)
            best = e;
    }
    // Below 70 ms the first reflection of a hard wall looks the same: only a repeat that is there without fail is taken for a delay.
    const bool near = std::min (best.timeMs[0], best.timeMs[1]) < 70.0;
    const double lasts = 3.0e-3 * std::max (best.timeMs[0], best.timeMs[1]) / -std::log10 (std::clamp (best.feedback, 1.0e-3, 0.999)); // s, for 60 dB
    if (best.simpler < (near ? 0.12 : kWorthwhile) || best.steadiness < (near ? 0.93 : kSteady) || best.feedback > kEndless || lasts > kLongest || cancelled (cancel))
        return {};
    // The arrow of time: what explains the recording as well when it runs backwards is its rhythm.
    Recording back = x;
    for (auto& c : back.channel)
        std::reverse (c.begin(), c.end());
    if (refined (back, middleOf (back), best, false).simpler > kBackwards * best.simpler)
        return {};
    return best;
}

Echo measuredEcho (const Recording& x, const Echo& start)
{
    const ScopedFlushDenormals quick;
    if (! start.found())
        return start;
    Echo e = refined (x, middleOf (x), start, false);
    e.steadiness = start.steadiness;
    return e;
}

double trueLevel (const Echo& heard, const Recording& rest, const Recording& direct)
{
    const ScopedFlushDenormals quick;
    if (! heard.found() || heard.level <= 0.0)
        return heard.level;
    Echo known = heard;
    for (double& t : known.timeMs)
        t *= std::max (heard.timeMs[0], heard.timeMs[1]) < 1700.0 ? 1.127 : 0.891;
    Recording y = rest;
    constexpr double kSoft = 1.0 / 32.0; // (the loop of the delay rounds off what is loud)
    auto add = [&] (auto& engine) {
        for (std::size_t i = 0; i < y.channel[0].size(); ++i)
        {
            double l = 0.0, r = 0.0;
            engine.process (kSoft * direct.channel[0][i], kSoft * direct.channel[direct.stereo ? 1 : 0][i], l, r);
            y.channel[0][i] += (float) (known.level / kSoft * l);
            if (y.stereo)
                y.channel[1][i] += (float) (known.level / kSoft * r);
        }
    };
    auto settle = [&] (auto& engine, auto s) {
        s.feedback = known.feedback;
        s.highCutHz = known.highCutHz;
        s.lowCutHz = known.lowCutHz;
        engine.prepare (kRate);
        engine.setSettings (s);
        engine.reset();
        add (engine);
    };
    if (known.kind == Echo::Kind::PingPong)
    {
        PingPongSettings s;
        s.input = known.rightFirst ? PingPongInput::RightFirst : PingPongInput::LeftFirst;
        s.timeS = 1.0e-3 * known.timeMs[0];
        s.width = known.width;
        PingPongEngine engine;
        settle (engine, s);
    }
    else
    {
        DelaySettings s;
        s.timeLeftS = 1.0e-3 * known.timeMs[0];
        s.timeRightS = 1.0e-3 * known.timeMs[1];
        DelayEngine engine;
        settle (engine, s);
    }
    // The estimate of the direct sound is itself a little less like it than it should be, so all of the correction is too much. Half of it, in
    // decibels, leaves 0.3 dB (typical) instead of 0.7 over 58 recordings; a quarter where the room repeats with the echo.
    const double shorter = std::clamp (known.level / std::max (measuredEcho (y, known).level, 1.0e-4), 1.0, 6.0);
    return std::min (kMostLevel, heard.level * std::pow (shorter, heard.throughRoom ? 0.25 : 0.5));
}

namespace
{
    /** `energy` and copies of it: copy k is weight[k - 1] strong and comes k times the lags of the echo later (half of it by either). */
    std::vector<double> withCopies (const std::vector<double>& energy, double first, const std::vector<double>& weight, const Echo& e, int hop)
    {
        const int n = (int) energy.size();
        std::vector<double> x (energy.size());
        for (std::size_t i = 0; i < x.size(); ++i)
            x[i] = first * energy[i];
        const bool same = std::abs (e.timeMs[0] - e.timeMs[1]) < 0.05;
        for (int c = 0; c < (same ? 1 : 2); ++c)
            for (std::size_t k = 0; k < weight.size(); ++k)
            {
                const double at = (double) (k + 1) * (1.0e-3 * e.timeMs[c] * kRate + 1.0) / hop, w = (same ? 1.0 : 0.5) * weight[k];
                const int whole = (int) at;
                const double part = at - whole;
                for (int i = whole; i < n; ++i)
                    x[(std::size_t) i] += w * ((1.0 - part) * energy[(std::size_t) (i - whole)] + (i > whole ? part * energy[(std::size_t) (i - whole - 1)] : 0.0));
            }
        return x;
    }
    constexpr int kMostCopies = 120;
    constexpr double kLeastCopy = 1.0e-8;
} // namespace

std::vector<double> energyOfRepeats (const std::vector<double>& energy, const Echo& e, double hz, int hop)
{
    if (! e.found())
        return std::vector<double> (energy.size(), 0.0);
    const double again = std::norm (e.feedback * loopFilter (hz, e.highCutHz, e.lowCutHz));
    std::vector<double> weight;
    for (double w = e.level * e.level * (e.kind == Echo::Kind::PingPong ? 0.5 : 1.0); w > kLeastCopy && (int) weight.size() < kMostCopies; w *= again)
        weight.push_back (w);
    return withCopies (energy, 0.0, weight, e, hop);
}

std::vector<double> energyThroughInverse (const std::vector<double>& energy, const Echo& e, double hz, int hop)
{
    if (! e.found())
        return energy;
    // The series of undoDelay and undoPingPong. The copies of a diffuse sound of different age are strangers to one another: their energies
    // add, but only after everything that comes at the same age has been added as it is. A middle has half the energy of its sides.
    const Complex g = e.feedback * loopFilter (hz, e.highCutHz, e.lowCutHz);
    const double m = levelToUndo (e, e.kind == Echo::Kind::PingPong);
    std::vector<double> weight;
    if (e.kind == Echo::Kind::PingPong)
    {
        const auto p = pansFor (e.width, e.rightFirst);
        const Complex b1 = 0.5 * m * (p.left[0] + p.right[0]), b2 = 0.5 * m * (p.left[1] + p.right[1]) * g - g * g;
        Complex e1 = 1.0, e2 = 0.0;
        for (int k = 0; k < kMostCopies && std::norm (e1) + std::norm (e2) > kLeastCopy; ++k)
        {
            weight.push_back (0.25 * m * m * (std::norm (p.left[0] * e1 + p.left[1] * g * e2) + std::norm (p.right[0] * e1 + p.right[1] * g * e2)));
            const Complex next = -b1 * e1 - b2 * e2;
            e2 = e1;
            e1 = next;
        }
    }
    else
        for (double w = m * m * (e.central ? 0.5 : 1.0); w > kLeastCopy && (int) weight.size() < kMostCopies; w *= std::norm (m - g))
            weight.push_back (w);
    return withCopies (energy, 1.0, weight, e, hop);
}

Recording withoutEcho (const Recording& x, const Echo& e)
{
    if (! e.found())
        return x;
    const ScopedFlushDenormals quick;
    Recording y = x;
    const bool bouncing = e.kind == Echo::Kind::PingPong && x.stereo, central = e.central && x.stereo;
    const auto pans = pansFor (e.width, e.rightFirst);
    const double level = levelToUndo (e, bouncing);
    std::vector<float> line[2];
    OnePoleTpt high[2], low[2];
    double at[2];
    for (int c = 0; c < 2; ++c)
    {
        line[c].assign ((std::size_t) x.length(), 0.0f);
        high[c].setCutoff (e.highCutHz, kRate);
        low[c].setCutoff (e.lowCutHz, kRate);
        at[c] = 1.0e-3 * e.timeMs[c] * kRate + 1.0;
    }
    auto read = [&] (int c, int n) { // third-order Hermite, like the engine
        const double p = n - at[c];
        const int i = (int) std::floor (p);
        if (i < 1 || i + 2 >= n)
            return i < 1 ? 0.0 : (double) line[c][(std::size_t) i];
        const double t = p - i, a = line[c][(std::size_t) (i - 1)], b = line[c][(std::size_t) i], d = line[c][(std::size_t) (i + 1)], f = line[c][(std::size_t) (i + 2)];
        const double c1 = 0.5 * (d - a), c2 = a - 2.5 * b + 2.0 * d - 0.5 * f, c3 = 0.5 * (f - a) + 1.5 * (b - d);
        return ((c3 * t + c2) * t + c1) * t + b;
    };
    auto filtered = [&] (int c, double v) {
        const double h = high[c].process (v);
        return h - low[c].process (h);
    };
    for (int n = 0; n < x.length(); ++n)
    {
        const auto i = (std::size_t) n;
        if (central)
        {
            const double r0 = read (0, n), l = x.channel[0][i] - level * r0, r = x.channel[1][i] - level * r0;
            y.channel[0][i] = (float) l;
            y.channel[1][i] = (float) r;
            line[0][i] = (float) (0.5 * (l + r) + e.feedback * filtered (0, r0));
        }
        else if (bouncing)
        {
            const double r0 = read (0, n), r1 = read (1, n);
            const double l = x.channel[0][i] - level * (pans.left[0] * r0 + pans.left[1] * r1), r = x.channel[1][i] - level * (pans.right[0] * r0 + pans.right[1] * r1);
            y.channel[0][i] = (float) l;
            y.channel[1][i] = (float) r;
            line[0][i] = (float) (0.5 * (l + r) + e.feedback * filtered (1, r1));
            line[1][i] = (float) (e.feedback * filtered (0, r0));
        }
        else
            for (int c = 0; c < x.numChannels(); ++c)
            {
                const double r = read (c, n), dry = x.channel[c][i] - level * r;
                y.channel[c][i] = (float) dry;
                line[c][i] = (float) (dry + e.feedback * filtered (c, r));
            }
    }
    return y;
}
} // namespace zygote::reverb::space
