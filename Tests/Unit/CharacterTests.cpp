// v0.5 vintage digital character (docs/CHARACTER.md).
#include "DSP/Character/VintageConverter.h"
#include "DSP/Core/MathUtils.h"
#include "DSP/Core/Random.h"
#include "DSP/Engine/ParameterMapping.h"
#include "DSP/Engine/ZusteEngine.h"
#include "DSP/Filters/Biquad.h"
#include "Support/AllocationCounter.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <complex>
#include <memory>
#include <vector>

using namespace zygote::reverb;

namespace
{
using Place = VintageConverter::Place;

std::vector<double> convertTone (double fs, Place place, const VintageSettings& s, double hz, double amplitude, double seconds)
{
    VintageConverter c;
    c.prepare (fs, place);
    c.setSettings (s);
    c.reset();
    std::vector<double> l ((std::size_t) (seconds * fs));
    for (std::size_t i = 0; i < l.size(); ++i)
        l[i] = amplitude * std::sin (kTwoPi * hz * (double) i / fs);
    auto r = l;
    c.process (l.data(), r.data(), (int) l.size());
    REQUIRE (l == r);
    return l;
}

/** Level of the component at `hz` relative to a sine of `amplitude`, in dB (Hann window). */
double levelAt (const std::vector<double>& x, double fs, double hz, double amplitude)
{
    const std::size_t from = x.size() / 5, n = x.size() - from;
    std::complex<double> sum;
    double weight = 0.0;
    for (std::size_t i = 0; i < n; ++i)
    {
        const double h = 0.5 - 0.5 * std::cos (kTwoPi * (double) i / (double) n);
        weight += h;
        sum += h * x[from + i] * std::polar (1.0, -kTwoPi * hz * (double) i / fs);
    }
    return amplitudeToDb (2.0 * std::abs (sum) / weight / amplitude);
}

/** Signal over everything else, dB. */
double signalToNoise (const std::vector<double>& x, double fs, double hz)
{
    const std::size_t from = x.size() / 5;
    double ss = 0, cc = 0, sc = 0, ys = 0, yc = 0;
    for (std::size_t i = from; i < x.size(); ++i)
    {
        const double a = std::sin (kTwoPi * hz * (double) i / fs), b = std::cos (kTwoPi * hz * (double) i / fs);
        ss += a * a;
        cc += b * b;
        sc += a * b;
        ys += x[i] * a;
        yc += x[i] * b;
    }
    const double det = ss * cc - sc * sc, p = (ys * cc - yc * sc) / det, q = (yc * ss - ys * sc) / det;
    double tone = 0.0, rest = 0.0;
    for (std::size_t i = from; i < x.size(); ++i)
    {
        const double y = p * std::sin (kTwoPi * hz * (double) i / fs) + q * std::cos (kTwoPi * hz * (double) i / fs);
        tone += y * y;
        rest += (x[i] - y) * (x[i] - y);
    }
    return 10.0 * std::log10 (tone / rest);
}
} // namespace

