#include "DSP/Analysis/Advisor.h"

#include "DSP/Analysis/Space/Ear.h"
#include "DSP/Core/MathUtils.h"
#include "DSP/Engine/ParameterMapping.h"

#include <algorithm>
#include <cmath>
#include <mutex>
#include <tuple>

namespace zygote::reverb
{
namespace
{
    namespace ps = params;
    using space::Energies;

    double db (double energy) noexcept { return 10.0 * std::log10 (std::max (energy, 1.0e-15)); }
    double timeAt (int index) noexcept { return 0.12 * std::pow (1.19, index); } // 0.12 .. 13 s

    double centreOf (int band) noexcept { return band == 0 ? 63.0 : 88.4 * std::exp2 ((band - 0.5) / 3.0); }

    /** K weighting of BS.1770 as a gain of energy (its two filters, from their analogue prototypes). */
    double kWeight (double hz) noexcept
    {
        const double w = hz / 38.135, shelf = hz / 1681.97;
        const double high = std::pow (w, 4.0) / (std::pow (1.0 - w * w, 2.0) + std::pow (w / 0.50033, 2.0));
        constexpr double g = 1.58486, q = 0.70718; // +4 dB above 1.7 kHz
        const double s2 = shelf * shelf, up = std::pow (1.0 - g * s2, 2.0) + s2 * g / (q * q), down = std::pow (1.0 - s2, 2.0) + s2 / (q * q);
        return high * up / down;
    }

    const char* const kModelNames[] = { "Room", "Chamber", "Hall", "Cathedral", "Plate", "Ambience" };

