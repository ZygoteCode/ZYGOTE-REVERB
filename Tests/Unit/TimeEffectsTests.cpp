// Delay, ping-pong, chorus and flanger engines (docs/MODULATION.md).
#include "DSP/Core/MathUtils.h"
#include "DSP/Core/Random.h"
#include "DSP/Delay/DelayEngine.h"
#include "DSP/Delay/PingPongEngine.h"
#include "DSP/Filters/Biquad.h"
#include "DSP/Modulation/ChorusEngine.h"
#include "DSP/Modulation/FlangerEngine.h"
#include "Support/AllocationCounter.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <vector>

using namespace zygote::reverb;
using Catch::Matchers::WithinAbs;

namespace
{
constexpr double kFs = 48000.0;

template <typename Engine>
std::vector<double> impulseLeft (Engine& e, int n, std::vector<double>* right = nullptr)
{
    std::vector<double> l ((std::size_t) n);
    if (right)
        right->assign ((std::size_t) n, 0.0);
    for (int i = 0; i < n; ++i)
    {
        double a = 0.0, b = 0.0;
        e.process (i == 0 ? 1.0 : 0.0, i == 0 ? 1.0 : 0.0, a, b);
        l[(std::size_t) i] = a;
        if (right)
            (*right)[(std::size_t) i] = b;
    }
    return l;
}

double energy (const std::vector<double>& x, int from, int to)
{
    double e = 0.0;
    for (int i = std::max (0, from); i < std::min ((int) x.size(), to); ++i)
        e += x[(std::size_t) i] * x[(std::size_t) i];
    return e;
}
} // namespace

//==================================================================================================
TEST_CASE ("Delay: repeats arrive at the set time and decay by the feedback per repeat", "[delay]")
{
    DelayEngine d;
    d.prepare (kFs);
    DelaySettings s;
    s.timeLeftS = s.timeRightS = 0.100;
    s.feedback = 0.5;
    s.lowCutHz = 10.0;
    s.highCutHz = 0.45 * kFs;
    d.setSettings (s);
    d.reset();
    const auto y = impulseLeft (d, (int) (0.5 * kFs));
    const int t = (int) (0.100 * kFs);
    for (int i = 0; i < t - 3; ++i)
        REQUIRE (std::abs (y[(std::size_t) i]) < 1.0e-9);
    const double e1 = energy (y, t - 4, t + 60), e2 = energy (y, 2 * t - 4, 2 * t + 60), e3 = energy (y, 3 * t - 4, 3 * t + 60);
    REQUIRE (e1 > 0.9);
    // From the second repeat on, every repeat crossed the same feedback path once more.
    REQUIRE_THAT (e3 / e2, WithinAbs (0.25, 0.03));
}

TEST_CASE ("Delay: time changes crossfade without clicks and freeze sustains", "[delay]")
{
    DelayEngine d;
    d.prepare (kFs);
    DelaySettings s;
    s.feedback = 0.6;
    s.timeLeftS = s.timeRightS = 0.200;
    d.setSettings (s);
    d.reset();
    double prev = 0.0, worst = 0.0;
    for (int n = 0; n < (int) (3 * kFs); ++n)
    {
        if (n == (int) kFs)
        {
            s.timeLeftS = s.timeRightS = 0.317;
            d.setSettings (s);
        }
        const double x = 0.5 * std::sin (kTwoPi * 330.0 * n / kFs);
        double l = 0.0, r = 0.0;
        d.process (x, x, l, r);
        if (n > (int) (0.5 * kFs))
            worst = std::max (worst, std::abs (l - prev));
        prev = l;
    }
    // A 330 Hz sine of amplitude <= 2.5 (repeats add up) moves at most 2.5 * 2 pi 330 / 48000 = 0.11 per sample.
    REQUIRE (worst < 0.12);

    s.freeze = true;
    d.setSettings (s);
    double l = 0.0, r = 0.0;
    for (int n = 0; n < (int) (0.2 * kFs); ++n)
        d.process (0.0, 0.0, l, r);
    auto rms = [&] (double seconds, double input) {
        double e = 0.0;
        for (int n = 0; n < (int) (seconds * kFs); ++n)
        {
            d.process (input, input, l, r);
            e += l * l;
        }
        return std::sqrt (e / (seconds * kFs));
    };
    const double a = rms (1.0, 0.8);   // input is muted while frozen
    for (int k = 0; k < 8; ++k)
        (void) rms (1.0, 0.8);
    const double b = rms (1.0, 0.8);
    REQUIRE (a > 0.01);
    REQUIRE (b <= a * 1.01);
    REQUIRE (b >= a * 0.95);
}

