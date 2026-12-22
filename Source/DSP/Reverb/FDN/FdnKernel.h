#pragma once

namespace zygote::reverb
{
/** Data of one internal block of the feedback delay network, laid out for the vector kernels
    (plain arrays only: this struct is shared with a translation unit compiled for AVX2). Line
    quantities are structures of arrays over the lines; block signals are [line][sample]. */
struct FdnBlock
{
    static constexpr int kMaxLines = 32;
    static constexpr int kMaxStages = 13; // ten octave bells, two parametric decay bands, the adaptive one (v0.5)
    static constexpr int kSamples = 16;   // internal block: shorter than every delay line
    static constexpr int kTaps = 12;      // polyphase interpolator length
    static constexpr int kPhases = 128;   // rows of the interpolator table (plus one)
    static constexpr int kGuard = 16;     // samples mirrored after the end of each ring buffer

    struct Shelf
    {
        alignas (32) double b0[kMaxLines], b1[kMaxLines], b2[kMaxLines], a1[kMaxLines], a2[kMaxLines];
        alignas (32) double s1[kMaxLines], s2[kMaxLines];
    };
    struct Stage // one TPT state-variable stage per line
    {
        alignas (32) double a1[kMaxLines], a2[kMaxLines], a3[kMaxLines], m0[kMaxLines], m1[kMaxLines], m2[kMaxLines];
        alignas (32) double ic1[kMaxLines], ic2[kMaxLines];
    };

    alignas (32) double gain[kMaxLines];
    Shelf low, high;
    Stage stage[kMaxStages];
    int lines = 0, stages = 0;

    // Delay-line reads: ring buffers of size mask + 1 (+ kGuard), newest sample at `write` before
    // the block starts; position[n][i] = delay in samples of line i at sample n of the block.
    double* buffer[kMaxLines] {};
    int mask = 0, write = 0;
    alignas (32) double position[kSamples][kMaxLines];
    bool polyphase = false;             // false: 4-point Hermite (v0.3), true: 12-tap table
    const double* table = nullptr;      // (kPhases + 1) x kTaps, oldest tap first

    // Length change: a second read at positionB fades in, so a new size never makes the reads jump.
    bool crossfading = false;
    alignas (32) double positionB[kSamples][kMaxLines];
    alignas (32) double fade[kSamples];

    // Freeze: y += hold[n] (holdGain[i] d - y).
    bool holding = false;
    alignas (32) double hold[kSamples];
    alignas (32) double holdGain[kMaxLines];

    alignas (32) double y[kMaxLines][kSamples]; // line outputs
};

/** The kernels, in the version the CPU supports. */
struct FdnKernels
{
    /** Reads every line, applies its attenuation filters: fills block.y. */
    void (*readAndFilter) (FdnBlock& block) noexcept;
    /** Orthonormal fast Walsh-Hadamard transform of `size` lines (a power of two) starting at `first`. */
    void (*hadamard) (double (*x)[FdnBlock::kSamples], int first, int size, double scale) noexcept;
    /** out[c][n] += (gain + n step) sign[c] x[n]: one output tap into both channels, with a ramp. */
    void (*addTap) (const double* x, double gain, double step, const double* sign, double* const* out) noexcept;
    /** out[n] = sum_i gains[i] x[i][n]. */
    void (*mixDown) (const double (*x)[FdnBlock::kSamples], const double* gains, int lines, double* out) noexcept;
    const char* name;
};

const FdnKernels& fdnKernels() noexcept;          // best version for this CPU
const FdnKernels& fdnKernelsBaseline() noexcept;  // SSE2 on x64, scalar elsewhere
const FdnKernels* fdnKernelsAvx2() noexcept;      // nullptr when not built or not supported

} // namespace zygote::reverb
