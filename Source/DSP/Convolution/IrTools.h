#pragma once

#include <vector>

namespace zygote::reverb
{
/** Zero-phase 4th-order Butterworth low-pass (`highPass` false) or high-pass, applied forward and
    backward: the response is |H(f)|^2, real and non-negative, so a low-pass and a high-pass at the
    same cutoff sum exactly to the input (|H_lp|^2 + |H_hp|^2 = 1). Offline only. */
void zeroPhaseButterworth4 (std::vector<float>& x, bool highPass, double cutoffHz, double sampleRate);

/** Octave band (4th-order Butterworth high-pass at fc/sqrt2 and low-pass at fc*sqrt2), causal. */
std::vector<float> octaveBand (const std::vector<float>& x, double centreHz, double sampleRate);

/** An impulse response as loaded from a file or generated: 1, 2 or 4 channels at `sampleRate`. */
struct IrData
{
    std::vector<std::vector<float>> channels;
    double sampleRate = 48000.0;

    [[nodiscard]] int length() const noexcept { return channels.empty() ? 0 : (int) channels[0].size(); }
};

/** Offline band-limited resampling with a Kaiser-windowed sinc (32 zero crossings, beta = 9):
        y[n] = sum_k x[k] fc sinc(fc (p - k)) w((p - k) / W),   p = n fs_in / fs_out,
    fc = min(1, fs_out / fs_in) so that downsampling low-passes at the new Nyquist frequency.
    Not real-time (allocates); used when an IR's rate differs from the session rate. */
std::vector<float> resampleOffline (const std::vector<float>& input, double fromRate, double toRate);

struct IrProcessOptions
{
    bool trimOnset = true;       // drop leading silence before the first sample within 40 dB of the peak
    double startMs = 0.0;        // further offset into the IR after the onset
    double lengthFraction = 1.0; // keep this fraction of what remains
    double fadeOutMs = 20.0;     // raised-cosine fade at the end (prevents a truncation click)
    bool reverse = false;        // time-reverse (reverse-reverb swell)
    bool normalize = true;       // unit energy on the loudest output channel
    double gainDb = 0.0;
    double targetRate = 48000.0; // resampled to this rate when different
};

/** Trim, length, fade, reverse, normalise, resample: everything an IR needs before it becomes a
    convolution kernel. Channel count is kept (1, 2 or 4). Not real-time. */
IrData processImpulseResponse (const IrData& input, const IrProcessOptions& options);

/** Analysis of an impulse response (docs/CONVOLUTION_ENGINE.md section 6). Decay times come from
    Schroeder integration and line fits (T30 over -5..-35 dB, T20 when the IR is shorter, EDT over
    0..-10 dB); the band values are measured in the octave bands at 125 Hz, 1 kHz and 8 kHz, the
    centres of the low / mid / high decay regions, away from the 250 Hz and 4 kHz crossovers where
    two decay rates mix (same method as docs/VALIDATION.md). The mixing time is the first instant at
    which the normalised echo density (Abel & Huang) reaches 0.9. */
struct IrAnalysis
{
    double lengthS = 0.0;
    double t30 = 0.0, edt = 0.0;
    double t30Low = 0.0, t30Mid = 0.0, t30High = 0.0; // octave bands 125 Hz, 1 kHz, 8 kHz
    double mixingTimeS = 0.0;
    bool mixingReached = false;  // false: echo density stayed below 0.9 in the first 400 ms (sparse IR)
    double correlation = 1.0;    // L/R normalised correlation at lag 0 after the mixing time (after 50 ms if not reached)
    double peakDb = -120.0;
    double energyDb = -120.0;
    int channels = 0;
    bool valid = false;
};

IrAnalysis analyseImpulseResponse (const IrData& ir);

/** Decay time of a signal by Schroeder integration (T30, T20 when it is too short; 0 if neither fits). */
double measureDecayTime (const std::vector<float>& h, double sampleRate);

/** Energy decay curve (Schroeder backward integration, dB, 0 dB at the start). */
std::vector<double> energyDecayCurveDb (const std::vector<float>& h);

} // namespace zygote::reverb
