#pragma once

#include "DSP/Convolution/PhysicalIr.h"
#include "DSP/Convolution/SpringIr.h"

#include <functional>
#include <string>
#include <vector>

namespace zygote::reverb
{
/** Where the impulse response of the convolution node comes from: one source, or a morph of two.
    Sources (the choice lists "IR Source" and "IR Source B"): 0 the user's file, then the built-in
    synthetic responses, then the spring tank, then (v0.5) the physical plate and the room designer.
    Sources are only ever appended. */
struct IrRecipe
{
    int sourceA = 0, sourceB = 0;
    double morph = 0.0;    // 0 only A .. 1 only B
    SpringSettings spring; // defaults when no spring is involved
    PlateSettings plate;   // v0.5 (defaults when the plate is not involved)
    RoomDesign room;       // v0.5 (defaults when the room designer is not involved)

    [[nodiscard]] bool operator== (const IrRecipe&) const = default;
    [[nodiscard]] bool usesA() const noexcept { return morph < 1.0; }
    [[nodiscard]] bool usesB() const noexcept { return morph > 0.0; }
    [[nodiscard]] bool uses (int source) const noexcept { return (usesA() && sourceA == source) || (usesB() && sourceB == source); }
};

/** Names of all sources in choice order. */
[[nodiscard]] std::vector<std::string> irSourceNames();
[[nodiscard]] int numIrSources() noexcept;
[[nodiscard]] int springSource() noexcept;
[[nodiscard]] int plateSource() noexcept; // v0.5
[[nodiscard]] int roomSource() noexcept;  // v0.5

/** The settings source `source` is generated from (the spring, plate or room part; defaults for the
    others), e.g. to cache generated IRs by what they depend on. */
[[nodiscard]] IrRecipe settingsForSource (const IrRecipe& recipe, int source);

/** Generates source `source` (>= 1) at `sampleRate` from the settings of `recipe`. Not real-time. The
    plate and the room give up (empty) soon after `cancelled` returns true; it is called from several threads. */
[[nodiscard]] IrData generateIrSource (int source, const IrRecipe& recipe, double sampleRate, const std::function<bool()>& cancelled = {});

/** The morph of two sources, each trimmed to its onset, resampled and normalised first. */
[[nodiscard]] IrData morphIrSources (const IrData& a, const IrData& b, double morph, double sampleRate);

} // namespace zygote::reverb
