// Defects found by the reviews before v0.6, each with the check that would have caught it.
#include "DSP/Core/MathUtils.h"
#include "DSP/Core/Random.h"
#include "DSP/Core/Smoothing.h"
#include "DSP/Delay/FeedbackEq.h"
#include "DSP/Delay/DelayEngine.h"
#include "DSP/Delay/PingPongEngine.h"
#include "DSP/Engine/ParameterMapping.h"
#include "DSP/Engine/ParameterSpecs.h"
#include "DSP/Engine/ZusteEngine.h"
#include "DSP/Eq/ParametricEq.h"
#include "DSP/Filters/Biquad.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_range.hpp>

#include <cmath>
#include <functional>
#include <memory>
#include <vector>

using namespace zygote::reverb;
using namespace zygote::reverb::params;

namespace
{
constexpr double kFs = 48000.0;
using Values = std::vector<float>;

void set (Values& v, int id, float x) { v[(std::size_t) id] = x; }

/** Default settings, wet only, with one node between input and output. */
Values onlyNode (Node node)
{
    auto v = defaultValues();
    const int on[kNumNodes] = { onEarly, onLate, onDelay, onPingPong, onChorus, onFlanger, onDiffusion, onConv };
    for (int i : on)
        set (v, i, 0.0f);
    for (int s = 0; s < kNumSendSources; ++s)
        for (int d = 0; d < kNumSendDestinations; ++d)
            if (const int k = sendIndex (s, d); k >= 0)
                set (v, k, 0.0f);
    set (v, on[(int) node], 1.0f);
    set (v, sendIndex (kInputSource, (int) node), 100.0f);
    set (v, sendIndex ((int) node, kWetOutput), 100.0f);
    set (v, dry, -60.0f);
    set (v, wet, 0.0f);
    set (v, protection, 0.0f);
    return v;
}

struct Stereo
{
    std::vector<float> l, r;
    explicit Stereo (int n) : l ((std::size_t) n), r ((std::size_t) n) {}
    [[nodiscard]] bool operator== (const Stereo&) const = default;
};

Stereo noise (int n, unsigned seed, double level = 0.2)
{
    Random rng (seed);
    Stereo s (n);
    for (std::size_t i = 0; i < s.l.size(); ++i)
    {
        s.l[i] = (float) (level * rng.nextBipolar());
        s.r[i] = (float) (level * rng.nextBipolar());
    }
    return s;
}

/** Plays io in blocks; before each one `change` may touch the settings (time in samples). */
void play (ZusteEngine& e, Values& v, Stereo& io, int block, const std::function<void (Values&, int)>& change = {})
{
    for (int at = 0; at < (int) io.l.size(); at += block)
    {
        if (change)
            change (v, at);
        e.setSettings (mapToEngine (v.data(), 120.0, kFs));
        e.process (io.l.data() + at, io.r.data() + at, std::min (block, (int) io.l.size() - at));
    }
}

std::unique_ptr<ZusteEngine> engineFor (const Values& v)
{
    auto e = std::make_unique<ZusteEngine>(); // (large: on the heap)
    e->setSettings (mapToEngine (v.data(), 120.0, kFs));
    e->prepare (kFs, 512);
    return e;
}

double peakOf (const std::vector<float>& x, std::size_t from = 0, std::size_t to = ~std::size_t {})
{
    double p = 0.0;
    for (std::size_t i = from; i < std::min (to, x.size()); ++i)
        p = std::isfinite (x[i]) ? std::max (p, (double) std::abs (x[i])) : 1.0e30;
    return p;
}

ParametricEqSettings boost (double hz, double gainDb, double q)
{
    ParametricEqSettings eq;
    eq.on = true;
    eq.bands[1].on = true;
    eq.bands[1].type = EqBandType::Bell;
    eq.bands[1].freqHz = hz;
    eq.bands[1].gainDb = gainDb;
    eq.bands[1].q = q;
    return eq;
}
} // namespace

