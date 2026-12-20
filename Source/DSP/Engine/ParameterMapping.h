#pragma once

#include "DSP/Engine/AlgorithmModels.h"
#include "DSP/Engine/ParameterSpecs.h"

namespace zygote::reverb::params
{
/** Maps one snapshot of plain parameter values (index order of specs()) to engine settings.
    Pure function: no allocation, no JUCE, safe on the audio thread. `tempoBpm` drives the
    synchronised delay times (one quarter note = 60 / bpm seconds). */
EngineSettings mapToEngine (const float* values, double tempoBpm, double sampleRate) noexcept;

/** Same, also returning the space model (for analysis displays). */
EngineSettings mapToEngine (const float* values, double tempoBpm, double sampleRate, SpaceModel& modelOut) noexcept;

/** Default values in specs() order. */
std::vector<float> defaultValues();

} // namespace zygote::reverb::params