TEST_CASE ("Delay: every time-change mode moves the read head as documented", "[delay][timechange]")
{
    // A ramp as input: the output is n - delay(n), so the delay can be read off the output (the
    // loop reads before it writes: one sample more than the read position).
    DelayEngine d;
    d.prepare (kFs);
    DelaySettings s;
    s.feedback = 0.0;
    s.timeLeftS = s.timeRightS = 0.250;
    auto trajectory = [&] (TimeChange mode, double from, double to, bool dragged) {
        s.timeChange = mode;
        s.timeLeftS = s.timeRightS = from;
        d.setSettings (s);
        d.reset();
        const int start = (int) kFs, total = (int) (3.5 * kFs), drag = dragged ? (int) (0.3 * kFs) : 1;
        std::vector<double> delay;
        for (int n = 0; n < total; ++n)
        {
            if (n % 64 == 0 && n >= start)
            {
                s.timeLeftS = s.timeRightS = from + (to - from) * std::min (1.0, (double) (n - start + 64) / drag);
                d.setSettings (s);
            }
            double l = 0.0, r = 0.0;
            d.process (n, n, l, r);
            if (n >= start)
                delay.push_back (n - 1 - l);
        }
        return delay;
    };
    const double a = 0.250 * kFs, b = 0.400 * kFs;
    SECTION ("Tape: bounded pitch bend, no overshoot, exact landing")
    {
        for (bool up : { true, false })
        {
            const auto t = trajectory (TimeChange::Tape, up ? 0.250 : 0.400, up ? 0.400 : 0.250, false);
            double fastest = -9.0, slowest = 9.0;
            for (std::size_t i = 1; i < t.size(); ++i)
            {
                const double ratio = 1.0 - (t[i] - t[i - 1]); // playback speed
                fastest = std::max (fastest, ratio);
                slowest = std::min (slowest, ratio);
                REQUIRE (t[i] < b + 1.0);
                REQUIRE (t[i] > a - 1.0);
            }
            REQUIRE (fastest < 2.02);
            REQUIRE (slowest > 0.48);
            REQUIRE ((up ? slowest < 0.60 : fastest > 1.4)); // and it does bend
            REQUIRE_THAT (t.back(), WithinAbs (up ? b : a, 0.01));
        }
    }
    SECTION ("Jump: at the new time after 3 ms")
    {
        const auto t = trajectory (TimeChange::Jump, 0.250, 0.400, false);
        REQUIRE_THAT (t[(std::size_t) (0.0045 * kFs)], WithinAbs (b, 0.1));
    }
    SECTION ("Hold: nothing moves while the control does, then one clean change")
    {
        const auto t = trajectory (TimeChange::Hold, 0.250, 0.400, true);
        for (std::size_t i = 0; i < (std::size_t) (0.45 * kFs); ++i) // 0.30 s of movement + 0.15 s of rest
            REQUIRE_THAT (t[i], WithinAbs (a, 0.1));
        REQUIRE_THAT (t[(std::size_t) (0.75 * kFs)], WithinAbs (b, 0.1)); // at most one repeat later
    }
}

TEST_CASE ("Reverse delay plays each chunk backwards at the same level", "[delay][reverse]")
{
    ReverseChunks r;
    r.prepare (kFs, 2.0);
    const int L = 12000;
    r.setLength (L);
    r.reset();
    Random rng (31u);
    std::vector<double> x (10 * (std::size_t) L), y (x.size());
    for (auto& v : x)
        v = rng.nextBipolar();
    for (std::size_t i = 0; i < x.size(); ++i)
        y[i] = r.process (x[i]);
    const int fade = 1440; // 30 ms
    for (int chunk = 1; chunk < 9; ++chunk)
        for (int m = fade + 1; m < L; m += 7)
            REQUIRE_THAT (y[(std::size_t) ((chunk + 1) * L + m)], WithinAbs (x[(std::size_t) ((chunk + 1) * L - 1 - m)], 1.0e-6));
    REQUIRE_THAT (energy (y, 2 * L, 9 * L) / energy (x, L, 8 * L), WithinAbs (1.0, 0.03));

    // A new length starts with a new chunk; whatever happens, the output has no steps.
    r.reset();
    double previous = 0.0, worst = 0.0;
    for (int i = 0; i < 200000; ++i)
    {
        if (i % 9000 == 0)
            r.setLength (400 + rng.nextInt (30000));
        const double v = r.process (std::sin (kTwoPi * 200.0 * i / kFs));
        worst = std::max (worst, std::abs (v - previous));
        previous = v;
    }
    REQUIRE (worst < 0.12); // two crossfading sines with their gains: at most about 3 x 0.026 plus the fades

    // In the engine: the repeats of a decaying click grow instead, toggling is click-free, nothing allocates.
    DelayEngine d;
    d.prepare (kFs);
    DelaySettings s;
    s.timeLeftS = s.timeRightS = 0.5;
    s.feedback = 0.0;
    s.reverse = true;
    d.setSettings (s);
    d.reset();
    zygote::test::ScopedAllocationCounter counter;
    double early = 0.0, late = 0.0;
    for (int i = 0; i < (int) (1.0 * kFs); ++i)
    {
        const double in = i < 24000 ? std::exp (-i / 4000.0) * std::sin (kTwoPi * 440.0 * i / kFs) : 0.0;
        double l = 0.0, rr = 0.0;
        d.process (in, in, l, rr);
        if (i >= 24000)
            (i < 36000 ? early : late) += l * l;
    }
    REQUIRE (late > 20.0 * early);
    s.reverse = false;
    d.setSettings (s);
    double l = 0.0, rr = 0.0;
    for (int i = 0; i < 48000; ++i)
        d.process (0.0, 0.0, l, rr);
    REQUIRE (counter.allocations() == 0);
    REQUIRE (l == 0.0);
}

