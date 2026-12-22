#pragma once

#include "DSP/Analysis/SpectrumTap.h"
#include "DSP/Core/Fft.h"
#include "GUI/Theme.h"

#include <array>
#include <complex>
#include <vector>

namespace zygote::ui
{
/** v0.5 live spectrum of the input (grey), the wet bus (accent) and the output (white, with a
    peak hold): 8192-point Hann FFT, 1/6-octave smoothing on 240 log-spaced points (20 Hz .. 20 kHz),
    about 120 ms of averaging. Level: dB relative to a full-scale sine. Drawn on the message thread
    from SpectrumTap, which the audio thread fills without locks. */
class SpectrumDisplay final : public juce::Component
{
public:
    SpectrumDisplay();

    /** Pulls the newest samples and updates the curves (editor timer). */
    void update (const reverb::SpectrumTap& tap, double sampleRate, float dt);
    void paint (juce::Graphics&) override;

private:
    static constexpr int kOrder = 13, kSize = 1 << kOrder, kPoints = 240;
    reverb::RealFft<float> fft;
    std::vector<float> window, frame;
    std::vector<std::complex<float>> bins;
    std::array<std::array<float, kPoints>, reverb::SpectrumTap::kSignals> level {}; // dB
    std::array<float, kPoints> peak {};
    double fs = 48000.0;
    bool primed = false;
};

} // namespace zygote::ui
