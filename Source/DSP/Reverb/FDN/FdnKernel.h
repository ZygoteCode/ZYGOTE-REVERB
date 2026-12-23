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

/** One pass of 16 samples through the all-passes and the lane mixers of the ring network (v0.6). For every line j
        z_j = through[j] x_j + stored[j] s_j,   next_j = keep[j] x_j + back[j] s_j,   s_j = T_j (gain[j] read[j][n])
    (an orthogonal 2 x 2 matrix; T_j: loss of the memory over frequency), then for the lanes j, j + 1 of a layer
    out = (z_j + z_j+1, z_j - z_j+1) / sqrt 2. */
struct ChainBlock
{
    int lines = 0;
    const double* read[FdnBlock::kMaxLines] {}; // 16 samples of each all-pass memory
    alignas (32) double gain[FdnBlock::kMaxLines] {};
    alignas (32) double through[FdnBlock::kMaxLines] {}, stored[FdnBlock::kMaxLines] {}, keep[FdnBlock::kMaxLines] {}, back[FdnBlock::kMaxLines] {};
    FdnBlock::Shelf tone {};
    bool holding = false; // freeze: s_j goes to read[j][n] along hold[n]
    alignas (32) double hold[FdnBlock::kSamples] {};
    alignas (32) double out[FdnBlock::kMaxLines][FdnBlock::kSamples];
    alignas (32) double next[FdnBlock::kMaxLines][FdnBlock::kSamples];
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
    /** All-passes and lane mixers of every layer (v0.6): fills chain.out and chain.next. */
    void (*runChain) (const double (*x)[FdnBlock::kSamples], ChainBlock& chain) noexcept;
    const char* name;
};

const FdnKernels& fdnKernels() noexcept;          // best version for this CPU
const FdnKernels& fdnKernelsBaseline() noexcept;  // SSE2 on x64, scalar elsewhere
const FdnKernels* fdnKernelsAvx2() noexcept;      // nullptr when not built or not supported

} // namespace zygote::reverb
