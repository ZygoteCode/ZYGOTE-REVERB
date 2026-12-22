// Parameter model and mapping to the engine (docs/PARAMETERS.md).
#include "DSP/Analysis/Assistant.h"
#include "DSP/Core/Random.h"
#include "DSP/Engine/ModSources.h"
#include "DSP/Engine/ParameterMapping.h"
#include "DSP/Engine/ParameterSpecs.h"
#include "DSP/Engine/ZusteEngine.h"
#include "Support/AllocationCounter.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <memory>
#include <set>

using namespace zygote::reverb;
using namespace zygote::reverb::params;
using Catch::Matchers::WithinAbs;

namespace
{
std::string t_id (int index)
{
    return index >= 0 ? specs()[(std::size_t) index].id : std::string();
}
} // namespace

TEST_CASE ("Parameter table: unique stable IDs, valid ranges and defaults", "[params]")
{
    const auto& t = specs();
    REQUIRE ((int) t.size() == numParameters());
    // 8 node sources + input, 8 node destinations + output, minus 8 self-sends and input->output;
    // then 6 parametric EQs (5 x 8 bands + 3 feedback bands, 6 fields each, plus one switch per
    // EQ) and 2 graphic EQs (3 settings + 31 sliders).
    REQUIRE (numParameters() == kNumFixed + (9 * 9 - 8 - 1) + (6 + (5 * 8 + 3) * 6) + 2 * 34);
    REQUIRE (numParameters() <= 1024); // plug-in snapshot capacity (kMaxParameters)
    REQUIRE (t[(std::size_t) eqBandIndex ((int) EqSlot::Output, 0, EqField::Freq)].id == "eqOutB1Freq");
    REQUIRE (t[(std::size_t) eqBandIndex ((int) EqSlot::Feedback, 2, EqField::Stereo)].id == "eqFbB3Stereo");
    REQUIRE (eqBandIndex ((int) EqSlot::Feedback, 3, EqField::On) == -1);
    REQUIRE (t[(std::size_t) geqSliderIndex ((int) GeqSlot::Output, 30)].id == "geqOutS31");
    REQUIRE (t[(std::size_t) geqSliderIndex ((int) GeqSlot::Output, 30)].name == "Output GEQ 20 kHz");
    REQUIRE (t[(std::size_t) geqSliderIndex ((int) GeqSlot::Input, 2)].name == "Input GEQ 31.5 Hz");
    REQUIRE (numParameters() == geqSliderIndex ((int) GeqSlot::Output, 30) + 1);
    std::set<std::string> ids;
    for (const auto& s : t)
    {
        REQUIRE (ids.insert (s.id).second);
        REQUIRE (s.max > s.min);
        REQUIRE (s.def >= s.min);
        REQUIRE (s.def <= s.max);
        if (s.kind == Kind::Choice)
            REQUIRE ((int) s.choices.size() == (int) s.max + 1);
        if (s.skewCentre != 0.0f)
        {
            REQUIRE (s.skewCentre > s.min);
            REQUIRE (s.skewCentre < s.max);
        }
    }
    REQUIRE (t[(std::size_t) algorithm].id == "algorithm");
    REQUIRE (t[(std::size_t) sendIndex (kInputSource, (int) Node::LateTail)].id == "snd_in_late");
    REQUIRE (sendIndex (kInputSource, kWetOutput) == -1);
    REQUIRE (sendIndex ((int) Node::Delay, (int) Node::Delay) == -1);
}

