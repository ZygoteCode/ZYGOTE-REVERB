#pragma once

#include "DSP/Convolution/ConvolutionNode.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <cstdint>
#include <vector>

namespace zygote::ui
{
/** What the convolution node is running, as shown by the CONV panel (filled by the plug-in's
    convolution manager after every build; plain data). */
struct IrInfo
{
    bool hasIr = false;
    bool busy = false, error = false;
    juce::String sourceName;   // file name or built-in IR name
    juce::String message;      // status line (loading, errors, details)
    int channels = 0;          // 1 mono, 2 stereo, 4 true stereo
    double fileSampleRate = 0.0, sampleRate = 48000.0;
    double lengthS = 0.0;      // processed IR
    reverb::ConvolutionMode mode = reverb::ConvolutionMode::Convolution;
    reverb::IrAnalysis analysis;
    reverb::HybridTailMatch tail;
    double kernelGainBound = 0.0;
    std::vector<float> envelopeDb, tailEnvelopeDb; // 1 ms bins
    std::uint64_t serial = 0;
};

/** Energy envelope of the loaded IR (dB against time, 1 ms bins). In hybrid mode the part after
    the split is dimmed (not convolved), the matched algorithmic tail is drawn over it, and the
    split and fade are marked. The analysis of the IR is printed with its units. */
class IrDisplay final : public juce::Component
{
public:
    void setInfo (const IrInfo& info);
    void paint (juce::Graphics&) override;

private:
    IrInfo info;
};

} // namespace zygote::ui
