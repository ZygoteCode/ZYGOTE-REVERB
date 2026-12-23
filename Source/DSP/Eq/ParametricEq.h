#pragma once

#include "DSP/Core/MathUtils.h"
#include "DSP/Core/Smoothing.h"
#include "DSP/Eq/EqBand.h"

#include <array>
#include <cmath>
#include <complex>
#include <limits>

namespace zygote::reverb
{
inline constexpr int kParametricBands = 8;

struct EqBandSettings
{
    bool on = false;
    EqBandType type = EqBandType::Bell;
    double freqHz = 1000.0;
    double gainDb = 0.0;
    double q = 0.70710678118654752440;
    EqStereoMode stereo = EqStereoMode::Stereo;

    [[nodiscard]] bool operator== (const EqBandSettings&) const = default;
};

struct ParametricEqSettings
{
    bool on = false;
    std::array<EqBandSettings, kParametricBands> bands {};
    EqMatching matching = EqMatching::Bilinear;

    [[nodiscard]] bool operator== (const ParametricEqSettings&) const = default;
};

/** 2x2 transfer matrix (L/R basis) of a stereo EQ at one frequency. */
using StereoResponse = std::array<std::array<std::complex<double>, 2>, 2>;

/** Largest singular value of a 2x2 complex matrix (the gain bound of a two-channel system). */
double largestSingularValue (const StereoResponse& h) noexcept;

/** Matrix of one band of response h processing `mode` (identity elsewhere). */
StereoResponse bandMatrix (std::complex<double> h, EqStereoMode mode) noexcept;

/** The response of a set of bands: designed once, evaluated at many frequencies. */
class ParametricEqCurve
{
public:
    ParametricEqCurve (const ParametricEqSettings& s, double sampleRate) noexcept;

    /** Response at normalised frequency t = tan(pi f / fs). */
    [[nodiscard]] StereoResponse at (double t) const noexcept;
    /** Its largest singular value: the gain bound at that frequency. */
    [[nodiscard]] double gainAt (double t) const noexcept;

    /** Largest value over frequency of weight(t) * gainAt(t): a logarithmic grid, then a climb from
        its best point and from the poles of every band, whose peaks can be much narrower than the
        grid. Infinite if the curve is not finite somewhere: no feedback is allowed then. */
    template <typename Weight>
    [[nodiscard]] double peak (Weight&& weight) const noexcept
    {
        constexpr int kPoints = 80;
        const double lo = std::log (10.0), step = (std::log (0.4999 * fs) - lo) / (kPoints - 1), hi = lo + step * (kPoints - 1);
        auto valueAt = [&] (double x) {
            const double t = std::tan (kPi * std::exp (std::clamp (x, lo, hi)) / fs), v = weight (t) * gainAt (t);
            return std::isfinite (v) ? v : std::numeric_limits<double>::infinity();
        };
        double worst = 0.0, best = lo;
        for (int p = 0; p < kPoints; ++p)
            if (const double v = valueAt (lo + step * p); v > worst)
            {
                worst = v;
                best = lo + step * p;
            }
        auto climb = [&] (double x, double h) {
            double v = valueAt (x);
            for (int i = 0; i < 40 && h > 1.0e-4; ++i)
            {
                const double below = valueAt (x - h), above = valueAt (x + h);
                if (below <= v && above <= v)
                {
                    h *= 0.3;
                    continue;
                }
                x += above > below ? h : -h;
                v = std::max (below, above);
            }
            worst = std::max (worst, v);
        };
        climb (best, 0.5 * step);
        for (int i = 0; i < count; ++i)
            for (int st = 0; st < bands[(std::size_t) i].design.stages; ++st)
                climb (bands[(std::size_t) i].resonance[st], bands[(std::size_t) i].width[st]);
        return worst;
    }

private:
    struct Band
    {
        EqBandDesign design;
        EqStereoMode stereo = EqStereoMode::Stereo;
        double resonance[2] {}, width[2] {}; // of each stage: logarithm of the pole frequency, scale of its peak
    };
    std::array<Band, kParametricBands> bands {};
    int count = 0;
    bool leftRight = true, midSide = true; // every band is diagonal in that basis
    double fs = 48000.0;
};

/** Parametric EQ with 8 independent bands (type, frequency, gain, Q, stereo mode, enable). Bands of
    mode Mid/Side work on M = (L+R)/2, S = (L-R)/2. No allocation.

    Any change of the settings builds a second, finished cascade next to the running one and moves from
    the output of the old to the output of the new within 30 ms along softStep() (v0.6): both are exact at
    every moment, a change of type or stereo mode no longer passes through silence, and nothing is left
    above -120 dB of the clicks that moving coefficients make. A band that hardly moves goes on from the
    state of its predecessor. A change during a crossfade waits for its end; while a control keeps moving the
    crossfades follow it in straight lines as long as the time between two changes (FadeCourse). */
class ParametricEq
{
public:
    void prepare (double sampleRate) noexcept;
    void reset() noexcept;
    void setSettings (const ParametricEqSettings& s) noexcept;

