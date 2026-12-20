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

/** Convolution parameters that change the kernel (IR processing, mode, hybrid split, 4-channel
    order). The owner rebuilds the node data off the audio thread when this changes. */
ConvolutionBuildSpec convolutionBuildSpec (const float* values) noexcept;

/** IR source of the convolution node: 0 = the user's file, n >= 1 = builtInSyntheticIrs()[n - 1]. */
int convolutionSource (const float* values) noexcept;

} // namespace zygote::reverb::params
