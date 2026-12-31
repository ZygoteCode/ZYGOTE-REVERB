#include "DSP/Analysis/Space/RoomFinder.h"

#include "DSP/Analysis/Space/EarWeights.h"
#include "DSP/Core/MathUtils.h"

#include <algorithm>
#include <mutex>
#include <numeric>

namespace zygote::reverb::space
{
namespace
{
    constexpr int kBands = Energies::kBands, kEarly = 9; // the exponential starts with frame 9
    constexpr double kHopS = Energies::kHop / kRate;
    // What may be left of an echo that has been taken off, as a part of its energy: its level was up to 3.7 dB wrong (one repeat), its feedback
    // up to 0.07 (a train as slow to die away as the echo itself). And of what the room made of the repeats: twice.
    constexpr double kMostFirst = 0.12, kMostTrain = 0.06, kMostAgain = 2.0;

    /** Energies [band][frame] of one octave, and what is known of them. */
    struct Octave
    {
        std::vector<const double*> y, s; // all of it, the direct sound
        std::vector<const double*> x;    // what the room answers: the direct sound, or that with the repeats an undone echo has given to the room
        // Only after an echo:
        std::vector<const double*> again;        // repeats that went into the room (or null: none did)
        std::vector<const double*> first, train; // rests of the repeats of the direct sound
        std::vector<double> noise, mostNoise;    // of the recording: at least, at most
        const std::vector<char>* cut = nullptr;  // Energies::cuts()
    };

    struct Fit
    {
        double t60 = 1.0, tail = 0.0, again = 0.0, first = 0.0, train = 0.0, distance = 1.0e30;
        std::array<double, Room::kGroups> early {};
        std::array<double, 3> noise {}; // band by band
    };

    /** The likeliest room for one octave at one decay time. `kEcho`: after an echo, with what may be left of it. */
    template <bool kEcho>
    Fit likeliest (double t60, const Octave& q, int frames, int rounds, const Fit* start)
    {
        constexpr int kTail = Room::kGroups, kRoom = kTail + 1, kParts = kEcho ? 2 * kRoom + 2 : kRoom, kFirst = 2 * kRoom, kTrain = kFirst + 1;
        const double a = std::pow (10.0, -6.0 * kHopS / t60);
        const std::size_t bands = q.y.size();
        std::vector<double> past ((std::size_t) (kParts * frames) * bands, 0.0); // energy each part would add at weight 1
        const auto& cut = *q.cut;
        auto answer = [&] (const double* x, double* p) { // of the first reflections and the tail to x
            double tail = 0.0;
            for (int n = 0, begun = 0; n < frames; ++n, p += kParts)
            {
                if (cut[(std::size_t) n] != 0) // (behind a cut nothing answers to what was before it)
                {
                    begun = n + 1;
                    tail = 0.0;
                    continue;
                }
                for (int g = 0; g < Room::kGroups; ++g)
                    for (int j = Room::kGroupStart[g]; j < Room::kGroupEnd[g] && j <= n - begun; ++j)
                        p[g] += x[n - j] / (Room::kGroupEnd[g] - Room::kGroupStart[g]);
                p[kTail] = tail = a * tail + (n - begun >= kEarly ? (1.0 - a) * x[n - kEarly] : 0.0);
            }
        };
        for (std::size_t b = 0; b < bands; ++b)
        {
            double* p = past.data() + b * (std::size_t) (kParts * frames);
            answer (q.x[b], p);
            if constexpr (kEcho)
            {
                if (! q.again.empty())
                    answer (q.again[b], p + kRoom);
                for (int n = 0; n < frames; ++n, p += kParts)
                {
                    p[kFirst] = q.first[b][n];
                    p[kTrain] = q.train[b][n];
                }
            }
        }
        double w[kRoom], again = 0.0, first = 0.0, train = 0.0;
        auto from = [start] (double before, double fresh) { return start != nullptr ? std::max (before, 1.0e-6) : fresh; };
        for (int g = 0; g < Room::kGroups; ++g)
            w[g] = from (start != nullptr ? start->early[(std::size_t) g] : 0.0, 0.03);
        w[kTail] = from (start != nullptr ? start->tail : 0.0, 0.1);
        if constexpr (kEcho)
        {
            again = q.again.empty() ? 0.0 : from (start != nullptr ? start->again : 0.0, 0.5);
            first = from (start != nullptr ? start->first : 0.0, 0.02);
            train = from (start != nullptr ? start->train : 0.0, 0.005);
        }
        // The noise of the recording is a part like the others: it does not answer to the sound, so it does not pass for a tail, nor a tail for it.
        std::array<double, 3> noise {};
        for (std::size_t b = 0; b < bands; ++b)
            noise[b] = start != nullptr ? start->noise[b] : std::sqrt (q.noise[b] * q.mostNoise[b]);
        double distance = 0.0;
        for (int round = 0; round <= rounds; ++round)
        {
            // Multiplicative steps (majorise and minimise, hence the root): no weight ever changes its sign, and the distance only falls.
            double up[kRoom + 3] {}, down[kRoom + 3] {};
            std::array<double, 3> noiseUp {}, noiseDown {};
            distance = 0.0;
            for (std::size_t b = 0; b < bands; ++b)
            {
                const double* p = past.data() + b * (std::size_t) (kParts * frames);
                const double *y = q.y[b], *s = q.s[b];
                for (int n = 0; n < frames; ++n, p += kParts)
                {
                    if (cut[(std::size_t) n] != 0 || y[n] < 1.0e-7 * q.noise[b])
                        continue; // digital silence is no level: it says nothing of the noise, and behind a cut nothing of the room
                    double part[kRoom + 3], m = s[n] + noise[b], repeated = 0.0;
                    for (int g = 0; g < kRoom; ++g)
                    {
                        part[g] = p[g];
                        if constexpr (kEcho)
                        {
                            part[g] += again * p[kRoom + g];
                            repeated += w[g] * p[kRoom + g];
                        }
                        m += w[g] * part[g];
                    }
                    if constexpr (kEcho)
                    {
                        part[kRoom] = repeated;
                        part[kRoom + 1] = p[kFirst];
                        part[kRoom + 2] = p[kTrain];
                        m += first * p[kFirst] + train * p[kTrain];
                    }
                    const double v = 1.0 / m, u = y[n] * v;
                    if (round == rounds)
                    {
                        distance += u - std::log (u + 1.0e-300) - 1.0;
                        continue;
                    }
                    for (int g = 0; g < (kEcho ? kRoom + 3 : kRoom); ++g)
                    {
                        up[g] += u * v * part[g];
                        down[g] += v * part[g];
                    }
                    noiseUp[b] += u * v;
                    noiseDown[b] += v;
                }
            }
            if (round < rounds)
            {
                auto step = [&] (int g) { return std::sqrt ((up[g] + 1.0e-30) / (down[g] + 1.0e-30)); };
                for (int g = 0; g < kRoom; ++g)
                    w[g] *= step (g);
                if constexpr (kEcho)
                {
                    again = std::min (again * step (kRoom), kMostAgain);
                    first = std::min (first * step (kRoom + 1), kMostFirst);
                    train = std::min (train * step (kRoom + 2), kMostTrain);
                }
                for (std::size_t b = 0; b < bands; ++b)
                    noise[b] = std::clamp (noise[b] * std::sqrt ((noiseUp[b] + 1.0e-300) / (noiseDown[b] + 1.0e-300)), q.noise[b], q.mostNoise[b]);
            }
        }
        Fit f;
        f.t60 = t60;
        f.distance = distance;
        for (int g = 0; g < Room::kGroups; ++g)
            f.early[(std::size_t) g] = w[g];
        f.tail = w[kTail];
        f.again = again;
        f.first = first;
        f.train = train;
        f.noise = noise;
        return f;
    }

