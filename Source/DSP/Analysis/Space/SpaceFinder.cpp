#include "DSP/Analysis/Space/SpaceFinder.h"

#include "DSP/Analysis/Rehearsal.h"
#include "DSP/Core/MathUtils.h"
#include "DSP/Engine/ParameterMapping.h"
#include "DSP/Eq/EqBand.h"

#include <algorithm>
#include <memory>
#include <optional>
#include <tuple>

namespace zygote::reverb::space
{
namespace
{
    namespace ps = zygote::reverb::params;
    constexpr int kOctaves = Room::kOctaves;
    constexpr double kCentre[kOctaves] { 63.0, 125.0, 250.0, 500.0, 1000.0, 2000.0, 4000.0, 8000.0, 16000.0 };
    constexpr double kLeastRoomDb = -33.0; // a room weaker than this is not worth copying

    double db (double energy) noexcept { return 10.0 * std::log10 (std::max (energy, 1.0e-15)); }
    double gain (double decibels) noexcept { return std::pow (10.0, 0.05 * decibels); }

    /** Bands of the tone correction: a low shelf, octave bells, a high shelf. */
    constexpr double kToneHz[8] { 90.0, 125.0, 250.0, 500.0, 1000.0, 2000.0, 4000.0, 7000.0 };
    constexpr int kWidthBand = 1; // the band that sets the width instead where Width cannot: its neighbours reach its octave
    double toneResponse (const std::array<double, 8>& g, double hz) noexcept
    {
        const double w = kTwoPi * hz / kRate;
        double sum = 0.0;
        for (int b = 0; b < 8; ++b)
        {
            const auto i = (std::size_t) b;
            if (std::abs (g[i]) < 1.0e-6)
                continue;
            const auto c = b == 0 ? svfLowShelf (kToneHz[b], 0.707, g[i], kRate) : b == 7 ? svfHighShelf (kToneHz[b], 0.707, g[i], kRate) : svfBell (kToneHz[b], 1.2, g[i], kRate);
            sum += 20.0 * std::log10 (std::abs (c.response (w)) + 1.0e-12);
        }
        return sum;
    }
    /** Gains of the bands that together give `wanted` dB at the octaves from 63 Hz to 8 kHz (least squares, a few rounds). */
    std::array<double, 8> toneFor (const std::array<double, kOctaves>& wanted, const std::array<double, kOctaves>& weight, bool leaveOne)
    {
        std::array<double, 8> g {};
        for (int round = 0; round < 40; ++round)
            for (int b = 0; b < 8; ++b)
            {
                if (leaveOne && b == kWidthBand)
                    continue;
                // The band's own octave (the shelves: the outer ones) decides, its neighbours have a say.
                double pull = 0.0, sum = 0.0;
                for (int o = 0; o < 8; ++o)
                {
                    const double near = std::exp (-2.0 * std::pow (std::log2 (kCentre[o] / (b == 0 ? 63.0 : b == 7 ? 8000.0 : kToneHz[b])), 2.0)) * weight[(std::size_t) o];
                    pull += near * (wanted[(std::size_t) o] - toneResponse (g, kCentre[o]));
                    sum += near;
                }
                if (sum > 1.0e-6)
                    g[(std::size_t) b] = std::clamp (g[(std::size_t) b] + 0.6 * pull / sum, -18.0, 12.0);
            }
        for (double& v : g)
            v = std::abs (v) < 0.4 ? 0.0 : std::round (10.0 * v) / 10.0;
        return g;
    }

} // namespace

// ================================================================================================== listening

Findings SpaceFinder::listen (const std::vector<std::vector<float>>& channels, double sampleRate, const Options& options, Cancel cancel, const Progress& progress)
{
    const ScopedFlushDenormals quick;
    auto say = [&] (double done, const char* words) {
        if (progress)
            progress (done, words);
    };
    found = {};
    settings = options;
    say (0.02, "Reading the recording");
    heard = Recording::from (channels, sampleRate, options.mostSeconds);
    found.seconds = heard.length() / kRate;
    found.stereo = heard.stereo;
    if (found.seconds < 3.0)
    {
        found.problem = "The recording is too short: at least three seconds are needed, ten are better.";
        return found;
    }
    double loudest = 0.0;
    for (const auto& c : heard.channel)
        for (const float v : c)
            loudest = std::max (loudest, (double) std::abs (v));
    if (loudest < 1.0e-6)
    {
        found.problem = "The recording is silent.";
        return found;
    }
    say (0.08, "Looking for repeats");
    found.echo = findEcho (heard, whitened (heard), cancel);
    if (cancelled (cancel))
        return found;
    say (0.28, "Listening for the direct sound");
    listenBehind (found.echo, {}, true, cancel);
    if (found.echo.found() && found.reverberant && ! cancelled (cancel))
    {
        found.echo.level = trueLevel (found.echo, withoutEcho (heard, found.echo), forRehearsal);
        listenBehind (found.echo, {}, true, cancel);
    }
    if (cancelled (cancel))
        return found;
    say (0.38, "Looking for a chorus or a flanger");
    found.sweep = findSweep (directOf, whitened (directOf), cancel); // (the room blurs what moves)
    if (cancelled (cancel))
        return found;
    if (found.sweep.found())
    {
        // Its mix as it is with the room. If only the dry sound went through it, and the room stands beside it, undoing it on the middle
        // alone leaves the simpler sound; and what the room hides of it is known from a sweep put there on purpose.
        say (0.60, "Measuring the room");
        const auto y = withoutEcho (heard, found.echo);
        Sweep middle = found.sweep;
        found.sweep = measuredSweep (y, found.sweep);
        middle.central = true;
        if (heard.stereo && ! cancelled (cancel))
            if (middle = measuredSweep (y, middle); middle.simpler > found.sweep.simpler)
                found.sweep = middle;
        listenBehind (found.echo, found.sweep, false, cancel);
        if (found.reverberant && ! cancelled (cancel))
        {
            if (std::abs (found.sweep.feedback) < 0.15) // (within what a room does to the measure)
                found.sweep.feedback = 0.0;
            found.sweep.mix = trueMix (found.sweep, withoutSweep (y, found.sweep), forRehearsal);
            listenBehind (found.echo, found.sweep, false, cancel);
        }
    }
    found.valid = ! cancelled (cancel);
    return found;
}

void SpaceFinder::listenBehind (Echo& echo, const Sweep& sweep, bool first, Cancel cancel)
{
    const auto rest = withoutSweep (withoutEcho (heard, echo), sweep);
    std::vector<float> share;
    const auto room = findRoom (rest, settings.neural, &share, cancel, &echo, first);
    if (cancelled (cancel))
        return;
    found.room = room;
    found.reverberant = room.wetDb > kLeastRoomDb;
    directOf = directSound (rest, share);
    forRehearsal = directSound (rest, share, true);
    if (echo.central || sweep.central) // the dry sound is in the middle: what is left at the sides is the room's, and the effects of the plug-in would repeat it
        for (std::size_t i = 0; i < forRehearsal.channel[0].size(); ++i)
            forRehearsal.channel[0][i] = forRehearsal.channel[1][i] = 0.5f * (forRehearsal.channel[0][i] + forRehearsal.channel[1][i]);
}

// ================================================================================================== settings

void SpaceFinder::shapeDecay (Plan& p) const
{
    // Decay, Low and High Decay give the shape as far as three bands can; the octaves of the decay EQ do the rest.
    std::array<double, kOctaves> want = p.t60, weight = found.room.heard;
    for (int o = 0; o < kOctaves; ++o) // an octave that is not heard follows its neighbour
        if (weight[(std::size_t) o] < 0.15)
            weight[(std::size_t) o] = 0.0;
    auto specOf = [] (const std::vector<double>& q) {
        DecaySpec d;
        d.t60Mid = std::exp (q[0]);
        d.t60Low = d.t60Mid * std::exp (q[1]);
        d.t60High = d.t60Mid * std::exp (q[2]);
        d.lowCrossoverHz = 250.0;
        d.highCrossoverHz = 4500.0;
        return d;
    };
    const auto q = minimise ({ std::log (std::clamp (want[4], 0.1, 20.0)), 0.0, -0.3 }, { 0.2, 0.2, 0.2 }, 160, [&] (const std::vector<double>& v) {
        const auto d = specOf (v);
        double e = 0.0;
        for (int o = 0; o < kOctaves; ++o)
            e += weight[(std::size_t) o] * std::pow (std::log (d.time (kCentre[o]) / want[(std::size_t) o]), 2.0);
        const double low = std::exp (v[1]), high = std::exp (v[2]);
        return e + 0.01 * (v[1] * v[1] + v[2] * v[2]) + 10.0 * (std::max (0.0, 0.25 / low - 1.0) + std::max (0.0, low / 4.0 - 1.0) + std::max (0.0, 0.1 / high - 1.0) + std::max (0.0, high / 2.0 - 1.0));
    });
    p.decay = std::clamp (std::exp (q[0]), 0.1, 30.0);
    p.lowDecay = std::clamp (std::exp (q[1]), 0.25, 4.0);
    p.highDecay = std::clamp (std::exp (q[2]), 0.1, 2.0);
    const auto base = specOf ({ std::log (p.decay), std::log (p.lowDecay), std::log (p.highDecay) });
    p.decayEq.fill (1.0);
    for (int o = 0; o < kOctaves; ++o)
        if (weight[(std::size_t) o] > 0.0)
        {
            const double r = std::clamp (want[(std::size_t) o] / base.time (kCentre[o]), 0.4, 2.5);
            p.decayEq[(std::size_t) o + 1] = std::abs (std::log (r)) < 0.03 ? 1.0 : r;
        }
    p.decayEq[0] = p.decayEq[1];
}

void SpaceFinder::prepareShapes (const Plan& p, Cancel cancel)
{
    // A click through every model at a few sizes, first reflections and tail apart.
    shapes.clear();
    for (int a = 0; a < 6; ++a)
        for (const double size : { 12.0, 30.0, 48.0, 66.0, 86.0 })
        {
            Shape s;
            s.algorithm = a;
            s.size = size;
            shapes.push_back (s);
        }
    Recording click;
    click.channel[0].assign (18432, 0.0f);
    click.channel[0][0] = 1.0f;
    // Direct sound: a click in both channels.
    std::array<double, kOctaves> direct {};
    {
        Recording both = click;
        both.stereo = true;
        both.channel[1] = both.channel[0];
        for (const auto& row : energySteps (both))
            for (int o = 0; o < kOctaves; ++o)
                direct[(std::size_t) o] += row[(std::size_t) o];
    }
    Findings only = found;
    only.echo = {};
    only.sweep = {};
    forEach ((int) shapes.size() * 2, kThreads, [&] (int k) {
        if (cancelled (cancel))
            return;
        auto& s = shapes[(std::size_t) (k / 2)];
        Plan q = p;
        q.algorithm = s.algorithm;
        q.size = s.size;
        q.preDelayMs = 0.0;
        q.earlyDb = 0.0;
        q.reverbDb = 0.0;
        q.toneDb.fill (0.0);
        q.echo = {}; // (the room alone)
        q.sweep = {};
        auto v = ps::defaultValues();
        for (const auto& [index, value] : values (only, q, {}))
            v[(std::size_t) index] = value;
        v[ps::dry] = -60.0f;
        v[ps::modulation] = 0.0f;
        v[k % 2 == 0 ? ps::onLate : ps::onEarly] = 0.0f;
        const auto steps = energySteps (rehearse (click, v, 120.0, cancel));
        auto& out = k % 2 == 0 ? s.early : s.late;
        for (int o = 0; o < 4; ++o)
        {
            auto& part = out[(std::size_t) o];
            double last = 0.0;
            for (std::size_t t = 0; t < steps.size(); ++t)
            {
                // Step t of the click lies between the moments t - 1 and t (they are 10.7 ms wide and overlap).
                const double e = steps[t][(std::size_t) (o + 3)] / direct[(std::size_t) (o + 3)];
                for (const auto& [to, weight] : { std::pair { -2, 0.1 }, { -1, 0.4 }, { 0, 0.4 }, { 1, 0.1 } })
                    part[(std::size_t) std::clamp ((int) t + to, 0, Room::kMoments - 1)] += weight * e;
                last += t + 16 >= steps.size() ? e : 0.0;
            }
            if (k % 2 == 1) // the rendering stops after 0.4 s, the tail goes on
                part.back() += last * p.t60[(std::size_t) (o + 3)] / (6.0 * std::log (10.0) * 16.0 * 256.0 / kRate);
        }
    });
}

SpaceFinder::Moments SpaceFinder::shapeAt (const Shape& s, double preDelayMs, double earlyDb, std::array<double, 4>* levels) const
{
    const double steps = preDelayMs / Arrival::kStepMs, g = std::pow (10.0, 0.1 * earlyDb);
    const int whole = (int) steps;
    const double part = steps - whole;
    double wantedSum = 1.0e-30;
    for (int o = 3; o < 7; ++o)
        wantedSum += found.room.level (o);
    Moments m {};
    for (std::size_t o = 0; o < 4; ++o)
    {
        Moments e;
        double sum = 0.0;
        for (std::size_t k = 0; k < e.size(); ++k)
        {
            e[k] = g * s.early[o][k] + s.late[o][k];
            sum += e[k];
        }
        if (levels != nullptr)
            (*levels)[o] = sum;
        const double weight = found.room.level ((int) o + 3) / (wantedSum * (sum + 1.0e-30));
        for (int k = 0; k < Room::kMoments; ++k)
        {
            m[(std::size_t) std::min (k + whole, Room::kMoments - 1)] += weight * (1.0 - part) * e[(std::size_t) k];
            m[(std::size_t) std::min (k + whole + 1, Room::kMoments - 1)] += weight * part * e[(std::size_t) k];
        }
    }
    return m;
}

void SpaceFinder::chooseStructure (Plan& p, const Moments& wanted, bool keep) const
{
    // Distance of Hellinger between the two distributions over time, a little smoothed.
    auto roots = [] (const Moments& m) {
        Moments r;
        for (int k = 0; k < Room::kMoments; ++k)
        {
            const auto at = [&] (int i) { return m[(std::size_t) std::clamp (i, 0, Room::kMoments - 2)]; };
            r[(std::size_t) k] = std::sqrt (std::max (0.0, k == Room::kMoments - 1 ? m.back() : 0.25 * at (k - 1) + 0.5 * at (k) + 0.25 * at (k + 1)));
        }
        return r;
    };
    const auto want = roots (wanted);
    struct Choice
    {
        double distance = 1.0e30, preDelayMs = 0.0, earlyDb = 0.0;
    };
    std::vector<Choice> best (shapes.size());
    forEach ((int) shapes.size(), kThreads, [&] (int i) {
        const auto& s = shapes[(std::size_t) i];
        const bool same = s.algorithm == p.algorithm && std::abs (s.size - p.size) < 0.1;
        if (keep && ! same)
            return;
        double early = 0.0;
        for (const auto& row : s.early)
            for (const double v : row)
                early += v;
        const bool plain = early < 1.0e-9; // a plate has no first reflections
        auto& b = best[(std::size_t) i];
        for (double pre = 0.0; pre <= 160.0; pre += 0.5 * Arrival::kStepMs)
            for (double balance = plain ? 0.0 : -15.0; balance <= (plain ? 0.0 : 9.0); balance += 1.5)
            {
                const auto m = roots (shapeAt (s, pre, balance));
                double d = 0.0;
                for (int k = 0; k < Room::kMoments; ++k)
                    d += 0.5 * std::pow (m[(std::size_t) k] - want[(std::size_t) k], 2.0);
                d += 0.0001 * balance * balance + 0.002 * std::pow ((s.size - 50.0) / 50.0, 2.0); // (nothing extreme without a reason)
                if (d < b.distance)
                    b = { d, pre, balance };
            }
    });
    std::size_t first = 0;
    for (std::size_t i = 1; i < best.size(); ++i)
        if (best[i].distance < best[first].distance)
            first = i;
    if (best[first].distance > 1.0e29)
        return;
    p.algorithm = shapes[first].algorithm;
    p.size = shapes[first].size;
    p.preDelayMs = best[first].preDelayMs;
    p.earlyDb = best[first].earlyDb;
}

std::vector<std::pair<int, float>> SpaceFinder::values (const Findings& f, const Plan& p, const Choice& c, const std::vector<float>* own)
{
    std::vector<std::pair<int, float>> v;
    auto entry = [&v] (int index) { return std::find_if (v.begin(), v.end(), [index] (const auto& e) { return e.first == index; }); };
    auto set = [&] (int index, double value) { // (the last word counts)
        const auto& s = ps::specs()[(std::size_t) index];
        const auto within = (float) std::clamp (value, (double) s.min, (double) s.max);
        if (const auto at = entry (index); at != v.end())
            at->second = within;
        else
            v.emplace_back (index, within);
    };
    auto send = [&set] (int source, int destination, double percent) { set (ps::sendIndex (source, destination), percent); };
    auto of = [own] (int index) { return own != nullptr ? (double) (*own)[(std::size_t) index] : (double) ps::specs()[(std::size_t) index].def; };

    // Whose the nodes are. A part that is chosen becomes what it is on the recording: if there is nothing of the kind on it, it is switched
    // off. A part that is not chosen stays as its user has it, and sounds as before.
    constexpr int kEr = (int) Node::EarlyReflections, kLate = (int) Node::LateTail, kDelay = (int) Node::Delay, kPing = (int) Node::PingPong, kChorus = (int) Node::Chorus, kFlanger = (int) Node::Flanger;
    constexpr int kSwitch[kNumNodes] { ps::onEarly, ps::onLate, ps::onDelay, ps::onPingPong, ps::onChorus, ps::onFlanger, ps::onDiffusion, ps::onConv };
    const bool taken[kNumNodes] { c.space, c.space, c.echo, c.echo, c.sweep, c.sweep, c.space, c.space }; // (a second room, or a diffuser before the output, would lie on top of the copy)
    for (int node = 0; node < kNumNodes; ++node)
        if (taken[node])
            set (kSwitch[node], 0);
    auto plays = [&] (int node) {
        const auto at = entry (kSwitch[node]);
        return at != v.end() ? at->second > 0.5f : own != nullptr && of (kSwitch[node]) > 0.5;
    };
    const bool reverb = f.reverberant, room = reverb && (c.space || c.tail || c.tone || c.width || c.level), echo = c.echo && p.echo.found(), sweep = c.sweep && p.sweep.found();
    const bool flanger = sweep && p.sweep.isFlanger(), chorus = sweep && ! flanger;

    if (reverb && c.space)
    {
        set (ps::engine, 0);
        set (ps::onEarly, 1);
        set (ps::onLate, 1);
        set (ps::algorithm, p.algorithm);
        set (ps::size, p.size);
        set (ps::preDelaySync, 0);
        set (ps::preDelay, std::round (10.0 * p.preDelayMs) / 10.0);
        for (const int i : { ps::earlyShape, ps::earlyDistance, ps::earlySpread, ps::earlyDamping, ps::erMicPattern, ps::erScatter, ps::diffusion, ps::modulation, ps::modRate, ps::motion })
            set (i, ps::specs()[(std::size_t) i].def);
        send (kInputSource, kEr, 100);
        send (kInputSource, kLate, 100);
        send (kEr, kLate, 100.0 * ps::defaultSend (kEr, kLate));
        send (kEr, kWetOutput, 100);
        send (kLate, kWetOutput, 100);
    }
    if (reverb && c.tail)
    {
        set (ps::decay, p.decay);
        set (ps::lowDecay, p.lowDecay);
        set (ps::highDecay, p.highDecay);
        set (ps::lowCross, 250);
        set (ps::highCross, 4500);
        for (int k = 0; k < 10; ++k)
            set (ps::decEq01 + k, p.decayEq[(std::size_t) k]);
        for (const int i : { ps::decB1On, ps::decB2On, ps::slopes, ps::freeze, ps::shimAmount, ps::gateOn, ps::toneCorrection, ps::adDepth })
            set (i, 0);
    }
    if (c.tone)
    {
        set (ps::wetLowCut, 20);
        set (ps::wetHighCut, 20000);
        for (const int i : { ps::clrDeEss, ps::clrMud, ps::vinOn })
            set (i, 0);
        set (ps::eqOnIndex ((int) ps::EqSlot::Input), 0);
        set (ps::eqOnIndex ((int) ps::EqSlot::Output), 0);
        set (ps::geqIndex ((int) ps::GeqSlot::Input, ps::GeqField::Bands), 0);
        set (ps::geqIndex ((int) ps::GeqSlot::Output, ps::GeqField::Bands), 0);
    }
    if (reverb && c.tone)
    {
        const bool narrows = p.ownWidth && c.width && f.stereo;
        const bool any = narrows || std::any_of (p.toneDb.begin(), p.toneDb.end(), [] (double g) { return g != 0.0; });
        for (const auto slot : { ps::EqSlot::Early, ps::EqSlot::Late })
        {
            set (ps::eqOnIndex ((int) slot), any ? 1 : 0);
            for (int b = 0; b < 8; ++b)
            {
                if (narrows && b == kWidthBand) // the sides alone, all of them: a shelf that begins at 20 Hz
                {
                    set (ps::eqBandIndex ((int) slot, b, ps::EqField::On), 1);
                    set (ps::eqBandIndex ((int) slot, b, ps::EqField::Type), (int) EqBandType::HighShelf);
                    set (ps::eqBandIndex ((int) slot, b, ps::EqField::Freq), 20);
                    set (ps::eqBandIndex ((int) slot, b, ps::EqField::Gain), std::round (200.0 * std::log10 (std::max (p.width, 1.0) / 100.0)) / 10.0);
                    set (ps::eqBandIndex ((int) slot, b, ps::EqField::Q), 0.707);
                    set (ps::eqBandIndex ((int) slot, b, ps::EqField::Stereo), (int) EqStereoMode::Side);
                    continue;
                }
                const double g = p.toneDb[(std::size_t) b];
                set (ps::eqBandIndex ((int) slot, b, ps::EqField::On), g != 0.0 ? 1 : 0);
                set (ps::eqBandIndex ((int) slot, b, ps::EqField::Type), (int) (b == 0 ? EqBandType::LowShelf : b == 7 ? EqBandType::HighShelf : EqBandType::Bell));
                set (ps::eqBandIndex ((int) slot, b, ps::EqField::Freq), kToneHz[b]);
                set (ps::eqBandIndex ((int) slot, b, ps::EqField::Gain), g);
                set (ps::eqBandIndex ((int) slot, b, ps::EqField::Q), b == 0 || b == 7 ? 0.707 : 1.2);
                set (ps::eqBandIndex ((int) slot, b, ps::EqField::Stereo), 0);
            }
        }
    }
    if (c.width && f.stereo)
    {
        set (ps::width, reverb && ! (p.ownWidth && c.tone) ? p.width : 100.0);
        set (ps::bassMono, 0);
    }

    // Levels. Wet carries the loudest part, the others are set against it: the tail with Tail Level, the effects with their way out. A
    // flanger is the whole sound, direct part included: it goes through at 0 dB, and Dry is off.
    const double echoDb = echo ? 20.0 * std::log10 (std::max (p.echo.level, 1.0e-4)) : -200.0, chorusDb = chorus ? 20.0 * std::log10 (std::max (std::abs (p.sweep.mix), 1.0e-4)) : -200.0;
    const double reverbDb = room ? p.reverbDb : -200.0;
    const bool ownLevel = ! (reverb && (c.level || c.space)); // of the first reflections and the tail
    // How the direct sound of the user goes: by Dry, or through a flanger with Dry all the way down. If that flanger goes, Dry has to come back.
    // With both down the plug-in is on a send, where the direct sound must not come through it.
    const auto carried = own != nullptr ? ps::soundThroughFlanger (own->data()) : std::nullopt;
    const bool onSend = own != nullptr && of (ps::dry) <= -59.9 && ! carried, freed = carried && c.sweep && ! flanger;
    // What stays its user's stays as loud against the direct sound as it was, wherever Wet and Dry go; also what came out through a diffuser that
    // is taken away.
    constexpr int kDiffuser = (int) Node::Diffusion;
    const double before = of (ps::wet) - (carried ? *carried : onSend ? 0.0 : of (ps::dry));
    auto wayOut = [&] (int node) {
        const double through = taken[kDiffuser] && of (ps::onDiffusion) > 0.5 && node != kDiffuser ? 0.01 * of (ps::sendIndex (node, kDiffuser)) * of (ps::sendIndex (kDiffuser, kWetOutput)) : 0.0;
        return std::min (100.0, of (ps::sendIndex (node, kWetOutput)) + through);
    };
    auto stays = [&] (int node) { return own != nullptr && ! taken[node] && plays (node) && wayOut (node) > 0.0 && (ownLevel || (node != kEr && node != kLate)); };
    const bool sets = (room || echo || sweep || freed) && (c.level || flanger || freed); // Wet and Dry
    double wet = std::max ({ reverbDb, echoDb, chorusDb, flanger ? 0.0 : -200.0 });
    for (int node = 0; node < kNumNodes; ++node)
        if (sets && stays (node))
            wet = std::max (wet, before);
    const bool any = wet > -100.0;
    wet = std::clamp (wet, -60.0, 6.0);
    if (sets)
    {
        if (any)
            set (ps::wet, std::round (10.0 * wet) / 10.0);
        if (! onSend)
            set (ps::dry, flanger || (carried && ! freed) ? -60.0 : 0.0);
        for (const int i : { ps::duckRange, ps::tgAmount, ps::gateOn })
            set (i, 0);
    }
    for (int node = 0; node < kNumNodes; ++node)
        if (stays (node))
            if (const double now = wayOut (node), then = now * (sets ? gain (before - wet) : 1.0); then != of (ps::sendIndex (node, kWetOutput)))
                send (node, kWetOutput, then);
    if (! ownLevel)
        for (const auto& [control, node, level] : { std::tuple { ps::lateLevel, kLate, reverbDb - wet }, { ps::earlyLevel, kEr, reverbDb - wet + p.earlyDb } })
        {
            const double within = std::clamp (level, -24.0, 12.0);
            set (control, within);
            if (level < within) // (what lies below the end of the control goes to the way out)
                send (node, kWetOutput, (c.space ? 100.0 : of (ps::sendIndex (node, kWetOutput))) * gain (level - within));
        }

    auto round = [] (double x) { return std::round (x * 1000.0) / 1000.0; };
    if (echo)
    {
        const int node = p.echo.kind == Echo::Kind::Delay ? kDelay : kPing;
        set (kSwitch[node], 1);
        if (node == kDelay)
        {
            set (ps::dlyMode, 0);
            set (ps::dlySync, 0);
            set (ps::dlyTimeL, round (p.echo.timeMs[0]));
            set (ps::dlyTimeR, round (p.echo.timeMs[1]));
            set (ps::dlyFeedback, 100.0 * p.echo.feedback);
            set (ps::dlyLowCut, p.echo.lowCutHz);
            set (ps::dlyHighCut, p.echo.highCutHz);
            for (const int i : { ps::dlyCross, ps::dlyDrive, ps::dlyDiffusion, ps::dlyWow, ps::dlyFlutter, ps::dlyDuck, ps::dlyFreeze, ps::dlyReverse, ps::dlyPitch })
                set (i, 0);
        }
        else
        {
            set (ps::ppInput, p.echo.rightFirst ? 1 : 0);
            set (ps::ppStages, 2);
            set (ps::ppSync, 0);
            set (ps::ppTime, round (p.echo.timeMs[0]));
            set (ps::ppFeedback, 100.0 * p.echo.feedback);
            set (ps::ppWidth, 100.0 * p.echo.width);
            set (ps::ppLowCut, p.echo.lowCutHz);
            set (ps::ppHighCut, p.echo.highCutHz);
            for (const int i : { ps::ppAsym, ps::ppMono, ps::ppDiffusion, ps::ppMod, ps::ppFreeze })
                set (i, 0);
        }
        set (ps::eqOnIndex ((int) ps::EqSlot::Delay), 0);
        set (ps::eqOnIndex ((int) ps::EqSlot::Feedback), 0);
        // The repeats go into the room as well, as strong as they are heard, or past it.
        const double percent = reverb && p.echo.throughRoom ? 100.0 * std::min (1.0, p.echo.level) : 0.0;
        send (node, kEr, percent);
        send (node, kLate, percent);
        send (kInputSource, node, 100);
        send (node, kWetOutput, 100.0 * std::min (1.0, gain (echoDb - wet)));
    }
    if (chorus)
    {
        set (ps::onChorus, 1);
        set (ps::choMode, 1);
        set (ps::choVoices, 1);
        set (ps::choDelay, round (p.sweep.centreMs));
        set (ps::choDepth, round (p.sweep.depthMs));
        set (ps::choRate, p.sweep.rateHz);
        set (ps::choShape, p.sweep.triangle ? 1 : 0);
        set (ps::choRandom, 0);
        set (ps::choSpread, 0);
        set (ps::choStereo, 100);
        set (ps::choPhase, 360.0 * std::abs (p.sweep.stereoPhase));
        set (ps::choFeedback, std::abs (p.sweep.feedback) < 0.03 ? 0.0 : 100.0 * p.sweep.feedback);
        set (ps::modLowDepth, 100);
        send (kInputSource, kChorus, 100);
        send (kChorus, kWetOutput, 100.0 * std::min (1.0, gain (chorusDb - wet)));
    }
    if (flanger)
    {
        set (ps::onFlanger, 1);
        set (ps::flaMode, 0);
        set (ps::flaManual, round (p.sweep.centreMs));
        set (ps::flaDepth, 100.0 * p.sweep.depthMs / std::max (p.sweep.centreMs, 0.05));
        set (ps::flaRate, p.sweep.rateHz);
        set (ps::flaShape, p.sweep.triangle ? 1 : 0);
        set (ps::flaFeedback, std::abs (p.sweep.feedback) < 0.03 ? 0.0 : 100.0 * p.sweep.feedback);
        set (ps::flaMix, 100.0 * p.sweep.mix);
        set (ps::flaPhase, 360.0 * std::abs (p.sweep.stereoPhase));
        set (ps::modLowDepth, 100);
        send (kInputSource, kFlanger, 100);
        send (kFlanger, kWetOutput, 100.0 * gain (-wet));
    }

    // Between the parts nothing passes that does not on the recording: no reverb into the chorus, no chorus into the room. (What its user keeps
    // may go on feeding the room.)
    for (int to = 0; to < kNumNodes; ++to)
        for (int from = 0; from < kNumNodes; ++from)
            if (const int index = from != to ? ps::sendIndex (from, to) : -1; index >= 0 && taken[to] && plays (to) && plays (from) && entry (index) == v.end())
                if (taken[from] || (to != kEr && to != kLate))
                    set (index, 0);
    // And no slot of the modulation matrix moves what the copy has set.
    for (int slot = 0; slot < ps::kModSlots && own != nullptr; ++slot)
    {
        const auto& targets = ps::modulationTargets();
        const auto target = (std::size_t) std::max (0.0, std::round (of (ps::modTargetIndex (slot))));
        if (of (ps::modSourceIndex (slot)) > 0.5 && of (ps::modAmountIndex (slot)) != 0.0 && target < targets.size() && entry (targets[target]) != v.end())
            set (ps::modAmountIndex (slot), 0);
    }
    return v;
}

Recording SpaceFinder::played (const Plan& p, Cancel cancel) const
{
    auto v = ps::defaultValues();
    v[ps::onEarly] = v[ps::onLate] = 0.0f;
    v[ps::wet] = 0.0f;
    v[ps::dry] = 0.0f;
    Findings f = found;
    for (const auto& [index, value] : values (f, p, {}))
        v[(std::size_t) index] = value;
    // Softly: the loop of the delay rounds off what is loud, and a rounded echo cannot be taken off again exactly.
    constexpr float kSoft = 1.0f / 32.0f;
    Recording x = forRehearsal;
    for (auto& c : x.channel)
        for (float& u : c)
            u *= kSoft;
    auto y = rehearse (x, v, 120.0, cancel);
    for (auto& c : y.channel)
        for (float& u : c)
            u /= kSoft;
    if (! heard.stereo) // one microphone hears one side
    {
        y.stereo = false;
        y.channel[1].clear();
    }
    return y;
}

Plan SpaceFinder::plan (Cancel cancel, const Progress& progress)
{
    const ScopedFlushDenormals quick;
    auto say = [&] (double done, const char* words) {
        if (progress)
            progress (done, words);
    };
    Plan p;
    if (! found.valid)
        return p;
    p.echo = found.echo;
    p.sweep = found.sweep;
    p.t60 = found.room.t60;
    p.ownWidth = found.reverberant && found.stereo && (p.echo.found() || p.sweep.found());
    std::array<double, kOctaves> wantedDb {}, tone {};
    double weightSum = 0.0;
    for (int o = 0; o < kOctaves; ++o)
    {
        wantedDb[(std::size_t) o] = db (found.room.level (o));
        weightSum += o >= 1 && o < 8 ? found.room.heard[(std::size_t) o] : 0.0;
    }
    /** Wet level at which a model is as loud as the room on the recording. */
    auto levelFor = [this, &wantedDb] (const Plan& q) {
        double sum = 0.0;
        for (const auto& shape : shapes)
            if (shape.algorithm == q.algorithm && std::abs (shape.size - q.size) < 0.1)
            {
                std::array<double, 4> levels {};
                (void) shapeAt (shape, q.preDelayMs, q.earlyDb, &levels);
                for (std::size_t o = 0; o < 4; ++o)
                    sum += 0.25 * (wantedDb[o + 3] - db (levels[o]));
            }
        return sum;
    };
    // Its effects are known, and taken off exactly. (Our own LFO starts at the beginning of its course.)
    Sweep moving = p.sweep;
    moving.phase = 0.0;
    moving.stereoPhase = std::abs (moving.stereoPhase);
    if (! found.reverberant)
    {
        // Effects alone: the plug-in plays, and they are measured again.
        say (0.80, "Checking");
        const auto y = played (p, cancel);
        double off = 0.0;
        if (p.echo.found())
        {
            const auto e = measuredEcho (y, p.echo);
            off += 0.05 * std::abs (20.0 * std::log10 (std::max (e.level, 1.0e-3) / std::max (p.echo.level, 1.0e-3))) + 0.5 * std::abs (e.feedback - p.echo.feedback);
        }
        if (moving.found())
            off += 0.5 * std::abs (measuredSweep (withoutEcho (y, p.echo), moving).mix - moving.mix);
        p.match = std::exp (-off);
        p.valid = ! cancelled (cancel);
        say (1.0, "Done");
        return p;
    }
    shapeDecay (p);
    say (0.66, "Choosing the room");
    prepareShapes (p, cancel);
    if (cancelled (cancel))
        return p;
    chooseStructure (p, found.room.arrival, false);
    p.reverbDb = levelFor (p);
    p.width = found.stereo ? std::clamp (100.0 * found.room.width, 0.0, 200.0) : 100.0;
    Moments wanted = found.room.arrival;
    // The plug-in plays, the same ears listen, and what differs is corrected.
    constexpr int kRounds = 3;
    Plan best;
    for (int round = 0; round <= kRounds && ! cancelled (cancel); ++round)
    {
        say (0.74 + 0.25 * round / (kRounds + 1.0), round < kRounds ? "Comparing with the plug-in" : "Checking");
        const Room r = findRoom (withoutSweep (withoutEcho (played (p, cancel), p.echo), moving), settings.neural, nullptr, cancel, &p.echo);

        // How close?
        double decayError = 0.0, levelError = 0.0;
        std::array<double, kOctaves> decayOff {}, levelOff {};
        for (int o = 0; o < kOctaves; ++o)
        {
            const auto at = (std::size_t) o;
            decayOff[at] = std::log (found.room.t60[at] / std::max (r.t60[at], 0.01));
            levelOff[at] = wantedDb[at] - db (r.level (o));
            if (o >= 1 && o < 8 && weightSum > 0.0)
            {
                decayError += found.room.heard[at] * std::abs (decayOff[at]) / weightSum;
                levelError += found.room.heard[at] * std::abs (levelOff[at]) / weightSum;
            }
        }
        double arrivalError = 0.0;
        for (std::size_t k = 0; k < wanted.size(); ++k)
            arrivalError += 0.5 * std::pow (std::sqrt (found.room.arrival[k]) - std::sqrt (r.arrival[k]), 2.0);
        const double match = std::exp (-(1.6 * decayError + 0.10 * levelError + 0.6 * arrivalError));
        if (round == 0 || match > best.match)
        {
            p.match = match;
            p.playedT60 = r.t60;
            for (int o = 0; o < kOctaves; ++o)
                p.playedDb[(std::size_t) o] = db (r.level (o));
            p.decayErrorPercent = 100.0 * (std::exp (decayError) - 1.0);
            p.levelErrorDb = levelError;
            best = p;
            best.valid = true;
        }
        if (round == kRounds)
        {
            p = best;
            break;
        }

        // Corrections, a little careful.
        double mean = 0.0;
        for (int o = 0; o < kOctaves; ++o)
        {
            const auto at = (std::size_t) o;
            p.t60[at] = std::clamp (p.t60[at] * std::exp (0.85 * std::clamp (decayOff[at], -0.5, 0.5) * found.room.heard[at]), 0.08, 25.0);
            tone[at] += 0.85 * std::clamp (levelOff[at], -9.0, 9.0) * found.room.heard[at];
            if (o >= 1 && o < 8)
                mean += found.room.heard[at] * tone[at] / std::max (weightSum, 1.0e-6);
        }
        for (double& t : tone)
            t -= mean;
        p.reverbDb = std::clamp (p.reverbDb + mean, -45.0, 12.0);
        tone[0] = found.room.heard[0] > 0.3 ? tone[0] : tone[1];
        p.toneDb = toneFor (tone, found.room.heard, p.ownWidth);
        // When the energy arrives. What was heard on the plug-in and is not what it does is an error of the ears, and as such it is also in
        // what was heard on the recording.
        for (const auto& shape : shapes)
            if (shape.algorithm == p.algorithm && std::abs (shape.size - p.size) < 0.1)
            {
                const auto does = shapeAt (shape, p.preDelayMs, p.earlyDb);
                double sum = 1.0e-30;
                for (std::size_t k = 0; k < wanted.size(); ++k)
                {
                    wanted[k] = std::max (0.0, found.room.arrival[k] - 0.8 * (r.arrival[k] - does[k]));
                    sum += wanted[k];
                }
                for (double& v : wanted)
                    v /= sum;
                break;
            }
        const double levelBefore = levelFor (p);
        chooseStructure (p, wanted, round > 0);
        p.reverbDb = std::clamp (p.reverbDb + levelFor (p) - levelBefore, -45.0, 12.0);
        if (found.stereo && r.width > 0.02)
            p.width = std::clamp (p.width * std::pow (std::clamp (found.room.width / r.width, 0.5, 2.0), 0.9), 0.0, 200.0);
        shapeDecay (p);
    }
    say (1.0, "Done");
    p.valid = ! cancelled (cancel);
    return p;
}
} // namespace zygote::reverb::space
