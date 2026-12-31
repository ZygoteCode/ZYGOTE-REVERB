#pragma once

#include "DSP/Convolution/IrRecipe.h"
#include "DSP/Engine/AlgorithmModels.h"
#include "DSP/Engine/ParameterSpecs.h"

#include <optional>

namespace zygote::reverb::params
{
/** Maps one snapshot of plain parameter values (index order of specs()) to engine settings.
    Pure function: no allocation, no JUCE, safe on the audio thread. `tempoBpm` drives the
    synchronised delay times (one quarter note = 60 / bpm seconds). */
EngineSettings mapToEngine (const float* values, double tempoBpm, double sampleRate) noexcept;

/** Same, also returning the space model (for analysis displays). */
EngineSettings mapToEngine (const float* values, double tempoBpm, double sampleRate, SpaceModel& modelOut) noexcept;

/** Sound engine of a snapshot: 3 (Classic 0.3), 4 (Classic 0.4), 5 (Classic 0.5), 6 (Classic 0.6) or 7 (current). Parts of the sound
    that changed in a release keep their earlier behaviour under the older engines, so sessions saved
    by that release sound as they did (docs/ARCHITECTURE.md, compatibility). */
int engineGeneration (const float* values) noexcept;

/** The decay EQ (v0.3) of a snapshot, on top of a three-band decay that is already in `decay`: octave
    multipliers and the two parametric bands, as multipliers or (v0.5) as dB/s. */
void applyDecayEq (const float* values, DecaySpec& decay) noexcept;

/** Dry is all the way down and a flanger carries the direct sound, as in the factory flangers: how loud, in dB. Nothing if the direct sound
    has its own way (Dry), or none: a plug-in on a send. */
std::optional<double> soundThroughFlanger (const float* values) noexcept;

/** Default values in specs() order. */
std::vector<float> defaultValues();

/** Convolution parameters that change the kernel (IR processing, mode, hybrid split, 4-channel
    order). The owner rebuilds the node data off the audio thread when this changes. */
ConvolutionBuildSpec convolutionBuildSpec (const float* values) noexcept;

/** EQ inside the delay and ping-pong feedback loops. */
ParametricEqSettings feedbackEqSettings (const float* values) noexcept;

/** Sources, morph position and spring settings of the convolution node's IR. */
IrRecipe irRecipe (const float* values) noexcept;

} // namespace zygote::reverb::params
