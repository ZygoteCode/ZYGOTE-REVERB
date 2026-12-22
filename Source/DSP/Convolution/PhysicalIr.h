#pragma once

#include "DSP/Convolution/IrTools.h"

#include <array>
#include <functional>

namespace zygote::reverb
{
/** v0.5 "Physical Plate": a tensioned steel plate (0.5 mm, 2:1, 1.0 .. 2.4 m long) computed from
    its physics. Modes of a simply supported thin plate, w_mn^2 = (D / rho h) k^4 + (T / rho h) k^2
    with k^2 = (m pi / Lx)^2 + (n pi / Ly)^2 (Kirchhoff bending plus the membrane term of the
    tension), every mode up to 18 kHz (33 589 at the largest size). The driver sits off-centre and
    two pickups take the left and right outputs, so every mode is weighted by the product of the mode
    shape at the driver and at its pickup. Damping: T60(f) = decay / sqrt(1 + (f / damping)^2) (the
    damping pad shortens the highs). The modal sum is exact, in the time domain (no truncated spectral
    lines, so no smeared attack and no pre-echo): each mode a complex recursion advanced 8 samples
    at a time, chunks on several threads, a mode dropped once 100 dB down. Not real-time.
    Empty soon after `cancelled` (called from several threads) returns true. */
struct PlateSettings
{
    double size = 0.5;        // 0 .. 1: 1.0 x 0.5 m .. 2.4 x 1.2 m
    double decayS = 3.5;      // T60 at low frequencies
    double dampingHz = 4000.0;
    double width = 0.7;       // 0 .. 1: spacing of the two pickups

    [[nodiscard]] bool operator== (const PlateSettings&) const = default;
};
IrData generatePlateIr (const PlateSettings& settings, double sampleRate, const std::function<bool()>& cancelled = {});

/** v0.5 "Room Designer": a rectangular room from its dimensions and the materials of its walls,
    floor and ceiling (docs/CONVOLUTION_ENGINE.md). Nine octaves, 63 Hz .. 16 kHz.
    - Decay per octave: Eyring, T60 = 0.161 V / (-S ln(1 - a) + 4 m V), a the mean absorption of the
      surfaces (published coefficient tables), m the absorption of the air (ISO 9613-1); 0.1 .. 20 s.
    - Mirror images (Allen & Berkley) of every order until 40 dB of their energy has been scattered, each
      with the reflection factors of the surfaces it hit; each hit scatters a share s of the
      energy (a typical value per material).
    - The scattered sound: random arrivals with the energy statistical room acoustics gives it, the growing density
      of the paths and the coherence of a diffuse field between the two pickups (50 cm apart).
    The response starts when the direct sound (the dry signal) arrives, so the gap before the first reflection,
    the build-up and the stereo width follow from the room; nothing is tuned by ear. The level is normalised. Not
    real-time (~0.1 s on several threads). Empty soon after `cancelled` (called from several threads) returns true. */
struct RoomDesign
{
    double width = 12.0, length = 20.0, height = 8.0; // metres
    int walls = 2, floor = 3, ceiling = 2;            // indices into roomMaterialNames()
    double distance = 0.4;                            // 0 .. 1: source to listener along the room

    [[nodiscard]] bool operator== (const RoomDesign&) const = default;
};
const std::array<const char*, 10>& roomMaterialNames();
inline constexpr int kRoomOctaves = 9; // 63 Hz .. 16 kHz
/** Eyring decay times of the design per octave, 63 Hz .. 16 kHz (seconds). */
std::array<double, kRoomOctaves> designedDecayTimes (const RoomDesign& room);
IrData generateDesignedRoomIr (const RoomDesign& room, double sampleRate, const std::function<bool()>& cancelled = {});

} // namespace zygote::reverb
