#include "DSP/Reverb/Weave/WeaveMotion.h"

#include <algorithm>

namespace zygote::reverb::weave
{
namespace
{
    constexpr int kPhases = 256;
    constexpr double kGlideS = 0.120, kRateGlideS = 0.060;
    constexpr double kDepth = 0.56;          // of the ring's delay depth, for five stages (measured: a held tone gets as wide)
    constexpr double kMostTurn = 0.25 * kPi;
    constexpr double kTurnRate[2] = { 1.00, 0.77 };
    constexpr float kHalf = 0.70710678118654752f;
} // namespace

void Motion::prepare (double sampleRate)
{
    fs = sampleRate;
    const int scale = Layout::forRate (sampleRate).unit / 256;
    leadSamples = 210 * scale; // (3, 5 and 7 stages of whole samples: without depth nothing is interpolated)
    int size = 1;
    while (size < 2 * leadSamples / 3 + 4 * kTaps + kStep)
        size *= 2;
    mask = size - 1;
    for (auto& s : stage)
        for (auto& l : s.line)
            l.assign ((std::size_t) size, 0.0f);
    table.resize ((std::size_t) (kPhases + 1) * kTaps);
    for (int p = 0; p <= kPhases; ++p)
    {
        const double f = (double) p / kPhases;
        double row[kTaps], sum = 0.0;
        for (int k = 0; k < kTaps; ++k)
        {
            const double t = k - (kTaps / 2 - 1) - f, w = std::cos (kPi * t / (kTaps + 1.0));
            row[k] = (std::abs (t) < 1.0e-12 ? 1.0 : std::sin (kPi * t) / (kPi * t)) * w * w;
            sum += row[k];
        }
        for (int k = 0; k < kTaps; ++k)
            table[(std::size_t) (p * kTaps + k)] = (float) (row[k] / sum);
    }
    Random r (0x7EA7u);
    for (std::size_t k = 0; k < lfo.size(); ++k)
    {
        lfo[k].prepare (fs / kStep);
        lfo[k].setShape (LfoShape::SmoothRandom);
        spread[k] = 0.8 + 0.4 * r.nextUniform();
    }
    depth.setTimeConstant (kGlideS, fs / kStep);
    turn.setTimeConstant (kGlideS, fs / kStep);
    delayRate.setTimeConstant (kRateGlideS, fs / kStep);
    turnRate.setTimeConstant (kRateGlideS, fs / kStep);
}

void Motion::reset (std::uint64_t seed) noexcept
{
    // The same course after every reset: a render repeats itself to the last bit.
    Random r (seed ^ 0x57454156u);
    stagesNow = stages;
    aim();
    depth.snapToTarget();
    turn.snapToTarget();
    delayRate.snapToTarget();
    turnRate.snapToTarget();
    write = 0;
    for (std::size_t k = 0; k < stage.size(); ++k)
    {
        for (auto& l : stage[k].line)
            std::fill (l.begin(), l.end(), 0.0f);
        lfo[k].setRate (delayRate.value() * spread[k]);
        const std::uint64_t low = r.nextUInt(), high = r.nextUInt();
        lfo[k].setSeed (low | (high << 32));
        lfo[k].reset (r.nextUniform());
        stage[k].from = stage[k].to = depth.value() * lfo[k].value();
    }
    for (int k = 0; k < 2; ++k)
    {
        phase[k] = kTwoPi * r.nextUniform();
        angle[k][0] = angle[k][1] = kMostTurn * turn.value() * std::sin (phase[k]);
    }
    chainOn = depth.value() > 0.0;
    turnOn = turn.value() > 0.0;
}

void Motion::setStages (int n) noexcept { stages = std::clamp (n, 1, kMaxStages) | 1; }

void Motion::aim() noexcept
{
    // As many stages, as many random steps: the width of a tone grows with the root of their number. Their delays share the lead: the
    // more there are, the less each may move, or it would read what has not been written yet.
    const double most = (double) leadSamples / stagesNow - kTaps / 2 - 1.0;
    depth.setTarget (std::clamp (kDepth * asked * std::sqrt (5.0 / stagesNow), 0.0, most));
}

void Motion::setDelays (double depthSamples, double rateHz, bool now) noexcept
{
    asked = depthSamples;
    if (now)
        stagesNow = stages;
    aim();
    delayRate.setTarget (rateHz);
    if (now)
    {
        depth.snapToTarget();
        delayRate.snapToTarget();
    }
}

void Motion::setTurn (double depth01, double rateHz, bool now) noexcept
{
    turnRate.setTarget (std::clamp (rateHz, 0.01, 10.0));
    turn.setTarget (clamp01 (depth01));
    if (now)
    {
        turn.snapToTarget();
        turnRate.snapToTarget();
    }
}

bool Motion::step() noexcept
{
    const bool was = chainOn;
    if (! was && stagesNow != stages) // (their number changes only at rest, or while no delay is heard)
    {
        stagesNow = stages;
        aim();
    }
    const double d = depth.next(), t = kMostTurn * turn.next(), rate = delayRate.next(), pace = turnRate.next();
    chainOn = d > 0.0 || depth.isSmoothing();
    turnOn = t > 0.0 || turn.isSmoothing();
    for (std::size_t k = 0; k < stage.size(); ++k)
    {
        if (! held)
        {
            lfo[k].setRate (rate * spread[k]);
            (void) lfo[k].next();
        }
        stage[k].from = stage[k].to;
        stage[k].to = d * lfo[k].value();
    }
    for (int k = 0; k < 2; ++k)
    {
        if (! held)
            phase[k] = std::fmod (phase[k] + kTwoPi * pace * kTurnRate[k] * kStep / fs, kTwoPi);
        angle[k][0] = angle[k][1];
        angle[k][1] = t * std::sin (phase[k]);
    }
    return chainOn && ! was;
}

float Motion::read (const std::vector<float>& line, int at, double delay) const noexcept
{
    // The signal `delay` samples before index `at`, between taps 7 and 8 of 16.
    const double back = std::floor (delay), row = (1.0 - (delay - back)) * kPhases;
    const int first = at - (int) back - kTaps / 2, p = std::min ((int) row, kPhases - 1);
    const float t = (float) (row - p);
    const float *a = table.data() + (std::ptrdiff_t) p * kTaps, *b = a + kTaps;
    float sum[4] {};
    for (int k = 0; k < kTaps; k += 4)
        for (int j = 0; j < 4; ++j)
            sum[j] += (a[k + j] + t * (b[k + j] - a[k + j])) * line[(std::size_t) ((first + k + j) & mask)];
    return (sum[0] + sum[1]) + (sum[2] + sum[3]);
}

void Motion::run (Complex* x, int place, int n, bool still) noexcept
{
    const double mean = (double) leadSamples / stagesNow;
    for (int s = 0; s < stagesNow; ++s)
    {
        auto& now = stage[(std::size_t) s];
        for (int i = 0; i < n; ++i)
        {
            const float a = kHalf * (x[i].real() - x[i].imag()), b = kHalf * (x[i].real() + x[i].imag());
            const int at = (write + i) & mask;
            now.line[0][(std::size_t) at] = a;
            now.line[1][(std::size_t) at] = b;
        }
        for (int i = 0; i < n; ++i)
        {
            const double d = still ? now.from : now.from + (now.to - now.from) * (place + i + 1) / kStep;
            x[i] = { read (now.line[0], write + i, mean - d), read (now.line[1], write + i, mean + d) };
        }
    }
    write = (write + n) & mask;
    // The turns of the stages taken back: an odd number of times 45 degrees.
    const double back = -0.25 * kPi * stagesNow;
    const auto c = (float) std::cos (back), v = (float) std::sin (back);
    for (int i = 0; i < n; ++i)
        x[i] = { c * x[i].real() - v * x[i].imag(), v * x[i].real() + c * x[i].imag() };
}

void Motion::fill (Complex* x, int n) noexcept { run (x, 0, n, true); }

void Motion::process (Complex* x, int place, int n) noexcept
{
    auto rotate = [&] (const double (&ends)[2]) {
        const double c0 = std::cos (ends[0]), s0 = std::sin (ends[0]), dc = std::cos (ends[1]) - c0, ds = std::sin (ends[1]) - s0;
        for (int i = 0; i < n; ++i)
        {
            const double t = (double) (place + i + 1) / kStep;
            double c = c0 + t * dc, s = s0 + t * ds;
            const double unit = 1.5 - 0.5 * (c * c + s * s); // back on the circle
            c *= unit;
            s *= unit;
            x[i] = { (float) (c * x[i].real() - s * x[i].imag()), (float) (s * x[i].real() + c * x[i].imag()) };
        }
    };
    if (turnOn)
        rotate (angle[0]);
    if (chainOn)
        run (x, place, n, false);
    if (turnOn)
        rotate (angle[1]);
}

} // namespace zygote::reverb::weave
