#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "GUI/AssistantPanel.h"
#include "GUI/Controls.h"
#include "GUI/ConvolutionPanel.h"
#include "GUI/Displays.h"
#include "GUI/EqDisplay.h"
#include "GUI/EqPanel.h"
#include "GUI/Meters.h"
#include "GUI/ModulationPanel.h"
#include "GUI/Panels.h"
#include "GUI/PresetBar.h"
#include "GUI/ShapePanel.h"
#include "GUI/SpacePanel.h"
#include "GUI/SpectrumDisplay.h"
#include "GUI/SmartPanel.h"
#include "GUI/ZygoteLookAndFeel.h"
#include "Plugin/ParameterLayout.h"

namespace zygote::reverb::plugin
{
class ZygoteReverbProcessor;

/** ZYGOTE REVERB editor ("spatial workstation"): header with presets, algorithm selector,
    analysis displays (decay, early reflections, routing graph), meters and output controls, and
    one panel per module of ZUSTE plus the ZUEIM routing matrix. All analysis shown is derived
    from the same parameter-to-engine mapping the audio thread uses. */
class ZygoteReverbEditor final : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit ZygoteReverbEditor (ZygoteReverbProcessor& processor);
    ~ZygoteReverbEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void paintOverChildren (juce::Graphics&) override;
    bool keyPressed (const juce::KeyPress& key) override;

    // An audio file dropped on the window: on its left half it is loaded as an impulse response (v0.5), on its right half its space
    // is taken (v0.7). While a file hangs over the window both halves say so.
    bool isInterestedInFileDrag (const juce::StringArray& files) override { return files.size() == 1 && ui::SpacePanel::canLoad (files[0]); }
    void fileDragEnter (const juce::StringArray& files, int x, int) override { setDropping (dropFor (files, x)); }
    void fileDragMove (const juce::StringArray& files, int x, int) override { setDropping (dropFor (files, x)); }
    void fileDragExit (const juce::StringArray&) override { setDropping (Drop::None); }
    void filesDropped (const juce::StringArray& files, int, int) override;

    /** v0.5: the layout is drawn at this size and scaled to the window (fixed proportions). */
    static constexpr int kBaseWidth = 1200, kBaseHeight = 800;

    /** Selects the analysis display (0 decay, 1 early, 2 graph, 3 EQ, 4 spectrum) and the module panel (tab
        order: reverb, shape, early, delay, ping-pong, chorus, flanger, diffuser, convolution, EQ, smart,
        routing, output). */
    void showView (int display, int panel)
    {
        showDisplay (display);
        showPanel (panel);
    }
    /** v0.7: the pages in place of the module panels: "Take the space" and the assistant. */
    enum class Page
    {
        None,
        Space,
        Assistant
    };
    void showPage (Page page);
    /** Shows the EQ panel on one of its pages (EqPanel::PageIndex) and the EQ display (tools). */
    void showEqPage (int page)
    {
        if (eqPanel == nullptr)
            return;
        showPanel (eqPanelIndex);
        eqPanel->showPage (page);
        if (eqPanel->onPageChange)
            eqPanel->onPageChange (page);
    }
    /** Pulls meters and the display model from the processor now (tools and tests). */
    void refreshNow()
    {
        timerCallback();
        refreshModel (true);
        if (eqPanel != nullptr)
            eqPanel->refresh();
        if (shapePanel != nullptr)
            shapePanel->refresh();
        for (auto* p : panels)
            if (auto* conv = dynamic_cast<ui::ConvolutionPanel*> (p))
                conv->refresh();
    }

private:
    void timerCallback() override;
    void refreshModel (bool force);
    void refreshEditButtons();
    void showDisplay (int index);
    void showPanel (int index);
    enum class Drop
    {
        None,
        Impulse,
        Recording
    };
    [[nodiscard]] Drop dropFor (const juce::StringArray& files, int x) const
    {
        const bool impulse = ! files.isEmpty() && ui::ConvolutionPanel::canLoad (files[0]);
        return impulse && x < getWidth() / 2 ? Drop::Impulse : Drop::Recording;
    }
    void setDropping (Drop now)
    {
        if (now == dropping)
            return;
        dropping = now;
        repaint();
    }

    ZygoteReverbProcessor& processor;
    Drop dropping = Drop::None;
    ui::ConvolutionPanel* convolutionPanel = nullptr; // one of `panels`
    ui::ZygoteLookAndFeel lookAndFeel;
    juce::TooltipWindow tooltips { this, 600 };

    ui::PresetBar presetBar;
    // v0.5 undo / redo, A/B compare and the morph between the two slots
    juce::TextButton undoButton { "UNDO" }, redoButton { "REDO" }, slotA { "A" }, slotB { "B" }, copyButton { "A > B" };
    juce::TextButton assistButton { "ASSIST" };          // the assistant (v0.5, new in v0.7)
    juce::TextButton spaceButton { "TAKE THE SPACE" };  // v0.7
    std::unique_ptr<ui::SpacePanel> spacePanel;         // made when first shown
    std::unique_ptr<ui::AssistantPanel> assistantPanel; // likewise
    Page currentPage = Page::None;
    juce::Rectangle<int> panelArea;
    ui::ParameterSlider morphSlider;
    juce::Label morphLabel { {}, "MORPH" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> morphAttachment;
    int seenHistory = -1;
    ui::SegmentedSelector algorithmSelector;
    ui::ChoiceBox densityBox;
    ui::Toggle freezeToggle, bypassToggle;

    juce::OwnedArray<juce::TextButton> displayTabs;
    ui::DecayDisplay decayDisplay;
    ui::EarlyDisplay earlyDisplay;
    ui::GraphDisplay graphDisplay;
    ui::EqDisplay eqDisplay;
    ui::SpectrumDisplay spectrumDisplay; // v0.5 live analyser
    int currentDisplay = 0;
    ui::EqPanel* eqPanel = nullptr;       // owned by panels
    ui::SmartPanel* smartPanel = nullptr; // owned by panels
    ui::ShapePanel* shapePanel = nullptr; // owned by panels
    int eqPanelIndex = -1;

    ui::LevelMeter inMeter { "IN", ui::LevelMeter::Kind::Level }, outMeter { "OUT", ui::LevelMeter::Kind::Level },
        wetMeter { "WET", ui::LevelMeter::Kind::Level };
    ui::Knob dryKnob, wetKnob, widthKnob, outputKnob;
    ui::Toggle protectionToggle;
    ui::CorrelationMeter correlationMeter; // v0.5
    juce::Label statusLabel;

    juce::OwnedArray<juce::TextButton> panelTabs;
    juce::OwnedArray<juce::Component> panels;
    int currentPanel = 0;

    juce::Rectangle<int> headerArea, mainArea;
    std::array<float, kMaxParameters> lastValues {};
    bool haveValues = false;
    int ticks = 0;
    ui::DisplayModel model;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ZygoteReverbEditor)
};

} // namespace zygote::reverb::plugin