    Fit fitAt (double t60, const Octave& q, int frames, int rounds, const Fit* start = nullptr)
    {
        return q.first.empty() ? likeliest<false> (t60, q, frames, rounds, start) : likeliest<true> (t60, q, frames, rounds, start);
    }

    /** Energies per band, one after the other. */
    std::vector<std::vector<double>> perBand (const Energies& e, const std::vector<float>* share)
    {
        std::vector<std::vector<double>> v ((std::size_t) kBands, std::vector<double> ((std::size_t) e.frames));
        for (int n = 0; n < e.frames; ++n)
            for (int b = 0; b < kBands; ++b)
            {
                const auto i = (std::size_t) (n * kBands + b);
                v[(std::size_t) b][(std::size_t) n] = ((double) e.middle[i] + e.side[i]) * (share != nullptr ? (double) (*share)[i] : 1.0);
            }
        return v;
    }

    /** The least that the noise of a recording can be, band by band; `most`: and the most. */
    std::vector<double> noiseOf (const std::vector<std::vector<double>>& y, std::vector<double>* most = nullptr)
    {
        std::vector<double> noise;
        for (const auto& v : y)
        {
            const double loudest = *std::max_element (v.begin(), v.end());
            std::vector<double> sorted;
            for (const double e : v)
                if (e > 1.0e-14 * loudest) // (digital silence is a cut, not the noise of the recording)
                    sorted.push_back (e);
            const auto k = (std::ptrdiff_t) (0.02 * (double) sorted.size());
            if (! sorted.empty())
                std::nth_element (sorted.begin(), sorted.begin() + k, sorted.end());
            // (at least 68 dB below the loudest moment: to a likelihood a rest nobody can hear is as good as any tail)
            noise.push_back ((sorted.empty() ? 0.0 : 0.3 * sorted[(std::size_t) k]) + 1.5e-7 * loudest + 1.0e-30);
            if (most != nullptr) // three times the mean of the quietest twentieth: they are the quiet ones of many
            {
                const auto few = std::max<std::size_t> (1, sorted.size() / 20);
                std::nth_element (sorted.begin(), sorted.begin() + (std::ptrdiff_t) std::min (few, sorted.empty() ? 0 : sorted.size() - 1), sorted.end());
                double sum = 0.0;
                for (std::size_t i = 0; i < std::min (few, sorted.size()); ++i)
                    sum += sorted[i];
                most->push_back (std::max (noise.back(), 3.0 * sum / (double) few));
            }
        }
        return noise;
    }

