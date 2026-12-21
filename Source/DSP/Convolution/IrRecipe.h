#pragma once

#include "DSP/Convolution/SpringIr.h"

#include <string>
#include <vector>

namespace zygote::reverb
{
/** Where the impulse response of the convolution node comes from: one source, or a morph of two.
    Sources (the choice lists "IR Source" and "IR Source B"): 0 the user's file, then the built-in
    synthetic responses, then the spring tank. */
struct IrRecipe
{
    int sourceA = 0, sourceB = 0;
    double morph = 0.0;    // 0 only A .. 1 only B
    SpringSettings spring; // defaults when no spring is involved

    [[nodiscard]] bool operator== (const IrRecipe&) const = default;
    [[nodiscard]] bool usesA() const noexcept { return morph < 1.0; }
    [[nodiscard]] bool usesB() const noexcept { return morph > 0.0; }
    [[nodiscard]] bool uses (int source) const noexcept { return (usesA() && sourceA == source) || (usesB() && sourceB == source); }
};

/** Names of all sources in choice order. */
[[nodiscard]] std::vector<std::string> irSourceNames();
[[nodiscard]] int numIrSources() noexcept;
[[nodiscard]] int springSource() noexcept;

/** Generates source `source` (>= 1) at `sampleRate`. Not real-time. */
[[nodiscard]] IrData generateIrSource (int source, const SpringSettings& spring, double sampleRate);

/** The morph of two sources, each trimmed to its onset, resampled and normalised first. */
[[nodiscard]] IrData morphIrSources (const IrData& a, const IrData& b, double morph, double sampleRate);

} // namespace zygote::reverb