TEST_CASE ("Default parameters map to the Classic Serial routing and the Hall model", "[params]")
{
    const auto v = defaultValues();
    SpaceModel model;
    const auto e = mapToEngine (v.data(), 120.0, 48000.0, model);
    const auto classic = makeRoutingPreset (RoutingPreset::ClassicSerial);
    for (int s = 0; s <= kNumNodes; ++s)
        for (int d = 0; d <= kNumNodes; ++d)
            if (sendIndex (s, d) >= 0)
                REQUIRE_THAT (e.routing.send (s, d), WithinAbs (classic.send (s, d), 1.0e-6));
    REQUIRE (e.routing.enabled[(std::size_t) Node::EarlyReflections]);
    REQUIRE (e.routing.enabled[(std::size_t) Node::LateTail]);
    REQUIRE_FALSE (e.routing.enabled[(std::size_t) Node::Delay]);
    REQUIRE_THAT (e.late.decay.t60Mid, WithinAbs (2.5, 1.0e-6));
    REQUIRE_THAT (e.preDelayS, WithinAbs (0.020, 1.0e-9));
    REQUIRE_THAT (e.wetDb, WithinAbs (-6.0, 1.0e-6));
}

TEST_CASE ("Convolution parameters: real-time controls and kernel build spec", "[params]")
{
    auto v = defaultValues();
    REQUIRE (t_id (sendIndex ((int) Node::Convolution, kWetOutput)) == "snd_conv_out");
    REQUIRE (t_id (sendIndex (kInputSource, (int) Node::Convolution)) == "snd_in_conv");
    REQUIRE (t_id (sendIndex ((int) Node::Convolution, (int) Node::LateTail)) == "snd_conv_late");
    REQUIRE (specs()[(std::size_t) sendIndex ((int) Node::EarlyReflections, kWetOutput)].name == "Send Early Reflections > Output");
    REQUIRE (specs()[(std::size_t) sendIndex (kInputSource, (int) Node::Convolution)].name == "Send Input > Convolution");
    REQUIRE_FALSE (mapToEngine (v.data(), 120.0, 48000.0).routing.enabled[(std::size_t) Node::Convolution]);
    REQUIRE (irRecipe (v.data()).sourceA == 2); // Velvet Hall
    REQUIRE (irRecipe (v.data()).morph == 0.0);
    REQUIRE (specs()[(std::size_t) convSource].choices[0] == "User IR File");

    v[(std::size_t) onConv] = 1.0f;
    v[(std::size_t) convLevel] = -3.0f;
    v[(std::size_t) convPreDelay] = 25.0f;
    v[(std::size_t) convWidth] = 150.0f;
    v[(std::size_t) convTailDecay] = 1.5f;
    v[(std::size_t) convMode] = 1.0f;
    v[(std::size_t) convSplit] = 120.0f;
    v[(std::size_t) convStart] = 10.0f;
    v[(std::size_t) convLength] = 50.0f;
    v[(std::size_t) convReverse] = 1.0f;
    v[(std::size_t) convOrder] = 1.0f;
    const auto e = mapToEngine (v.data(), 120.0, 48000.0);
    REQUIRE (e.routing.enabled[(std::size_t) Node::Convolution]);
    REQUIRE_THAT (e.conv.levelDb, WithinAbs (-3.0, 1.0e-6));
    REQUIRE_THAT (e.conv.preDelayS, WithinAbs (0.025, 1.0e-9));
    REQUIRE_THAT (e.conv.width, WithinAbs (1.5, 1.0e-6));
    REQUIRE_THAT (e.conv.tailDecayScale, WithinAbs (1.5, 1.0e-6));
    const auto b = convolutionBuildSpec (v.data());
    REQUIRE (b.mode == ConvolutionMode::Hybrid);
    REQUIRE (b.order == TrueStereoOrder::LL_RL_LR_RR);
    REQUIRE_THAT (b.splitS, WithinAbs (0.120, 1.0e-9));
    REQUIRE_THAT (b.processing.startMs, WithinAbs (10.0, 1.0e-6));
    REQUIRE_THAT (b.processing.lengthFraction, WithinAbs (0.5, 1.0e-6));
    REQUIRE (b.processing.reverse);
    REQUIRE_FALSE (b == convolutionBuildSpec (defaultValues().data()));
}