TEST_CASE ("v0.5 delay: Repeat Pitch transposes every repeat again, in time and passive", "[delay][pitch]")
{
    // A 500 Hz burst of 40 ms, repeats every 400 ms: an octave up at every pass.
    auto render = [] (double semitones, bool reverse, double feedback, double seconds, auto&& input) {
        DelayEngine d;
        d.prepare (kFs);
        DelaySettings s;
        s.timeLeftS = s.timeRightS = 0.400;
        s.feedback = feedback;
        s.lowCutHz = 10.0;
        s.highCutHz = 0.45 * kFs;
        s.pitchSemitones = semitones;
        s.reverse = reverse;
        d.setSettings (s);
        d.reset();
        std::vector<double> y ((std::size_t) (seconds * kFs));
        for (std::size_t i = 0; i < y.size(); ++i)
        {
            const double x = input ((int) i);
            double r = 0.0;
            d.process (x, x, y[i], r);
        }
        return y;
    };
    const int burst = (int) (0.040 * kFs);
    auto tone = [burst] (int i) {
        const double w = i < burst ? std::sin (kPi * i / burst) : 0.0;
        return w * w * std::sin (kTwoPi * 500.0 * i / kFs);
    };
    // Level of one frequency in a repeat (Hann-weighted DFT over 200 ms around it), and the centre of its energy.
    auto level = [] (const std::vector<double>& y, double at, double hz) {
        const int n = (int) (0.2 * kFs), from = (int) (at * kFs) - n / 2;
        double re = 0.0, im = 0.0;
        for (int i = 0; i < n; ++i)
        {
            const double w = 0.5 - 0.5 * std::cos (kTwoPi * i / n), v = w * y[(std::size_t) (from + i)];
            re += v * std::cos (kTwoPi * hz * i / kFs);
            im += v * std::sin (kTwoPi * hz * i / kFs);
        }
        return std::sqrt (re * re + im * im);
    };
    auto centre = [] (const std::vector<double>& y, double at) {
        double e = 0.0, t = 0.0;
        for (int i = (int) ((at - 0.15) * kFs); i < (int) ((at + 0.15) * kFs); ++i)
        {
            const double p = y[(std::size_t) i] * y[(std::size_t) i];
            e += p;
            t += p * i / kFs;
        }
        return t / std::max (e, 1.0e-30);
    };
    const auto up = render (12.0, false, 0.7, 2.0, tone);
    const double first = 0.420, second = 0.820; // the middle of the burst, 400 and 800 ms later
    CHECK (level (up, first, 1000.0) > 20.0 * level (up, first, 500.0));
    CHECK (level (up, second, 2000.0) > 20.0 * level (up, second, 1000.0));
    INFO ("repeats centred at " << centre (up, first) << " and " << centre (up, second) << " s");
    CHECK (std::abs (centre (up, first) - first) < 0.020); // in time (the shifter's own delay is taken off)
    CHECK (std::abs (centre (up, second) - second) < 0.030);
    const auto down = render (-7.0, false, 0.7, 2.0, tone);
    CHECK (level (down, first, 500.0 * std::exp2 (-7.0 / 12.0)) > 10.0 * level (down, first, 500.0));
    // Reverse: what is played backwards is transposed as well.
    const auto back = render (12.0, true, 0.0, 2.0, tone);
    double upBack = 0.0, plainBack = 0.0;
    for (double at = 0.2; at < 1.4; at += 0.05)
    {
        upBack = std::max (upBack, level (back, at, 1000.0));
        plainBack = std::max (plainBack, level (back, at, 500.0));
    }
    CHECK (upBack > 10.0 * plainBack);
    // Off it is the plain delay, sample for sample; the loop stays bounded at full feedback with any interval.
    REQUIRE (render (0.0, false, 0.7, 1.0, tone) == render (-0.0, false, 0.7, 1.0, tone));
    for (double semitones : { -24.0, -5.0, 1.0, 12.0, 24.0 })
    {
        Random rng (5);
        const auto y = render (semitones, false, 0.98, 12.0, [&rng] (int i) { return i < (int) (2.0 * kFs) ? 0.5 * rng.nextBipolar() : 0.0; });
        const double early = energy (y, (int) (2.0 * kFs), (int) (3.0 * kFs)), late = energy (y, (int) (11.0 * kFs), (int) (12.0 * kFs));
        INFO (semitones << " st: energy " << early << " -> " << late);
        CHECK (late < early);
    }
}