    /** Any number of samples in place. The active bands run together as one vectorised cascade (SvfCascade). */
    void process (double* l, double* r, int n) noexcept;
    void process (double& l, double& r) noexcept
    {
        running = true;
        if (isActive())
            process (&l, &r, 1);
        else
            course.pass (1);
    }

    /** One sample without sound: only the transitions go on, so that this EQ stays in step with one that plays. */
    void skip() noexcept;
    /** Forgets the sound, not the state of a transition. */
    void clearMemory() noexcept
    {
        for (auto& c : chains)
            clearStates (c);
    }

    /** Share of the newer state in the sample that was processed last (1: no crossfade). */
    [[nodiscard]] double share() const noexcept { return fadeLeft > 0 ? course.weight (fadeLeft) : 1.0; }
    /** Counts how often new settings were taken up: the older state of share() is then the one that played before. */
    [[nodiscard]] unsigned changesTaken() const noexcept { return taken; }

    /** True while any band is on or fading (otherwise process() is a no-op). */
    [[nodiscard]] bool isActive() const noexcept { return pending || fadeLeft > 0 || chains[(std::size_t) now].numRuns > 0; }

    /** Response of the target settings at `freqHz` (for displays). */
    [[nodiscard]] StereoResponse response (double freqHz) const noexcept;
    /** Largest gain over frequency of the target settings (cached; for the stability analysis). */
    [[nodiscard]] double maxGain() const noexcept
    {
        if (maxGainStale) // computed when it is asked for: some equalisers never are
            cachedMaxGain = maxGainOf (settings, fs);
        maxGainStale = false;
        return cachedMaxGain;
    }

    /** Response of settings `s` at `freqHz` without an instance (displays, tests). */
    static StereoResponse responseOf (const ParametricEqSettings& s, double freqHz, double sampleRate) noexcept;
    static double maxGainOf (const ParametricEqSettings& s, double sampleRate) noexcept;

private:
    struct Run // neighbouring bands processed together, in left/right or in mid/side
    {
        int firstStage = 0, stages = 0;
        bool midSide = false;
        std::array<int, 2 * kParametricBands> used {}; // the stages that do something, in order
        int numUsed = 0;
    };
    struct Chain // the cascade of one state of the settings
    {
        SvfCascade cascade {}; // band i: stages 2 i and 2 i + 1; channels left/right or mid/side
        std::array<bool, kParametricBands> on {};
        std::array<EqBandSettings, kParametricBands> band {};
        std::array<Run, kParametricBands> runs {};
        int numRuns = 0; // 0: a plain wire
    };

    void load (Chain& c) const noexcept;
    void startFade() noexcept;
    static void clearStates (Chain& c) noexcept;
    static void run (Chain& c, double* l, double* r, int n) noexcept;

    double fs = 48000.0;
    ParametricEqSettings settings;
    std::array<Chain, 2> chains;
    int now = 0;                        // the running one
    int fadeLeft = 0; // samples of the crossfade to the other one that remain
    FadeCourse course;
    unsigned taken = 0;
    bool pending = false, running = false; // running: something was processed since the last reset
    mutable double cachedMaxGain = 1.0; // (audio thread, like everything here)
    mutable bool maxGainStale = true;
};

} // namespace zygote::reverb