//==================================================================================================
TEST_CASE ("Decay times at the edge of every range stay finite", "[review6][engine][stability]")
{
    // Decay 0.1 s, a slope of 0.05 times that and a decay EQ that shortens the mids next to longer lows asked a shelf
    // for 6750 dB: an infinite coefficient, and NaN in the memories until the next reset.
    auto v = onlyNode (Node::LateTail);
    set (v, algorithm, GENERATE (0.0f, 2.0f, 3.0f));
    set (v, decay, GENERATE (0.1f, 30.0f));
    set (v, slopes, GENERATE (1.0f, 2.0f));
    set (v, slope2Time, GENERATE (0.05f, 20.0f));
    set (v, slope3Time, 0.05f);
    const bool lowsLonger = GENERATE (true, false);
    const int bands[10] = { decEq01, decEq02, decEq03, decEq04, decEq05, decEq06, decEq07, decEq08, decEq09, decEq10 };
    for (int k = 0; k < 10; ++k)
        set (v, bands[k], (k < 4 || k > 7) == lowsLonger ? 4.0f : 0.25f);
    auto e = engineFor (v);
    auto io = noise (12000, 5);
    play (*e, v, io, 480);
    CHECK (peakOf (io.l) < 20.0);
    CHECK (peakOf (io.r) < 20.0);
}

TEST_CASE ("A switch of the sound engine that is taken back loses no setting", "[review6][engine]")
{
    // While the other late network was awaited, what arrived was remembered as done: coming back, the network that had
    // stayed kept its old modulation.
    auto v = onlyNode (Node::LateTail);
    set (v, engine, 3.0f);
    set (v, decay, 0.3f);
    set (v, modulation, 100.0f);
    auto e = engineFor (v);
    auto io = noise (24000, 7);
    play (*e, v, io, 480, [] (Values& w, int at) {
        if (at == 480 * 20)
            set (w, engine, 0.0f);
        if (at == 480 * 22) // the network that has just been left still holds sound: it is awaited
        {
            set (w, engine, 3.0f);
            set (w, modulation, 0.0f);
        }
        if (at == 480 * 23)
            set (w, engine, 0.0f);
    });
    Stereo silence (480 * 300);
    play (*e, v, silence, 480);
    Stereo hit (24000);
    hit.l[0] = hit.r[0] = 1.0f;
    play (*e, v, hit, 480);

    auto fresh = engineFor (v);
    Stereo wanted (24000);
    wanted.l[0] = wanted.r[0] = 1.0f;
    play (*fresh, v, wanted, 480);
    double worst = 0.0;
    for (std::size_t i = 0; i < hit.l.size(); ++i)
        worst = std::max (worst, (double) std::abs (hit.l[i] - wanted.l[i]));
    REQUIRE (peakOf (wanted.l) > 0.01);
    CHECK (worst < 1.0e-5);
}

TEST_CASE ("Two switches of the sound engine in a row sound the same with every block size", "[review6][engine]")
{
    auto change = [] (Values& v, int at) {
        if (at == 9600 || at == 14400 || at == 16800)
            set (v, engine, at == 14400 ? 0.0f : 3.0f);
    };
    auto render = [&] (int block) {
        auto v = onlyNode (Node::LateTail);
        auto e = engineFor (v);
        auto io = noise (38400, 9);
        play (*e, v, io, block, change);
        return io;
    };
    const auto reference = render (480);
    CHECK (render (96) == reference);
    CHECK (render (160) == reference);
}

TEST_CASE ("What is set before the first sample does not fade in", "[review6][engine]")
{
    // Stopped, Dry taken from 0 dB to nothing, play: 40 ms of the dry signal came through. A delay that was off when
    // its time changed began with the old time.
    auto v = onlyNode (Node::Delay);
    set (v, dry, 0.0f);
    set (v, dlySync, 0.0f);
    set (v, dlyTimeL, 375.0f);
    set (v, dlyTimeR, 375.0f);
    set (v, dlyTimeMode, 2.0f); // tape
    set (v, dlyFeedback, 0.0f);
    auto e = engineFor (v);
    set (v, dry, -60.0f); // (silent)
    set (v, dlyTimeL, 200.0f);
    set (v, dlyTimeR, 200.0f);
    Stereo io (24000);
    io.l[100] = io.r[100] = 1.0f;
    play (*e, v, io, 480);
    CHECK (peakOf (io.l, 0, 9000) < 1.0e-6);
    CHECK (peakOf (io.l, 9650, 9750) > 0.3); // the first repeat, 200 ms later
}

