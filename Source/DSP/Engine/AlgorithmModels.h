#pragma once

#include "DSP/Engine/ZusteEngine.h"

namespace zygote::reverb
{
/** Reverb algorithm models (docs/ALGORITHMS.md). Each model is a documented mapping from a few
    musical controls to the structure of the late network and of the early reflections — not a
    preset, and not a copy of any commercial algorithm. */
enum class Algorithm
{
    Room,
    Chamber,
    Hall,
    Cathedral,
    Plate,
    Ambience,
    Count
};

inline constexpr int kNumAlgorithms = static_cast<int> (Algorithm::Count);
const char* algorithmName (Algorithm a) noexcept;

/** Musical controls shared by every model. */
struct SpaceControls
{
    Algorithm algorithm = Algorithm::Hall;
    double size = 0.5;            // 0 .. 1
    double decayS = 2.5;          // mid-band T60
    double lowDecayRatio = 1.2;   // T60_low / T60_mid
    double highDecayRatio = 0.55; // T60_high / T60_mid
    double lowCrossoverHz = 250.0;
    double highCrossoverHz = 4500.0;
    double diffusion = 0.7;       // 0 .. 1 (scaled to the allpass coefficient range)
    double modulation = 0.3;      // 0 .. 1 (scaled to the model's depth range)
    double modRateHz = 0.5;
    double motion = 0.0;          // v0.5: 0 .. 1 rotating feedback matrix (no Doppler)
    bool toneCorrection = false;  // v0.5: Jot's tonal correction after the network
    double earlyShape = 0.5;      // 0 .. 1 room proportions (narrow/tall .. wide/low)
    double sourceDistance = 0.4;  // 0 .. 1 source-to-listener distance inside the room
    double earlySpread = 0.5;     // 0 .. 1 receiver spacing (early-reflection width)
    double earlyDampingHz = 9000.0;
    double micPattern = 1.0;      // v0.5: a of the receivers' pickup a + (1 - a) cos(theta) (1 omni .. 0 figure-8)
    double micAngleRad = 0.0;     // v0.5: receivers turned this far from the source, each to its side
    double scattering = 0.0;      // v0.5: share of every wall hit that is scattered (0 .. 1)
    int quality = 1;              // 0: 8 lines, 1: 16 lines, 2: 32 lines (raised automatically, see below)
    bool freeze = false;
    bool classic = false;         // the v0.3 sound: network, reflections and tail onset as they were
    int generation = 7;           // sound engine: 3 (Classic 0.3, with classic), 4 (v0.4), 5 (v0.5), 6 (v0.6), 7 (current)
    bool shimmer = false;         // the tail is to climb in pitch: from v0.7 on the ring network of v0.6 does that
    int slopes = 1;               // decay slopes (docs/FDN_THEORY.md section 9), time and level of each
    std::array<double, FdnStructure::kMaxSlopes> slopeTime { 1.0, 1.0, 1.0 };
    std::array<double, FdnStructure::kMaxSlopes> slopeLevelDb { 0.0, -120.0, -120.0 };
};

/** Result of a model: settings for the late network and the early reflections, plus the timing
    of the hand-over between them. */
struct SpaceModel
{
    LateSettings late;
    EarlySettings early;
    double lateOffsetS = 0.0;     // late tail start after the early reflections
    double earlyOffsetDb = 0.0;   // model level of the early reflections (-120 = none, e.g. Plate)
    double roomVolume = 0.0;      // m^3 of the early-reflection room
    double mixingTimeS = 0.0;     // Lindau et al. perceptual mixing time t_mp50 for that volume
    bool modalDensityOk = true;   // Schroeder: total delay >= 0.15 T60 fs (else lines were raised)
};

/** Builds the model:
    - early room: dimensions scale with size and are shaped by earlyShape; perceptual mixing time
      t_mp50 = 0.58 sqrt(V) + 21.2 ms (Lindau, Kosanke & Weinzierl, JAES 2012) sets the length of
      the reflection window (2 t_mp50, at most 150 ms) and the late offset (t_mp50 / 2 in the
      classic sound; a quarter of it now that the tail leaves at full energy from the start);
      the source stands off the centre line and the receivers up to 1.9 m apart, so that the
      reflections of large rooms differ between the channels;
    - late network: per-model delay range scaled by size; the line count is raised from the
      requested quality until Schroeder's modal-density rule sum(m_i) >= 0.15 T60 fs holds (32
      lines at most; modalDensityOk reports whether it could be met); from v0.5 the scattering
      delays bring the sum of all loop delays to 1.3 s (docs/FDN_THEORY.md section 10), with the
      output level kept as it was;
    - decay: T60 per band from decayS and the two ratios. */
SpaceModel buildSpaceModel (const SpaceControls& c, double sampleRate) noexcept;

} // namespace zygote::reverb