TEST_CASE ("Tempo sync: note divisions follow the host tempo", "[params]")
{
    auto v = defaultValues();
    v[(std::size_t) dlySync] = 1.0f;
    v[(std::size_t) dlyDivL] = 11.0f; // 1/4
    v[(std::size_t) dlyDivR] = 10.0f; // 1/8 dotted
    const auto e = mapToEngine (v.data(), 100.0, 48000.0);
    REQUIRE_THAT (e.delay.timeLeftS, WithinAbs (0.6, 1.0e-9));
    REQUIRE_THAT (e.delay.timeRightS, WithinAbs (0.45, 1.0e-9));
    v[(std::size_t) dlySync] = 0.0f;
    v[(std::size_t) dlyTimeL] = 333.0f;
    REQUIRE_THAT (mapToEngine (v.data(), 100.0, 48000.0).delay.timeLeftS, WithinAbs (0.333, 1.0e-6));
}

TEST_CASE ("Mapping is allocation-free", "[params][realtime]")
{
    const auto v = defaultValues();
    (void) mapToEngine (v.data(), 120.0, 48000.0); // static tables initialised
    zygote::test::ScopedAllocationCounter counter;
    for (int i = 0; i < 100; ++i)
        (void) mapToEngine (v.data(), 90.0 + i, 48000.0);
    REQUIRE (counter.allocations() == 0);
}

TEST_CASE ("v0.5 decay bands in dB/s: the band adds its rate to the decay at its centre", "[params][decayeq]")
{
    using namespace zygote::reverb::params;
    auto v = defaultValues();
    v[decB1On] = 1.0f;
    v[decB1Freq] = 1000.0f;
    v[decB1Scale] = 3.0f;
    v[decB1Rate] = 24.0f;
    // Multiplier (default): the scale as set, the rate ignored.
    REQUIRE (mapToEngine (v.data(), 120.0, 48000.0).late.decay.bands[0].scale == Catch::Approx (3.0));
    v[decBandUnit] = 1.0f;
    const auto e = mapToEngine (v.data(), 120.0, 48000.0);
    const double base = 60.0 / e.late.decay.baseTime (1000.0);
    REQUIRE (e.late.decay.bands[0].scale == Catch::Approx (base / (base + 24.0)));
    // The same rate with a longer Decay: the absolute change stays.
    v[decay] = 2.0f * v[decay];
    const auto longer = mapToEngine (v.data(), 120.0, 48000.0);
    const double base2 = 60.0 / longer.late.decay.baseTime (1000.0);
    REQUIRE (60.0 / (longer.late.decay.time (1000.0)) == Catch::Approx (base2 + 24.0).epsilon (1.0e-6));
    // Lengthening stops at 1 dB/s.
    v[decB1Rate] = -60.0f;
    const auto slow = mapToEngine (v.data(), 120.0, 48000.0);
    REQUIRE (60.0 / slow.late.decay.time (1000.0) >= 1.0 - 1.0e-9);
}

TEST_CASE ("v0.5 pre-delay follows the tempo when synchronised", "[params]")
{
    auto v = defaultValues();
    v[preDelaySync] = 1.0f;
    v[preDelayDiv] = 8.0f; // 1/8
    REQUIRE (mapToEngine (v.data(), 120.0, 48000.0).preDelayS == Catch::Approx (0.25));
    v[preDelayDiv] = 17.0f; // 1/1: longer than the line, clamped
    REQUIRE (mapToEngine (v.data(), 120.0, 48000.0).preDelayS == Catch::Approx (0.5));
    v[preDelaySync] = 0.0f;
    REQUIRE (mapToEngine (v.data(), 120.0, 48000.0).preDelayS == Catch::Approx (v[preDelay] * 1.0e-3));
}

