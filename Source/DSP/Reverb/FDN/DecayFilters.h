#pragma once

#include "DSP/Eq/EqBand.h"
#include "DSP/Eq/GraphicEq.h"
#include "DSP/Filters/Biquad.h"
#include "DSP/Reverb/FDN/DecaySpec.h"
#include "DSP/Reverb/FDN/FdnKernel.h"

#include <array>
#include <vector>

namespace zygote::reverb
{
/** Squared magnitude of a biquad as a function of p0 = cos^2 (w/2), p1 = sin^2 (w/2), p2 = 4 p0 p1. */
struct SquaredResponse // (n0 p0 + n1 p1 + n2 p2) / (d0 p0 + d1 p1 + d2 p2)
{
    double n0, n1, n2, d0, d1, d2;
    explicit SquaredResponse (const BiquadCoefficients& c) noexcept
    {
        auto sq = [] (double x) { return x * x; };
        n0 = sq (c.b0 + c.b1 + c.b2);
        n1 = sq (c.b0 - c.b1 + c.b2);
        n2 = -4.0 * c.b0 * c.b2;
        d0 = sq (1.0 + c.a1 + c.a2);
        d1 = sq (1.0 - c.a1 + c.a2);
        d2 = -4.0 * c.a2;
    }
    [[nodiscard]] double at (double p0, double p1, double p2) const noexcept
    {
        return (n0 * p0 + n1 * p1 + n2 * p2) / (d0 * p0 + d1 * p1 + d2 * p2);
    }
};

/** (Down to -300 dB: a pass can be longer than its decay time.) */
[[nodiscard]] inline double responseToDb (double power) noexcept { return 10.0 * std::log10 (std::max (power, 1.0e-30)); }

/** Attenuation filter of one recirculating line: a gain, a low and a high shelf, then the stages of
    the decay EQ (docs/EQ.md section 5). */
struct LineFilter
{
    double gain = 1.0;
    BiquadCoefficients low, high;
    std::array<SvfCoefficients, FdnBlock::kMaxStages> stage {};
    std::array<int, FdnBlock::kMaxStages> kind {}; // 0 .. 9 octave bands, 10 and 11 parametric bands, 12 the adaptive one
    int stages = 0;
    double peak = 1.0; // largest magnitude of shelves and stages over frequency (without `gain`)

    /** Loss at one frequency, in dB. */
    [[nodiscard]] double responseDb (double freqHz, double sampleRate) const noexcept;
};

/** Decay of an all-pass memory (v0.6): a gain and one biquad, the first-order shelves of three decay times at the
    crossovers of the specification. With a decay EQ the times are those of the equalised decay at the low, middle
    and high octaves; where that would lose more than the whole pass may (a stretched band), all of them are longer. */
struct StoreDecay
{
    double samples = 0.0;                      // delay of the memory, scaled by the share of its loss it takes
    double t60Low = 1.0, t60Mid = 1.0, t60High = 1.0;
    double lowDb = 0.0, highDb = 0.0;          // gains of the two shelves
    double gain = 1.0;
    BiquadCoefficients tone;

    /** @param spec   decay asked for, times `ratio`
        @param delay  of the memory, samples
        @param pass   of the whole pass, the memory included */
    void design (const DecaySpec& spec, double ratio, double delay, double pass, double sampleRate) noexcept;
    /** Only the three decay times. */
    void setTimes (const DecaySpec& spec, double ratio) noexcept;
    /** The two first-order shelves at the crossovers of `spec` as one biquad (1 between them). */
    [[nodiscard]] static BiquadCoefficients shelves (const DecaySpec& spec, double lowDb, double highDb, double sampleRate) noexcept;
    [[nodiscard]] double lossDb (double freqHz, double sampleRate) const noexcept; // (a negative gain in dB)
    [[nodiscard]] double largestGain() const noexcept;
};

/** Designs the attenuation filters of the late networks (Jot & Chaigne 1991, decay EQ after Prawda,
    Schlecht & Valimaki 2019): a signal that spends `length` samples per pass must lose
    60 length / (fs T60(f)) dB at every frequency. prepare() allocates, design() does not. */
class DecayFilterDesigner
{
public:
    void prepare (double sampleRate);

    /** @param length           samples per pass, all delays of the pass included
        @param ratio            decay time of the line's slope over the main one
        @param extraGain        further gain of the pass that the filter has to include (losses of a pitch voice)
        @param compensateReads  the pass goes through a modulated polyphase read, whose loss is part of the target
        @param store            loss that the pass has elsewhere (v0.6: in the memory of an all-pass): the filter does the rest */
    void design (const DecaySpec& spec, double length, double ratio, double extraGain, bool compensateReads, LineFilter& out, const StoreDecay* store = nullptr) noexcept;

private:
    struct GridPoint // squared-magnitude terms of a biquad at one frequency
    {
        double p0 = 0.0, p1 = 0.0, p2 = 0.0;
    };
    /** baseDb: loss of the pass without the EQ, runningDb: what is there before the bells (null: the same). */
    template <typename BaseDb, typename RunningDb> void solveOctaves (const double* logScale, double* gains, bool compensate, const BaseDb& baseDb, const RunningDb* runningDb) const noexcept;

    double fs = 48000.0;
    GeqDesigner octaves;           // ten octave bands
    std::vector<GridPoint> grid;   // loop-gain grid, 20 Hz .. Nyquist
    std::vector<double> gridTan;   // tan(w/2) of the same points
    std::vector<double> gridPower; // scratch of design()
    std::array<GridPoint, 2 * DecaySpec::kGraphicBands - 1> designPoint {};
    std::array<double, 2 * DecaySpec::kGraphicBands - 1> designFrequency {};
};

} // namespace zygote::reverb
