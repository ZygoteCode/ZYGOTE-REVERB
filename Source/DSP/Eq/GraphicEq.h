#pragma once

#include "DSP/Core/Smoothing.h"
#include "DSP/Core/VectorKernels.h"
#include "DSP/Eq/EqBand.h"

#include <algorithm>
#include <array>
#include <complex>
#include <vector>

namespace zygote::reverb
{
/** Least-squares design of a cascade of bell filters (the "accurate cascade" graphic EQ method of
    Välimäki & Liski, with RBJ/SVF bells; docs/EQ.md section 3). The cascade's dB response is
    modelled as sum_k g_k B_k(f), B_k the dB response of band k at a reference gain (17 dB) divided
    by that gain. The gains minimise the squared error at the band centres and the geometric
    midpoints (target = mean of the neighbouring centres), with a small Tikhonov term; the
    non-linearity of large gains is corrected by iterating on the true response of the cascade.
    Allocation only in prepare(); solving is const and allocation-free. */
class GeqDesigner
{
public:
    static constexpr int kMaxBands = 64;

    /** `pointWeights` (optional, one per design point: centres and midpoints alternate) weigh the
        least-squares fit; the operator is built once here, so solving stays as cheap. */
    void prepare (const double* centresHz, const double* q, int bands, double sampleRate, const double* pointWeights = nullptr);

    /** Bell gains (dB) for `targetDb` at the centres (midpoints: mean of the neighbours). */
    void solve (const double* targetDb, double* gainsDb, int iterations = 4) const noexcept;
    /** Same for a target given at every design point (centres and midpoints alternate). Fixed-point
        iteration g <- g + F (t - D(g)) with the least-squares operator F of prepare() and the true
        cascade response D: no matrix is rebuilt or factorised, so it is cheap enough for the audio
        thread (31 bands: about 10 us; ten bands: about 2 us). */
    void solvePoints (const double* targetAtPoints, double* gainsDb, int iterations = 4) const noexcept;
    /** Same with a weight per design point (decay EQ: the error that counts there is relative to
        the attenuation left, so points with a long decay weigh more). One factorisation per call. */
    void solveWeighted (const double* targetAtPoints, const double* weights, double* gainsDb, int iterations = 4) const noexcept;
    [[nodiscard]] int points() const noexcept { return m; }
    /** tan(w/2) of design point j. */
    [[nodiscard]] double pointTangent (int j) const noexcept { return pointTan[(std::size_t) j]; }

    [[nodiscard]] int size() const noexcept { return n; }
    [[nodiscard]] double centre (int k) const noexcept { return fc[(std::size_t) k]; }
    [[nodiscard]] double quality (int k) const noexcept { return qs[(std::size_t) k]; }

    /** dB response of a bell (centre fc, Q q, gain g dB) at the pre-warped point x = tan(w/2)/tan(pi fc/fs). */
    [[nodiscard]] static double bellDb (double x, double q, double gainDb) noexcept;
    /** |H|^2 of the same bell given A = 10^(g/40) (no transcendental calls). */
    [[nodiscard]] static double bellPower (double x, double q, double A) noexcept
    {
        const double re = 1.0 - x * x;
        const double num = re * re + (A * x / q) * (A * x / q);
        const double den = re * re + (x / (A * q)) * (x / (A * q));
        return num / den;
    }
    [[nodiscard]] double warped (int k) const noexcept { return warpedCentre[(std::size_t) k]; }

    /** target - true response of the cascade with these gains, at every design point. */
    void residual (const double* targetAtPoints, const double* gainsDb, double* out) const noexcept;

private:
    bool choleskySolve (int size) noexcept;

    int n = 0, m = 0;
    double fs = 48000.0;
    std::vector<double> fc, qs, warpedCentre, pointTan;
    std::vector<double> basis;     // m x n at the reference gain (row major)
    std::vector<double> firstPass; // n x m least-squares operator
    std::vector<double> alpha, beta; // m x n: (1 - x^2)^2 and (x/q)^2, normalised to a unit sum
    std::vector<double> normal, rhs; // scratch of prepare()
};

struct GraphicEqSettings
{
    int bands = 0;          // 0 off, 10 (octave), 15 (2/3 octave), 31 (1/3 octave)
    double rangeDb = 12.0;  // slider +-100 % maps to +-rangeDb
    EqStereoMode stereo = EqStereoMode::Stereo;
    std::array<double, 31> sliders {}; // -1 .. 1, one per ISO 1/3-octave slot
    bool fine = false;      // v0.5: bells also between the centres (used at +-18 dB, docs/EQ.md section 3.2)

