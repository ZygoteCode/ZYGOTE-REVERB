#include "DSP/Character/VintageConverter.h"

#include "DSP/Core/MathUtils.h"
#include "DSP/Core/Smoothing.h"
#include "DSP/Core/VectorKernels.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace zygote::reverb
{
namespace
{
    constexpr int kCrossings = WindowedSincReader::kZeroCrossings, kRes = 256, kTableSize = kCrossings * kRes + 2;
    constexpr double kCleanRatio = 0.46; // -6 dB point of the filters; their transition ends at 0.52 of the clock
    constexpr double kAliasRatio = 0.34;
    constexpr double kHostLimit = 0.46;  // of the host rate

    double besselI0 (double x) noexcept
    {
        double sum = 1.0, term = 1.0;
        for (int k = 1; k < 60 && term > 1.0e-18 * sum; ++k)
        {
            term *= (0.5 * x / k) * (0.5 * x / k);
            sum += term;
        }
        return sum;
    }

    /** P(v) = sinc(v) under a Kaiser window (beta 6.755: -70 dB) for v = 0 .. 16, 256 points per zero crossing. */
    const std::array<double, kTableSize>& kernelTable()
    {
        static const auto table = [] {
            std::array<double, kTableSize> t {};
            constexpr double beta = 6.755;
            const double norm = 1.0 / besselI0 (beta);
            for (int i = 0; i < kCrossings * kRes; ++i)
            {
                const double v = (double) i / kRes, u = v / kCrossings;
                const double window = norm * besselI0 (beta * std::sqrt (1.0 - u * u));
                t[(std::size_t) i] = window * (i == 0 ? 1.0 : std::sin (kPi * v) / (kPi * v));
            }
            return t; // (zero from v = 16 on)
        }();
        return table;
    }
} // namespace

//==================================================================================================
void WindowedSincReader::prepare (double smallestScale, int phases)
{
    kernelTable(); // built here, not on the audio thread
    kernels = &vectorKernels();
    numPhases = phases;
    maximum = 2 * (int) std::ceil (kZeroCrossings / smallestScale) + 8;
    maximum = (maximum + 7) / 8 * 8;
    rows.assign ((std::size_t) (maximum * (numPhases + 1)), 0.0f);
    scratch.assign ((std::size_t) maximum, 0.0f);
    version.assign ((std::size_t) (numPhases + 1), 0u);
    current = 1;
    scale = 0.0;
}

void WindowedSincReader::setScale (double g, bool gliding) noexcept
{
    exact = gliding;
    if (g == scale)
        return;
    scale = g;
    half = std::min ((int) std::ceil (kZeroCrossings / g), maximum / 2);
    taps = (2 * half + 7) / 8 * 8;
    if (++current == 0u) // (4 billion changes later: every kept row is old)
    {
        std::fill (version.begin(), version.end(), 0u);
        current = 1;
    }
}

void WindowedSincReader::fill (float* row, double fraction) const noexcept
{
    const double* table = kernelTable().data();
    const double step = scale * kRes, first = (fraction - half) * step;
    constexpr double last = (double) (kCrossings * kRes);
    for (int j = 0; j < 2 * half; ++j)
    {
        const double p = std::min (std::abs (first + j * step), last);
        const int i = (int) p;
        row[j] = (float) (scale * (table[i] + (p - i) * (table[i + 1] - table[i])));
    }
    for (int j = 2 * half; j < taps; ++j)
        row[j] = 0.0f;
}

void WindowedSincReader::read (const float* l, const float* r, double fraction, float* y) noexcept
{
    if (exact)
    {
        fill (scratch.data(), fraction);
        kernels->tapPair (scratch.data(), scratch.data(), 0.0f, l, r, taps, y);
        return;
    }
    const double p = std::clamp (fraction, 0.0, 1.0) * numPhases;
    const int i = std::min ((int) p, numPhases - 1);
    const double t = p - i;
    for (int k = i; k <= i + 1; ++k)
        if (version[(std::size_t) k] != current)
        {
            fill (rows.data() + k * maximum, (double) k / numPhases);
            version[(std::size_t) k] = current;
        }
    const float* a = rows.data() + i * maximum;
    kernels->tapPair (a, a + maximum, (float) t, l, r, taps, y);
}

//==================================================================================================
double VintageConverter::cutoffRatio() const noexcept
{
    return kCleanRatio + kAliasRatio * std::clamp (settings.alias, 0.0, 1.0);
}

VintageConverter::Scales VintageConverter::scalesFor (double rateHz, double ratio) const noexcept
{
    Scales s;
    s.period = fs / rateHz;
    const double limit = 2.0 * kHostLimit;
    s.down = std::min (2.0 * ratio / s.period, limit);
    s.up = std::min (2.0 * (place == Place::Output ? ratio : kCleanRatio), limit * s.period);
    return s;
}

void VintageConverter::prepare (double sampleRate, Place where)
{
    fs = sampleRate;
    place = where;
    sampler.prepare (std::min (2.0 * kCleanRatio * kMinRate / fs, 2.0 * kHostLimit), 64);
    reconstructor.prepare (2.0 * kHostLimit * std::min (1.0, fs / kMaxRate), 128);
    size = 1;
    while (size < sampler.maxTaps() + 64)
        size *= 2;
    for (auto& r : input)
        r.assign ((std::size_t) (2 * size), 0.0f);
    aGlide = onePoleCoefficient (0.015, fs);
    mixStep = 1.0 / (0.020 * fs);
    reset();
}

void VintageConverter::updateKernels (bool gliding) noexcept
{
    scales = scalesFor (rate, cutoff);
    sampler.setScale (scales.down, gliding);
    reconstructor.setScale (scales.up, gliding);
    halfDown = WindowedSincReader::kZeroCrossings / scales.down;
    backOffset = halfDown / scales.period + WindowedSincReader::kZeroCrossings / scales.up;
    aEnvelope = std::exp (-scales.period / (0.010 * fs));
}

void VintageConverter::setSettings (const VintageSettings& s) noexcept
{
    const bool start = s.on && ! active();
    settings = s;
    settings.rateHz = std::clamp (s.rateHz, kMinRate, kMaxRate);
    settings.bits = std::clamp (s.bits, kMinBits, kMaxBits);
    if (start)
    {
        reset(); // from empty memories, then the 20 ms fade
        mix = 0.0;
    }
}

void VintageConverter::reset() noexcept
{
    for (auto& r : input)
        std::fill (r.begin(), r.end(), 0.0f);
    for (auto& v : converted)
        std::fill (std::begin (v), std::end (v), 0.0f);
    write = newest = 0;
    due = envelope = 0.0;
    rate = rateStage = settings.rateHz;
    cutoff = cutoffStage = cutoffRatio();
    updateKernels (false);
    mix = settings.on ? 1.0 : 0.0;
}

double VintageConverter::latencySamples() const noexcept
{
    if (! settings.on)
        return 0.0;
    const auto s = scalesFor (settings.rateHz, cutoffRatio());
    return WindowedSincReader::kZeroCrossings * (1.0 / s.down + s.period / s.up) + s.period;
}

double VintageConverter::gainBound() const noexcept
{
    if (! settings.on)
        return 1.0;
    // Sampling and reconstructing at rate 1/T: gain^2 <= sup sum_m |G(f + m/T)|^2 sup sum_m |R(f + m/T)|^2.
    // Rounding: half a step at most, against a peak of at least half the range. In the lowest range the converter
    // truncates and never adds anything, so a loop dies away completely.
    const double copies = settings.alias > 0.0 ? (place == Place::Output ? 2.0 : std::numbers::sqrt2) : 1.0;
    return 1.001 * copies * (1.0 + std::ldexp (1.0, 2 - settings.bits));
}

void VintageConverter::convertOne (int position) noexcept
{
    // The instant lies `due` host samples before the input sample at `position`: between the samples
    // `whole` + 1 and `whole` before it.
    const int whole = (int) due;
    const int start = (position - whole - sampler.halfLength()) & (size - 1);
    float x[2];
    sampler.read (input[0].data() + start, input[1].data() + start, due - whole, x);
    due -= scales.period;

    // Gain ranging: the smallest range 2^e (at least 2^-8) that holds the stereo peak.
    envelope = std::max (aEnvelope * envelope, (double) std::max (std::abs (x[0]), std::abs (x[1])));
    int e = -8;
    if (envelope > 0.00390625)
        std::frexp (envelope, &e); // envelope = m 2^e, 0.5 <= m < 1
    const double step = std::ldexp (1.0, std::min (e, 16) + 1 - settings.bits), inverse = 1.0 / step;
    newest = (newest + 1) & (kVirtual - 1);
    for (int ch = 0; ch < 2; ++ch)
    {
        const double steps = x[ch] * inverse;
        converted[ch][newest] = converted[ch][newest + kVirtual] = (float) (step * (e > -8 ? std::nearbyint (steps) : std::trunc (steps)));
    }
}

void VintageConverter::glide() noexcept
{
    // Two smoothers in a row: the clock starts to move without a corner, which would be heard as a tick.
    const double rateTarget = settings.rateHz, cutoffTarget = cutoffRatio();
    rateStage = rateTarget + aGlide * (rateStage - rateTarget);
    cutoffStage = cutoffTarget + aGlide * (cutoffStage - cutoffTarget);
    rate = rateStage + aGlide * (rate - rateStage);
    cutoff = cutoffStage + aGlide * (cutoff - cutoffStage);
    const bool there = std::max (std::abs (rate - rateTarget), std::abs (rateStage - rateTarget)) < 1.0e-6 * rateTarget
                       && std::max (std::abs (cutoff - cutoffTarget), std::abs (cutoffStage - cutoffTarget)) < 1.0e-7;
    if (there)
    {
        rate = rateStage = rateTarget;
        cutoff = cutoffStage = cutoffTarget;
    }
    updateKernels (! there);
}

void VintageConverter::process (double* l, double* r, int numSamples) noexcept
{
    constexpr int kBlock = 32; // (much shorter than the ring of converted samples)
    int start[kBlock];
    double fraction[kBlock];
    for (int offset = 0; offset < numSamples;)
    {
        const bool gliding = rate != settings.rateHz || cutoff != cutoffRatio();
        const int n = gliding ? 1 : std::min (kBlock, numSamples - offset);
        if (gliding)
            glide();
        double* const io[2] = { l + offset, r + offset };
        offset += n;
        const int before = write;
        for (int i = 0; i < n; ++i)
        {
            write = (write + 1) & (size - 1);
            for (int ch = 0; ch < 2; ++ch)
                input[ch][(std::size_t) write] = input[ch][(std::size_t) (write + size)] = (float) io[ch][i];
        }
        for (int i = 0; i < n; ++i)
        {
            due += 1.0;
            while (due >= halfDown)
                convertOne (before + 1 + i);
            // The point read now lies `back` clock periods behind the newest converted sample: always
            // the same delay in periods, so a gliding clock bends the time axis and never breaks it.
            const double back = backOffset - due / scales.period;
            const int whole = (int) back;
            start[i] = (newest - whole - reconstructor.halfLength()) & (kVirtual - 1);
            fraction[i] = back - whole;
        }
        for (int i = 0; i < n; ++i)
        {
            float y[2];
            reconstructor.read (converted[0] + start[i], converted[1] + start[i], fraction[i], y);
            if (settings.on ? mix < 1.0 : mix > 0.0)
                mix = settings.on ? std::min (1.0, mix + mixStep) : std::max (0.0, mix - mixStep);
            const double m = mix >= 1.0 ? 1.0 : smoothStep (mix);
            for (int ch = 0; ch < 2; ++ch)
                io[ch][i] += m * (y[ch] - io[ch][i]);
        }
    }
}

} // namespace zygote::reverb