TEST_CASE ("v0.5 modulation sources: LFO shapes, beat lock, envelope", "[params][modulation]")
{
    ModSources m;
    m.prepare (48000.0);
    ModSources::LfoSettings lfo[2];
    lfo[0].shape = ModSources::Sine;
    lfo[0].rateHz = 1.0;
    lfo[1].shape = ModSources::Triangle;
    lfo[1].rateHz = 2.0;
    double t = 0.0;
    for (int b = 0; b < 100; ++b) // 1 s in 480-sample blocks
    {
        m.advance (lfo, 0.01, 0.3, 0.0f, 480, 120.0, -1.0);
        t += 0.01;
        REQUIRE_THAT (m.lfo (0), WithinAbs (std::sin (2.0 * 3.14159265358979323846 * t), 1.0e-9));
        const double p2 = std::fmod (0.25 + 2.0 * t, 1.0);
        REQUIRE_THAT (m.lfo (1), WithinAbs (1.0 - 4.0 * std::abs (p2 - 0.5), 1.0e-9));
    }
    // Synchronised to a 1/4 note while the host plays: the phase is the beat position.
    lfo[0].sync = true;
    lfo[0].beats = 1.0;
    m.advance (lfo, 0.01, 0.3, 0.0f, 480, 120.0, 10.25);
    REQUIRE_THAT (m.lfo (0), WithinAbs (std::sin (2.0 * 3.14159265358979323846 * 0.25), 1.0e-9));
    // The envelope rises towards 1 at 0 dBFS and falls back.
    for (int b = 0; b < 100; ++b)
        m.advance (lfo, 0.01, 0.3, 1.0f, 480, 120.0, -1.0);
    REQUIRE (m.env() > 0.99);
    for (int b = 0; b < 300; ++b)
        m.advance (lfo, 0.01, 0.3, 0.0f, 480, 120.0, -1.0);
    REQUIRE (m.env() < 0.01);
    // Targets: continuous controls only, never the matrix's own, stable order.
    const auto& targets = modulationTargets();
    REQUIRE (! targets.empty());
    for (int i : targets)
    {
        const auto& s = specs()[(std::size_t) i];
        REQUIRE ((s.kind == Kind::Float || s.kind == Kind::Int));
        REQUIRE (s.id.rfind ("lfo", 0) != 0);
        REQUIRE (! (s.id.size() >= 4 && s.id.rfind ("mod", 0) == 0 && s.id[3] >= '1' && s.id[3] <= '9'));
    }
}

TEST_CASE ("Every routing preset is free of loops or guaranteed stable at the default settings, with every engine", "[parameters][routing]")
{
    auto z = std::make_unique<ZusteEngine>();
    z->prepare (48000.0, 256);
    for (int e = 0; e < 3; ++e)
        for (int preset = 0; preset < (int) RoutingPreset::Count; ++preset)
        {
            auto v = defaultValues();
            v[engine] = (float) e;
            const auto m = makeRoutingPreset ((RoutingPreset) preset);
            for (int s = 0; s <= kNumNodes; ++s)
                for (int d = 0; d <= kNumNodes; ++d)
                    if (const int idx = sendIndex (s, d); idx >= 0)
                        v[(std::size_t) idx] = (float) (100.0 * m.send (s, d));
            const int switches[] = { onEarly, onLate, onDelay, onPingPong, onChorus, onFlanger, onDiffusion, onConv };
            for (int n = 0; n < kNumNodes; ++n)
                v[(std::size_t) switches[n]] = m.enabled[(std::size_t) n] ? 1.0f : 0.0f;
            z->setSettings (mapToEngine (v.data(), 120.0, 48000.0));
            z->reset(); // (at rest: nothing is on its way from the preset before)
            const auto& r = z->getTelemetry().stability;
            INFO (routingPresetName ((RoutingPreset) preset) << ", engine " << e << ": bound " << r.gainBound << ", margin " << r.marginDb << " dB");
            using Status = StabilityReport::Status;
            CHECK ((r.status == Status::Acyclic || (r.status == Status::GuaranteedStable && r.marginDb >= 0.5)));
        }
}

