#include "DSP/Engine/AlgorithmModels.h"

#include "DSP/Core/MathUtils.h"
#include "DSP/Reverb/ReverbSetup.h"

#include <algorithm>
#include <cmath>

namespace zygote::reverb
{
namespace
{
    struct ModelTable
    {
        double minDelayMs[2], maxDelayMs[2];   // at size 0 and size 1 (geometric interpolation)
        double dimsSmall[3], dimsLarge[3];     // early-reflection room, metres
        double reflectivity;
        int maxOrder;
        double diffusionMax;                   // allpass coefficient at diffusion = 1
        int diffusionStages;
        double diffusionSizeMs[2];
        double modDepthMaxMs;
        double earlyOffsetDb;                  // model level of the early reflections
        std::uint64_t seed;
        double scatterMs;                      // longest delay inside the mixing matrix
    };
    constexpr double kLateOffset = 0.25;       // tail start, times the mixing time
    constexpr double kDiffuserScale = 0.4;     // the network is dense by itself: less smearing at the input
    constexpr double kModalDensity = 0.30;     // total delay / (T60 fs), twice Schroeder's minimum
    // v0.5: sum of the line delays and of the mean scattering delays of all lines. Every second of
    // loop delay is one mode per hertz; at about one mode per hertz the late spectrum is as even as
    // noise at 1 Hz resolution (VALIDATION section 8), so the tail stops ringing on single modes.
    constexpr double kLoopDelayS = 1.3;
    constexpr double kMaxScatterMeanMs = 30.0; // scattering delays spread over 0 .. 2 x mean
    constexpr double kMaxHoldShare = 0.03;     // mean scattering delay at most 3 % of T60
    constexpr double kScatterStepMs = 5.0;     // the mean scattering delay moves in steps
    constexpr double kDirectInput = 0.25;      // share of the input energy entering the lines at once
    constexpr double kLn10 = 2.302585092994046;

    // Values are design choices documented in docs/ALGORITHMS.md; the delay ranges keep the
    // modal density above Schroeder's limit for the model's typical decay times.
    constexpr ModelTable kTables[kNumAlgorithms] = {
        // Room
        { { 7.0, 14.0 }, { 28.0, 55.0 }, { 3.5, 2.8, 2.4 }, { 10.0, 8.0, 3.8 }, 0.82, 3, 0.72, 4, { 6.0, 12.0 }, 0.4, 0.0, 0x524F4Fu, 1.5 },
        // Chamber
        { { 12.0, 22.0 }, { 45.0, 85.0 }, { 5.0, 3.5, 3.0 }, { 14.0, 9.0, 6.0 }, 0.88, 3, 0.75, 5, { 8.0, 16.0 }, 0.5, -1.0, 0x434841u, 2.0 },
        // Hall
        { { 20.0, 40.0 }, { 75.0, 140.0 }, { 16.0, 11.0, 7.0 }, { 45.0, 28.0, 17.0 }, 0.80, 2, 0.75, 6, { 12.0, 26.0 }, 0.8, -2.0, 0x48414Cu, 3.0 },
        // Cathedral
        { { 35.0, 60.0 }, { 120.0, 220.0 }, { 35.0, 18.0, 18.0 }, { 90.0, 40.0, 35.0 }, 0.85, 2, 0.78, 6, { 18.0, 34.0 }, 1.0, -3.0, 0x434154u, 4.0 },
        // Plate: no early reflections (a plate has no walls), dense short lines, fast build-up
        { { 4.0, 7.0 }, { 30.0, 55.0 }, { 3.0, 2.0, 2.0 }, { 3.0, 2.0, 2.0 }, 0.5, 1, 0.80, 8, { 4.0, 9.0 }, 0.25, -120.0, 0x504C41u, 1.0 },
        // Ambience
        { { 4.0, 8.0 }, { 16.0, 32.0 }, { 3.0, 2.5, 2.3 }, { 8.0, 6.0, 3.0 }, 0.78, 3, 0.60, 3, { 4.0, 8.0 }, 0.2, 2.0, 0x414D42u, 1.0 },
    };

