#pragma once

#include <algorithm>
#include <array>
#include <cmath>

namespace zygote::reverb
{
/** Decay specification of the late field: a three-band base (seconds of 60 dB decay below the low
    crossover, between the crossovers, above the high crossover), then the decay EQ (v0.3):
    T60 multipliers at the ten ISO octave centres (31.5 Hz .. 16 kHz) and two bell-shaped
    parametric decay bands. The decay EQ changes how long each frequency rings, never its level
    (docs/EQ.md section 5). */
struct DecaySpec
{
    static constexpr int kGraphicBands = 10;
    static constexpr int kParametricBands = 2;

    struct Band
    {
        bool on = false;
        double freqHz = 1000.0;
        double q = 1.0;
        double scale = 1.0; // T60 multiplier at the centre frequency

        [[nodiscard]] bool operator== (const Band&) const = default;
    };

    double t60Low = 2.0;
    double t60Mid = 2.0;
    double t60High = 1.2;
    double lowCrossoverHz = 250.0;
    double highCrossoverHz = 4000.0;
    std::array<double, kGraphicBands> graphicScale { 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0 };
    std::array<Band, kParametricBands> bands {};
    Band adaptive {};   // v0.5 Adaptive Decay: set by the engine from the smart damping, only shortens (scale <= 1)

    [[nodiscard]] bool operator== (const DecaySpec&) const = default;

    /** v0.5: decay time this spec asks for at f, without the parametric bands: the three-band
        shelves as decay rates with first-order transitions, times the graphic octave factor
        (log-interpolated between centres). The design reaches it within a few %. */
    [[nodiscard]] double baseTime (double f, bool round = false) const noexcept
    {
        const double rl = 1.0 / std::max (t60Low, 0.01), rm = 1.0 / std::max (t60Mid, 0.01), rh = 1.0 / std::max (t60High, 0.01);
        const double xl = f / std::max (lowCrossoverHz, 1.0), xh = f / std::max (highCrossoverHz, 1.0);
        double rate = rm + (rl - rm) / (1.0 + xl * xl) + (rh - rm) * xh * xh / (1.0 + xh * xh);
        const double place = std::clamp (std::log2 (std::max (f, 1.0) / kGraphicCentres[0]), 0.0, (double) kGraphicBands - 1.0);
        const int k = std::min (kGraphicBands - 2, (int) place);
        double r = place - k;
        if (round)
            r = r * r * (3.0 - 2.0 * r);
        rate /= std::exp ((1.0 - r) * std::log (std::clamp (graphicScale[(std::size_t) k], 0.05, 20.0))
                          + r * std::log (std::clamp (graphicScale[(std::size_t) k + 1], 0.05, 20.0)));
        return 1.0 / std::max (rate, 1.0e-3);
    }
    /** The three-band decay alone, without the decay EQ. */
    [[nodiscard]] double withoutEq (double f) const noexcept
    {
        const double rl = 1.0 / std::max (t60Low, 0.01), rm = 1.0 / std::max (t60Mid, 0.01), rh = 1.0 / std::max (t60High, 0.01);
        const double xl = f / std::max (lowCrossoverHz, 1.0), xh = f / std::max (highCrossoverHz, 1.0);
        return 1.0 / std::max (rm + (rl - rm) / (1.0 + xl * xl) + (rh - rm) * xh * xh / (1.0 + xh * xh), 1.0e-3);
    }
    /** baseTime with the parametric bands (bell weights in the decay-rate domain, as designed). `round`: between the
        octave centres along smoothStep instead of straight lines, so the curve has no corners (v0.7, the woven tail,
        which follows it bin by bin: a corner in frequency is a long echo in time). */
    [[nodiscard]] double time (double f, bool round = false) const noexcept
    {
        double rate = 1.0 / baseTime (f, round);
        for (const auto& b : { bands[0], bands[1], adaptive })
            if (b.on && b.scale != 1.0)
            {
                const double c = std::max (b.freqHz, 1.0), y = (f / c - c / std::max (f, 1.0)) * std::clamp (b.q, 0.2, 20.0);
                rate *= 1.0 + (1.0 / std::clamp (b.scale, 0.05, 20.0) - 1.0) / (1.0 + y * y);
            }
        return 1.0 / std::max (rate, 1.0e-3);
    }

