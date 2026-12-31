#pragma once

#include "DSP/Core/Fft.h"

#include <array>
#include <complex>
#include <cstdint>
#include <memory>
#include <vector>

namespace zygote::reverb::weave
{
using Complex = std::complex<float>;

// The designed noise (WeaveSequence.cpp), at 44.1 or 48 kHz as it is.
extern const int kSequenceLength;            // samples per channel, one period
extern const float kSequenceStep;            // of the 16-bit numbers
extern const std::uint64_t kSequenceData[];  // left channel, then the right one

/** Sizes of the woven tail (docs/WEAVE_THEORY.md section 3), in samples at the running rate. */
struct Layout
{
    static constexpr int kPartitions = 72; // of the memory; with the head before them they are one period of the sequence
    int unit = 256;                        // N = 16 units, a hop is 7, the ramp of a block 1, the guard half a unit
    int size = 4096;                       // N: transform
    int hop = 1792;                        // B: a new block, and a partition of the sequence
    int ramp = 256;                        // X: a block fades in and out over this
    int guard = 128;                       // G: kept free on either side for what the weights spread
    int head = 4096;                       // H: the first part of the tail, done with short blocks

    static Layout forRate (double sampleRate) noexcept;
    [[nodiscard]] bool operator== (const Layout&) const = default;
};

/** What every instance at one sample rate shares: the designed sequence in the forms the network needs. */
struct Tables
{
    static constexpr int kHeadBands = 12;
    static constexpr int kPeakBands = 64;

    Layout layout;
    ComplexFft<float> fft;                    // of layout.size
    std::vector<float> window;                // of a block: ramp, flat, ramp (hop + ramp); the ramps of two blocks add up to 1
    std::vector<Complex> flat, slope;         // spectra of the partitions as they are, and times 2 v - 1 (v: 0 .. 1 along the partition)
    std::array<double, kHeadBands> headCentre {};
    std::vector<Complex> headBands;           // [band][sample] of the first `head` samples
    std::vector<float> flatPeak;              // [partition][band]: largest |flat| in each of kPeakBands parts of the spectrum

    [[nodiscard]] const Complex* flatOf (int partition) const noexcept { return flat.data() + (std::ptrdiff_t) partition * layout.size; }
    [[nodiscard]] const Complex* slopeOf (int partition) const noexcept { return slope.data() + (std::ptrdiff_t) partition * layout.size; }
    [[nodiscard]] const Complex* headBand (int band) const noexcept { return headBands.data() + (std::ptrdiff_t) band * layout.head; }

    /** Made by the first caller, kept while somebody uses it. Not for the audio thread. */
    static std::shared_ptr<const Tables> forRate (double sampleRate);
};

/** One period of the sequence at a rate that is `scale` (1, 2, 4) times that of the design, unit mean square per channel. */
std::vector<Complex> sequence (int scale);

} // namespace zygote::reverb::weave