    using PerBand = std::vector<std::vector<double>>;

    /** An echo that has been taken off a recording, as the law sees it. */
    struct Rests
    {
        PerBand again, first, train;
    };

    /** The law of decay for all octaves. `stillThere`: how much of what the room made of the repeats. */
    void fitRoom (Room& room, const PerBand& y, const PerBand& s, const PerBand& x, const Rests* rests, bool behind, const std::vector<char>& cut, Cancel cancel, std::array<double, Room::kOctaves>& stillThere)
    {
        const int frames = (int) cut.size();
        std::array<double, Room::kOctaves> distance {};
        std::vector<double> mostNoise;
        const auto noise = noiseOf (y, &mostNoise);
        double loudest = 0.0;
        std::array<double, Room::kOctaves> energy {};
        for (int b = 0; b < kBands; ++b)
            energy[(std::size_t) Energies::octaveOf (b)] += std::accumulate (y[(std::size_t) b].begin(), y[(std::size_t) b].end(), 0.0);
        loudest = *std::max_element (energy.begin(), energy.end());
        std::array<Octave, Room::kOctaves> octaves;
        for (auto& q : octaves)
            q.cut = &cut;
        std::array<std::vector<Fit>, Room::kOctaves> tried;
        for (std::size_t b = 0; b < (std::size_t) kBands; ++b)
        {
            auto& q = octaves[(std::size_t) Energies::octaveOf ((int) b)];
            q.y.push_back (y[b].data());
            q.s.push_back (s[b].data());
            q.x.push_back (x[b].data());
            q.noise.push_back (noise[b]);
            q.mostNoise.push_back (mostNoise[b]);
            if (rests == nullptr)
                continue;
            q.first.push_back (rests->first[b].data());
            q.train.push_back (rests->train[b].data());
            if (behind)
                q.again.push_back (rests->again[b].data());
        }
        constexpr int kTimes = 18;
        for (auto& f : tried)
            f.resize ((std::size_t) kTimes);
        auto timeOf = [] (int k) { return 0.1 * std::pow (1.35, k); }; // 0.1 .. 16.4 s
        forEach (Room::kOctaves * kTimes, kThreads, [&] (int i) {
            const auto o = (std::size_t) (i / kTimes);
            const Fit f = cancelled (cancel) ? Fit {} : fitAt (timeOf (i % kTimes), octaves[o], frames, behind ? 40 : 22);
            tried[o][(std::size_t) (i % kTimes)] = f;
        });
        if (cancelled (cancel))
            return;
        // One room: its decay changes slowly from octave to octave. Where little is heard, a rest of noise passes for an endless tail and the end
        // of a sound for a very short one; the neighbours know better. Evidence counts for no more than kMost, whatever its cause.
        // And where it says next to nothing, as with a short room of which only the first reflections stand out, a room of about a second is
        // likelier than one of 0.1 or 16.
        constexpr double kSpread = 0.3, kTemper = 0.15, kMost = 12.0, kUsual = 1.2;
        std::array<std::array<double, kTimes>, Room::kOctaves> cost {}, ahead {};
        std::array<std::array<int, kTimes>, Room::kOctaves> from {};
        for (std::size_t o = 0; o < octaves.size(); ++o)
        {
            const auto& fits = tried[o];
            const double least = std::min_element (fits.begin(), fits.end(), [] (auto& p, auto& q) { return p.distance < q.distance; })->distance;
            room.heard[o] = clamp01 ((10.0 * std::log10 (energy[o] / loudest + 1.0e-30) + 62.0) / 20.0);
            for (std::size_t k = 0; k < kTimes; ++k)
                cost[o][k] = room.heard[o] * (std::min (kTemper * (fits[k].distance - least), kMost) + 0.5 * std::pow (std::log (fits[k].t60) / kUsual, 2.0));
        }
        const double step = std::log (1.35) / kSpread;
        for (std::size_t o = 0; o < octaves.size(); ++o)
            for (int k = 0; k < kTimes; ++k)
            {
                double best = o == 0 ? 0.0 : 1.0e30;
                for (int l = 0; l < kTimes && o > 0; ++l)
                    if (const double c = ahead[o - 1][(std::size_t) l] + 0.5 * std::pow ((k - l) * step, 2.0); c < best)
                    {
                        best = c;
                        from[o][(std::size_t) k] = l;
                    }
                ahead[o][(std::size_t) k] = cost[o][(std::size_t) k] + best;
            }
        std::array<int, Room::kOctaves> chosen {};
        chosen.back() = (int) (std::min_element (ahead.back().begin(), ahead.back().end()) - ahead.back().begin());
        for (std::size_t o = octaves.size() - 1; o > 0; --o)
            chosen[o - 1] = from[o][(std::size_t) chosen[o]];
        forEach (Room::kOctaves, kThreads, [&] (int o) {
            if (cancelled (cancel))
                return;
            const auto at = (std::size_t) o;
            const double centre = timeOf (chosen[at]);
            std::vector<Fit> fits;
            for (const auto& f : tried[at])
                if (std::abs (std::log (f.t60 / centre)) < 1.6 * std::log (1.35))
                    fits.push_back (f);
            auto least = [&] { return *std::min_element (fits.begin(), fits.end(), [] (auto& p, auto& r) { return p.distance < r.distance; }); };
            for (const double narrow : { 1.16, 1.075, 1.035 })
            {
                const Fit best = least();
                for (const double t : { best.t60 / narrow, best.t60 * narrow })
                    fits.push_back (fitAt (t, octaves[at], frames, behind ? 25 : 14, &best));
            }
            // Mean and scatter of ln T60 under the likelihood (frames overlap four times: half the distance counts).
            std::sort (fits.begin(), fits.end(), [] (auto& p, auto& r) { return p.t60 < r.t60; });
            const Fit best = least();
            double sum = 0.0, mean = 0.0, square = 0.0, tail = 0.0, again = 0.0;
            std::array<double, Room::kGroups> early {};
            for (std::size_t k = 0; k < fits.size(); ++k)
            {
                const double lt = std::log (fits[k].t60), before = k > 0 ? std::log (fits[k - 1].t60) : lt - 0.3, after = k + 1 < fits.size() ? std::log (fits[k + 1].t60) : lt + 0.3;
                const double w = std::exp (-0.5 * (fits[k].distance - best.distance)) * (after - before);
                sum += w;
                mean += w * lt;
                square += w * lt * lt;
                tail += w * fits[k].tail;
                again += w * fits[k].again;
                for (int g = 0; g < Room::kGroups; ++g)
                    early[(std::size_t) g] += w * fits[k].early[(std::size_t) g];
            }
            mean /= sum;
            room.t60[at] = std::exp (mean);
            room.bar[at] = std::sqrt (std::max (square / sum - mean * mean, 0.0) + 0.0004);
            room.tail[at] = tail / sum;
            stillThere[at] = again / sum;
            for (int g = 0; g < Room::kGroups; ++g)
                room.early[at][(std::size_t) g] = early[(std::size_t) g] / sum;
            distance[at] = room.heard[at] * best.distance / (double) (frames * (o == 0 ? 1 : 3));
        });
        room.distance = std::accumulate (distance.begin(), distance.end(), 0.0) / (std::accumulate (room.heard.begin(), room.heard.end(), 0.0) + 1.0e-9);
    }

