#include "DSP/Analysis/Assistant.h"

#include "DSP/Core/Fft.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <numeric>

namespace zygote::reverb
{
namespace
{
    constexpr double kIsoCentres[31] = { 20, 25, 31.5, 40, 50, 63, 80, 100, 125, 160, 200, 250, 315, 400, 500, 630, 800,
                                         1000, 1250, 1600, 2000, 2500, 3150, 4000, 5000, 6300, 8000, 10000, 12500, 16000, 20000 };

    double median (std::vector<double> v)
    {
        if (v.empty())
            return 0.0;
        std::nth_element (v.begin(), v.begin() + (std::ptrdiff_t) (v.size() / 2), v.end());
        return v[v.size() / 2];
    }

    /** Steadiness and wander of the air, from spectra of 21 ms every 10 ms where the source sounds (levelDb: per 10 ms). */
    void spectraOverTime (const std::vector<float>& x, double fs, const std::vector<double>& levelDb, SourceProfile& p)
    {
        const int order = 10 + std::max (0, (int) std::lround (std::log2 (fs / 48000.0))), size = 1 << order, hop = std::max (1, (int) std::lround (0.010 * fs));
        const double perBin = fs / size, loudest = *std::max_element (levelDb.begin(), levelDb.end());
        const int from = (int) std::ceil (150.0 / perBin), to = (int) (4000.0 / perBin), lowTo = (int) (2000.0 / perBin), airTo = (int) (std::min (10000.0, 0.45 * fs) / perBin);
        RealFft<float> fft;
        fft.prepare (order);
        std::vector<float> window ((std::size_t) size), in (window);
        for (int i = 0; i < size; ++i)
            window[(std::size_t) i] = (float) (0.5 - 0.5 * std::cos (6.283185307179586 * i / size));
        std::vector<std::complex<float>> out ((std::size_t) (size / 2 + 1));
        const int frames = std::min ((int) levelDb.size(), ((int) x.size() - size) / hop + 1), bins = to - from;
        if (frames < 10)
            return;
        std::vector<std::vector<float>> shape ((std::size_t) frames);
        std::vector<double> alike, air;
        const float quiet = (float) (std::pow (10.0, 0.1 * (loudest - 70.0)) * size); // of a bin
        for (int t = 0; t < frames; ++t)
        {
            if (levelDb[(std::size_t) t] < std::max (loudest - 45.0, -60.0))
                continue;
            for (int i = 0; i < size; ++i)
                in[(std::size_t) i] = window[(std::size_t) i] * x[(std::size_t) (t * hop + i)];
            fft.forward (in.data(), out.data());
            double low = 1.0e-12, high = 1.0e-12, mean = 0.0;
            auto& s = shape[(std::size_t) t];
            s.resize ((std::size_t) bins);
            for (int k = from; k < airTo; ++k)
            {
                const float e = std::norm (out[(std::size_t) k]);
                low += k < lowTo ? e : 0.0f;
                high += k >= to ? e : 0.0f;
                if (k < to)
                    mean += (s[(std::size_t) (k - from)] = std::log (e + quiet)) / bins;
            }
            double energy = 1.0e-12;
            for (float& v : s)
            {
                v -= (float) mean;
                energy += (double) v * v;
            }
            for (float& v : s)
                v /= (float) std::sqrt (energy);
            air.push_back (10.0 * std::log10 (high / low));
            if (t >= 5 && ! shape[(std::size_t) (t - 5)].empty())
            {
                double c = 0.0;
                for (int k = 0; k < bins; ++k)
                    c += s[(std::size_t) k] * shape[(std::size_t) (t - 5)][(std::size_t) k];
                alike.push_back (c);
            }
        }
        p.steadiness = median (alike);
        double mean = 0.0, square = 0.0;
        for (const double a : air)
            mean += a / (double) air.size();
        for (const double a : air)
            square += (a - mean) * (a - mean) / (double) air.size();
        p.airWanderDb = std::sqrt (square);
    }
} // namespace

SourceProfile analyseSource (const std::vector<float>& x, double fs)
{
    SourceProfile p;
    const int frame = std::max (1, (int) std::lround (0.010 * fs));
    const int frames = (int) x.size() / frame;
    if (frames < 50)
        return p;
    // 10 ms frames: RMS, peak.
    std::vector<double> rms ((std::size_t) frames), peak ((std::size_t) frames);
    for (int f = 0; f < frames; ++f)
    {
        double e = 0.0, pk = 0.0;
        for (int i = f * frame; i < (f + 1) * frame; ++i)
        {
            e += (double) x[(std::size_t) i] * x[(std::size_t) i];
            pk = std::max (pk, (double) std::abs (x[(std::size_t) i]));
        }
        rms[(std::size_t) f] = std::sqrt (e / frame);
        peak[(std::size_t) f] = pk;
    }
    const double gate = 0.001; // -60 dBFS
    std::vector<double> db ((std::size_t) frames);
    double activeEnergy = 0.0;
    int active = 0, playing = 0, sinceActive = 1000, onsets = 0, sinceOnset = 1000;
    for (int f = 0; f < frames; ++f)
    {
        const double r = rms[(std::size_t) f];
        db[(std::size_t) f] = 20.0 * std::log10 (std::max (r, 1.0e-9));
        ++sinceActive;
        if (r > gate)
        {
            ++active;
            activeEnergy += r * r;
            sinceActive = 0;
        }
        playing += sinceActive < 100 ? 1 : 0; // up to 1 s between two sounds belongs to the rhythm
    }
    // Onsets on a 30 ms envelope (beating tones do not count): 9 dB above the quietest of the previous
    // 80 ms, at most one per 100 ms.
    std::vector<double> smooth ((std::size_t) frames);
    for (int f = 0; f < frames; ++f)
    {
        double e = 0.0;
        int c = 0;
        for (int k = std::max (0, f - 2); k <= f; ++k, ++c)
            e += rms[(std::size_t) k] * rms[(std::size_t) k];
        smooth[(std::size_t) f] = 10.0 * std::log10 (std::max (e / c, 1.0e-18));
    }
    std::vector<double> falls;
    for (int f = 0; f < frames; ++f)
    {
        double floor = smooth[(std::size_t) f];
        for (int k = 1; k <= 8 && f - k >= 0; ++k)
            floor = std::min (floor, smooth[(std::size_t) (f - k)]);
        ++sinceOnset;
        if (rms[(std::size_t) f] > gate && smooth[(std::size_t) f] > floor + 9.0 && sinceOnset >= 10)
        {
            ++onsets;
            sinceOnset = 0;
            if (f + 32 < frames)
            {
                const auto top = std::max_element (smooth.begin() + f, smooth.begin() + f + 12);
                falls.push_back (*top - *(top + 20));
            }
        }
    }
    // Dynamic crest: loudest point of the 30 ms envelope over the mean level of each second, median
    // of the seconds (beating partials of a steady sound average out over 30 ms).
    std::vector<double> crest;
    for (int w = 0; w + 100 <= frames; w += 100)
    {
        double mx = 0.0, mean = 0.0;
        for (int f = w; f < w + 100; ++f)
        {
            const double a = std::pow (10.0, smooth[(std::size_t) f] / 20.0);
            mx = std::max (mx, a);
            mean += a / 100.0;
        }
        if (mean > gate)
            crest.push_back (20.0 * std::log10 (mx / mean));
    }
    p.crestDb = median (crest);

    if (active < 100)
        return p; // less than 1 s of signal
    p.seconds = active * 0.010;
    p.levelDb = 10.0 * std::log10 (activeEnergy / active);
    p.onsetsPerSecond = onsets / (0.010 * playing);
    p.fallDb = median (falls);

    // Long-term spectrum: Hann frames of about 0.17 s (8192 samples at 48 kHz) with half overlap, long enough
    // for several bins in every third octave from 40 Hz on.
    const int order = 13 + std::max (0, (int) std::lround (std::log2 (fs / 48000.0))), kN = 1 << order;
    RealFft<float> fft;
    fft.prepare (order);
    std::vector<float> buf ((std::size_t) kN);
    std::vector<std::complex<float>> bins ((std::size_t) (kN / 2 + 1));
    std::vector<double> power ((std::size_t) (kN / 2 + 1), 0.0);
    for (std::size_t start = 0; start + (std::size_t) kN <= x.size(); start += kN / 2)
    {
        for (int i = 0; i < kN; ++i)
            buf[(std::size_t) i] = x[start + (std::size_t) i] * (float) (0.5 - 0.5 * std::cos (6.283185307179586 * i / kN));
        fft.forward (buf.data(), bins.data());
        for (std::size_t k = 0; k < power.size(); ++k)
            power[k] += std::norm (bins[k]);
    }
    double sum = 0.0, weighted = 0.0, voice = 0.0;
    for (std::size_t k = 1; k < power.size(); ++k)
    {
        const double f = k * fs / kN;
        sum += power[k];
        weighted += power[k] * f;
        if (f >= 200.0 && f <= 4000.0)
            voice += power[k];
    }
    if (sum <= 0.0)
        return p;
    p.centroidHz = weighted / sum;
    // Third octaves against pink noise (pink: equal energy per band), mean removed.
    p.thirdOctaveDb.assign (31, 0.0);
    std::vector<double> used;
    for (int b = 0; b < 31; ++b)
    {
        const double lo = kIsoCentres[b] / std::pow (2.0, 1.0 / 6.0), hi = kIsoCentres[b] * std::pow (2.0, 1.0 / 6.0);
        double e = 0.0;
        for (std::size_t k = 1; k < power.size(); ++k)
            if (const double f = k * fs / kN; f >= lo && f < hi)
                e += power[k];
        p.thirdOctaveDb[(std::size_t) b] = 10.0 * std::log10 (e + 1.0e-30);
        if (kIsoCentres[b] < 0.45 * fs && kIsoCentres[b] >= 40.0)
            used.push_back (p.thirdOctaveDb[(std::size_t) b]);
    }
    const double mean = used.empty() ? 0.0 : std::accumulate (used.begin(), used.end(), 0.0) / (double) used.size();
    for (auto& v : p.thirdOctaveDb)
        v -= mean;
    // Tilt: least squares over the bands 63 Hz .. 12.5 kHz (dB per octave).
    double sx = 0, sy = 0, sxx = 0, sxy = 0;
    int n = 0;
    for (int b = 5; b <= 28; ++b)
    {
        if (kIsoCentres[b] >= 0.45 * fs)
            continue;
        const double xo = std::log2 (kIsoCentres[b] / 1000.0), y = p.thirdOctaveDb[(std::size_t) b];
        sx += xo; sy += y; sxx += xo * xo; sxy += xo * y;
        ++n;
    }
    p.tiltDbPerOctave = n > 2 ? (n * sxy - sx * sy) / (n * sxx - sx * sx) : 0.0;
    // A voice: most energy 200 Hz .. 4 kHz and syllable-rate level changes (2 .. 8 onsets/s).
    const double share = voice / sum;
    const double o = p.onsetsPerSecond; // syllables: 2 .. 8 per second
    const double syllabic = o < 2.0 ? std::clamp (o / 2.0, 0.0, 1.0) : (o <= 8.0 ? 1.0 : std::clamp ((14.0 - o) / 6.0, 0.0, 1.0));
    p.voiceShare = std::clamp (share, 0.0, 1.0) * syllabic;
    p.midShare = std::clamp (share, 0.0, 1.0);
    {
        double mean31 = 0.0, square = 0.0;
        int bands = 0;
        for (int b = 4; b <= 27; ++b, ++bands) // 50 Hz .. 10 kHz
            mean31 += p.thirdOctaveDb[(std::size_t) b];
        for (int b = 4; b <= 27; ++b)
            square += std::pow (p.thirdOctaveDb[(std::size_t) b] - mean31 / bands, 2.0);
        p.unevennessDb = std::sqrt (square / bands);
    }
    spectraOverTime (x, fs, db, p);

    // Kinds from the dynamics, the spectrum and how it changes (v0.7: docs/ASSISTANT.md section 2, with how often each is right).
    const double onsetRate = p.onsetsPerSecond;
    const bool words = p.steadiness < 0.72 && onsetRate >= 1.8 && onsetRate <= 8.0 && p.voiceShare >= 0.6 && p.crestDb > 2.5;
    const bool singing = p.airWanderDb < 9.5 && p.midShare >= 0.8 && onsetRate < 1.2 && p.steadiness > 0.5 && p.steadiness < 0.95 && p.crestDb >= 2.0 && p.unevennessDb >= 9.5;
    if (words || singing)
        p.kind = "vocal";
    else if (p.crestDb > 6.0 && onsetRate >= 1.0 && onsetRate <= 14.0 && p.voiceShare < 0.5 && p.steadiness < 0.8)
        p.kind = "drums";
    else if (p.unevennessDb < 5.5 && p.midShare < 0.8 && p.steadiness < 0.9)
        p.kind = "full mix";
    else if ((p.crestDb < 2.5 && onsetRate < 1.5) || (p.steadiness >= 0.9 && p.fallDb < 5.0 && onsetRate < 2.5))
        p.kind = "sustained";
    else
        p.kind = onsetRate >= 0.3 || p.fallDb >= 5.0 ? "plucked" : "sustained";
    p.valid = true;
    return p;
}

Suggestion suggestSettings (const SourceProfile& p, double tempo)
{
    Suggestion s;
    if (! p.valid)
        return s;
    auto set = [&s] (const char* id, double v) {
        for (auto& [known, value] : s.values)
            if (known == id)
            {
                value = (float) v;
                return;
            }
        s.values.emplace_back (id, (float) v);
    };
    // What a rule below does not use goes back to neutral, so that a proposal never depends on the one
    // applied before it. Bands 7 and 8 of the output EQ belong to the assistant.
    for (const auto& [id, v] : { std::pair { "tgAmount", 0.0 }, { "clrDeEss", 0.0 }, { "clrMud", 0.0 }, { "duckRange", 0.0 }, { "wetLowCut", 20.0 },
                                 { "modulation", 30.0 }, { "motion", 0.0 }, { "eqOutB7On", 0.0 }, { "eqOutB8On", 0.0 } })
        set (id, v);
    tempo = std::clamp (tempo, 40.0, 240.0);
    const double beat = 60.0 / tempo;
    // Space, decay, pre-delay, level by kind of source.
    if (p.kind == "drums")
    {
        set ("algorithm", 0); // Room
        set ("decay", std::clamp (0.6 * beat * 2.0, 0.6, 1.4));
        set ("preDelay", 8.0);
        set ("wet", -12.0);
        set ("tgAmount", 6.0); // transient guard: the hits stay dry and clear
        s.reasons.push_back ("Drums (sharp transients): a room, a decay of about one beat, the transient guard on.");
    }
    else if (p.kind == "vocal")
    {
        set ("algorithm", 4); // Plate
        set ("decay", std::clamp (1.2 + 0.8 * beat, 1.4, 2.6));
        set ("preDelay", std::clamp (beat / 8.0 * 1000.0, 40.0, 120.0)); // a 1/32 note: the words stay in front
        set ("wet", -11.0);
        set ("clrDeEss", 4.0);
        set ("clrMud", 3.0);
        set ("duckRange", 4.0);
        set ("wetLowCut", 150.0);
        s.reasons.push_back ("Voice (syllabic, 200 Hz..4 kHz): a plate, a pre-delay of a 1/32 note, de-essing, low-mid tamer, light ducking.");
    }
    else if (p.kind == "sustained")
    {
        set ("algorithm", 2); // Hall
        set ("decay", std::clamp (2.5 + 2.0 * beat, 3.0, 5.5));
        set ("preDelay", 20.0);
        set ("wet", -9.0);
        set ("modulation", 40.0);
        set ("motion", 30.0);
        s.reasons.push_back ("Sustained sound (pads, strings): a hall, a long decay, motion and modulation for a living tail.");
    }
    else if (p.kind == "plucked")
    {
        set ("algorithm", 1); // Chamber
        set ("decay", std::clamp (1.4 + beat, 1.6, 2.8));
        set ("preDelay", 25.0);
        set ("wet", -12.0);
        s.reasons.push_back ("Plucked or struck sound (guitar, piano): a chamber with a medium decay.");
    }
    else
    {
        set ("algorithm", 2);
        set ("decay", 1.8);
        set ("preDelay", 15.0);
        set ("wet", -16.0);
        set ("wetLowCut", 200.0);
        s.reasons.push_back ("Full mix: a short hall, low in the mix, the lows cut from the wet.");
    }
    // Colour: a bright source gets a darker tail (no hiss in the reverb), a dark one a little air.
    const double high = p.centroidHz > 3000.0 || p.tiltDbPerOctave > -1.0 ? 0.45 : (p.centroidHz < 1200.0 ? 0.75 : 0.6);
    set ("highDecay", high);
    s.reasons.push_back (high < 0.5 ? "Bright source: the highs of the tail die sooner." : "Darker source: the tail keeps some air.");
    // "Free the source": the two strongest regions (200 Hz..5 kHz, against pink) are cut from the wet.
    std::vector<std::pair<double, int>> peaks;
    for (int b = 10; b <= 24; ++b) // 200 Hz .. 5 kHz
        if (! p.thirdOctaveDb.empty())
            peaks.emplace_back (p.thirdOctaveDb[(std::size_t) b], b);
    std::sort (peaks.begin(), peaks.end(), std::greater<>());
    int used = 0;
    std::vector<int> chosen;
    for (const auto& [db, b] : peaks)
    {
        if (used == 2 || db < 2.0)
            break;
        if (std::any_of (chosen.begin(), chosen.end(), [b] (int c) { return std::abs (c - b) < 3; }))
            continue; // a third of an octave apart is the same region
        chosen.push_back (b);
        const std::string band = std::to_string (7 + used); // output EQ bands 7 and 8 (the last two)
        set (("eqOutB" + band + "On").c_str(), 1.0);
        set (("eqOutB" + band + "Type").c_str(), 0.0); // bell
        set (("eqOutB" + band + "Freq").c_str(), kIsoCentres[b]);
        set (("eqOutB" + band + "Gain").c_str(), -std::clamp (db, 2.0, 5.0));
        set (("eqOutB" + band + "Q").c_str(), 1.4);
        ++used;
    }
    if (used > 0)
    {
        set ("eqOutOn", 1.0);
        s.reasons.push_back ("Free the source: the wet is cut by 2..5 dB where the source is strongest, so the reverb leaves it room.");
    }
    return s;
}

} // namespace zygote::reverb