TEST_CASE ("v0.5 vintage converters: band, fold-over and grain as set, at any host rate", "[character]")
{
    const double fs = GENERATE (44100.0, 48000.0, 96000.0);
    VintageSettings s;
    s.on = true;
    s.rateHz = 24000.0;
    s.bits = 16;

    // Filters below half the clock: flat to 0.38 of it, nothing folds.
    s.alias = 0.0;
    for (double f : { 100.0, 3000.0, 9000.0 })
        CHECK (std::abs (levelAt (convertTone (fs, Place::Output, s, f, 0.5, 0.5), fs, f, 0.5)) < 0.05);
    const auto high = convertTone (fs, Place::Output, s, 15000.0, 0.5, 0.5);
    CHECK (levelAt (high, fs, 15000.0, 0.5) < -90.0);
    CHECK (levelAt (high, fs, 9000.0, 0.5) < -70.0); // 24 - 15 kHz

    // Open filters: 15 kHz folds to 9 kHz at full level; the image comes out only at the output place.
    s.alias = 1.0;
    const auto folded = convertTone (fs, Place::Output, s, 15000.0, 0.5, 0.5);
    CHECK (std::abs (levelAt (folded, fs, 9000.0, 0.5)) < 0.1);
    CHECK (std::abs (levelAt (folded, fs, 15000.0, 0.5)) < 0.1);
    const auto entering = convertTone (fs, Place::Input, s, 15000.0, 0.5, 0.5);
    CHECK (std::abs (levelAt (entering, fs, 9000.0, 0.5)) < 0.1);
    CHECK (levelAt (entering, fs, 15000.0, 0.5) < -70.0);

    // Grain: follows the level (gain ranging), 6 dB per bit.
    s.alias = 0.0;
    double snr[2];
    for (int k = 0; k < 2; ++k)
    {
        s.bits = k == 0 ? 12 : 8;
        const double loud = signalToNoise (convertTone (fs, Place::Output, s, 997.0, 0.9, 0.5), fs, 997.0);
        const double soft = signalToNoise (convertTone (fs, Place::Output, s, 997.0, 0.02, 0.5), fs, 997.0);
        INFO (s.bits << " bits: " << loud << " dB loud, " << soft << " dB at -34 dBFS");
        CHECK (std::abs (loud - soft) < 6.5); // (at most one range)
        snr[k] = loud;
    }
    CHECK (std::abs (snr[0] - 73.0) < 4.0);
    CHECK (std::abs (snr[0] - snr[1] - 24.0) < 3.0);
}

TEST_CASE ("v0.5 vintage converters: any block size, silence stays silence, no clicks", "[character][realtime]")
{
    constexpr double fs = 48000.0;
    VintageSettings s;
    s.on = true;
    Random rng (5u);
    std::vector<double> x (24000);
    for (std::size_t i = 0; i < 12000; ++i)
        x[i] = 0.2 * rng.nextBipolar();
    auto render = [&] (int block) {
        VintageConverter c;
        c.prepare (fs, Place::Output);
        c.setSettings (s);
        c.reset();
        auto l = x, r = x;
        Random sizes (17u);
        for (std::size_t at = 0; at < l.size();)
        {
            const auto n = std::min (l.size() - at, (std::size_t) (block > 0 ? block : 1 + sizes.nextInt (300)));
            if (at >= 6000 && at < 6000 + n)
                s.rateHz = 24000.0; // (the same settings again)
            c.process (l.data() + at, r.data() + at, (int) n);
            at += n;
        }
        return l;
    };
    const auto a = render (64);
    CHECK (a == render (1));
    CHECK (a == render (0));
    for (std::size_t i = 12400; i < a.size(); ++i)
        if (a[i] != 0.0)
            FAIL ("sound after the end: " << a[i] << " at " << i);

    // A 1 kHz tone while the clock, the filters and the switch jump: nothing above 6 kHz.
    const double q[4] = { 0.5098, 0.6013, 0.9000, 2.5629 };
    Biquad highPass[4];
    for (int i = 0; i < 4; ++i)
        highPass[i].setCoefficients (designBiquad (FilterType::HighPass, 6000.0, q[i], 0.0, fs));
    VintageConverter c;
    s = {};
    s.bits = 16;
    s.alias = 0.0;
    c.prepare (fs, Place::Output);
    c.setSettings (s);
    std::int64_t t = 0;
    double worst = 0.0;
    auto run = [&] (int samples, bool measure) {
        std::vector<double> l ((std::size_t) samples), r;
        for (auto& v : l)
            v = 0.25 * std::min (1.0, (double) t / 4800.0) * std::sin (kTwoPi * 1000.0 * (double) t / fs), ++t;
        r = l;
        c.process (l.data(), r.data(), samples);
        for (double v : l)
        {
            for (auto& f : highPass)
                v = f.process (v);
            if (measure)
                worst = std::max (worst, std::abs (v));
        }
    };
    run (12000, false);
    for (const auto& [on, rate, alias] : { std::tuple { true, 24000.0, 0.0 }, { true, 14000.0, 0.0 }, { true, 40000.0, 0.0 }, { true, 40000.0, 0.3 },
                                           { true, 40000.0, 0.0 }, { false, 24000.0, 0.0 } })
    {
        s.on = on;
        s.rateHz = rate;
        s.alias = alias;
        c.setSettings (s);
        run (9600, true);
        INFO ("clock " << rate << " alias " << alias << ": " << amplitudeToDb (worst / 0.25) << " dB");
        CHECK (worst < 0.25 * dbToAmplitude (-60.0));
    }
    CHECK_FALSE (c.active());

    // Real-time safe, changes of the clock included.
    std::vector<double> l (512, 0.1), r (512, 0.1);
    std::size_t allocations = 0;
    {
        zygote::test::ScopedAllocationCounter counter;
        for (const double rate : { 24000.0, 9000.0, 33000.0 })
        {
            s.on = true;
            s.rateHz = rate;
            c.setSettings (s);
            for (int k = 0; k < 20; ++k)
                c.process (l.data(), r.data(), 512);
        }
        allocations = counter.allocations();
    }
    CHECK (allocations == 0);
}