TEST_CASE ("v0.5 delay: Repeat Pitch switches and moves without clicks, holds its pitch when frozen, allocates nothing", "[delay][pitch]")
{
    DelayEngine d;
    d.prepare (kFs);
    DelaySettings s;
    s.timeLeftS = s.timeRightS = 0.200;
    s.feedback = 0.5;
    s.highCutHz = 0.45 * kFs;
    d.setSettings (s);
    d.reset();
    double previous[2] {}, largest = 0.0;
    int i = 0;
    auto run = [&] (int n, double gain) {
        double power = 0.0;
        for (int k = 0; k < n; ++k, ++i)
        {
            const double x = gain * std::sin (kTwoPi * 200.0 * i / kFs);
            double l = 0.0, r = 0.0;
            d.process (x, x, l, r);
            largest = std::max (largest, std::abs (l - 2.0 * previous[0] + previous[1])); // second difference: corners stand out
            previous[1] = previous[0];
            previous[0] = l;
            power += l * l;
        }
        return power / n;
    };
    (void) run ((int) kFs, 0.25);
    const double steady = largest;
    zygote::test::ScopedAllocationCounter counter;
    for (double semitones : { 7.0, 12.0, -12.0, 0.0, 3.0, 0.0 })
    {
        s.pitchSemitones = semitones;
        d.setSettings (s);
        (void) run ((int) (0.5 * kFs), 0.25);
    }
    const double moved = largest;
    // Frozen, the loop is not transposed: its level holds.
    s.pitchSemitones = 12.0;
    d.setSettings (s);
    (void) run ((int) kFs, 0.25);
    s.freeze = true;
    d.setSettings (s);
    (void) run ((int) (0.5 * kFs), 0.0);
    const double held = run ((int) kFs, 0.0);
    (void) run ((int) (5.0 * kFs), 0.0);
    const double later = run ((int) kFs, 0.0);
    REQUIRE (counter.allocations() == 0);
    INFO ("largest second difference " << moved << ", without changes " << steady);
    CHECK (moved < 12.0 * steady); // 200 Hz -> 400 Hz alone is a factor of 4
    CHECK_THAT (10.0 * std::log10 (later / held), WithinAbs (0.0, 0.5));
}

TEST_CASE ("Delay: ducking lowers the repeats while the input is loud", "[delay]")
{
    DelayEngine d;
    d.prepare (kFs);
    DelaySettings s;
    s.timeLeftS = s.timeRightS = 0.050;
    s.feedback = 0.0;
    s.duckRangeDb = 12.0;
    s.duckThresholdDb = -30.0;
    d.setSettings (s);
    d.reset();
    auto outRms = [&] (double amp) {
        double e = 0.0, l = 0.0, r = 0.0;
        for (int n = 0; n < (int) kFs; ++n)
        {
            const double x = amp * std::sin (kTwoPi * 440.0 * n / kFs);
            d.process (x, x, l, r);
            if (n > (int) (0.5 * kFs))
                e += l * l;
        }
        return std::sqrt (e / (0.5 * kFs));
    };
    const double quiet = outRms (0.01) / 0.01;  // -40 dBFS: below threshold, no ducking
    const double loud = outRms (0.5) / 0.5;     // -6 dBFS: 24 dB over, full 12 dB range
    REQUIRE_THAT (20.0 * std::log10 (loud / quiet), WithinAbs (-12.0, 0.5));
}