    [[nodiscard]] bool hasDecayEq() const noexcept
    {
        for (double s : graphicScale)
            if (s != 1.0)
                return true;
        for (const auto& b : bands)
            if (b.on && b.scale != 1.0)
                return true;
        return adaptive.on && adaptive.scale != 1.0;
    }
    /** ISO octave centres of the graphic decay bands. */
    static constexpr double kGraphicCentres[kGraphicBands] = { 31.5, 63.0, 125.0, 250.0, 500.0, 1000.0, 2000.0, 4000.0, 8000.0, 16000.0 };
};

/** What happens to the network while Freeze is engaged (docs/FDN_THEORY.md section 8). */
enum class FreezeMode : int
{
    Freeze = 0,   // the tail is held, new input is muted
    Infinite,     // the tail is held and new input keeps adding to it (energy governor)
    NearInfinite, // very long flat decay (90 s), input on
    KillInput,    // input muted, the tail decays normally
    Count
};

/** Structure of the network beyond the plain delay lines (v0.4). The defaults are exactly the v0.3
    network ("Classic" engine): Hermite reads, one Hadamard matrix, one decay slope. */
struct FdnStructure
{
    static constexpr int kMaxSlopes = 3;
    static constexpr int kMaxTaps = 4;

    bool polyphase = false;   // 12-tap passive interpolator instead of the 4-point Hermite one
    double scatterMs = 0.0;   // longest delay inside the mixing matrix (0: plain matrix)
    int outputTaps = 1;       // points of each line that feed the output, 1 (its end) .. 4
    bool levelled = false;    // output level independent of the number of lines (v0.3: -3 dB per doubling)
    int slopes = 1;           // number of decay slopes (groups of lines), 1 .. 3
    std::array<double, kMaxSlopes> slopeTime { 1.0, 1.0, 1.0 };        // T60 of each slope, times the main decay
    std::array<double, kMaxSlopes> slopeLevelDb { 0.0, -120.0, -120.0 }; // initial level of each slope
    double outputScale = 1.0; // v0.5: output level, against the longer passes of a larger scattering
    bool scatteredInput = false; // v0.5: the input enters before the mixing matrix (spread like every pass)
    double directInput = 0.0;    // v0.5: share of the input energy that still enters the lines directly
    bool lengthWeightedInput = false; // v0.5 hybrid tail: input energy of each line in proportion to its length
    bool seededStart = false; // v0.5: after every reset() the modulation starts where the seed says, whatever has
                              // sounded before (the earlier versions go on from where they are)

    // v0.6: a closed chain of all-pass layers (RingNetwork) in place of the mixing matrix. It uses slopes and
    // slopeTime / slopeLevelDb of the above, and
    bool ring = false;
    double storeMinMs = 10.0, storeMaxMs = 60.0; // delays of the all-passes, ascending along the chain
    double allpass = 0.6;                        // their coefficient
    double passMs = 45.0; // the tail returns the energy of a mixing-matrix network whose passes last this long

    // v0.7: the woven tail (WeaveNetwork) in place of both. It uses passMs, and
    bool weave = false;
    double weaveTurn = 0.0;  // radians the stereo picture is turned by: another tail of the same qualities
    double weaveGrain = 0.0; // 0 dense from the first sample .. 1 single grains that close up within the first 85 ms

    [[nodiscard]] bool operator== (const FdnStructure&) const = default;
};

struct ShimmerSettings
{
    double amount = 0.0;      // 0 .. 1: share of the shimmer lines that carry the shifted signal
    double semitones = 12.0;
    double cutoffHz = 8000.0;

    [[nodiscard]] bool operator== (const ShimmerSettings&) const = default;
};

} // namespace zygote::reverb