    PerBand through (const PerBand& s, const Echo& e, std::vector<double> (*what) (const std::vector<double>&, const Echo&, double, int))
    {
        PerBand x;
        for (int b = 0; b < kBands; ++b)
            x.push_back (what (s[(std::size_t) b], e, b == 0 ? 63.0 : 88.4 * std::exp2 ((b - 0.5) / 3.0), Energies::kHop));
        return x;
    }

    /** What the law expects the room to add at every moment. */
    std::vector<float> expectedEnergy (const Room& room, const std::vector<std::vector<double>>& s, const std::vector<char>& cut)
    {
        const int frames = (int) cut.size();
        std::vector<float> r ((std::size_t) (frames * kBands));
        for (int b = 0; b < kBands; ++b)
        {
            const auto o = (std::size_t) Energies::octaveOf (b);
            const double a = std::pow (10.0, -6.0 * kHopS / room.t60[o]);
            const auto& v = s[(std::size_t) b];
            double tail = 0.0;
            for (int n = 0, begun = 0; n < frames; ++n)
            {
                if (cut[(std::size_t) n] != 0)
                {
                    begun = n + 1;
                    tail = 0.0;
                    continue;
                }
                double e = 0.0;
                for (int g = 0; g < Room::kGroups; ++g)
                    for (int j = Room::kGroupStart[g]; j < Room::kGroupEnd[g] && j <= n - begun; ++j)
                        e += room.early[o][(std::size_t) g] * v[(std::size_t) (n - j)] / (Room::kGroupEnd[g] - Room::kGroupStart[g]);
                tail = a * tail + (n - begun >= kEarly ? (1.0 - a) * v[(std::size_t) (n - kEarly)] : 0.0);
                r[(std::size_t) (n * kBands + b)] = (float) (e + room.tail[o] * tail);
            }
        }
        return r;
    }

    // ------------------------------------------------------------------------------------------------- without the ear

    float quickExp (float x) noexcept // to 0.2 %, for -80 < x < 80
    {
        x = std::clamp (x, -80.0f, 80.0f) * 1.44269504f;
        const float whole = std::floor (x), f = x - whole;
        union
        {
            std::uint32_t i;
            float v;
        } u { (std::uint32_t) ((int) whole + 127) << 23 };
        return u.v * (1.0f + f * (0.6951786f + f * (0.2261698f + f * 0.0782452f)));
    }

