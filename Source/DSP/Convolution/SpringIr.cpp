#include "DSP/Convolution/SpringIr.h"

#include "DSP/Convolution/ConvolutionKernel.h"
#include "DSP/Core/Fft.h"
#include "DSP/Core/MathUtils.h"
#include "DSP/Core/Random.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <vector>

namespace zygote::reverb
{
namespace
{
    constexpr double kTop = 0.52991; // x_t, where g is largest

    double g (double x) noexcept { return x * (1.0 - x * x) / std::sqrt (1.0 + x * x); }
    double slope (double x) noexcept
    {
        const double y = x * x;
        return (1.0 - 3.0 * y - 2.0 * y * y) / ((1.0 + y) * std::sqrt (1.0 + y));
    }

    /** Smooth random function of the bin index: unit variance, independent about every `step` bins. */
    class SmoothNoise
    {
    public:
        SmoothNoise (double step, int bins, Random& rng) : spacing (step), values ((std::size_t) (bins / step) + 4)
        {
            for (auto& v : values)
                v = rng.nextGaussian();
        }
        [[nodiscard]] double at (int bin) const noexcept
        {
            const double p = bin / spacing;
            const auto i = (std::size_t) p;
            const double f = p - (double) i, w = 0.5 - 0.5 * std::cos (kPi * f);
            return (values[i] + w * (values[i + 1] - values[i])) * 1.15; // (interpolation lowers the variance)
        }

    private:
        double spacing;
        std::vector<double> values;
    };
} // namespace

IrData generateSpringIr (const SpringSettings& s, double fs)
{
    using C = std::complex<double>;
    const double decay = std::clamp (s.decayS, 0.2, 8.0);
    const double lengthS = std::min (10.0, 1.4 * decay + 0.3);
    const int length = std::min ((int) std::ceil (lengthS * fs), ConvolutionPlan::maxIrSamples (fs));
    int order = 10;
    while ((1 << order) < length + (int) (0.5 * fs) && order < 21)
        ++order;
    const int n = 1 << order, bins = n / 2 + 1;
    RealFft<double> fft;
    fft.prepare (order);

    // Springs of a tank differ a little so that their echoes never coincide; the two pick-ups
    // combine them with different signs.
    static constexpr double kEcho[3] = { 1.0, 1.107, 0.913 }, kPitch[3] = { 1.0, 0.955, 1.06 };
    static constexpr double kMix[2][3] = { { 1.0, 0.72, -0.55 }, { -0.55, 0.78, 1.0 } };
    const int springs = std::clamp (s.springs, 1, 3);
    const double wash = clamp01 (s.wash);
    const double hz = fs / n;

    std::vector<C> spectrum[2];
    for (auto& x : spectrum)
        x.assign ((std::size_t) bins, C {});
    for (int j = 0; j < springs; ++j)
    {
        const double top = std::clamp (s.transitionHz * kPitch[j], 500.0, 0.45 * fs);
        const double echo = std::clamp (s.echoMs, 5.0, 200.0) * 1.0e-3 * kEcho[j];
        // Phase of one crossing: theta = (T / 2) (w_t / g(x_t)) x(w).
        const double phase = 0.5 * echo * kTwoPi * top / g (kTop);
        Random rng (0x5B21u + (unsigned) j * 977u);
        const SmoothNoise common (90.0 / hz, bins, rng), left (90.0 / hz, bins, rng), right (90.0 / hz, bins, rng);
        double x = 0.0;
        for (int k = 1; k < bins && k * hz < 0.9995 * top; ++k)
        {
            const double f = k * hz, wanted = g (kTop) * f / top;
            for (int i = 0; i < 6; ++i) // Newton, from the solution of the bin below
                x = std::clamp (x + (wanted - g (x)) / std::max (slope (x), 1.0e-3), 0.0, kTop);
            const double ratio = f / top;
            const double delay = 0.5 * echo / std::max (slope (x), 1.0e-4);
            const double t60 = decay * (1.0 - 0.35 * ratio * ratio);
            const double loss = std::pow (10.0, -3.0 * delay / t60);
            // Pick-ups: second-order high-pass at 90 Hz; the response closes smoothly at the transition.
            const C sp (0.0, f / 90.0);
            const C highPass = sp * sp / (sp * sp + 1.41421356 * sp + 1.0);
            const double close = 1.0 - std::pow (ratio, 8.0);
            for (int c = 0; c < 2; ++c)
            {
                const double delta = 0.5 * wash * (0.8 * common.at (k) + 0.6 * (c == 0 ? left : right).at (k));
                const C q = std::polar (loss, -(phase * x + delta));
                const double mix = springs == 1 ? 1.0 : kMix[c][j];
                spectrum[c][(std::size_t) k] += mix * close * highPass * q / (1.0 + 0.985 * q * q);
            }
        }
    }

    IrData ir;
    ir.sampleRate = fs;
    ir.channels.resize (2);
    std::vector<double> y ((std::size_t) n);
    double loudest = 0.0;
    for (int c = 0; c < 2; ++c)
    {
        fft.inverse (spectrum[c].data(), y.data());
        auto& h = ir.channels[(std::size_t) c];
        h.resize ((std::size_t) length);
        const int fade = std::min (length, (int) (0.05 * fs));
        double energy = 0.0;
        for (int i = 0; i < length; ++i)
        {
            const int left = length - 1 - i;
            const double w = left < fade ? 0.5 - 0.5 * std::cos (kPi * (left + 0.5) / fade) : 1.0;
            h[(std::size_t) i] = (float) (w * y[(std::size_t) i]);
            energy += (double) h[(std::size_t) i] * h[(std::size_t) i];
        }
        loudest = std::max (loudest, energy);
    }
    if (loudest > 0.0)
        for (auto& h : ir.channels)
            for (auto& v : h)
                v = (float) (v / std::sqrt (loudest));
    return ir;
}

} // namespace zygote::reverb