TEST_CASE ("Any settings made before the first sample sound as if the engine had started with them", "[review6][engine]")
{
    const auto seed = GENERATE (range (1u, 25u));
    Random rng (seed);
    auto v = defaultValues();
    const auto& all = specs();
    for (std::size_t i = 0; i < all.size(); ++i)
    {
        const auto& s = all[i];
        if (s.id == "bypass" || s.id == "outputGain" || s.id == "inputGain" || rng.nextUniform() > 0.5)
            continue;
        const double x = s.min + rng.nextUniform() * (s.max - s.min);
        v[i] = (float) (s.kind == Kind::Float ? x : std::round (x));
    }
    for (int id : { onEarly, onLate, onDelay, onPingPong, onChorus, onFlanger, onDiffusion })
        set (v, id, 1.0f);
    set (v, freeze, 0.0f);
    set (v, dlyTimeL, 20.0f + 100.0f * (float) rng.nextUniform()); // heard within the test
    set (v, dlySync, 0.0f);
    set (v, ppSync, 0.0f);
    set (v, ppTime, 10.0f + 80.0f * (float) rng.nextUniform());
    auto changed = engineFor (defaultValues()); // (what was there before)
    auto fresh = engineFor (v);
    auto a = noise (19200, 100 + seed), b = a;
    play (*changed, v, a, 480);
    play (*fresh, v, b, 480);
    std::size_t first = 0;
    while (first < a.l.size() && a.l[first] == b.l[first] && a.r[first] == b.r[first])
        ++first;
    INFO ("seed " << seed << ": the same up to sample " << first);
    CHECK (first == a.l.size());
}

TEST_CASE ("A reset while a switch of the sound engine is pending starts with the engine that is wanted", "[review6][engine]")
{
    auto v = onlyNode (Node::LateTail);
    auto e = engineFor (v);
    auto io = noise (480 * 12, 13);
    play (*e, v, io, 480, [] (Values& w, int at) {
        if (at == 480 * 4)
            set (w, engine, 3.0f);
        if (at == 480 * 9) // the other network is still being faded out or cleared
            set (w, engine, 0.0f);
    });
    e->reset();
    auto a = noise (14400, 14), b = a;
    play (*e, v, a, 480);
    auto fresh = engineFor (v);
    play (*fresh, v, b, 480);
    CHECK (a == b);
}

TEST_CASE ("The gain of a delay loop keeps moving while the EQ in it changes", "[review6][delay][modulation]")
{
    // Every change of the EQ started the way of the gain again: with a band that changes every 5 ms the feedback took
    // a quarter of a second to follow its control instead of 50 ms.
    LoopGain gain;
    gain.prepare (kFs);
    gain.setPath (1.0, 1.0, false, false);
    gain.setFeedback (0.9);
    gain.arrive (0);
    double g = 0.0;
    gain.setFeedback (0.0);
    unsigned taken = 0;
    for (int i = 0; i < 4800; ++i)
    {
        if (i % 240 == 0)
        {
            gain.setPath (i % 480 == 0 ? 1.1 : 1.0, i % 480 == 0 ? 1.1 : 1.0, true, false);
            ++taken;
        }
        g = gain.next (taken, (i % 240 + 1) / 240.0);
    }
    CHECK (g < 0.01);
}