    /** For every third of an octave: the source sounds, its level walking at random, or is silent, and then the room alone is heard. Every
        pair of decay time and level foretells the room from the past of the source; the pair that explains the recording best wins.
        Returns the share of direct sound that goes with it. */
    std::vector<float> shareByRule (const Energies& e, int channels, Cancel cancel)
    {
        constexpr int kTimes = 20, kLevels = 16, kEvery = 2; // (every second frame: they overlap by half, enough to be told apart)
        const auto y = perBand (e, nullptr);
        const auto cut = e.cuts();
        std::vector<float> share ((std::size_t) (e.frames * kBands), 1.0f);
        std::vector<std::vector<double>> evidence ((std::size_t) kBands, std::vector<double> ((std::size_t) (kTimes * kLevels), 0.0));
        const auto noise = noiseOf (y);
        auto timeOf = [] (int i) { return 0.18 * std::pow (60.0, i / (kTimes - 1.0)); };       // 0.18 .. 10.8 s
        auto levelOf = [] (int j) { return std::pow (10.0, 0.1 * (-26.0 + 2.2 * j)); };        // -26 .. +7 dB
        // The walk of one hypothesis through one band.
        auto walk = [&] (int band, int i, int j, float* out) {
            const double a = std::pow (10.0, -6.0 * kEvery * kHopS / timeOf (i)), r = levelOf (j) * (1.0 - a);
            const double freedom = std::clamp (0.45 * channels * (Energies::endBin (band) - Energies::firstBin (band)), 0.8, 9.0); // of the chi-square, halved
            const double c0 = freedom * std::log (freedom) - std::lgamma (freedom);
            double room = 0.0, source = 0.0, sounds = 0.7, sum = 0.0, last = std::log (y[(std::size_t) band][0] + noise[(std::size_t) band]);
            for (int n = 0; n < e.frames; n += kEvery)
            {
                const double v = y[(std::size_t) band][(std::size_t) n] + 1.0e-30, l = std::log (v + 1.0e-3 * noise[(std::size_t) band]);
                room = a * room + r * source;
                if (v < 1.0e-7 * noise[(std::size_t) band]) // digital silence: a cut
                {
                    source = 0.0;
                    if (cut[(std::size_t) n] != 0)
                        room = 0.0;
                    continue;
                }
                const double m = room + noise[(std::size_t) band], u = l - std::log (m);
                const double silent = quickExp ((float) (c0 + freedom * (u - (double) quickExp ((float) u))));
                const double step = std::abs (l - last), wander = 0.95 * 0.884 * (double) quickExp ((float) (-1.768 * step)) + 0.05 / 12.7;
                const double alive = wander / (1.0 + (double) quickExp ((float) (-3.0 * std::sqrt (freedom) * (u + 0.1)))) + 1.0e-9;
                const double prior = 0.8 * sounds + 0.2 * (1.0 - sounds), total = prior * alive + (1.0 - prior) * silent + 1.0e-30;
                sounds = prior * alive / total;
                sum += std::log (total);
                source = sounds * std::max (v - m, 0.0);
                last = l;
                if (out != nullptr)
                    for (int k = n; k < std::min (n + kEvery, e.frames); ++k)
                        out[(std::size_t) (k * kBands + band)] = (float) clamp01 (source / v);
            }
            return 0.65 * sum; // (neighbouring frames and bands say partly the same)
        };
        forEach (kBands * kTimes, kThreads, [&] (int k) {
            const int band = k / kTimes, i = k % kTimes;
            for (int j = 0; j < kLevels && ! cancelled (cancel); ++j)
                evidence[(std::size_t) band][(std::size_t) (i * kLevels + j)] = walk (band, i, j, nullptr);
        });
        // Neighbouring bands belong to one room: decay times and levels change slowly from band to band (forward and backward pass).
        const int states = kTimes * kLevels;
        std::vector<std::vector<double>> ahead (evidence), behind ((std::size_t) kBands, std::vector<double> ((std::size_t) states, 0.0));
        auto pass = [&] (const std::vector<double>& from, std::vector<double>& to, const std::vector<double>* own) {
            for (int t = 0; t < states; ++t)
            {
                double best = -1.0e300;
                for (int f = 0; f < states; ++f)
                {
                    const double dt = (t / kLevels - f / kLevels) * std::log (60.0) / (kTimes - 1.0) / 0.15, dl = std::abs (t % kLevels - f % kLevels) * 2.2 / 3.0;
                    best = std::max (best, from[(std::size_t) f] - 0.5 * dt * dt - dl);
                }
                to[(std::size_t) t] = best + (own != nullptr ? (*own)[(std::size_t) t] : 0.0);
            }
        };
        for (int b = 1; b < kBands; ++b)
            pass (ahead[(std::size_t) (b - 1)], ahead[(std::size_t) b], &evidence[(std::size_t) b]);
        for (int b = kBands - 2; b >= 0; --b)
        {
            std::vector<double> both ((std::size_t) states);
            for (int t = 0; t < states; ++t)
                both[(std::size_t) t] = behind[(std::size_t) (b + 1)][(std::size_t) t] + evidence[(std::size_t) (b + 1)][(std::size_t) t];
            pass (both, behind[(std::size_t) b], nullptr);
        }
        forEach (kBands, kThreads, [&] (int b) {
            int best = 0;
            for (int t = 1; t < states; ++t)
                if (ahead[(std::size_t) b][(std::size_t) t] + behind[(std::size_t) b][(std::size_t) t] > ahead[(std::size_t) b][(std::size_t) best] + behind[(std::size_t) b][(std::size_t) best])
                    best = t;
            (void) walk (b, best / kLevels, best % kLevels, share.data());
        });
        return share;
    }