    // v0.6, the ring network (docs/RING_THEORY.md), at size 0 and size 1: the shortest line and all-pass, where
    // the sound enters the chain; the time of one turn (with 32 lines); the size of the input diffuser, eight
    // short all-passes for every model.
    struct RingTable
    {
        double shortestMs[2];
        double turnS[2];
        double diffuserMs[2];
        double trimDb; // measured: level of the v0.5 tail
        std::uint64_t seed; // of the taps, signs and all-pass delays: the best of 200 over 18 settings
    };
    constexpr RingTable kRing[kNumAlgorithms] = {
        { { 4.0, 6.0 }, { 0.90, 1.40 }, { 1.4, 2.0 }, -0.5, 199 },  // Room
        { { 5.0, 8.0 }, { 1.00, 1.60 }, { 1.5, 2.2 }, -0.3, 180 },  // Chamber
        { { 6.0, 10.0 }, { 1.30, 2.10 }, { 1.5, 2.4 }, -0.2, 182 }, // Hall
        { { 9.0, 14.0 }, { 1.70, 2.70 }, { 1.8, 3.0 }, 0.3, 147 },  // Cathedral
        { { 3.0, 5.0 }, { 1.10, 1.50 }, { 1.2, 1.8 }, -0.5, 97 },  // Plate
        { { 3.0, 4.5 }, { 0.70, 1.00 }, { 1.2, 1.6 }, -1.0, 67 },  // Ambience
    };
    constexpr double kLongestLineMs = 300.0, kLongestStoreMs = 160.0;
    constexpr double kMaxStoreMeanMs = 72.0, kMinStoreMeanMs = 8.0;
    constexpr double kDiffuserMax = 0.86;      // coefficient of the input diffuser at 100 % diffusion
    constexpr double kDenseDiffusion = 0.6;    // v0.7: from here on the tail has no single grains

    /** Longest value of a geometric series that starts at `shortest` and has the mean `mean`. */
    double longestFor (double shortest, double mean) noexcept
    {
        double hi = 3.0 * mean;
        for (int i = 0; i < 40 && hi > shortest; ++i)
            hi = shortest + mean * std::log (hi / shortest);
        return std::max (hi, 1.01 * shortest);
    }

    double geometricMix (const double (&v)[2], double t) noexcept { return v[0] * std::pow (v[1] / v[0], t); }