TEST_CASE ("The gain of a delay loop falls ahead of a cut that opens", "[review6][delay][stability]")
{
    const double hz = GENERATE (40.0, 300.0, 1000.0, 5000.0, 12000.0), db = GENERATE (12.0, 24.0);
    enum What { HighOpens, HighCloses, LowOpens, LowCloses };
    const auto what = GENERATE (HighOpens, HighCloses, LowOpens, LowCloses);
    const auto eq = boost (hz, db, 1.0);
    const double high[2] = { what == HighOpens ? 500.0 : 20000.0, what == HighCloses ? 500.0 : 20000.0 };
    const double low[2] = { what == LowOpens ? 2000.0 : 10.0, what == LowCloses ? 2000.0 : 10.0 };
    LoopGain gain;
    gain.prepare (kFs);
    gain.setPath (feedbackLoopPeak (eq, low[0], high[0], kFs), feedbackLoopPeak (eq, 1.0, 0.45 * kFs, kFs), false, false);
    gain.setFeedback (0.98);
    gain.arrive (0);
    gain.setPath (feedbackLoopPeak (eq, low[1], high[1], kFs), feedbackLoopPeak (eq, 1.0, 0.45 * kFs, kFs), false, true);
    auto place = [] (double f) { const double g = std::tan (kPi * f / kFs); return g / (1.0 + g); };
    SoftSmoother lowNow, highNow; // as OnePoleTpt moves them
    for (auto* s : { &lowNow, &highNow })
        s->setTimeConstant (kLoopCutS, kFs);
    lowNow.snap (place (low[0]));
    lowNow.setTarget (place (low[1]));
    highNow.snap (place (high[0]));
    highNow.setTarget (place (high[1]));
    const ParametricEqCurve curve (eq, kFs);
    double worst = 0.0;
    for (int i = 0; i < 14400; ++i)
    {
        const double g = gain.next (0, 1.0), l = lowNow.next(), h = highNow.next();
        if (i % (i < 4800 ? 24 : 240) != 0)
            continue;
        const double gl = l / (1.0 - l), gh = h / (1.0 - h);
        const double path = curve.peak ([&] (double t) {
            const double xl = t / gh, xh = t / gl;
            return (1.0 / std::sqrt (1.0 + xl * xl)) * (xh / std::sqrt (1.0 + xh * xh));
        });
        worst = std::max (worst, g * path);
    }
    INFO (db << " dB at " << hz << " Hz, case " << (int) what << ": at most " << worst);
    CHECK (worst < 1.0);
}

TEST_CASE ("No change of its settings lets a delay loop grow", "[review6][delay][stability]")
{
    // The EQ in the loop and the feedback limit went their own ways: Freeze, a cut or a band that changed every tenth of
    // a second took the loop to 1e38 within five seconds (v0.5), and a boost that was switched on multiplied it by six.
    enum What { Switched, Square, Cuts, Frozen, Slow, Fast };
    const auto what = GENERATE (Switched, Square, Cuts, Frozen, Slow, Fast);
    const double timeS = GENERATE (0.010, 0.15);
    const bool pingPong = GENERATE (false, true);
    auto drive = [&] (auto& effect, auto settings, auto setTime) {
        setTime (settings, timeS);
        settings.feedback = 0.98;
        settings.lowCutHz = 20.0;
        settings.highCutHz = what == Cuts ? 500.0 : 20000.0;
        settings.feedbackEq = what == Switched ? ParametricEqSettings {} : boost (what == Cuts ? 5000.0 : 1500.0, what == Square ? 0.0 : 24.0, 1.0);
        effect.prepare (kFs);
        effect.setSettings (settings);
        effect.reset();
        Random rng (11);
        double before = 0.0, after = 0.0, l = 0.0, r = 0.0;
        for (int i = 0; i < 6 * 48000; ++i)
        {
            if (i % 480 == 0 && i >= 48000)
            {
                const int k = (i - 48000) / 480; // 10 ms steps
                if (what == Switched)
                    settings.feedbackEq = boost (1500.0, 24.0, 1.0);
                if (what == Square)
                    settings.feedbackEq = boost (1500.0, k / 10 % 2 == 0 ? 24.0 : 0.0, 1.0);
                if (what == Cuts)
                    settings.highCutHz = k / 10 % 2 == 0 ? 20000.0 : 500.0;
                if (what == Frozen)
                    settings.freeze = k / 10 % 2 == 0;
                effect.setSettings (settings);
            }
            if (i % 256 == 0 && i >= 48000 && (what == Slow || what == Fast)) // a sine on the gain, and one on a cut
            {
                const double phase = kTwoPi * (what == Slow ? 0.7 : 6.0) * (i - 48000) / kFs;
                settings.feedbackEq = boost (1500.0, 24.0 * std::sin (phase), 1.0);
                if (what == Fast)
                    settings.highCutHz = 3000.0 * std::exp2 (2.0 * std::sin (0.37 * phase));
                effect.setSettings (settings);
            }
            const double x = i < 48000 ? 0.1 * rng.nextBipolar() : 0.0;
            effect.process (x, x, l, r);
            const double p = std::isfinite (l + r) ? std::max (std::abs (l), std::abs (r)) : 1.0e30;
            (i < 48000 ? before : after) = std::max (i < 48000 ? before : after, p);
        }
        INFO ("change " << (int) what << ", " << timeS << " s, " << (pingPong ? "ping-pong" : "delay") << ": peak " << before << " before, " << after << " after");
        CHECK (after < 1.6 * before + 0.2);
    };
    if (pingPong)
    {
        auto p = std::make_unique<PingPongEngine>();
        PingPongSettings s;
        s.input = PingPongInput::StereoInput;
        drive (*p, s, [] (PingPongSettings& x, double t) { x.timeS = t; });
    }
    else
    {
        auto d = std::make_unique<DelayEngine>();
        drive (*d, DelaySettings {}, [] (DelaySettings& x, double t) { x.timeLeftS = x.timeRightS = t; });
    }
}

