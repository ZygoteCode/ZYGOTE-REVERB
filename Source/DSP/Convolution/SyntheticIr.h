#pragma once

#include "DSP/Convolution/IrTools.h"

#include <cstdint>
#include <string>
#include <vector>

namespace zygote::reverb
{
/** Envelope families of the synthetic impulse responses. */
enum class SyntheticShape
{
    Natural,   // exponential decay per band
    Gated,     // nearly flat, then a short fade at the gate time (gated reverb)
    Reverse,   // a natural decay played backwards: the energy swells towards the end
    Nonlinear, // rises to 40 % of the length, then falls linearly to silence
    Bloom,     // slow attack (1 - e^{-t/a}) times the natural decay
};

/** Recipe of a synthetic IR (docs/CONVOLUTION_ENGINE.md section 7). Every value is deterministic
    for a given seed, so presets that use a synthetic IR are reproducible bit for bit. */
struct SyntheticIrSpec
{
    std::string name;
    SyntheticShape shape = SyntheticShape::Natural;
    double t60Low = 2.0, t60Mid = 2.0, t60High = 1.2;
    double lengthS = 0.0;       // 0: derived from the decay (1.5 x the longest band T60, <= 10 s)
    double gateS = 0.35;        // Gated / Nonlinear: active length
    double attackS = 0.3;       // Bloom
    double density = 4000.0;    // velvet-noise pulses per second
    double roomSize = 0.0;      // 0: no discrete early reflections; else size (0..1) of an image-source room
    double width = 0.9;         // 0 identical channels .. 1 uncorrelated
    bool trueStereo = false;    // 4 channels (LL, LR, RL, RR) instead of 2
    std::uint64_t seed = 1;
    // v0.5 Room Designer: explicit room for the early reflections (0: from roomSize)
    double roomLx = 0.0, roomLy = 0.0, roomLz = 0.0;
    double sourceDistance = 0.5; // 0 .. 1 of the free length in front of the listener
    double reflectivity = 0.0;   // pressure reflection coefficient of the walls (0: the model's default)
};

/** Velvet-noise synthesis (Järveläinen & Karjalainen 2007; Välimäki et al. 2017): one pulse of
    random sign at a random position in every grid cell of fs/density samples. The sequence is split
    by a zero-phase complementary filter bank (4th-order Butterworth forward-backward at 250 Hz and
    4 kHz: low + mid + high = input exactly), each band is multiplied by its own exponential envelope
    10^(-3 t / T60_band), and the bands are summed and shaped by the envelope family. With equal band
    decays the result is the velvet sequence times one exponential, without colouration. Channels
    mix a common and an independent sequence for the requested width (correlation 1 - width).
    Optional discrete early reflections come from the same image-source model as the algorithmic
    engine. The result is normalised to unit energy on the loudest channel. Not real-time. */
IrData generateSyntheticIr (const SyntheticIrSpec& spec, double sampleRate);

/** The built-in synthetic IRs offered by the convolution node (index = parameter choice). */
const std::vector<SyntheticIrSpec>& builtInSyntheticIrs();

} // namespace zygote::reverb
