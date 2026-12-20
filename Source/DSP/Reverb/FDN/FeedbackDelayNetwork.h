#pragma once

#include "DSP/Core/DelayLine.h"
#include "DSP/Core/Smoothing.h"
#include "DSP/Filters/Biquad.h"
#include "DSP/Modulation/Lfo.h"
#include "DSP/Reverb/FDN/FeedbackMatrix.h"

#include <array>

namespace zygote::reverb
{
/** Three-band decay specification of the late field (seconds of 60 dB decay per band). */
struct DecaySpec
{
    double t60Low = 2.0;
    double t60Mid = 2.0;
    double t60High = 1.2;
    double lowCrossoverHz = 250.0;
    double highCrossoverHz = 4000.0;

    [[nodiscard]] bool operator== (const DecaySpec&) const = default;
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

    Stability: ||A||_2 = 1 and max_w |H_i(e^jw)| < 1 for every line imply that every pole lies
    inside the unit circle (the loop gain is a contraction). maxLoopGain() reports the measured
    maximum on a frequency grid. Freeze: input faded out, filters crossfaded to a per-pass gain of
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
    void setSeed (std::uint64_t seed) noexcept;

    void process (double inL, double inR, double& outL, double& outR) noexcept;

    /** Largest |H_i(e^jw)| over active lines and a log-spaced grid (20 Hz .. Nyquist). < 1 means the
        recirculation is contractive. Cached: recomputed only after setDecay / setNumLines /
        setDelayLengths / prepare (the grid evaluation costs ~75 us). */
    [[nodiscard]] double maxLoopGain() const noexcept;

private:
    struct Line
    {
        DelayLine<double> delay;
        Biquad lowShelf, highShelf;
        double gain = 0.0;
        double length = 1000.0;
        ControlRateLfo lfo;
        double inGainL = 0.0, inGainR = 0.0, outGainL = 0.0, outGainR = 0.0;
    };

    void updateGainVectors() noexcept;

    std::array<Line, kMaxLines> lines {};
    double fs = 48000.0;
    int numLines = 16;
    int maxDelaySamples = 0;
    FeedbackMatrixType matrix = FeedbackMatrixType::Hadamard;
    double modDepth = 0.0;
    double freezeTarget = 0.0, freezeMix = 0.0, freezeStep = 0.0;
    mutable double cachedLoopGain = -1.0; // < 0: to be recomputed
    std::array<double, kMaxLines> work {};
};

} // namespace zygote::reverb