    [[nodiscard]] bool operator== (const GraphicEqSettings&) const = default;
};

/** Graphic EQ with 10, 15 or 31 bands at the ISO 266 centres. One set of 31 sliders serves all
    three sizes: the 10-band EQ uses the octave slots (31.5 Hz .. 16 kHz), the 15-band EQ the
    2/3-octave slots (25 Hz .. 16 kHz). Bells are TPT SVF stages; their gains come from
    GeqDesigner (two refinement passes). A change builds a second, finished cascade and moves to its output
    within 30 ms (as ParametricEq, v0.6). */
class GraphicEq
{
public:
    static constexpr int kSlots = 31;
    static const std::array<double, kSlots>& isoCentres() noexcept;
    [[nodiscard]] static bool slotUsed (int bands, int slot) noexcept;
    /** Bell Q of each band from its neighbours in the pre-warped domain (docs/EQ.md section 3):
            rho_m = tan(pi f_m / fs) / tan(pi f_{m-1} / fs),   Q_m = 1 / (rho_m^b - rho_m^-b),  b = 0.7
        (b = 1 would put a bell's half-gain point on the next centre; 0.7 was the best width for the
        least-squares design at every size and rate tested). Near Nyquist the warping widens the
        ratio and the rule adapts the bandwidth by itself. */
    static void bandQs (const double* centresHz, int bands, double sampleRate, double* qOut) noexcept;

    void prepare (double sampleRate);
    void reset() noexcept;
    /** Off and silent, as an EQ that has been running flat: the next settings fade in (reset() would apply them at once). */
    void resetToWire() noexcept;
    void setSettings (const GraphicEqSettings& s) noexcept;
    /** Any number of samples in place. The bells run as one vectorised cascade (SvfCascade). */
    void process (double* l, double* r, int n) noexcept;
    void process (double& l, double& r) noexcept { process (&l, &r, 1); }

    [[nodiscard]] bool isActive() const noexcept { return pending || fadeLeft > 0 || chains[(std::size_t) now].config >= 0; }
    /** Response of the processed component (designed gains of the current settings). */
    [[nodiscard]] std::complex<double> response (double freqHz) const noexcept;
    /** Largest gain over frequency of the whole two-channel unit (>= 1 when only part of it is processed). */
    [[nodiscard]] double maxGain() const noexcept { return cachedMaxGain; }
    static constexpr int kMaxBells = 64;
    /** Designed bell gains (dB) of the active size, in bell order (with `fine`, the bells between the
        centres come in between). */
    [[nodiscard]] const std::array<double, kMaxBells>& designedGains() const noexcept { return gainsTarget; }
    [[nodiscard]] int activeBands() const noexcept { return chains[(std::size_t) now].config >= 0 ? kSizes[chains[(std::size_t) now].config % 3] : 0; }

private:
    static constexpr int kSizes[3] = { 10, 15, 31 };
    static constexpr int kBells[6] = { 10, 15, 31, 19, 29, 61 }; // configurations 3 .. 5: fine
    static int configOf (int bands, bool fine) noexcept;
    struct Chain // the bells of one state of the settings
    {
        int config = -1; // -1: a plain wire
        EqStereoMode stereo = EqStereoMode::Stereo;
        std::array<SvfCascade, 2> bank {}; // bells 1 .. 32 and 33 .. 64
    };
    void design() noexcept;
    void load (Chain& c) const noexcept;
    void startFade() noexcept;
    static void clearStates (Chain& c) noexcept;
    static void run (Chain& c, double* l, double* r, int n) noexcept;

    double fs = 48000.0;
    GraphicEqSettings settings;
    std::array<GeqDesigner, 6> designers;
    std::array<double, kMaxBells> gainsTarget {};
    std::array<Chain, 2> chains;
    int now = 0;                      // the running one
    int fadeLeft = 0; // samples of the crossfade to the other one that remain
    FadeCourse course;
    bool pending = false, running = false;
    double cachedMaxGain = 1.0;
};

} // namespace zygote::reverb