TEST_CASE ("Delay and ping-pong stay bounded under random settings", "[delay][stability]")
{
    DelayEngine d;
    PingPongEngine p;
    d.prepare (kFs);
    p.prepare (kFs);
    Random rng (17u);
    double peak = 0.0;
    for (int block = 0; block < 600; ++block) // 600 x 960 = 12 s
    {
        if (block % 20 == 0)
        {
            DelaySettings ds;
            ds.mode = (DelayMode) rng.nextInt (3);
            ds.timeLeftS = 0.01 + 1.5 * rng.nextUniform();
            ds.timeRightS = 0.01 + 1.5 * rng.nextUniform();
            ds.feedback = 0.98 * rng.nextUniform();
            ds.crossFeedback = rng.nextUniform();
            ds.drive = rng.nextUniform();
            ds.diffusion = 0.8 * rng.nextUniform();
            ds.wowDepthMs = 3.0 * rng.nextUniform();
            ds.flutterDepthMs = 0.3 * rng.nextUniform();
            ds.timeChange = rng.nextUniform() < 0.5 ? TimeChange::Glide : TimeChange::Crossfade;
            ds.tapLevel = { rng.nextUniform(), rng.nextUniform(), 0.0, 0.5 };
            d.setSettings (ds);
            PingPongSettings ps;
            ps.stages = 2 + rng.nextInt (3);
            ps.timeS = 0.02 + rng.nextUniform();
            ps.asymmetry = rng.nextBipolar() * 0.5;
            ps.feedback = 0.98 * rng.nextUniform();
            ps.diffusion = 0.8 * rng.nextUniform();
            ps.modDepthMs = 2.0 * rng.nextUniform();
            ps.input = (PingPongInput) rng.nextInt (3);
            p.setSettings (ps);
        }
        for (int i = 0; i < 960; ++i)
        {
            const double x = 0.5 * rng.nextBipolar();
            double a = 0.0, b = 0.0, c = 0.0, e = 0.0;
            d.process (x, -x, a, b);
            p.process (x, x, c, e);
            REQUIRE (std::isfinite (a + b + c + e));
            peak = std::max ({ peak, std::abs (a), std::abs (b), std::abs (c), std::abs (e) });
        }
    }
    REQUIRE (peak < 60.0); // |x| <= 0.5 and loop gain <= 0.98: geometric bound 0.5 / (1 - 0.98) = 25 per path
}

//==================================================================================================
TEST_CASE ("Ping-pong: repeats alternate sides and lose fb per hop", "[pingpong]")
{
    PingPongEngine p;
    p.prepare (kFs);
    PingPongSettings s;
    s.timeS = 0.100;
    s.feedback = 0.5;
    s.lowCutHz = 10.0;
    s.highCutHz = 0.45 * kFs;
    p.setSettings (s);
    p.reset();
    std::vector<double> r;
    const auto l = impulseLeft (p, (int) (0.45 * kFs), &r);
    const int t = (int) (0.100 * kFs);
    // Hop 1 (left), hop 2 (right), hop 3 (left) ...
    REQUIRE (energy (l, t - 4, t + 60) > 0.9);
    REQUIRE (energy (r, t - 4, t + 60) < 1.0e-12);
    REQUIRE (energy (r, 2 * t - 4, 2 * t + 60) > 0.1);
    REQUIRE (energy (l, 2 * t - 4, 2 * t + 60) < 1.0e-12);
    const double e2 = energy (r, 2 * t - 4, 2 * t + 60), e3 = energy (l, 3 * t - 4, 3 * t + 60), e4 = energy (r, 4 * t - 4, 4 * t + 60);
    REQUIRE_THAT (e4 / e3, WithinAbs (0.25, 0.03));
    REQUIRE_THAT (e3 / e2, WithinAbs (0.25, 0.03));
}

TEST_CASE ("Ping-pong mono compatibility makes the mono sum independent of the pan", "[pingpong]")
{
    PingPongEngine p;
    p.prepare (kFs);
    PingPongSettings s;
    s.timeS = 0.050;
    s.feedback = 0.0;
    s.width = 0.5;
    s.monoCompat = 1.0;
    s.lowCutHz = 10.0;
    s.highCutHz = 0.45 * kFs;
    p.setSettings (s);
    p.reset();
    std::vector<double> r;
    const auto l = impulseLeft (p, (int) (0.08 * kFs), &r);
    double monoPeak = 0.0;
    for (std::size_t i = 0; i < l.size(); ++i)
        monoPeak = std::max (monoPeak, std::abs (l[i] + r[i]));
    // Linear law: l + r = 1 for any pan, so the mono sum of the first repeat equals the
    // unpanned repeat (peak ~1 for the impulse, softened only by the one-pole filters).
    REQUIRE_THAT (monoPeak, WithinAbs (1.0, 0.05));
}

//==================================================================================================
TEST_CASE ("Chorus: stereo voices, bounded output, reproducible movement, no allocation", "[chorus]")
{
    ChorusEngine a, b;
    a.prepare (kFs);
    b.prepare (kFs);
    ChorusSettings s;
    s.voices = 4;
    s.feedback = 0.3;
    a.setSettings (s);
    b.setSettings (s);
    a.reset();
    b.reset();
    double sumLL = 0.0, sumRR = 0.0, sumLR = 0.0, prev = 0.0, worst = 0.0;
    zygote::test::ScopedAllocationCounter counter;
    for (int n = 0; n < (int) (4 * kFs); ++n)
    {
        const double x = 0.5 * std::sin (kTwoPi * 220.0 * n / kFs);
        double l = 0.0, r = 0.0, l2 = 0.0, r2 = 0.0;
        a.process (x, x, l, r);
        b.process (x, x, l2, r2);
        REQUIRE (l == l2);
        REQUIRE (r == r2);
        REQUIRE (std::abs (l) < 2.0);
        if (n > (int) kFs)
        {
            sumLL += l * l;
            sumRR += r * r;
            sumLR += l * r;
            worst = std::max (worst, std::abs (l - prev));
        }
        prev = l;
    }
    REQUIRE (counter.allocations() == 0);
    REQUIRE (sumLR / std::sqrt (sumLL * sumRR) < 0.95); // the voices decorrelate the sides
    REQUIRE (worst < 0.1);                              // smooth: no steps beyond the signal slope
}