TEST_CASE ("The gain of a delay loop has no corners", "[review6][delay][smoothing]")
{
    // Limited to what the EQ in the loop allows, the gain was the smaller of two curves: a click where they crossed.
    enum What { Boost, Flat, Cut, Feedback, Both };
    const auto what = GENERATE (Boost, Flat, Cut, Feedback, Both);
    const bool pingPong = GENERATE (false, true);
    Biquad high[4];
    const double q[4] = { 0.5098, 0.6013, 0.9000, 2.5629 };
    for (int i = 0; i < 4; ++i)
        high[i].setCoefficients (designBiquad (FilterType::HighPass, 7000.0, q[i], 0.0, kFs));
    double worst = 0.0, level = 0.0;
    auto drive = [&] (auto& effect, auto settings, auto setTime) {
        setTime (settings, 0.02);
        settings.feedback = what == Feedback ? 0.1 : (what == Both ? 0.0 : 0.6);
        settings.lowCutHz = 20.0;
        settings.highCutHz = what == Cut ? 500.0 : 20000.0;
        settings.feedbackEq = boost (1500.0, what == Boost || what == Both ? 0.0 : 18.0, 1.0);
        effect.prepare (kFs);
        effect.setSettings (settings);
        effect.reset();
        for (int i = 0; i < 48000; ++i)
        {
            if (i == 24000)
            {
                settings.highCutHz = 20000.0;
                settings.feedbackEq = boost (1500.0, what == Flat ? 0.0 : 18.0, 1.0);
                settings.feedback = what == Feedback || what == Both ? 0.9 : 0.6;
                effect.setSettings (settings);
            }
            const double x = 0.25 * softStep (std::min (1.0, i / 9600.0)) * std::sin (kTwoPi * 1000.0 * i / kFs);
            double l = 0.0, r = 0.0;
            effect.process (x, x, l, r);
            level = std::max (level, std::abs (l));
            for (auto& f : high)
                l = f.process (l);
            if (i > 23900)
                worst = std::max (worst, std::abs (l));
        }
    };
    if (pingPong)
    {
        auto p = std::make_unique<PingPongEngine>();
        PingPongSettings s;
        s.input = PingPongInput::StereoInput;
        drive (*p, s, [] (PingPongSettings& x, double t) { x.timeS = t; });
    }
    else
    {
        auto d = std::make_unique<DelayEngine>();
        drive (*d, DelaySettings {}, [] (DelaySettings& x, double t) { x.timeLeftS = x.timeRightS = t; });
    }
    INFO ("change " << (int) what << (pingPong ? ", ping-pong: " : ", delay: ") << amplitudeToDb (worst / level) << " dB above 7 kHz");
    CHECK (worst < level * dbToAmplitude (-96.0));
}

TEST_CASE ("The ping-pong follows a time that creeps without a zipper", "[review6][delay][smoothing]")
{
    // Steps of up to half a sample were jumps of the read head, one per block of the host.
    PingPongEngine p;
    PingPongSettings s;
    s.input = PingPongInput::StereoInput;
    s.feedback = 0.0;
    s.lowCutHz = 20.0;
    s.highCutHz = 20000.0;
    p.prepare (kFs);
    p.setSettings (s);
    p.reset();
    Biquad high[4];
    const double q[4] = { 0.5098, 0.6013, 0.9000, 2.5629 };
    for (int i = 0; i < 4; ++i)
        high[i].setCoefficients (designBiquad (FilterType::HighPass, 12000.0, q[i], 0.0, kFs));
    double worst = 0.0;
    for (int i = 0; i < 96000; ++i)
    {
        if (i % 512 == 0)
        {
            s.timeS = 0.25 + 0.0005 * std::sin (kTwoPi * 0.2 * i / kFs);
            p.setSettings (s);
        }
        const double x = 0.5 * std::min (1.0, i / 4800.0) * std::sin (kTwoPi * 5000.0 * i / kFs);
        double l = 0.0, r = 0.0;
        p.process (x, x, l, r);
        for (auto& f : high)
            l = f.process (l);
        if (i > 48000)
            worst = std::max (worst, std::abs (l));
    }
    INFO (amplitudeToDb (worst) << " dB above 12 kHz");
    CHECK (worst < dbToAmplitude (-80.0));
}

