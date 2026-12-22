#pragma once

#include "DSP/Convolution/IrTools.h"

#include <array>

namespace zygote::reverb
{
/** v0.5 "Physical Plate": a tensioned steel plate (0.5 mm, 2:1, 1.0 .. 2.4 m long) computed from
    its physics. Modes of a simply supported thin plate, w_mn^2 = (D / rho h) k^4 + (T / rho h) k^2
    with k^2 = (m pi / Lx)^2 + (n pi / Ly)^2 (Kirchhoff bending plus the membrane term of the
    tension), every mode up to 18 kHz (~20 000 at the largest size). The driver sits off-centre and
    two pickups take the left and right outputs, so every mode is weighted by the product of the mode
    shape at the driver and at its pickup. Damping: T60(f) = decay / sqrt(1 + (f / damping)^2) (the
    damping pad shortens the highs). The modal sum is exact, in the time domain (no truncated spectral
    lines, so no smeared attack and no pre-echo): each mode a complex recursion advanced 8 samples
    at a time, chunks on several threads, a mode dropped once 100 dB down. Not real-time. */
struct PlateSettings
{
    double size = 0.5;        // 0 .. 1: 1.0 x 0.5 m .. 2.4 x 1.2 m
    double decayS = 3.5;      // T60 at low frequencies
    double dampingHz = 4000.0;
    double width = 0.7;       // 0 .. 1: spacing of the two pickups

    [[nodiscard]] bool operator== (const PlateSettings&) const = default;
};
IrData generatePlateIr (const PlateSettings& settings, double sampleRate);

/** v0.5 "Room Designer": a rectangular room from its dimensions and the materials of its walls,
    floor and ceiling. Absorption per octave (125 Hz .. 4 kHz) from published coefficient tables,
    Eyring's T60 = 0.161 V / (-S ln(1 - a) + 4 m V) per band (air absorption m included), the
    early reflections from the same image-source model as the algorithmic engine (reflection
    coefficient from the mean absorption), the late field as velvet noise with the three-band decay
    of the room. Not real-time. */
struct RoomDesign
{
    double width = 12.0, length = 20.0, height = 8.0; // metres
    int walls = 2, floor = 3, ceiling = 2;            // indices into roomMaterialNames()
    double distance = 0.4;                            // 0 .. 1: source to listener along the room

    [[nodiscard]] bool operator== (const RoomDesign&) const = default;
};
const std::array<const char*, 10>& roomMaterialNames();
/** Eyring decay times of the design per octave 125, 250, 500, 1k, 2k, 4k Hz (seconds). */
std::array<double, 6> designedDecayTimes (const RoomDesign& room);
IrData generateDesignedRoomIr (const RoomDesign& room, double sampleRate);

} // namespace zygote::reverb
