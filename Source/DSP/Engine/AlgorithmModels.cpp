#include "DSP/Engine/AlgorithmModels.h"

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
    };

    // Values are design choices documented in docs/ALGORITHMS.md; the delay ranges keep the
    // modal density above Schroeder's limit for the model's typical decay times.
    constexpr ModelTable kTables[kNumAlgorithms] = {
        // Room
        { { 7.0, 14.0 }, { 28.0, 55.0 }, { 3.5, 2.8, 2.4 }, { 10.0, 8.0, 3.8 }, 0.82, 3, 0.72, 4, { 6.0, 12.0 }, 0.4, 0.0, 0x524F4Fu },
        // Chamber
        { { 12.0, 22.0 }, { 45.0, 85.0 }, { 5.0, 3.5, 3.0 }, { 14.0, 9.0, 6.0 }, 0.88, 3, 0.75, 5, { 8.0, 16.0 }, 0.5, -1.0, 0x434841u },
        // Hall
        { { 20.0, 40.0 }, { 75.0, 140.0 }, { 16.0, 11.0, 7.0 }, { 45.0, 28.0, 17.0 }, 0.80, 2, 0.75, 6, { 12.0, 26.0 }, 0.8, -2.0, 0x48414Cu },
        // Cathedral
        { { 35.0, 60.0 }, { 120.0, 220.0 }, { 35.0, 18.0, 18.0 }, { 90.0, 40.0, 35.0 }, 0.85, 2, 0.78, 6, { 18.0, 34.0 }, 1.0, -3.0, 0x434154u },
        // Plate: no early reflections (a plate has no walls), dense short lines, fast build-up
        { { 4.0, 7.0 }, { 30.0, 55.0 }, { 3.0, 2.0, 2.0 }, { 3.0, 2.0, 2.0 }, 0.5, 1, 0.80, 8, { 4.0, 9.0 }, 0.25, -120.0, 0x504C41u },
        // Ambience
        { { 4.0, 8.0 }, { 16.0, 32.0 }, { 3.0, 2.5, 2.3 }, { 8.0, 6.0, 3.0 }, 0.78, 3, 0.60, 3, { 4.0, 8.0 }, 0.2, 2.0, 0x414D42u },
    };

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
    room.sy = std::min (room.ry + std::max (distance, 0.3), room.ly - 0.3);
    room.sz = room.rz;
    room.micSpacing = 0.05 + 0.95 * clamp01 (c.earlySpread);
    room.reflectivity = t.reflectivity;
    room.maxOrder = t.maxOrder;
    m.early.dampingHz = std::clamp (c.earlyDampingHz, 1000.0, 20000.0);

    m.roomVolume = room.lx * room.ly * room.lz;
    m.mixingTimeS = (0.58 * std::sqrt (m.roomVolume) + 21.2) * 1.0e-3;
    room.maxTimeSeconds = std::clamp (2.0 * m.mixingTimeS, 0.030, 0.150);
    m.lateOffsetS = 0.5 * m.mixingTimeS;

    // --- late network ------------------------------------------------------------------------
    double lo = geometricMix (t.minDelayMs, size), hi = geometricMix (t.maxDelayMs, size);
    int lines = (c.quality <= 0) ? 8 : (c.quality == 1 ? 16 : 32);
    const double t60 = std::max (c.decayS, 0.05);
    const double required = 0.15 * t60 * fs; // Schroeder's modal-density rule
    while (totalDelaySamples (lines, lo, hi, fs) < required && lines < 32)
        lines *= 2;
    if (totalDelaySamples (lines, lo, hi, fs) < required)
    {
        const double scale = std::min (required / totalDelaySamples (lines, lo, hi, fs), 300.0 / hi);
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
    late.freeze = c.freeze;
    late.seed = t.seed;
    late.matrix = FeedbackMatrixType::Hadamard;
    m.earlyOffsetDb = t.earlyOffsetDb;
    return m;
}

} // namespace zygote::reverb
