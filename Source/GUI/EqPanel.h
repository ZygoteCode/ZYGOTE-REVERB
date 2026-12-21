#pragma once

#include "DSP/Analysis/TailAnalysis.h"
#include "GUI/Controls.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <cstdint>
#include <functional>

namespace zygote::ui
{
/** What the EQ panel needs from the processor for the tail analysis (all on the message thread). */
struct EqPanelHost
{
    std::function<bool()> startAnalysis;             // renders and analyses the current setting
    std::function<bool()> isAnalysing;
    std::function<std::uint64_t()> analysisSerial;   // changes when a new result is published
    std::function<reverb::TailAnalysis()> analysisResult;
    std::function<std::uint64_t()> settingHash;      // hash of the current parameter values
    std::function<std::uint64_t()> analysedHash;     // hash of the values the result comes from
    /** Continuous analysis: Off, of the setting (again whenever it changes), or of the tails heard
        when the input falls silent. */
    enum Live : int { LiveOff = 0, LiveSetting, LiveAudio };
    std::function<int()> getLive;
    std::function<void (int)> setLive;
    std::function<void()> updateLive;                // called regularly while the page is on screen
    std::function<bool()> isFromAudio;               // the result comes from recorded audio
};

/** EQ editor (docs/EQ.md): one page per EQ location. The parametric pages (input, early, late,
    delay, output, feedback) list their bands as rows (on, type, frequency, gain, Q, stereo mode);
    the decay page holds the ten graphic decay multipliers and two parametric decay bands; the
    graphic pages the 10 / 15 / 31-band sliders; the modulation page the modulation EQ (chorus and
    flanger depth below a crossover); the tail page runs the spectral tail analysis and turns a
    finding into a late-EQ cut or a decay-EQ band. Pages 0..6 follow the order of EqView, so the
    editor keeps the page and the unified EQ display in step. */
class EqPanel final : public juce::Component, private juce::Timer
{
public:
    enum PageIndex : int { Input = 0, Early, Late, Delay, Output, Feedback, Decay, GraphicIn, GraphicOut, Modulation, Tail, PageCount };

    explicit EqPanel (juce::AudioProcessorValueTreeState& state, EqPanelHost host = {});
    ~EqPanel() override;

    void showPage (int index);
    /** Picks up a finished tail analysis and refreshes the page now (tools; the timer does it live). */
    void refresh() { timerCallback(); }
    [[nodiscard]] int getPage() const noexcept { return page; }
    /** Called when the user picks a page with the page buttons. */
    std::function<void (int)> onPageChange;
    /** Called when a tail analysis result arrives (and with stale = true once the setting changes). */
    std::function<void (const reverb::TailAnalysis&, bool stale)> onAnalysis;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    juce::AudioProcessorValueTreeState& state;
    juce::OwnedArray<juce::TextButton> pageButtons;
    juce::OwnedArray<juce::Component> pages;
    juce::Component* tailPage = nullptr; // owned by pages
    int page = 0;
};

} // namespace zygote::ui