//==================================================================================================
TEST_CASE ("Flanger: static comb notches sit where comb theory puts them", "[flanger]")
{
    FlangerEngine f;
    f.prepare (kFs);
    FlangerSettings s;
    s.manualMs = 1.0;  // notches at (2k + 1) / (2 * 1 ms) = 500, 1500, ... Hz for mix = +1
    s.depth = 0.0;
    s.mix = 1.0;
    f.setSettings (s);
    f.reset();
    auto gainDb = [&] (double hz) {
        f.reset();
        double eIn = 0.0, eOut = 0.0;
        for (int n = 0; n < (int) kFs; ++n)
        {
            const double x = std::sin (kTwoPi * hz * n / kFs);
            double l = 0.0, r = 0.0;
            f.process (x, x, l, r);
            if (n > 4800)
            {
                eIn += x * x;
                eOut += l * l;
            }
        }
        return 10.0 * std::log10 (eOut / eIn);
    };
    REQUIRE (gainDb (500.0) < -40.0);
    REQUIRE (gainDb (1500.0) < -35.0);
    REQUIRE_THAT (gainDb (1000.0), WithinAbs (6.02, 0.2)); // peaks: 1 + 1 = +6 dB
}

TEST_CASE ("Through-zero flanger cancels completely at the zero point", "[flanger]")
{
    FlangerEngine f;
    f.prepare (kFs);
    FlangerSettings s;
    s.mode = FlangerMode::ThroughZero;
    s.manualMs = 3.0;
    s.depth = 0.0; // swept path parked on the reference delay
    s.mix = -1.0;
    f.setSettings (s);
    f.reset();
    Random rng (4u);
    double worst = 0.0;
    for (int n = 0; n < 9600; ++n)
    {
        double l = 0.0, r = 0.0;
        const double x = rng.nextBipolar();
        f.process (x, x, l, r);
        worst = std::max (worst, std::abs (l));
    }
    REQUIRE (worst < 1.0e-12);
}

TEST_CASE ("Flanger with strong feedback stays bounded", "[flanger][stability]")
{
    FlangerEngine f;
    f.prepare (kFs);
    FlangerSettings s;
    s.feedback = 0.95;
    s.rateHz = 0.8;
    s.depth = 1.0;
    f.setSettings (s);
    f.reset();
    Random rng (8u);
    double peak = 0.0;
    for (int n = 0; n < (int) (10 * kFs); ++n)
    {
        double l = 0.0, r = 0.0;
        const double x = 0.5 * rng.nextBipolar();
        f.process (x, x, l, r);
        peak = std::max (peak, std::abs (l));
    }
    REQUIRE (peak < 25.0); // 0.5 * (1 + 1 / (1 - 0.95)) = 10.5 for an exact comb; margin for interpolation
}

TEST_CASE ("Classic chorus: one LFO, the right side ahead by the stereo phase", "[chorus]")
{
    // A slow ramp goes in: what comes out is the input minus the delay times its slope, so every delay can be read.
    ChorusSettings s;
    s.classic = true;
    s.voices = 1;
    s.delayMs = 12.0;
    s.depthMs = 3.0;
    s.rateHz = 0.8;
    s.randomness = 0.0;
    s.stereoPhase = 0.25;
    ChorusEngine c;
    c.prepare (kFs);
    c.setSettings (s);
    c.reset();
    const double slope = 1.0e-4;
    double least = 1.0e9, most = -1.0e9;
    auto delayAt = [&] (double t, double phase) { return 1.0e-3 * kFs * (s.delayMs + s.depthMs * std::sin (kTwoPi * (s.rateHz * t + phase))); };
    int n = 0;
    double l = 0.0, r = 0.0;
    auto run = [&] (double seconds, double phase, bool check) {
        for (const int end = n + (int) (seconds * kFs); n < end; ++n)
        {
            c.process (slope * n, slope * n, l, r);
            if (! check || n < 2000)
                continue;
            const double t = n / kFs;
            for (const double off : { n - l / slope - delayAt (t, 0.0), n - r / slope - delayAt (t, phase) })
            {
                least = std::min (least, off);
                most = std::max (most, off);
            }
        }
    };
    run (3.0, 0.25, true);
    CHECK (most - least < 0.7); // samples (the LFO is drawn in steps of 32)
    CHECK_THAT (0.5 * (most + least), WithinAbs (0.0, 1.5)); // (no crossover on the way: with it, 72 samples more)
    // A new phase, while it runs: the left side goes on, the right one takes its new place.
    s.stereoPhase = 0.5;
    c.setSettings (s);
    run (0.2, 0.5, false);
    least = 1.0e9;
    most = -1.0e9;
    run (2.0, 0.5, true);
    CHECK (most - least < 0.7);
}