TEST_CASE ("Reverse starts with a chunk of the present delay time", "[review6][delay][reverse]")
{
    // It started with the time of the last reset: silence for two seconds after a long one.
    auto d = std::make_unique<DelayEngine>();
    DelaySettings s;
    s.timeLeftS = s.timeRightS = 2.0;
    s.feedback = 0.0;
    d->prepare (kFs);
    d->setSettings (s);
    d->reset();
    Random rng (3);
    double heard = 0.0;
    for (int i = 0; i < 48000; ++i)
    {
        if (i == 9600)
            s.timeLeftS = s.timeRightS = 0.125;
        if (i == 24000)
            s.reverse = true;
        if (i % 480 == 0)
            d->setSettings (s);
        const double x = 0.3 * rng.nextBipolar();
        double l = 0.0, r = 0.0;
        d->process (x, x, l, r);
        if (i > 24000 + 9600 && i < 24000 + 14400) // 200 to 300 ms after the switch
            heard += l * l;
    }
    CHECK (heard > 10.0);
}

TEST_CASE ("A delay time set during a crossfade is taken up at the same sample with every block size", "[review6][delay]")
{
    auto render = [] (int block, TimeChange mode) {
        auto d = std::make_unique<DelayEngine>();
        DelaySettings s;
        s.timeLeftS = s.timeRightS = 0.1;
        s.timeChange = TimeChange::Crossfade;
        d->prepare (kFs);
        d->setSettings (s);
        d->reset();
        std::vector<double> y;
        for (int i = 0; i < 28800; ++i)
        {
            if (i % block == 0)
            {
                if (i >= 9600)
                    s.timeLeftS = s.timeRightS = 0.13;
                if (i >= 10560)
                {
                    s.timeLeftS = s.timeRightS = 0.16;
                    s.timeChange = mode;
                }
                d->setSettings (s);
            }
            double l = 0.0, r = 0.0;
            const double x = 0.4 * std::sin (kTwoPi * 440.0 * i / kFs);
            d->process (x, x, l, r);
            y.push_back (l);
        }
        return y;
    };
    CHECK (render (48, TimeChange::Crossfade) == render (960, TimeChange::Crossfade));
    // Glide that is chosen while the crossfade runs: no jump (it used to leave the crossfade half way, twice).
    const auto y = render (480, TimeChange::Glide);
    double step = 0.0;
    for (std::size_t i = 9000; i + 1 < y.size(); ++i)
        step = std::max (step, std::abs (y[i + 1] - y[i]));
    CHECK (step < 0.4 * kTwoPi * 440.0 / kFs * 1.6);
}

TEST_CASE ("A cut of the adaptive damping survives a change of the sound engine", "[review6][smart]")
{
    // Each form of the cut kept only its own coefficients: after a switch it was gone until the reduction moved.
    const bool toClassic = GENERATE (true, false);
    auto v = defaultValues();
    set (v, onEarly, 0.0f);
    set (v, onLate, 0.0f);
    set (v, onDiffusion, 1.0f);
    set (v, sendIndex (kInputSource, (int) Node::Diffusion), 100.0f);
    set (v, sendIndex ((int) Node::Diffusion, kWetOutput), 100.0f);
    set (v, difAmount, 0.0f);
    set (v, dry, -60.0f);
    set (v, wet, 0.0f);
    set (v, adDepth, 3.0f); // at its limit with a steady tone
    set (v, adFreq, 2500.0f);
    set (v, engine, toClassic ? 0.0f : 3.0f);
    auto e = engineFor (v);
    Stereo io (96000);
    for (std::size_t i = 0; i < io.l.size(); ++i)
        io.l[i] = io.r[i] = (float) (0.2 * std::sin (kTwoPi * 2500.0 * (double) i / kFs));
    play (*e, v, io, 480, [&] (Values& w, int at) {
        if (at == 48000)
            set (w, engine, toClassic ? 3.0f : 0.0f);
    });
    const double before = peakOf (io.l, 43000, 47900), after = peakOf (io.l, 48000, 60000), later = peakOf (io.l, 90000);
    INFO ("level " << before << " before, at most " << after << " after, " << later << " later");
    REQUIRE (before < 0.2 * dbToAmplitude (-1.2)); // the cut works
    CHECK (after < before * dbToAmplitude (0.3));
    CHECK (later < before * dbToAmplitude (0.3));
}