    std::string number (double v, int decimals)
    {
        char text[32];
        std::snprintf (text, sizeof text, "%.*f", decimals, v);
        return text;
    }
} // namespace

const std::vector<Advisor::Model>& Advisor::models()
{
    static std::mutex making;
    static std::vector<Model> all;
    const std::lock_guard<std::mutex> lock (making);
    if (! all.empty())
        return all;
    constexpr double kDecay = 1.6;
    std::vector<Model> made;
    for (int a = 0; a < 6; ++a)
        for (const double size : { 25.0, 45.0, 65.0, 85.0 })
        {
            Model m;
            m.algorithm = a;
            m.size = size;
            made.push_back (m);
        }
    space::Recording click;
    click.stereo = true;
    for (auto& c : click.channel)
    {
        c.assign (36864, 0.0f);
        c[0] = 1.0f;
    }
    std::array<double, kRehearsalOctaves> unit {};
    for (const auto& row : energySteps (click))
        for (std::size_t o = 0; o < unit.size(); ++o)
            unit[o] += row[o];
    space::forEach ((int) made.size() * 2, space::kThreads, [&] (int k) {
        auto& m = made[(std::size_t) (k / 2)];
        auto v = ps::defaultValues();
        v[ps::algorithm] = (float) m.algorithm;
        v[ps::size] = (float) m.size;
        v[ps::decay] = (float) kDecay;
        v[ps::lowDecay] = v[ps::highDecay] = 1.0f;
        v[ps::preDelay] = v[ps::modulation] = v[ps::wet] = 0.0f;
        v[ps::dry] = -60.0f;
        v[k % 2 == 0 ? ps::onLate : ps::onEarly] = 0.0f;
        const auto steps = energySteps (rehearse (click, v));
        double all4 = 0.0, tenth = 0.0;
        std::array<double, kRehearsalOctaves> e {};
        for (const auto& row : steps)
            for (std::size_t o = 0; o < e.size(); ++o)
                e[o] += row[o];
        for (int o = 3; o < 7; ++o)
            all4 += e[(std::size_t) o];
        double at = 0.0;
        for (std::size_t t = 0; t < steps.size() && all4 > 0.0; ++t)
        {
            for (int o = 3; o < 7; ++o)
                tenth += steps[t][(std::size_t) o];
            at = 1000.0 * ((double) t + 0.5) * 256.0 / space::kRate;
            if (tenth >= (k % 2 == 0 ? 0.5 : 0.05) * all4)
                break;
        }
        for (std::size_t o = 0; o < e.size(); ++o)
            (k % 2 == 0 ? m.early : m.tail)[o] = e[o] / unit[o] / (k % 2 == 0 ? 1.0 : kDecay);
        (k % 2 == 0 ? m.earlyMs : m.tailMs) = at;
    });
    all = std::move (made);
    return all;
}

bool Advisor::listen (const std::vector<float>& played, double sampleRate, double bpm, const std::vector<float>& present, space::Cancel cancel)
{
    const ScopedFlushDenormals quick;
    auto mono = played;
    for (float& v : mono) // (what is no number is no sound)
        if (! std::isfinite (v))
            v = 0.0f;
    source = analyseSource (mono, sampleRate);
    tempo = std::clamp (bpm, 40.0, 240.0);
    now = present;
    decayFound.fill (0.0);
    weighed = 0;
    if (! source.valid)
        return false;
    // (space::Recording brings the level to a common one, which must not happen to the setting's own compressors: undone.)
    heard = space::Recording::from ({ mono }, sampleRate, 12.0);
    double before = 0.0, after = 0.0;
    for (const float v : mono)
        before += (double) v * v / (double) mono.size();
    for (const float v : heard.channel[0])
        after += (double) v * v / (double) heard.length();
    const float level = (float) std::sqrt (before / (after + 1.0e-30));
    for (float& v : heard.channel[0])
        v *= level;
    heardLu = loudnessOf (heard);
    (void) models();
    if (space::cancelled (cancel))
        return false;

    const auto e = Energies::of (heard);
    frames = e.frames;
    const auto cells = (std::size_t) (kBands * frames);
    direct.assign (cells, 0.0f);
    detail = direct;
    sum.assign ((std::size_t) frames, 0.0f);
    active = sum;
    total.fill (0.0);
    for (int b = 0; b < kBands; ++b)
        for (int t = 0; t < frames; ++t)
        {
            const double v = kWeight (centreOf (b)) * ((double) e.middle[(std::size_t) (t * kBands + b)] + e.side[(std::size_t) (t * kBands + b)]);
            direct[(std::size_t) (b * frames + t)] = (float) v;
            sum[(std::size_t) t] += (float) v;
            total[(std::size_t) b] += v;
        }
    const float loudest = *std::max_element (sum.begin(), sum.end());
    if (loudest <= 0.0f)
        return false;
    const float quiet = 1.0e-7f * loudest / kBands;
    loudness = detailAll = 0.0;
    float running = 0.0f;
    for (std::size_t t = 0; t < sum.size(); ++t)
    {
        running = std::max (sum[t], running * 0.965f); // falls by 60 dB in 4 s
        active[t] = sum[t] > 0.03f * running && sum[t] > 1.0e-5f * loudest ? 1.0f : 0.0f;
        loudness += std::pow ((double) sum[t], 0.3) / frames;
    }
    for (std::size_t i = 0; i < cells; ++i)
    {
        detail[i] = std::pow (direct[i] + quiet, 0.3f) - std::pow (quiet, 0.3f);
        detailAll += detail[i];
    }
    ringing.assign ((std::size_t) kTimes * cells, 0.0f);
    space::forEach (kTimes, space::kThreads, [&] (int k) {
        const float a = (float) std::pow (10.0, -6.0 * Energies::kHop / space::kRate / timeAt (k));
        for (int b = 0; b < kBands; ++b)
        {
            const float* d = direct.data() + (std::ptrdiff_t) b * frames;
            float* out = ringing.data() + (std::ptrdiff_t) (k * kBands + b) * frames;
            float state = 0.0f;
            for (int t = 0; t < frames; ++t)
                out[t] = state = a * state + (1.0f - a) * d[t];
        }
    });
    return ! space::cancelled (cancel);
}

void Advisor::setKind (const std::string& kind)
{
    source.kind = kind;
    decayFound.fill (0.0);
}

std::array<int, 2> Advisor::characters() const noexcept
{
    if (source.kind == "drums")
        return { 0, 4 }; // room, plate
    if (source.kind == "vocal")
        return { 4, 2 }; // plate, hall
    if (source.kind == "sustained")
        return { 2, 3 }; // hall, cathedral
    if (source.kind == "plucked")
        return { 1, 2 }; // chamber, hall
    return { 2, 0 };     // hall, room
}

Advisor::Habit Advisor::habit (int algorithm) const
{
    // The rules of docs/ASSISTANT.md section 3 (v0.5) are the practice; the loudness is that of mixes people liked (section 4).
    Habit h;
    const auto rules = suggestSettings (source, tempo);
    for (const auto& [id, value] : rules.values)
    {
        if (id == "decay")
            h.decay = value;
        else if (id == "preDelay")
            h.preDelayMs = value;
        else if (id == "highDecay")
            h.high = value;
        else if (id == "wetLowCut")
            h.lowCut = std::max (value, 40.0f);
        else if (id == "duckRange")
            h.duck = value;
        else if (id == "tgAmount")
            h.guard = value;
    }
    h.amountLu = source.kind == "drums" ? -15.0 : source.kind == "vocal" ? -13.0 : source.kind == "sustained" ? -11.0 : source.kind == "plucked" ? -14.0 : -18.0;
    h.size = source.kind == "drums" ? 40.0 : source.kind == "sustained" ? 65.0 : 50.0;
    constexpr double longer[6] { 0.8, 0.9, 1.0, 1.35, 1.0, 0.6 }; // a cathedral rings longer than a room
    int natural = characters()[0];
    h.decay *= longer[std::clamp (algorithm, 0, 5)] / longer[natural];
    return h;
}

double Advisor::timeOf (const Setting& s, int band) const noexcept
{
    DecaySpec d;
    d.t60Mid = s.decay;
    d.t60Low = s.decay * s.low;
    d.t60High = s.decay * s.high;
    d.lowCrossoverHz = 250.0;
    d.highCrossoverHz = 4500.0;
    return d.time (centreOf (band));
}

Advisor::Effect Advisor::weigh (const Setting& s, double amountLu) const
{
    const auto& m = *s.model;
    double tailGain[kBands], earlyGain[kBands], at[kBands];
    double wet = 0.0, dry = 0.0, lowMid = 0.0, lowMidDry = 0.0, high = 0.0, highDry = 0.0;
    const double g = std::pow (10.0, 0.1 * s.earlyDb);
    for (int b = 0; b < kBands; ++b)
    {
        const double hz = centreOf (b), t = std::clamp (timeOf (s, b), timeAt (0), timeAt (kTimes - 1) * 0.999);
        const auto o = (std::size_t) Energies::octaveOf (b);
        const double cut = 1.0 / ((1.0 + std::pow (s.lowCut / hz, 4.0)) * (1.0 + std::pow (hz / s.highCut, 4.0)));
        at[b] = std::log (t / timeAt (0)) / std::log (timeAt (1) / timeAt (0));
        tailGain[b] = cut * m.tail[o] * t;
        earlyGain[b] = cut * g * m.early[o];
        const double energy = (tailGain[b] + earlyGain[b]) * total[(std::size_t) b];
        wet += energy;
        dry += total[(std::size_t) b];
        if (hz > 150.0 && hz < 480.0)
        {
            lowMid += energy;
            lowMidDry += total[(std::size_t) b];
        }
        if (hz > 5000.0 && hz < 12000.0)
        {
            high += energy;
            highDry += total[(std::size_t) b];
        }
    }
    const double scale = std::pow (10.0, 0.1 * amountLu) * dry / (wet + 1.0e-30), hopMs = 1000.0 * Energies::kHop / space::kRate;
    const int tailLate = std::max (1, (int) std::lround ((s.preDelayMs + m.tailMs) / hopMs)), earlyLate = std::max (1, (int) std::lround ((s.preDelayMs + m.earlyMs) / hopMs));
    std::vector<float> reverb ((std::size_t) frames, 0.0f), old (reverb);
    double covered = 0.0;
    for (int b = 0; b < kBands; ++b)
    {
        const int k = std::clamp ((int) at[b], 0, kTimes - 2);
        const float second = (float) (scale * tailGain[b] * (at[b] - k)), first = (float) (scale * tailGain[b]) - second, early = (float) (scale * earlyGain[b]);
        const float *d = direct.data() + (std::ptrdiff_t) b * frames, *p = detail.data() + (std::ptrdiff_t) b * frames;
        const float *q = ringing.data() + (std::ptrdiff_t) (k * kBands + b) * frames - tailLate, *next = q + (std::ptrdiff_t) kBands * frames, *e = d - earlyLate;
        const int start = std::max (tailLate, earlyLate);
        for (int t = std::min (tailLate, earlyLate); t < std::min (start, frames); ++t) // (one of the two has not come yet)
            reverb[(std::size_t) t] += t >= tailLate ? first * q[t] + second * next[t] : early * e[t];
        constexpr int kWide = 8;
        float hidden[kWide] {};
        int t = start;
        for (; t + kWide <= frames; t += kWide)
            for (int i = 0; i < kWide; ++i)
            {
                const float r = first * q[t + i] + second * next[t + i] + early * e[t + i];
                reverb[(std::size_t) (t + i)] += r;
                hidden[i] += p[t + i] * r / (r + d[t + i] + 1.0e-25f);
                old[(std::size_t) (t + i)] += r > d[t + i] ? r : 0.0f;
            }
        for (const float h : hidden)
            covered += h;
    }
    Effect e;
    double added = 0.0, clash = 0.0, sounding = 0.0;
    int counted = 0;
    for (std::size_t t = 0; t < sum.size(); t += 2, ++counted)
    {
        added += std::pow (sum[t] + reverb[t], 0.3f) - std::pow (sum[t], 0.3f);
        clash += active[t] * old[t] / (sum[t] + 1.0e-20f);
        sounding += active[t];
    }
    e.space = added / counted / (loudness + 1.0e-30);
    e.covered = covered / (detailAll + 1.0e-30);
    e.clash = clash / (sounding + 1.0);
    e.mud = db (lowMid / (wet + 1.0e-30)) - db (lowMidDry / (dry + 1.0e-30));
    e.splash = db (high / (wet + 1.0e-30)) - db (highDry / (dry + 1.0e-30));
    return e;
}

std::vector<std::pair<Advisor::Setting, double>> Advisor::around (const Habit& h, int algorithm, const Taste& taste, const std::vector<double>& decays) const
{
    const double near = taste.at[Taste::Near], bright = taste.at[Taste::Bright];
    const double preCentre = std::clamp (h.preDelayMs * std::exp2 (0.9 * near), 4.0, 160.0), highCentre = std::clamp (h.high * std::exp2 (0.6 * bright), 0.12, 1.4), cutCentre = h.lowCut * std::pow (1.3, near);
    std::vector<std::pair<double, double>> pre; // ms, what speaks for it
    auto odds = [] (double x, double centre, double spread) { return -0.5 * std::pow (std::log (x / centre) / spread, 2.0); };
    for (const double r : { 0.5, 0.71, 1.0, 1.41, 2.0 })
        pre.emplace_back (std::round (preCentre * r), odds (r, 1.0, 0.5));
    for (const double part : { 1.0 / 16.0, 1.0 / 8.0, 1.0 / 12.0, 1.0 / 24.0 }) // of a beat: 1/64, 1/32 and their triplets
        if (const double ms = 60000.0 / tempo * part; ms > 0.5 * preCentre && ms < 2.0 * preCentre)
            pre.emplace_back (ms, odds (ms, preCentre, 0.5) + 0.12);
    std::vector<std::pair<Setting, double>> list;
    for (const auto& m : models())
        if (m.algorithm == algorithm)
            for (const double decay : decays)
                for (const auto& [ms, forIt] : pre)
                    for (const double highRatio : { 0.71, 0.84, 1.0, 1.19, 1.41 })
                        for (const double low : { 0.8, 1.0, 1.25 })
                            for (const double cutRatio : { 0.6, 1.0, 1.6, 2.5 })
                            {
                                Setting s;
                                s.model = &m;
                                s.decay = std::clamp (decay, 0.15, 12.0);
                                s.low = low;
                                s.high = std::clamp (highCentre * highRatio, 0.1, 1.6);
                                s.preDelayMs = ms;
                                s.lowCut = std::clamp (cutCentre * cutRatio, 20.0, 600.0);
                                s.highCut = bright < 0.0 ? 20000.0 * std::exp2 (1.5 * bright) : 20000.0;
                                s.earlyDb = -2.5 * near;
                                list.emplace_back (s, forIt + odds (highRatio, 1.0, 0.25) + odds (low, h.low, 0.2) + odds (cutRatio, 1.0, 0.6) - 0.5 * std::pow ((m.size - h.size) / 25.0, 2.0));
                            }
    return list;
}

std::pair<Advisor::Setting, Advisor::Effect> Advisor::bestOf (const std::vector<std::pair<Setting, double>>& settings, double amountLu, double near, space::Cancel cancel)
{
    std::vector<Effect> effects (settings.size());
    const double care = std::exp2 (0.8 * near);
    constexpr int kPiece = 64;
    space::forEach (((int) settings.size() + kPiece - 1) / kPiece, space::kThreads, [&] (int piece) {
        if (space::cancelled (cancel))
            return;
        for (std::size_t i = (std::size_t) (piece * kPiece); i < std::min (settings.size(), (std::size_t) ((piece + 1) * kPiece)); ++i)
        {
            auto e = weigh (settings[i].first, amountLu);
            // Space heard between the sounds, against what it costs: each in proportion, so that a dense and a sparse recording are asked the
            // same question and give their own answers.
            e.score = settings[i].second + 2.0 * std::log (e.space + 0.002) - care * (1.2 * std::log (e.covered + 0.01) + std::log (e.clash + 0.03)) - 0.03 * std::pow (std::max (0.0, e.mud + 1.0), 2.0)
                      - 0.03 * std::pow (std::max (0.0, e.splash + 2.0), 2.0);
            effects[i] = e;
        }
    });
    weighed += (long long) settings.size();
    std::size_t best = 0;
    for (std::size_t i = 1; i < effects.size(); ++i)
        if (effects[i].score > effects[best].score)
            best = i;
    return { settings[best].first, effects[best] };
}

double Advisor::decayFor (int algorithm, space::Cancel cancel)
{
    auto& found = decayFound[(std::size_t) std::clamp (algorithm, 0, 5)];
    if (found > 0.0)
        return found;
    const auto h = habit (algorithm);
    std::vector<double> decays;
    for (const double r : { 0.5, 0.6, 0.71, 0.84, 1.0, 1.19, 1.41, 1.68, 2.0 })
        decays.push_back (h.decay * r);
    auto list = around (h, algorithm, {}, decays);
    for (auto& [s, odds] : list)
        odds -= 0.5 * std::pow (std::log (s.decay / h.decay) / 0.35, 2.0);
    const auto best = bestOf (list, h.amountLu, 0.0, cancel);
    if (space::cancelled (cancel))
        return h.decay;
    return found = best.first.decay;
}

void Advisor::play (Proposal& p, std::vector<float> values, const double* targetLu, space::Cancel cancel) const
{
    const double dry = values[ps::dry];
    const auto carried = ps::soundThroughFlanger (values.data());
    values[ps::dry] = -60.0f;
    values[ps::bypass] = 0.0f;
    values[ps::freeze] = 0.0f;
    auto wet = rehearse (heard, values, tempo, cancel); // (Dry all the way down is nothing at all)
    const double reference = heardLu + values[ps::inputGain] + values[ps::outputGain];
    if (carried) // the wet sound is all there is; the reverb is what the flanger leaves
    {
        p.togetherLu = loudnessOf (wet) - reference;
        values[ps::onFlanger] = 0.0f;
        p.amountLu = loudnessOf (rehearse (heard, values, tempo, cancel)) - reference - *carried;
        return;
    }
    const double wetLu = loudnessOf (wet);
    double amount = wetLu - reference, change = 0.0;
    if (targetLu != nullptr && wetLu > -100.0) // (of silence no level makes a reverb)
    {
        const double level = std::clamp (values[ps::wet] + *targetLu - amount, -60.0, 6.0);
        change = std::round (10.0 * level) / 10.0 - values[ps::wet];
        for (auto& [index, value] : p.values)
            if (index == ps::wet)
                value = (float) (values[ps::wet] + change);
        amount += change;
    }
    p.amountLu = amount;
    if (dry > -40.0)
    {
        const float g = (float) std::pow (10.0, 0.05 * change), d = (float) std::pow (10.0, 0.05 * (dry + values[ps::inputGain] + values[ps::outputGain]));
        for (auto& c : wet.channel)
            for (std::size_t i = 0; i < c.size(); ++i)
                c[i] = g * c[i] + d * heard.channel[0][i];
        p.togetherLu = loudnessOf (wet) - reference;
    }
}

Proposal Advisor::propose (const Taste& taste, int algorithm, space::Cancel cancel)
{
    const ScopedFlushDenormals quick;
    Proposal p;
    if (! source.valid || frames < 50)
        return p;
    algorithm = std::clamp (algorithm, 0, 5);
    const auto h = habit (algorithm);
    const double target = std::min (h.amountLu + 4.0 * taste.at[Taste::Much], -2.0), near = taste.at[Taste::Near];
    const double decay = std::clamp (decayFor (algorithm, cancel) * std::exp (0.55 * taste.at[Taste::Longer]), 0.15, 12.0);
    if (space::cancelled (cancel))
        return p;
    const auto [s, e] = bestOf (around (h, algorithm, taste, { decay }), target, near, cancel);
    if (space::cancelled (cancel))
        return p;
    p.taste = taste;
    p.algorithm = algorithm;
    p.decayS = s.decay;
    p.preDelayMs = s.preDelayMs;
    p.size = s.model->size;
    p.highDecay = s.high;
    p.covered = e.covered;

    auto set = [&p] (int index, double value) {
        const auto& spec = ps::specs()[(std::size_t) index];
        p.values.emplace_back (index, (float) std::clamp (value, (double) spec.min, (double) spec.max));
    };
    // What the rules set besides (motion, the EQ that frees the source): as it was. What is worked out here follows and wins.
    const auto rules = suggestSettings (source, tempo);
    const auto& specs = ps::specs();
    for (const auto& [id, value] : rules.values)
        for (std::size_t i = 0; i < specs.size(); ++i)
            if (specs[i].id == id && id != "wet")
            {
                set ((int) i, value);
                break;
            }
    auto replace = [&] (int index, double value) {
        p.values.erase (std::remove_if (p.values.begin(), p.values.end(), [index] (const auto& v) { return v.first == index; }), p.values.end());
        set (index, value);
    };
    replace (ps::onEarly, 1);
    replace (ps::onLate, 1);
    replace (ps::onConv, 0); // (a second room under the one that is worked out)
    const bool freed = ps::soundThroughFlanger (now.data()).has_value();
    if (freed) // the wet way is for the reverb now: the direct sound takes its own
    {
        replace (ps::onFlanger, 0);
        replace (ps::dry, 0);
    }
    constexpr int kEarly = (int) Node::EarlyReflections, kLate = (int) Node::LateTail;
    for (const auto& [from, to, percent] : { std::tuple { kInputSource, kEarly, 100.0 }, { kInputSource, kLate, 100.0 }, { kEarly, kLate, 100.0 * ps::defaultSend (kEarly, kLate) }, { kEarly, kWetOutput, 100.0 }, { kLate, kWetOutput, 100.0 } })
        replace (ps::sendIndex (from, to), percent); // (some presets feed other nodes, or none)
    replace (ps::algorithm, algorithm);
    replace (ps::size, s.model->size);
    replace (ps::decay, std::round (100.0 * s.decay) / 100.0);
    replace (ps::lowDecay, s.low);
    replace (ps::highDecay, std::round (100.0 * s.high) / 100.0);
    replace (ps::preDelaySync, 0);
    replace (ps::preDelay, std::round (10.0 * s.preDelayMs) / 10.0);
    replace (ps::wetLowCut, std::round (s.lowCut));
    replace (ps::wetHighCut, std::round (s.highCut / 10.0) * 10.0);
    replace (ps::lateLevel, 0.0);
    replace (ps::earlyLevel, s.earlyDb);
    replace (ps::duckRange, std::clamp (h.duck + 2.5 * near, 0.0, 9.0));
    replace (ps::tgAmount, std::clamp (h.guard + (h.guard > 0.0 ? 2.5 * near : 0.0), 0.0, 9.0));
    replace (ps::clrDeEss, std::clamp (e.splash + 3.0, 0.0, 6.0));
    replace (ps::clrMud, std::clamp (e.mud + 2.0, 0.0, 6.0));
    replace (ps::wet, -12.0);
    auto values = now;
    for (const auto& [index, value] : p.values)
        values[(std::size_t) index] = value;
    play (p, values, &target, cancel);
    if (space::cancelled (cancel))
        return p;

    // In words.
    const double rate = source.onsetsPerSecond;
    p.reasons.push_back (std::string ("Heard: ") + source.kind + ", " + number (rate, 1) + " attacks a second. " + kModelNames[algorithm] + ", size " + number (s.model->size, 0) + " %.");
    p.reasons.push_back ("Decay " + number (s.decay, 2) + " s, lows x" + number (s.low, 2) + ", highs x" + number (s.high, 2) + ": the most space between the sounds before old notes ring under new ones.");
    std::string note;
    for (const auto& [part, name] : { std::pair { 1.0 / 16.0, "1/64" }, { 1.0 / 8.0, "1/32" }, { 1.0 / 12.0, "1/32 triplet" }, { 1.0 / 24.0, "1/64 triplet" } })
        if (std::abs (s.preDelayMs - 60000.0 / tempo * part) < 0.05)
            note = std::string (", ") + name + " at " + number (tempo, 0) + " BPM";
    p.reasons.push_back ("Pre-delay " + number (s.preDelayMs, 0) + " ms" + note + "; low cut " + number (s.lowCut, 0) + " Hz.");
    if (now[ps::onConv] > 0.5f)
        p.reasons.push_back ("The convolution is switched off: it would be a second reverb.");
    if (freed)
        p.reasons.push_back ("The flanger that carried the direct sound is switched off, and Dry is up.");
    p.reasons.push_back ("Reverb " + number (-p.amountLu, 1) + " LU below the source, measured by playing it; it covers " + number (100.0 * e.covered, 0) + " % of the source's detail.");
    p.valid = true;
    return p;
}

Proposal Advisor::judge (const std::vector<float>& values, space::Cancel cancel) const
{
    const ScopedFlushDenormals quick;
    Proposal p;
    if (! source.valid || values.size() < ps::specs().size())
        return p;
    p.algorithm = std::clamp ((int) std::lround (values[ps::algorithm]), 0, 5);
    const auto h = habit (p.algorithm);
    p.decayS = values[ps::decay];
    p.preDelayMs = values[ps::preDelay];
    p.size = values[ps::size];
    p.highDecay = values[ps::highDecay];
    play (p, values, nullptr, cancel);
    const double base = decayFound[(std::size_t) p.algorithm] > 0.0 ? decayFound[(std::size_t) p.algorithm] : h.decay;
    p.taste.at = { (p.amountLu - h.amountLu) / 4.0, std::log (p.decayS / base) / 0.55, std::log2 (std::max (p.preDelayMs, 1.0) / h.preDelayMs) / 0.9, std::log2 (p.highDecay / h.high) / 0.6 };
    for (double& v : p.taste.at)
        v = std::clamp (v, -Taste::kMost, Taste::kMost);
    p.valid = ! space::cancelled (cancel);
    return p;
}
} // namespace zygote::reverb