TEST_CASE ("Classic chorus: voices that come back keep step at once", "[chorus]")
{
    // On a ramp every voice gives its delay; evenly spread sines cancel, so four voices in step leave no movement at all.
    ChorusSettings s;
    s.classic = true;
    s.voices = 4;
    s.spreadMs = 0.0;
    s.depthMs = 2.0;
    s.randomness = 0.0;
    s.rateHz = 10.0;
    s.stereoPhase = 0.0;
    ChorusEngine c;
    c.prepare (48000.0);
    c.setSettings (s);
    c.reset();
    double t = 0.0, l = 0.0, r = 0.0;
    auto ripple = [&] (double seconds) {
        double least = 1.0e9, most = -1.0e9;
        for (int i = 0; i < (int) (seconds * 48000.0); ++i, t += 1.0e-6)
        {
            c.process (t, t, l, r);
            const double d = 2.0 * t - l; // sqrt (V) times the ramp, less what the delays take
            least = std::min (least, d);
            most = std::max (most, d);
        }
        return (most - least) / (1.0e-6 * 2.0 * 2.0e-3 * 48000.0 * 2.0); // of the movement of one voice
    };
    (void) ripple (1.0);
    REQUIRE (ripple (0.5) < 0.02);
    s.voices = 1;
    c.setSettings (s);
    (void) ripple (0.5);
    s.rateHz = 0.5;
    c.setSettings (s);
    (void) ripple (1.0);
    s.voices = 4;
    c.setSettings (s);
    (void) ripple (1.0);
    CHECK (ripple (3.0) < 0.02);
}

TEST_CASE ("Classic chorus: a voice that joins while the rate still glides keeps step too", "[chorus]")
{
    ChorusSettings s;
    s.classic = true;
    s.voices = 1;
    s.spreadMs = 0.0;
    s.depthMs = 2.0;
    s.randomness = 0.0;
    s.rateHz = 9.0;
    s.stereoPhase = 0.0;
    ChorusEngine c;
    c.prepare (48000.0);
    c.setSettings (s);
    c.reset();
    double t = 0.0, l = 0.0, r = 0.0;
    auto ripple = [&] (double seconds) {
        double least = 1.0e9, most = -1.0e9;
        for (int i = 0; i < (int) (seconds * 48000.0); ++i, t += 1.0e-6)
        {
            c.process (t, t, l, r);
            const double d = std::sqrt ((double) s.voices) * t - l;
            least = std::min (least, d);
            most = std::max (most, d);
        }
        return (most - least) / (1.0e-6 * std::sqrt ((double) s.voices) * 2.0e-3 * 48000.0 * 2.0);
    };
    REQUIRE (ripple (0.5) > 0.9); // (one voice moves)
    s.voices = 4; // both at once, as a preset does it
    s.rateHz = 0.6;
    c.setSettings (s);
    (void) ripple (1.0);
    CHECK (ripple (3.0) < 0.02);
    s.voices = 1; // gone and back before they have faded, another rate in between
    c.setSettings (s);
    (void) ripple (0.004);
    s.rateHz = 5.0;
    c.setSettings (s);
    (void) ripple (0.004);
    s.voices = 4;
    c.setSettings (s);
    (void) ripple (1.0);
    CHECK (ripple (1.0) < 0.02);
}

TEST_CASE ("Chorus: a render after a reset is the first render, randomness included", "[chorus]")
{
    ChorusSettings s;
    s.classic = GENERATE (false, true);
    s.randomness = 0.6;
    s.rateHz = 2.0;
    ChorusEngine c;
    c.prepare (48000.0);
    c.setSettings (s);
    c.reset();
    auto render = [&c] {
        std::vector<double> y;
        Random rng (4u);
        double l = 0.0, r = 0.0;
        for (int i = 0; i < 96000; ++i)
        {
            c.process (0.3 * rng.nextBipolar(), 0.3 * rng.nextBipolar(), l, r);
            y.push_back (l);
            y.push_back (r);
        }
        return y;
    };
    const auto first = render();
    c.reset();
    CHECK (render() == first);
}

