#pragma once

#include <vector>

namespace zygote::reverb
{
/** v0.5 "Vintage Digital": the converters of an early digital reverberator around the reverb nodes. */
struct VintageSettings
{
    bool on = false;
    double rateHz = 24000.0; // clock of the converters
    int bits = 12;           // mantissa of the gain-ranging quantiser
    double alias = 0.25;     // 0: the filters stop below half the clock .. 1: at 0.8 of it (fold-over, images)

    [[nodiscard]] bool operator== (const VintageSettings&) const = default;
};

/** Reads two signals at any point between their samples through a low-pass: y = g sum_j x_j P(g (j - u)),
    P a sinc of 16 zero crossings a side under a Kaiser window (-70 dB), g <= 1 lowers the cut-off to
    g / 2 of the sample rate (above 1 the spectral copies of the signal come through as well). The taps
    of every 1/64 or 1/128 of a sample are kept once computed (linear interpolation in between, below
    -80 dB); while the cut-off glides they are computed where they are needed. */
class WindowedSincReader
{
public:
    static constexpr int kZeroCrossings = 16;

    void prepare (double smallestScale, int phases);
    void setScale (double g, bool gliding) noexcept;
    [[nodiscard]] int halfLength() const noexcept { return half; }
    /** Taps read from memory (a multiple of 8, the last ones weigh nothing). */
    [[nodiscard]] int numTaps() const noexcept { return taps; }
    [[nodiscard]] int maxTaps() const noexcept { return maximum; }
    /** `l`, `r`: the first of the numTaps() samples. Sample number halfLength() lies `fraction`
        (0 .. 1) sample periods after the point that is read. y: left, right. */
    void read (const float* l, const float* r, double fraction, float* y) noexcept;

private:
    void fill (float* row, double fraction) const noexcept;

    const struct VectorKernels* kernels = nullptr;
    std::vector<float> rows, scratch;
    std::vector<unsigned> version;
    unsigned current = 1;
    double scale = 1.0;
    int numPhases = 64, maximum = 0, half = 16, taps = 32;
    bool exact = false;
};

/** One stereo A/D + D/A pair with its own clock (docs/CHARACTER.md section 2).

    The clock runs at `rateHz`, unrelated to the host rate, with period T = fs / rate host samples:
      1. sampler: x_k = the input at t_k, read through a low-pass at f_c = (0.46 + 0.34 alias) rate:
         anti-alias filter and fractional sampling in one, so the only fold-over is the one f_c lets
         in, never one of the host's grid;
      2. quantiser with gain ranging, as the converters of the time worked: the range 2^e covers the
         stereo peak (instant attack, 10 ms release), the step is 2^(e + 1 - bits), so the grain
         follows the level of the tail; below the last range (-48 dBFS) the step stays and the tail
         ends in exact silence;
      3. reconstruction from the samples x_k at the host's rate through a low-pass at f_c (never above
         0.46 fs): the images above half the clock are heard as far as f_c lets them through.
    Everything follows from the clock's phase, with no filter memory: the rate can be swept (or
    modulated) without clicks. The signal comes out latencySamples() late; the engine takes that off
    the pre-delay. Switching on and off crossfades in 20 ms; off and settled it is not run at all. */
class VintageConverter
{
public:
    /** Input: fold-over at the sampler, clean reconstruction (what enters a network). Output: the
        reconstruction lets the images through as well (what leaves it). */
    enum class Place { Input, Output };
    static constexpr double kMinRate = 4000.0, kMaxRate = 40000.0;
    static constexpr int kMinBits = 6, kMaxBits = 16;

    void prepare (double sampleRate, Place where);
    void reset() noexcept;
    void setSettings (const VintageSettings& s) noexcept;
    [[nodiscard]] bool active() const noexcept { return settings.on || mix > 0.0; }
    void process (double* l, double* r, int numSamples) noexcept;

    /** Delay of the pair at these settings, in host samples (0 when off). */
    [[nodiscard]] double latencySamples() const noexcept;
    /** Upper bound of its L2 gain: 1 while the filters stop below half the clock, 2 when two spectral
        copies can overlap on both sides (1.42 at the input place), times 1 + 2^(2 - bits) for the
        quantiser. */
    [[nodiscard]] double gainBound() const noexcept;

private:
    static constexpr int kVirtual = 128; // ring of converted samples (a power of two, longer than any reconstruction)

    struct Scales
    {
        double period = 2.0, down = 1.0, up = 1.0; // T, cut-offs relative to each side's Nyquist
    };
    [[nodiscard]] Scales scalesFor (double rateHz, double cutoff) const noexcept;
    [[nodiscard]] double cutoffRatio() const noexcept;
    void updateKernels (bool gliding) noexcept;
    void glide() noexcept;
    void convertOne (int position) noexcept;

    VintageSettings settings;
    Place place = Place::Output;
    double fs = 48000.0;

    // Clock and cut-off (they glide to their targets in about 50 ms) and what follows from them.
    double rate = 24000.0, cutoff = 0.46, rateStage = 24000.0, cutoffStage = 0.46, aGlide = 0.0, aEnvelope = 0.0;
    Scales scales;
    double halfDown = 16.0, backOffset = 0.0;
    double mix = 0.0, mixStep = 0.0;

    WindowedSincReader sampler, reconstructor;
    std::vector<float> input[2]; // ring, written twice so that every window is contiguous
    int size = 0, write = 0;
    alignas (32) float converted[2][2 * kVirtual] {};
    int newest = 0;
    double due = 0.0;            // host samples since the next instant of the clock
    double envelope = 0.0;
};

} // namespace zygote::reverb
