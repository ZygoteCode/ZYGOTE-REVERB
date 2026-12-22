#pragma once

#include "DSP/Engine/ParameterSpecs.h"
#include "GUI/Controls.h"
#include "GUI/Theme.h"

#include <array>
#include <functional>
#include <memory>

namespace zygote::ui
{
/** v0.5 modulation matrix page: two LFOs and the input envelope on the left, six slots on the right
    (source, target, amount, live value). The target menu lists the continuous controls by panel, and the sends. */
class ModulationPanel final : public juce::Component, private juce::Timer
{
public:
    ModulationPanel (juce::AudioProcessorValueTreeState& state, std::function<float (int)> slotValue, std::function<float (int)> sourceValue);
    ~ModulationPanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void chooseTarget (int slot);
    [[nodiscard]] juce::String targetName (int slot) const;

    juce::AudioProcessorValueTreeState& state;
    std::function<float (int)> slotValue, sourceValue;

    std::unique_ptr<ChoiceBox> shape[2], note[2];
    std::unique_ptr<Knob> rate[2], attack, release;
    std::unique_ptr<Toggle> sync[2];

    struct Slot
    {
        ParameterCombo source;
        juce::TextButton target;
        ParameterSlider amount;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> sourceAttachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> amountAttachment;
        juce::Rectangle<int> bar;
        float shown = 0.0f;
    };
    std::array<Slot, reverb::params::kModSlots> slots;
    std::array<float, 3> sources {};
    juce::Rectangle<int> sourceArea, slotArea, sourceBars[3];
};

} // namespace zygote::ui