TEST_CASE ("v0.5 vintage digital in the engine: off by default, dark tail when on, the pre-delay kept", "[character][engine]")
{
    constexpr double fs = 48000.0;
    using namespace params;
    auto v = defaultValues();
    REQUIRE_FALSE (mapToEngine (v.data(), 120.0, fs).vintage.on);
    v[dry] = -60.0f;
    v[preDelay] = 30.0f;
    v[highDecay] = 1.0f;
    auto render = [&] (bool on, float clock) {
        v[vinOn] = on ? 1.0f : 0.0f;
        v[vinRate] = clock;
        v[vinAlias] = 0.0f;
        auto e = std::make_unique<ZusteEngine>();
        const auto s = mapToEngine (v.data(), 120.0, fs);
        e->setSettings (s);
        e->prepare (fs, 512);
        std::vector<float> l (48000, 0.0f), r;
        l[0] = 0.8f;
        r = l;
        for (std::size_t at = 0; at < l.size(); at += 480)
            e->process (l.data() + at, r.data() + at, 480);
        return l;
    };
    // The band and the first arrival.
    auto measure = [&] (const std::vector<float>& x) {
        Biquad low, high[8];
        low.setCoefficients (designBiquad (FilterType::LowPass, 4000.0, 0.7071, 0.0, fs));
        for (auto& f : high)
            f.setCoefficients (designBiquad (FilterType::HighPass, 13000.0, 0.7071, 0.0, fs));
        double eLow = 0.0, eHigh = 0.0, peak = 0.0;
        std::size_t first = 0;
        for (float s : x)
            peak = std::max (peak, (double) std::abs (s));
        while (first < x.size() && std::abs (x[first]) < 0.5 * peak)
            ++first;
        for (float s : x)
        {
            const double a = low.process (s);
            double b = s;
            for (auto& f : high)
                b = f.process (b);
            eLow += a * a;
            eHigh += b * b;
        }
        return std::tuple { 10.0 * std::log10 (eLow), 10.0 * std::log10 (eHigh), (double) first / fs };
    };
    const auto [low0, high0, first0] = measure (render (false, 24000.0f));
    const auto [low1, high1, first1] = measure (render (true, 16000.0f));
    INFO ("below 4 kHz " << low0 << " -> " << low1 << " dB, above 13 kHz " << high0 << " -> " << high1 << " dB, first arrival " << 1000.0 * first0 << " -> "
                         << 1000.0 * first1 << " ms");
    CHECK (std::abs (low1 - low0) < 0.5);
    CHECK (high1 < high0 - 45.0);
    CHECK (std::abs (first1 - first0) < 0.0005);
}