TEST_CASE ("Chorus: from Ensemble to Classic and back without a click", "[chorus][smoothing]")
{
    ChorusSettings a, b;
    b.classic = true;
    b.voices = 2;
    ChorusEngine c;
    c.prepare (kFs);
    c.setSettings (a);
    c.reset();
    Biquad high[4]; // what is above 6 kHz of a tone at 500 Hz is a click
    const double q[4] = { 0.5098, 0.6013, 0.9000, 2.5629 };
    for (int i = 0; i < 4; ++i)
        high[i].setCoefficients (designBiquad (FilterType::HighPass, 6000.0, q[i], 0.0, kFs));
    double loudest = 0.0, peak = 0.0;
    for (int n = 0; n < (int) (6.0 * kFs); ++n)
    {
        if (n % 24000 == 23999)
            c.setSettings ((n / 24000) % 2 == 0 ? b : a);
        const double x = 0.5 * std::sin (kTwoPi * 500.0 * n / kFs) * std::min (1.0, n / 9600.0);
        double l = 0.0, r = 0.0;
        c.process (x, x, l, r);
        double h = l;
        for (auto& f : high)
            h = f.process (h);
        peak = std::max (peak, std::abs (l));
        if (n > 9600)
            loudest = std::max (loudest, std::abs (h));
    }
    INFO (amplitudeToDb (loudest / peak) << " dB");
    CHECK (loudest < dbToAmplitude (-80.0) * peak);
}

TEST_CASE ("Chorus with eight voices and maximum feedback stays bounded", "[chorus][stability]")
{
    ChorusEngine c;
    c.prepare (kFs);
    ChorusSettings s;
    s.voices = 8;
    s.feedback = 0.7;
    s.depthMs = 4.0;
    s.rateHz = 1.0;
    c.setSettings (s);
    c.reset();
    double peak = 0.0;
    for (int n = 0; n < (int) (10 * kFs); ++n)
    {
        const double x = 0.5; // DC: the worst case for in-phase voices
        double l = 0.0, r = 0.0;
        c.process (x, x, l, r);
        peak = std::max (peak, std::abs (l));
    }
    // Lines settle at x / (1 - fb) = 1.67; the panned sum of 8 voices is at most sqrt(8) times that.
    REQUIRE (peak < 5.0);
}

TEST_CASE ("Feedback EQ: boosts limit the feedback, cuts shape the repeats, no allocation", "[delay][feedbackeq]")
{
    constexpr double fs = 48000.0;
    DelayEngine d;
    d.prepare (fs);
    DelaySettings s;
    s.timeLeftS = s.timeRightS = 0.05;
    s.feedback = 0.9;
    s.lowCutHz = 20.0;
    s.highCutHz = 20000.0;
    s.feedbackEq.on = true;
    s.feedbackEq.bands[0] = { true, EqBandType::Bell, 1000.0, 12.0, 4.0, EqStereoMode::Stereo }; // resonant boost
    d.setSettings (s);
    d.reset();
    REQUIRE (d.feedbackLimit() < 0.30);          // 0.98 / ~4 (+12 dB peak)
    {
        DelayEngine plain; // without a feedback EQ the ceiling stays 0.98
        plain.prepare (fs);
        DelaySettings ps;
        ps.feedback = 0.98;
        plain.setSettings (ps);
        REQUIRE (plain.feedbackLimit() == 0.98);
    }
    REQUIRE (d.loopGainBound() < 0.985);
    double first = 0.0, last = 0.0;
    for (int i = 0; i < (int) (8.0 * fs); ++i)
    {
        double l = 0.0, r = 0.0;
        d.process (i == 0 ? 1.0 : 0.0, i == 0 ? 1.0 : 0.0, l, r);
        REQUIRE (std::isfinite (l));
        if (i < (int) (0.5 * fs))
            first += l * l;
        if (i >= (int) (7.5 * fs))
            last += l * l;
    }
    REQUIRE (last < first); // resonant but decaying

    // Dark feedback: a high-shelf cut keeps the full feedback and shortens the high repeats.
    PingPongEngine p;
    p.prepare (fs);
    PingPongSettings ps;
    ps.timeS = 0.05;
    ps.feedback = 0.9;
    ps.lowCutHz = 20.0;
    ps.highCutHz = 20000.0;
    ps.feedbackEq.on = true;
    ps.feedbackEq.bands[0] = { true, EqBandType::HighShelf, 3000.0, -12.0, 0.707, EqStereoMode::Stereo };
    p.setSettings (ps);
    p.reset();
    REQUIRE (p.feedbackLimit() > 0.97);
    zygote::test::ScopedAllocationCounter counter;
    for (int i = 0; i < 20000; ++i)
    {
        double l = 0.0, r = 0.0;
        if (i == 10000)
        {
            ps.feedbackEq.bands[1] = { true, EqBandType::Notch, 500.0, 0.0, 3.0, EqStereoMode::Stereo };
            p.setSettings (ps);
        }
        p.process (0.1, -0.1, l, r);
    }
    REQUIRE (counter.allocations() == 0);
}