    /** The first 53 ms by the arrival. What the ear leaves of the direct sound is spread out like first reflections; behind them the law of
        decay is to be trusted, and from there the arrival says how much came before.

        With one microphone the arrival is deaf to the first hundredths of a second, where a real room has most of its reflections. What the
        law hears there counts as well, as far as it is more than the ear leaves of a dry sound and no more than a real room has: in 44 that
        were measured, the first reflections are what the decay of the tail gives when it is carried back, and 1.4 and 0.5 dB more. */
    void beginAgain (Room& room, const Arrival& a)
    {
        constexpr double kLeft[2] { 0.05, 0.015 }, kNatural[2] { 1.38, 1.12 }; // up to 16 ms and up to 53 ms after the direct sound
        constexpr double kFrom[3] { 0.005, 0.0213, 0.0587 };
        const double hop = 1000.0 * kHopS, trusted = (Room::kGroupStart[2] - 0.5) * hop, late = (kEarly - 0.5) * hop, end = (Arrival::kSteps + 0.5) * Arrival::kStepMs;
        double before[2] {}, behind = 0.0;
        int steps[2] {};
        auto partOf = [&] (int k) { // 0, 1: before the law is to be trusted, 2: behind
            const double ms = (k + 1) * Arrival::kStepMs;
            return ms > trusted ? 2 : ms > (Room::kGroupStart[1] - 0.5) * hop ? 1 : 0;
        };
        for (int k = 0; k < Arrival::kSteps; ++k)
        {
            const int part = partOf (k);
            (part == 2 ? behind : before[part]) += a.energy[(std::size_t) k];
            if (part < 2)
                ++steps[part];
        }
        room.clearness = a.clearness;
        room.arrival.fill (0.0);
        if (behind <= 0.0)
        {
            room.arrival.back() = 1.0;
            return;
        }
        double all = 0.0;
        for (int o = 0; o < Room::kOctaves; ++o)
        {
            const auto at = (std::size_t) o;
            const double rate = 6.0 * std::log (10.0) / (1000.0 * room.t60[at]), rest = room.tail[at] * std::exp (-rate * (end - late)); // (after the last step)
            const double unit = (room.early[at][2] + room.tail[at] - rest) / behind;
            double more[2] {};
            for (int part = 0; part < 2; ++part)
            {
                const double s = 1000.0 * rate, natural = (room.early[at][2] + room.tail[at]) * (std::exp (s * (kFrom[2] - kFrom[part])) - std::exp (s * (kFrom[2] - kFrom[part + 1])));
                const double heard = unit * before[part], law = a.fromSide ? 0.0 : std::min (room.early[at][(std::size_t) part] - kLeft[part], kNatural[part] * natural);
                more[part] = std::max (0.0, law - heard);
                room.early[at][(std::size_t) part] = heard + more[part];
            }
            if (o < 3 || o > 6)
                continue;
            for (int k = 0; k < Arrival::kSteps; ++k)
            {
                const int part = partOf (k);
                room.arrival[(std::size_t) k] += unit * a.energy[(std::size_t) k] + (part < 2 ? more[part] / steps[part] : 0.0);
            }
            room.arrival.back() += rest;
            all += unit * (before[0] + before[1] + behind) + more[0] + more[1] + rest;
        }
        for (double& v : room.arrival)
            v /= all + 1.0e-30;
    }