TEST_CASE ("v0.5 assistant: kinds of sources and the settings they get", "[assistant]")
{
    const double fs = 48000.0;
    const int n = (int) (6.0 * fs);
    Random rng (77u);
    std::vector<float> drums ((std::size_t) n), pad ((std::size_t) n), voice ((std::size_t) n);
    // Drums: a noise hit every 250 ms (sharp attack, 60 ms decay).
    for (int i = 0; i < n; ++i)
    {
        const double t = std::fmod ((double) i / fs, 0.25);
        drums[(std::size_t) i] = (float) (0.8 * std::exp (-t / 0.06) * rng.nextBipolar());
    }
    // Pad: three sines with a slow swell.
    for (int i = 0; i < n; ++i)
    {
        const double t = (double) i / fs;
        pad[(std::size_t) i] = (float) (0.2 * (1.0 + 0.2 * std::sin (2.0 * 3.14159265 * 0.3 * t))
                                        * (std::sin (2.0 * 3.14159265 * 220.0 * t) + std::sin (2.0 * 3.14159265 * 277.0 * t)
                                           + std::sin (2.0 * 3.14159265 * 330.0 * t)));
    }
    // Voice-like: noise band-passed to 300 Hz..3 kHz (four one-poles each side), syllables at 4.5 per second.
    {
        double lo[4] {}, hi[4] {};
        const double kLo = 1.0 - std::exp (-2.0 * 3.14159265 * 3000.0 / fs), kHi = 1.0 - std::exp (-2.0 * 3.14159265 * 300.0 / fs);
        for (int i = 0; i < n; ++i)
        {
            double x = rng.nextBipolar();
            for (double& s : lo)
                x = s += kLo * (x - s);
            double y = x;
            for (double& s : hi)
            {
                s += kHi * (y - s);
                y -= s;
            }
            const double t = (double) i / fs, syllable = std::fmod (t * 4.5, 1.0);
            const double env = syllable < 0.6 ? std::sin (3.14159265 * syllable / 0.6) : 0.0;
            voice[(std::size_t) i] = (float) (4.0 * env * y);
        }
    }
    const auto d = analyseSource (drums, fs), p = analyseSource (pad, fs), v = analyseSource (voice, fs);
    INFO ("drums: " << d.kind << " crest " << d.crestDb << " onsets " << d.onsetsPerSecond << " voice " << d.voiceShare);
    INFO ("pad: " << p.kind << " crest " << p.crestDb << " onsets " << p.onsetsPerSecond);
    INFO ("voice: " << v.kind << " crest " << v.crestDb << " onsets " << v.onsetsPerSecond << " voice " << v.voiceShare);
    REQUIRE (d.valid);
    REQUIRE (d.kind == "drums");
    REQUIRE (p.kind == "sustained");
    REQUIRE (v.kind == "vocal");
    // Settings: every ID exists, every value inside its range; the voice gets the clarity controls.
    for (const auto* prof : { &d, &p, &v })
    {
        const auto s = suggestSettings (*prof, 120.0);
        REQUIRE (! s.values.empty());
        for (const auto& [id, value] : s.values)
        {
            const auto it = std::find_if (specs().begin(), specs().end(), [&] (const Spec& sp) { return sp.id == id; });
            INFO (id);
            REQUIRE (it != specs().end());
            REQUIRE (value >= it->min - 1.0e-4f);
            REQUIRE (value <= it->max + 1.0e-4f);
        }
    }
    // Every proposal sets the same dynamic controls, so it does not depend on the one applied before it.
    auto valueOf = [] (const Suggestion& s, const char* id) {
        const auto it = std::find_if (s.values.begin(), s.values.end(), [id] (const auto& kv) { return kv.first == id; });
        return it != s.values.end() ? it->second : -1.0f;
    };
    const auto sd = suggestSettings (d, 120.0), sp = suggestSettings (p, 120.0), sv = suggestSettings (v, 120.0);
    CHECK (valueOf (sv, "clrDeEss") > 0.0f);
    CHECK (valueOf (sd, "clrDeEss") == 0.0f);
    CHECK (valueOf (sd, "tgAmount") > 0.0f);
    CHECK (valueOf (sp, "tgAmount") == 0.0f);
    CHECK (valueOf (sp, "motion") > 0.0f);
    CHECK (valueOf (sv, "motion") == 0.0f);
    // Silence is not a source.
    REQUIRE_FALSE (analyseSource (std::vector<float> ((std::size_t) n, 0.0f), fs).valid);
}