    double totalDelaySamples (int lines, double loMs, double hiMs, double fs) noexcept
    {
        double sum = 0.0;
        for (int i = 0; i < lines; ++i)
            sum += loMs * std::pow (hiMs / loMs, lines > 1 ? (double) i / (lines - 1) : 0.0);
        return sum * 1.0e-3 * fs;
    }
} // namespace

const char* algorithmName (Algorithm a) noexcept
{
    switch (a)
    {
        case Algorithm::Room:      return "Room";
        case Algorithm::Chamber:   return "Chamber";
        case Algorithm::Hall:      return "Hall";
        case Algorithm::Cathedral: return "Cathedral";
        case Algorithm::Plate:     return "Plate";
        case Algorithm::Ambience:  return "Ambience";
        case Algorithm::Count:     break;
    }
    return "Hall";
}

SpaceModel buildSpaceModel (const SpaceControls& c, double fs) noexcept
{
    const int index = std::clamp (static_cast<int> (c.algorithm), 0, kNumAlgorithms - 1);
    const auto& t = kTables[index];
    const double size = clamp01 (c.size);
    SpaceModel m;

    // --- early reflections -----------------------------------------------------------------
    const double shape = clamp01 (c.earlyShape);
    auto& room = m.early.room;
    room.lx = (t.dimsSmall[0] + size * (t.dimsLarge[0] - t.dimsSmall[0])) * (0.75 + 0.5 * shape);
    room.ly = (t.dimsSmall[1] + size * (t.dimsLarge[1] - t.dimsSmall[1])) * (1.25 - 0.5 * shape);
    room.lz = (t.dimsSmall[2] + size * (t.dimsLarge[2] - t.dimsSmall[2])) * (1.15 - 0.3 * shape);
    room.rx = 0.5 * room.lx;
    room.ry = 0.35 * room.ly;
    room.rz = std::min (1.6, 0.6 * room.lz);
    const double distance = (0.15 + 0.6 * clamp01 (c.sourceDistance)) * (room.ly - room.ry - 0.3);
    room.sx = 0.5 * room.lx + 0.12 * room.lx * (clamp01 (c.sourceDistance) - 0.5);
    if (! c.classic)
    {
        room.rx = 0.524 * room.lx;
        room.sx = 0.44 * room.lx;
        room.balance = true;
    }
    room.sy = std::min (room.ry + std::max (distance, 0.3), room.ly - 0.3);
    room.sz = room.rz;
    room.micSpacing = 0.05 + (c.classic ? 0.95 : 1.85) * clamp01 (c.earlySpread);
    room.micPattern = std::clamp (c.micPattern, 0.0, 1.0);
    room.micAngleRad = std::clamp (c.micAngleRad, 0.0, 0.5 * kPi);
    room.scattering = clamp01 (c.scattering);
    room.reflectivity = t.reflectivity;
    room.maxOrder = t.maxOrder;
    m.early.dampingHz = std::clamp (c.earlyDampingHz, 1000.0, 20000.0);
    m.early.roughWalls = c.generation >= 6;

    m.roomVolume = room.lx * room.ly * room.lz;
    m.mixingTimeS = (0.58 * std::sqrt (m.roomVolume) + 21.2) * 1.0e-3;
    room.maxTimeSeconds = std::clamp (2.0 * m.mixingTimeS, 0.030, 0.150);
    m.lateOffsetS = (c.classic ? 0.5 : kLateOffset) * m.mixingTimeS;

    // --- late network ------------------------------------------------------------------------
    double lo = geometricMix (t.minDelayMs, size), hi = geometricMix (t.maxDelayMs, size);
    int lines = (c.quality <= 0) ? 8 : (c.quality == 1 ? 16 : 32);
    const double t60 = std::max (c.decayS, 0.05);
    // Schroeder's modal-density rule; with several slopes each group of lines must meet it alone.
    const int slopes = c.classic ? 1 : std::clamp (c.slopes, 1, FdnStructure::kMaxSlopes);
    const double density = c.classic ? 0.15 : kModalDensity;
    double required = density * t60 * fs;
    const double share[3] = { slopes == 1 ? 1.0 : 0.5, slopes == 2 ? 0.5 : 0.25, 0.25 };
    for (int k = 0; k < slopes; ++k)
        required = std::max (required, density * t60 * std::clamp (c.slopeTime[(std::size_t) k], 0.05, 20.0) * fs / share[k]);
    while (totalDelaySamples (lines, lo, hi, fs) < required && lines < 32)
        lines *= 2;
    required *= 0.15 / density; // more lines for the generous rule, longer ones only for the minimum
    if (totalDelaySamples (lines, lo, hi, fs) < required)
    {
        const double most = slopes == 1 ? 1.0e9 : 1.5; // extra slopes never stretch the room much
        const double scale = std::min ({ required / totalDelaySamples (lines, lo, hi, fs), 300.0 / hi, most });
        lo *= scale;
        hi *= scale;
    }
    m.modalDensityOk = totalDelaySamples (lines, lo, hi, fs) >= required * 0.999;

    auto& late = m.late;
    late.lines = lines;
    late.minDelayMs = lo;
    late.maxDelayMs = hi;
    late.decay.t60Mid = t60;
    late.decay.t60Low = t60 * std::clamp (c.lowDecayRatio, 0.1, 4.0);
    late.decay.t60High = t60 * std::clamp (c.highDecayRatio, 0.05, 2.0);
    late.decay.lowCrossoverHz = std::clamp (c.lowCrossoverHz, 50.0, 1000.0);
    late.decay.highCrossoverHz = std::clamp (c.highCrossoverHz, 1000.0, 16000.0);
    late.diffusion = t.diffusionMax * clamp01 (c.diffusion);
    late.diffusionStages = t.diffusionStages;
    late.diffusionSizeMs = geometricMix (t.diffusionSizeMs, size);
    late.modDepthMs = t.modDepthMaxMs * clamp01 (c.modulation);
    late.modRateHz = std::clamp (c.modRateHz, 0.05, 5.0);
    late.motion = clamp01 (c.motion);
    late.toneCorrection = c.toneCorrection;
    late.freeze = c.freeze;
    late.seed = t.seed;
    late.matrix = FeedbackMatrixType::Hadamard;
    if (! c.classic)
    {
        auto& s = late.structure;
        s.polyphase = true;
        s.scatterMs = t.scatterMs * (0.35 + 0.65 * clamp01 (c.diffusion));
        s.outputTaps = FdnStructure::kMaxTaps;
        s.levelled = true;
        late.diffusionSizeMs *= kDiffuserScale;
        s.slopes = slopes;
        s.slopeTime = c.slopeTime;
        s.slopeLevelDb = c.slopeLevelDb;
        s.seededStart = c.generation >= 5;
        if (c.generation >= 5)
        {
            // Modal density from the scattering delays, which spread every echo over many arrival
            // times instead of lengthening the lines (that would slow the build-up of the echoes).
            // They never hold the sound back by more than 3 % of the decay time: short decays die
            // out before single modes could be heard, and their level stays predictable.
            const double lineSumS = totalDelaySamples (lines, lo, hi, fs) / fs;
            const double meanLineMs = 1.0e3 * lineSumS / lines;
            const double before = 0.5 * s.scatterMs;
            const double wanted = 1.0e3 * std::max (0.0, kLoopDelayS - lineSumS) / lines;
            // In steps of 5 ms: moving Size, Decay or Diffusion changes the matrix (a crossfade of
            // two networks) only when a step is crossed, not at every value.
            const double cap = std::floor (std::min (kMaxScatterMeanMs, kMaxHoldShare * 1.0e3 * t60) / kScatterStepMs) * kScatterStepMs;
            const double mean = std::min (cap, std::ceil (std::max (wanted, 0.0) / kScatterStepMs) * kScatterStepMs);
            if (mean > before + 1.0e-6) // (long lines already give the density: the v0.4 network as it was)
            {
                s.scatterMs = 2.0 * mean;
                // Three quarters of the input enter before the scattering delays (spread like every
                // later pass), a quarter enters the lines at once so the tail starts without a gap.
                s.scatteredInput = true;
                s.directInput = kDirectInput;
                // Level of the v0.4 network: the energy a tail returns is T60 / pass, and a pass now
                // lasts longer (power ratio `pass`); the spread input reaches the lines later, by a
                // delay spread evenly over 2 x the added mean, so the decay has less of its course
                // behind it (`held`).
                const double pass = (meanLineMs + mean) / (meanLineMs + before);
                const double rate = 6.0 * kLn10 / (1.0e3 * t60); // natural-log power decay per ms
                const double span = 2.0 * (mean - before);
                const double grown = std::expm1 (rate * span) / (rate * span);
                const double held = kDirectInput + (1.0 - kDirectInput) * grown;
                s.outputScale = std::sqrt (pass / held); // within 0.5 dB rms of v0.4 (1.7 dB at most, small Ambience)
            }
        }
    }
    if (c.generation >= 6)
    {
        // The chain of all-pass layers: lines of the model's range, whatever the decay time (moving Decay
        // never changes a delay), and all-passes that fill one turn up to its length.
        const auto& r = kRing[index];
        const double before = 1.0e3 * totalDelaySamples (lines, lo, hi, fs) / fs / lines + 0.5 * late.structure.scatterMs; // (v0.5: one pass)
        const int asked = c.quality <= 0 ? 8 : (c.quality == 1 ? 16 : 32);
        late.lines = slopes > 1 ? std::max (asked, 16) : asked;
        // Mean line of the model's range (as in v0.5); the all-passes fill the turn, and lines that are few get longer.
        const double shortest = geometricMix (r.shortestMs, size);
        const double plainLo = geometricMix (t.minDelayMs, size), plainHi = geometricMix (t.maxDelayMs, size);
        const double plain = (plainHi - plainLo) / std::log (plainHi / plainLo);
        const double section = 1.0e3 * geometricMix (r.turnS, size) / (late.lines / 2);
        const double storeMean = std::clamp (section - plain, kMinStoreMeanMs, kMaxStoreMeanMs);
        late.minDelayMs = shortest;
        late.maxDelayMs = std::min (kLongestLineMs, longestFor (shortest, std::max (plain, section - storeMean)));
        const double lineMean = 1.0e3 * totalDelaySamples (late.lines, late.minDelayMs, late.maxDelayMs, fs) / fs / late.lines;
        FdnStructure s;
        s.polyphase = true;
        s.ring = true;
        s.slopes = slopes;
        s.slopeTime = c.slopeTime;
        s.slopeLevelDb = c.slopeLevelDb;
        s.storeMinMs = std::min (shortest, 0.7 * storeMean);
        s.storeMaxMs = std::min (kLongestStoreMs, longestFor (s.storeMinMs, storeMean));
        s.allpass = 0.1 + 0.7 * clamp01 (c.diffusion);
        // Level of v0.4 and v0.5: one pass of their network, but always of the model's own lines. (They stretched them for
        // long decays; a level that depends on the decay time beyond energy ~ T60 swells the tail when it is shortened.)
        s.passMs = 1.0e3 * totalDelaySamples (16, plainLo, plainHi, fs) / fs / 16.0 + 0.5 * t.scatterMs * (0.35 + 0.65 * clamp01 (c.diffusion));
        s.passMs *= dbToPower (-r.trimDb);
        late.seed = r.seed;
        late.diffusion = kDiffuserMax * clamp01 (c.diffusion);
        late.diffusionStages = 8;
        late.diffusionSizeMs = geometricMix (r.diffuserMs, size);
        late.diffusionDecays = true;
        s.passMs *= setup::diffuserEnergy (late.diffusionStages, late.diffusionSizeMs, late.diffusion, t60); // short decays keep their level
        late.structure = s;
        // Fewer and longer sections than the lines of v0.5: a deeper movement in each keeps the width of a held
        // tone in the tail (measured, docs/VALIDATION.md).
        late.modDepthMs *= std::pow ((lineMean + storeMean) / before, 0.35);
        m.modalDensityOk = true;
    }
    if (c.generation >= 7 && slopes == 1 && ! c.shimmer)
    {
        // The woven tail (docs/WEAVE_THEORY.md): dense by itself, so no diffuser in front of it. Size and model leave
        // their mark on the reflections, the onset and the movement; the level is that of the versions before.
        auto& s = late.structure;
        s.passMs /= setup::diffuserEnergy (late.diffusionStages, late.diffusionSizeMs, late.diffusion, t60);
        s.ring = false;
        s.weave = true;
        s.weaveTurn = index * kPi / 6.0;
        s.weaveGrain = clamp01 (1.0 - clamp01 (c.diffusion) / kDenseDiffusion);
        late.diffusion = 0.0;
        late.diffusionStages = 0;
    }
    m.earlyOffsetDb = t.earlyOffsetDb;
    if (! c.classic && t.earlyOffsetDb < 0.0 && t.earlyOffsetDb > -100.0)
        m.earlyOffsetDb -= 1.5; // the tail now carries its share of the first 100 ms
    return m;
}

} // namespace zygote::reverb
