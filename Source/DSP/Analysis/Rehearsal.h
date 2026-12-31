#pragma once

#include "DSP/Analysis/Space/SpaceSignal.h"

#include <array>
#include <vector>

namespace zygote::reverb
{
/** Our own engine playing where nobody listens: what a setting does is found out, not guessed (v0.7, docs/SPACE.md and docs/ASSISTANT.md).
    Offline, for a background thread. `values`: plain values of all of params::specs(). */
space::Recording rehearse (const space::Recording& x, const std::vector<float>& values, double tempoBpm = 120.0, space::Cancel cancel = nullptr);

/** Energy of both channels in the octaves from 63 Hz to 16 kHz, in steps of 256 samples (5.3 ms). */
inline constexpr int kRehearsalOctaves = 9;
std::vector<std::array<double, kRehearsalOctaves>> energySteps (const space::Recording& h);

/** Loudness after ITU-R BS.1770 (K weighting, both gates) of a recording at 48 kHz, LUFS; -120 for silence. */
double loudnessOf (const space::Recording& x);
} // namespace zygote::reverb