    /** In stereo there is a witness: the side signal. What the sources send to both microphones alike is not in it, the room is, and the room
        is as strong in the middle as in the side, but for one constant per band, seen wherever no source sounds. False: the side says too
        little (one microphone, or sources of its own). */
    bool shareBySide (const Recording& x, const Energies& e, std::vector<float>& share)
    {
        if (! x.stereo)
            return false;
        Recording apart = x; // middle and side, the side freed of what leans to one side as a whole
        double cross = 0.0, square = 1.0e-30, side = 0.0;
        const auto n = (std::size_t) x.length();
        for (std::size_t i = 0; i < n; ++i)
        {
            const double m = 0.5 * (x.channel[0][i] + x.channel[1][i]), s = 0.5 * (x.channel[0][i] - x.channel[1][i]);
            cross += m * s;
            square += m * m;
        }
        const double lean = cross / square;
        for (std::size_t i = 0; i < n; ++i)
        {
            const double m = 0.5 * (x.channel[0][i] + x.channel[1][i]), s = 0.5 * (x.channel[0][i] - x.channel[1][i]) - lean * m;
            side += s * s;
            apart.channel[0][i] = (float) (m + s);
            apart.channel[1][i] = (float) (m - s);
        }
        if (side < 1.0e-5 * square)
            return false;
        const auto a = Energies::of (apart);
        double sure = 0.0;
        for (int b = 0; b < kBands; ++b)
        {
            auto around = [&] (const std::vector<float>& v, int t) {
                double sum = 0.0;
                for (int k = std::max (0, t - 1); k <= std::min (a.frames - 1, t + 1); ++k)
                    sum += v[(std::size_t) (k * kBands + b)];
                return sum;
            };
            double loudest = 0.0;
            for (int t = 0; t < a.frames; ++t)
                loudest = std::max (loudest, (double) a.side[(std::size_t) (t * kBands + b)]);
            std::vector<double> ratios;
            for (int t = 0; t < a.frames; ++t)
                if (const double w = around (a.side, t); w > 3.0e-6 * loudest)
                    ratios.push_back (std::log ((around (a.middle, t) + 1.0e-20) / w));
            if (ratios.size() < 50)
                return false;
            std::sort (ratios.begin(), ratios.end());
            const double low = ratios[ratios.size() / 5], constant = std::exp (low);
            sure += (ratios[9 * ratios.size() / 10] - low) / kBands;
            for (int t = 0; t < a.frames; ++t)
            {
                const auto i = (std::size_t) (t * kBands + b);
                const double all = (double) e.middle[i] + e.side[i] + 1.0e-30;
                share[i] = (float) clamp01 (1.0 - (1.0 + constant) * std::sqrt (around (a.side, t) / 3.0 * a.side[i]) / all);
            }
        }
        return sure > 1.6; // (7 dB between the moments with a source and those without)
    }
} // namespace

Room findRoom (const Recording& x, bool neural, std::vector<float>* directShare, Cancel cancel, Echo* echo, bool tellWiring)
{
    const ScopedFlushDenormals quick;
    Room room;
    const auto e = Energies::of (x);
    if (e.frames < 100)
        return room;
    room.neural = neural && Ear::available();
    const bool repeats = echo != nullptr && echo->found();
    const auto y = perBand (e, nullptr);
    const auto cut = e.cuts();
    std::vector<float> share;
    if (room.neural)
        share = Ear::directShare (e, nullptr, cancel);
    else if (share.resize ((std::size_t) (e.frames * kBands)); ! shareBySide (x, e, share))
        share = shareByRule (e, x.numChannels(), cancel);
    PerBand s, into; // the direct sound; what the room answers
    auto fit = [&] {
        s = perBand (e, &share);
        std::array<double, Room::kOctaves> stillThere {};
        if (! repeats)
        {
            fitRoom (room, y, s, into = s, nullptr, false, cut, cancel, stillThere);
            return;
        }
        // Beside the room: the undoing has given the room repeats of its own. Behind it: the room stands on the repeats as well, and they are
        // gone with those of the direct sound if it stands still. If it moves, what it made of a repeat is no repeat of what it made of the
        // sound: some of it is there still, more in the highs, or twice. In either case a rest of the echo is left on the direct sound.
        Rests rests;
        rests.again = through (s, *echo, energyOfRepeats);
        rests.train = rests.again;
        Echo once = *echo;
        once.feedback = 0.0;
        rests.first = through (s, once, energyOfRepeats);
        Room beside = room, behind = room;
        if (tellWiring || ! echo->throughRoom)
            fitRoom (beside, y, s, into = through (s, *echo, energyThroughInverse), &rests, false, cut, cancel, stillThere);
        if (tellWiring || echo->throughRoom)
            fitRoom (behind, y, s, s, &rests, true, cut, cancel, stillThere);
        if (tellWiring)
        {
            // Three witnesses. The law. The tail: repeats in the wrong place pass for a longer one, whichever is wrong. And, for a delay that is
            // the same on both sides, whether undoing it on the middle alone was simpler (beside) or not (rather behind).
            const bool same = x.stereo && echo->kind == Echo::Kind::Delay && std::abs (echo->timeMs[0] - echo->timeMs[1]) < 0.05;
            double longer = 0.0, sum = 1.0e-9;
            for (std::size_t o = 1; o < Room::kOctaves - 1; ++o)
            {
                const double w = std::min (behind.heard[o], beside.heard[o]);
                longer += w * std::log (behind.t60[o] / beside.t60[o]);
                sum += w;
            }
            echo->throughRoom = behind.distance / beside.distance + 0.3 * longer / sum < (echo->central ? 0.9 : same ? 1.1 : 0.98);
        }
        room = echo->throughRoom ? behind : beside;
        if (echo->throughRoom)
        {
            into = s;
            for (std::size_t b = 0; b < into.size(); ++b)
                for (std::size_t n = 0; n < into[b].size(); ++n)
                    into[b][n] += stillThere[(std::size_t) Energies::octaveOf ((int) b)] * rests.again[b][n];
        }
    };
    if (cancelled (cancel))
        return room;
    fit();
    if (room.neural && kEarListensTwice && ! cancelled (cancel))
    {
        const auto expected = expectedEnergy (room, into, cut);
        share = Ear::directShare (e, &expected, cancel);
        if (cancelled (cancel))
            return room;
        fit();
    }
    beginAgain (room, findArrival (x, cancel));
    // Width, where the room is heard alone; level over the bands that carry the sound.
    double middle = 0.0, side = 0.0, wet = 0.0, dry = 0.0;
    std::array<double, Room::kOctaves> direct {};
    for (int n = 0; n < e.frames; ++n)
        for (int b = 4; b < 22; ++b)
        {
            const auto i = (std::size_t) (n * kBands + b);
            const double total = (double) e.middle[i] + e.side[i], w = share[i];
            direct[(std::size_t) Energies::octaveOf (b)] += w * total;
            if (w < 0.25)
            {
                const double weight = 1.0 / (total + 1.0e-6); // every moment the same
                side += weight * e.side[i];
                middle += weight * e.middle[i];
            }
        }
    for (int o = 1; o < Room::kOctaves - 1; ++o)
    {
        wet += room.level (o) * direct[(std::size_t) o];
        dry += direct[(std::size_t) o];
    }
    room.width = ! x.stereo ? 0.0 : middle + side > 0.0 ? std::sqrt (side / (middle + 1.0e-20)) : 1.0; // (never heard alone: as wide as rooms are)
    room.wetDb = 10.0 * std::log10 (wet / (dry + 1.0e-20) + 1.0e-12);
    if (directShare != nullptr)
        *directShare = std::move (share);
    return room;
}

Recording directSound (const Recording& x, const std::vector<float>& share, bool strict)
{
    const ScopedFlushDenormals quick;
    constexpr int kSize = Energies::kSize, kHop = Energies::kHop, kBins = kSize / 2 + 1;
    const int frames = (int) share.size() / kBands, n = x.length();
    // Gain per bin: between the centres of the bands in straight lines over the bins.
    std::vector<float> centre;
    for (int b = 0; b < kBands; ++b)
        centre.push_back (0.5f * (float) (Energies::firstBin (b) + Energies::endBin (b) - 1));
    std::vector<int> below ((std::size_t) kBins);
    std::vector<float> part ((std::size_t) kBins);
    for (int k = 0; k < kBins; ++k)
    {
        int b = 0;
        while (b + 2 < kBands && (float) k >= centre[(std::size_t) (b + 1)])
            ++b;
        below[(std::size_t) k] = b;
        part[(std::size_t) k] = (float) clamp01 (((float) k - centre[(std::size_t) b]) / (centre[(std::size_t) (b + 1)] - centre[(std::size_t) b]));
    }
    std::vector<float> window ((std::size_t) kSize);
    for (int i = 0; i < kSize; ++i)
        window[(std::size_t) i] = (float) (0.5 - 0.5 * std::cos (kTwoPi * i / kSize));
    Recording y;
    y.stereo = x.stereo;
    forEach (x.numChannels(), 2, [&] (int c) {
        y.channel[c].assign ((std::size_t) n, 0.0f);
        RealFft<float> fft;
        fft.prepare (11);
        std::vector<float> in ((std::size_t) kSize);
        std::vector<std::complex<float>> bin ((std::size_t) kBins);
        for (int t = -3; t < frames + 3; ++t)
        {
            const std::ptrdiff_t from = (std::ptrdiff_t) t * kHop;
            for (int i = 0; i < kSize; ++i)
                in[(std::size_t) i] = from + i >= 0 && from + i < n ? window[(std::size_t) i] * x.channel[c][(std::size_t) (from + i)] : 0.0f;
            fft.forward (in.data(), bin.data());
            const float* w = share.data() + (std::ptrdiff_t) std::clamp (t, 0, frames - 1) * kBands;
            for (int k = 0; k < kBins; ++k)
            {
                const float *p = w + below[(std::size_t) k];
                const float g = p[0] + part[(std::size_t) k] * (p[1] - p[0]);
                bin[(std::size_t) k] *= strict ? g : std::sqrt (g);
            }
            fft.inverse (bin.data(), in.data());
            for (int i = 0; i < kSize; ++i)
                if (from + i >= 0 && from + i < n)
                    y.channel[c][(std::size_t) (from + i)] += in[(std::size_t) i] * window[(std::size_t) i] / 1.5f;
        }
    });
    return y;
}
} // namespace zygote::reverb::space
