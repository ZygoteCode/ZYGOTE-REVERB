#pragma once

#include "DSP/Core/DelayLine.h"
#include "DSP/Core/Smoothing.h"
#include "DSP/Eq/EqBand.h"
#include "DSP/Eq/GraphicEq.h"
#include "DSP/Filters/Biquad.h"
#include "DSP/Modulation/Lfo.h"
#include "DSP/Reverb/FDN/FeedbackMatrix.h"

#include <array>
#include <vector>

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

    [[nodiscard]] bool operator== (const DecaySpec&) const = default;
    [[nodiscard]] bool hasDecayEq() const noexcept
    {
        for (double s : graphicScale)
            if (s != 1.0)
                return true;
        for (const auto& b : bands)
            if (b.on && b.scale != 1.0)
                return true;
        return false;
    }
    /** ISO octave centres of the graphic decay bands. */
    static constexpr double kGraphicCentres[kGraphicBands] = { 31.5, 63.0, 125.0, 250.0, 500.0, 1000.0, 2000.0, 4000.0, 8000.0, 16000.0 };
};

/** Feedback delay network (docs/FDN_THEORY.md):

        s[n] = A y[n] + b_L x_L[n] + b_R x_R[n]        A orthogonal (Hadamard or Householder)
        d_i[n] = s_i[n - m_i(n)]                         modulated fractional delays (Hermite)
        y_i[n] = H_i(d_i)[n]                             attenuation filter of line i
        out_L = c_L^T y,  out_R = c_R^T y                c_L, c_R orthogonal Hadamard rows

    Decay (Jot & Chaigne 1991): line i must lose 60 m_i / (fs T60(f)) dB per pass at every
    frequency, so that all recirculation paths decay alike. H_i = g_i * LowShelf_i * HighShelf_i with
        g_i         = 10^(-3 m_i / (fs T60_mid))
        lowShelf_i  : DC gain  -60 m_i / fs * (1/T60_low  - 1/T60_mid) dB at f_lo
        highShelf_i : HF gain  -60 m_i / fs * (1/T60_high - 1/T60_mid) dB at f_hi
    (second-order RBJ shelves, Q = 1/sqrt 2: monotone, so |H_i| lies between g_low and g_high).

    Decay EQ (v0.3, two-stage like Prawda, Schlecht & Valimaki 2019): after the shelves, line i gets
    a cascade of ten octave bells whose dB gains add the residual per-pass loss
        R_i(f_k) = A_base,i(f_k) (1 / scale_k - 1),  A_base,i = dB response of g_i * shelves,
    solved by least squares (GeqDesigner, one refinement), plus one bell per parametric decay band
    with gain A_i(f_b) (1 / scale_b - 1) - so the attenuation stays proportional to m_i, as Jot
    requires, and T60(f) is multiplied by the scales.
    Stability: ||A||_2 = 1 and max_w |H_i(e^jw)| < 1 for every line imply that every pole lies
    inside the unit circle (the loop gain is a contraction). maxLoopGain() reports the measured
    maximum on a frequency grid; if a decay EQ ever pushed it to 1, all line gains are scaled down
    to keep it at 0.9995 (strictly contractive). Freeze: input faded out, filters crossfaded to a per-pass gain of
    1 - 1e-6 (a 60 dB decay takes days, yet the network stays strictly contractive even with the
    small interpolation losses/gains of the modulated reads). */
class FeedbackDelayNetwork
{
public:
    static constexpr int kMaxLines = 32;

    void prepare (double sampleRate, double maxDelaySeconds);
    void reset() noexcept;

    /** 4, 8, 16 or 32 lines (a power of two, for the Hadamard matrix). */
    void setNumLines (int n) noexcept;
    [[nodiscard]] int getNumLines() const noexcept { return numLines; }

    /** Nominal delay lengths in samples (>= 4), one per active line. Takes effect at the next
        setDecay() for the attenuation filters; the reads follow immediately. */
    void setDelayLengths (const double* samples, int count) noexcept;
    [[nodiscard]] double getDelayLength (int line) const noexcept { return lines[(std::size_t) line].length; }

    void setDecay (const DecaySpec& spec) noexcept;
    void setModulation (double depthSamples, double rateHz) noexcept;
    void setMatrixType (FeedbackMatrixType type) noexcept { matrix = type; }
    void setFreeze (bool shouldFreeze) noexcept { freezeTarget = shouldFreeze ? 1.0 : 0.0; }
    /** While fully frozen, hold the delay modulation still (v0.3 "Freeze Modulation"). */
    void setFreezeModulation (bool hold) noexcept { holdModulation = hold; }
    void setSeed (std::uint64_t seed) noexcept;

    void process (double inL, double inR, double& outL, double& outR) noexcept;

    /** Largest |H_i(e^jw)| over active lines and a log-spaced grid (20 Hz .. Nyquist). < 1 means the
        recirculation is contractive. Cached: recomputed only after setDecay / setNumLines /
        setDelayLengths / prepare (the grid evaluation costs ~75 us). */
    [[nodiscard]] double maxLoopGain() const noexcept;
    /** Per-pass gain of line `line` at `freqHz` in dB (gain, shelves and decay EQ). The line's
        reverberation time there is -60 m / (fs * this). */
    [[nodiscard]] double lineLoopGainDb (int line, double freqHz) const noexcept;

private:
    struct Line
    {
        DelayLine<double> delay;
        Biquad lowShelf, highShelf;
        double gain = 0.0;
        double length = 1000.0;
        ControlRateLfo lfo;
        double inGainL = 0.0, inGainR = 0.0, outGainL = 0.0, outGainR = 0.0;
        std::array<SvfCoefficients, DecaySpec::kGraphicBands + DecaySpec::kParametricBands> eq {};
        std::array<SvfState, DecaySpec::kGraphicBands + DecaySpec::kParametricBands> eqState {};
        int eqCount = 0;
    };

    void updateGainVectors() noexcept;
    void designDecayEq (const DecaySpec& spec) noexcept;

    std::array<Line, kMaxLines> lines {};
    double fs = 48000.0;
    int numLines = 16;
    int maxDelaySamples = 0;
    FeedbackMatrixType matrix = FeedbackMatrixType::Hadamard;
    double modDepth = 0.0;
    double freezeTarget = 0.0, freezeMix = 0.0, freezeStep = 0.0;
    mutable double cachedLoopGain = -1.0; // < 0: to be recomputed
    bool holdModulation = false;
    std::array<double, kMaxLines> heldModulation {};
    GeqDesigner decayDesigner;            // ten octave bands (prepared in prepare())
    std::vector<double> gridTan;          // tan(w/2) of the loop-gain grid
    std::array<double, kMaxLines> work {};
};

} // namespace zygote::reverb
