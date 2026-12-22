#pragma once

#include "DSP/Analysis/TailAnalysis.h"
#include "DSP/Eq/GraphicEq.h"
#include "DSP/Eq/ParametricEq.h"
#include "DSP/Reverb/FDN/FeedbackDelayNetwork.h"
#include "GUI/Displays.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <functional>
#include <vector>

namespace zygote::ui
{
/** The EQ locations of the EQ system (order of params::EqSlot, then the decay EQ). */
enum class EqView : int
{
    Input = 0,
    Early,
    Late,
    Delay,
    Output,
    Feedback,
    Decay,
    Count
};

juce::Colour eqViewColour (EqView v) noexcept;
const char* eqViewName (EqView v) noexcept;

/** Unified frequency display of every EQ (docs/EQ.md section 8). The upper pane draws the static
    frequency responses of the input, early, late, delay, feedback and output EQs (dB), each in the
    colour of its node; the selected EQ shows its band handles (drag: frequency / gain, wheel: Q,
    double-click: add or remove a band). Bands set to Side or Right act on another component than
    bands set to Mid or Left: an EQ that has any draws them as a second, dashed curve. The lower pane, with its own scale, draws the decay EQ as
    the T60 multiplier the late network actually achieves (from its per-line filters), so a decay
    curve is never read as a frequency response; its graphic points and decay bands are draggable. */
class EqDisplay final : public juce::Component
{
public:
    explicit EqDisplay (juce::AudioProcessorValueTreeState& state);

    void setModel (const DisplayModel& m);
    void setSelected (EqView v);
    /** Marks the resonances found by the tail analysis (dimmed when the setting changed since). */
    void setTailAnalysis (const reverb::TailAnalysis& a, bool stale);
    [[nodiscard]] EqView getSelected() const noexcept { return selected; }
    std::function<void (EqView)> onSelect;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    static constexpr int kPoints = 240;
    struct Handle
    {
        int band = -1;
        bool decayGraphic = false, decayBand = false;
        juce::Point<float> position;
    };

    void recompute();
    std::vector<Handle> handles() const;
    const reverb::ParametricEqSettings* parametric (EqView v) const noexcept;
    [[nodiscard]] float xForFreq (double f) const noexcept;
    [[nodiscard]] double freqForX (float x) const noexcept;
    [[nodiscard]] float yForDb (double db) const noexcept;
    [[nodiscard]] double dbForY (float y) const noexcept;
    [[nodiscard]] float yForScale (double s) const noexcept;
    [[nodiscard]] double scaleForY (float y) const noexcept;
    void setParameter (const juce::String& id, float plain);
    [[nodiscard]] bool bandsInRates() const; // the parametric decay bands work in dB/s (v0.5)
    void setDecayBand (int band, juce::Point<float> at);
    void beginGesture (const juce::String& id);
    void endGesture (const juce::String& id);

    juce::AudioProcessorValueTreeState& state;
    DisplayModel model;
    bool haveModel = false;
    reverb::GraphicEq geqIn, geqOut;
    reverb::FeedbackDelayNetwork decayNet;
    double preparedFs = 0.0;
    std::array<std::vector<float>, 6> curves;     // bands on Stereo, Mid or Left (solid)
    std::array<std::vector<float>, 6> curvesAlt;  // bands on Stereo, Side or Right (dashed, when any)
    std::array<bool, 6> active {}, hasAlt {};
    std::vector<float> decayCurve;
    bool decayActive = false;
    EqView selected = EqView::Output;
    std::vector<reverb::TailResonance> resonances;
    bool resonancesStale = false;
    Handle dragging;
    juce::StringArray dragIds;
    juce::Rectangle<float> responseArea, decayArea;
};

} // namespace zygote::ui
