#pragma once

#include "DSP/Core/Denormals.h"
#include "DSP/Core/Fft.h"
#include "DSP/Core/ParallelFor.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <complex>
#include <cstdint>
#include <functional>
#include <vector>

namespace zygote::reverb::space
{
// Reading the space from a recording (v0.7, docs/SPACE.md). Offline, on a background thread; everything works at 48 kHz.
inline constexpr double kRate = 48000.0;
inline constexpr int kThreads = 4;

/** What is analysed: one or two channels of the same length at 48 kHz. */
struct Recording
{
    std::vector<float> channel[2];
    bool stereo = false; // false: both channels are the same, only the first one is looked at

    [[nodiscard]] int length() const noexcept { return (int) channel[0].size(); }
    [[nodiscard]] int numChannels() const noexcept { return stereo ? 2 : 1; }

    /** Resamples, brings the level to a common one and keeps at most `mostSeconds`, where most sounds end. */
    static Recording from (const std::vector<std::vector<float>>& channels, double sampleRate, double mostSeconds);
};

/** Where to listen in a long recording: the first of `length` steps of 20 ms in a row (their levels in dB) in which most sound dies away,
    which is where a space is heard. */
[[nodiscard]] std::size_t bestStretch (const std::vector<double>& levelDb, std::size_t length);

/** parallelFor for signals that die away: numbers too small to matter are zero, which is a hundred times faster. */
template <typename F>
void forEach (int count, int threads, F&& fn)
{
    parallelFor (count, threads, [&] (int i) {
        const ScopedFlushDenormals quick;
        fn (i);
    });
}

/** Asked between steps: true stops the analysis. */
using Cancel = const std::atomic<bool>*;
[[nodiscard]] inline bool cancelled (Cancel c) noexcept { return c != nullptr && c->load (std::memory_order_relaxed); }

/** Short-time spectra of one signal: frame t covers the samples from t hop on (Hann window). `lag` delays the signal by any
    time; only the bins first .. first + bins - 1 are kept. */
struct Spectra
{
    int log2Size = 10, hop = 512, first = 0, bins = 0, frames = 0;
    std::vector<std::complex<float>> value; // [frame][bin]

    void analyse (const std::vector<float>& x, double lag = 0.0);
    [[nodiscard]] double hz (int bin) const noexcept { return (first + bin) * kRate / (1 << log2Size); }
};

/** Moments that hold nothing of a recording, 1 each: digital silence before its beginning, behind its end, and where it was cut or muted in the
    middle of a sound. They say nothing of the room, and its answer to what came before is gone. A sound that has died away by itself is not
    cut: the silence behind it tells how short the room is. `energy` of every moment; a moment reaches `overlap` steps on. */
std::vector<char> cutsOf (const std::vector<double>& energy, int overlap);

/** Both channels divided by one slowly moving level per bin: steady partials and noise count the same, delays stay as they
    are. */
Recording whitened (const Recording& x);

/** The settings that make a sound simplest: Nelder and Mead's search from `start` with first steps `step`. */
std::vector<double> minimise (const std::vector<double>& start, const std::vector<double>& step, int evaluations,
                              const std::function<double (const std::vector<double>&)>& f, double* least = nullptr);

/** Sum of ln x over positive numbers between 1e-15 and 1e15, sixteen at a time under one logarithm. */
class LogSum
{
public:
    void add (const float* x, int n) noexcept
    {
        int i = 0;
        for (; i + 16 <= n; i += 16)
        {
            double a = x[i], b = x[i + 1], c = x[i + 2], d = x[i + 3];
            for (int j = 4; j < 16; j += 4)
            {
                a *= x[i + j];
                b *= x[i + j + 1];
                c *= x[i + j + 2];
                d *= x[i + j + 3];
            }
            total += std::log ((a * b) * (c * d));
        }
        for (; i < n; ++i)
            total += std::log ((double) x[i]);
    }
    [[nodiscard]] double get() const noexcept { return total; }

private:
    double total = 0.0;
};

/** How complicated a sound is, spectrum by spectrum: the mean of the logarithm of its local energy (docs/SPACE.md section 2). For a source
    whose level and colour change from moment to moment this is, but for a constant, minus its log-likelihood, so what makes it least is the most
    likely explanation. Local: averaged over `reach` bins either way, wide enough to see through the teeth of a comb. With two channels it is
    the determinant of their local covariance: it also falls when the channels turn out to be the same sound. */
class Complexity
{
public:
    Complexity (int numBins, int binsEitherWay) : bins (numBins), reach (binsEitherWay), sum ((std::size_t) (4 * (numBins + 1))), row ((std::size_t) numBins) {}
    /** One frame of one or two channels (right: nullptr for one); floors: energies that count as silence. */
    void add (const std::complex<float>* left, const std::complex<float>* right, const float* floorLeft, const float* floorRight) noexcept;
    [[nodiscard]] double get() const noexcept { return total / std::max (count, 1); }
    void merge (const Complexity& o) noexcept
    {
        total += o.total;
        count += o.count;
    }

private:
    int bins, reach, count = 0;
    std::vector<double> sum; // running sums of |L|^2, |R|^2 and L R*
    std::vector<float> row;
    double total = 0.0;
};
} // namespace zygote::reverb::space
