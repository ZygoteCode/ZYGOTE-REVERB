#pragma once

#include <vector>

namespace zygote::reverb
{
/** One persistent narrow-band component of a reverb tail (docs/SMART.md section 6). */
struct TailResonance
{
    double freqHz = 0.0;        // peak frequency (parabolic interpolation on the averaged spectrum)
    double widthHz = 0.0;       // -3 dB width of the time-averaged prominence
    double intensityDb = 0.0;   // median level above the local spectral reference (+-1/6 octave), dB
    double t60s = 0.0;          // decay time at the peak (fit of the energy decay relief)
    double neighbourT60s = 0.0; // decay time of the surrounding region (median, peak excluded)
    double persistence = 0.0;   // fraction of the analysed frames in which it stands out by >= 6 dB
    double confidence = 0.0;    // 0..1 heuristic score (docs/SMART.md 6.3), not a probability
};

struct TailAnalysis
{
    std::vector<TailResonance> resonances; // most confident first, at most kMaxResonances
    double fromS = 0.0, toS = 0.0;         // analysed range: from the mixing time to 60 dB below its start
    int frames = 0;
    double resolutionHz = 0.0;             // FFT bin spacing
    bool tooShort = false;                 // fewer than kMinFrames usable frames: nothing reported

    static constexpr int kMaxResonances = 8;
    static constexpr int kMinFrames = 6;
};

/** Looks for persistent resonances in an impulse response (any number of channels; their energies
    are summed, so opposite polarities cannot cancel). Short-time spectra (Hann, about 85 ms, hop
    1/4) from 80 ms after the energy peak, while the broadband energy stays within 60 dB of its
    start; per bin: prominence over the +-1/6-octave neighbourhood (frame by frame), persistence,
    decay time from the energy decay relief, compared with the neighbourhood's. Offline (allocates):
    worker thread only. */
TailAnalysis analyseTail (const std::vector<std::vector<float>>& channels, double sampleRate);

} // namespace zygote::reverb