TEST_CASE ("An EQ gain that a modulation moves is followed, not sampled", "[review6][eq][modulation]")
{
    // One crossfade of 30 ms after the other took a 16 Hz modulation for something slow that comes and goes.
    for (const double hz : { 1.0, 5.0, 16.0 })
    {
        ParametricEq eq;
        eq.prepare (kFs);
        auto s = boost (1000.0, 0.0, 1.0);
        eq.setSettings (s);
        eq.reset();
        double worst = 0.0;
        std::vector<double> level;
        double peak = 0.0;
        for (int i = 0; i < 4 * 48000; ++i)
        {
            if (i % 256 == 0)
            {
                s.bands[1].gainDb = 6.0 * std::sin (kTwoPi * hz * i / kFs);
                eq.setSettings (s);
            }
            double l = std::sin (kTwoPi * 1000.0 * i / kFs), r = l;
            eq.process (l, r);
            peak = std::max (peak, std::abs (l));
            if (i % 48 == 47) // every period
            {
                if (i > 24000)
                    level.push_back (amplitudeToDb (peak));
                peak = 0.0;
            }
        }
        // In every stretch of 250 ms (or one period) the gain must get near both of its ends.
        const std::size_t stretch = (std::size_t) std::max (250.0, 1000.0 / hz);
        for (std::size_t at = 0; at + stretch <= level.size(); at += stretch)
        {
            const auto [low, high] = std::minmax_element (level.begin() + (long long) at, level.begin() + (long long) (at + stretch));
            worst = std::max ({ worst, 6.0 - *high, 6.0 + *low });
        }
        INFO (hz << " Hz: misses its ends by up to " << worst << " dB");
        CHECK (worst < (hz > 10.0 ? 2.0 : 0.6));
    }
}

TEST_CASE ("A tap that is modulated glides, one that jumps crossfades", "[review6][smoothing]")
{
    FadingTap tap;
    tap.prepare (kFs);
    tap.setTarget (960.0);
    tap.snapToTarget();
    int reads = 0, both = 0;
    double last = 960.0, speed = 0.0;
    for (int i = 0; i < 96000; ++i)
    {
        if (i % 512 == 0)
            tap.setTarget (960.0 + 240.0 * std::sin (kTwoPi * 1.0 * i / kFs)); // 5 ms, once per second
        tap.next();
        reads = 0;
        const double at = tap ([&reads] (double d) { ++reads; return d; });
        both += reads > 1;
        speed = std::max (speed, std::abs (at - last));
        last = at;
    }
    CHECK (both == 0);
    CHECK (speed < 0.05); // samples per sample: a few per cent of pitch
    tap.setTarget (9600.0);
    for (int i = 0; i < 1000; ++i)
    {
        tap.next();
        reads = 0;
        (void) tap ([&reads] (double d) { ++reads; return d; });
        both += reads > 1;
    }
    CHECK (both > 900);
}

TEST_CASE ("A smoother always arrives, at large targets too", "[review6][smoothing]")
{
    for (const double target : { 1.0e-3, 1.0, 120.0, 480.0, 28800.0 })
    {
        SoftSmoother s;
        s.setTimeConstant (0.050, kFs);
        s.snap (0.0);
        s.setTarget (target);
        for (int i = 0; i < 96000; ++i)
            (void) s.next();
        CHECK_FALSE (s.isSmoothing());
        CHECK (s.value() == target);
    }
}
