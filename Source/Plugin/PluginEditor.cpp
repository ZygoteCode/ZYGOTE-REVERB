#include "Plugin/PluginEditor.h"

#include "Plugin/PluginProcessor.h"

namespace zygote::reverb::plugin
{
namespace c = zygote::ui::colours;

namespace
{
    constexpr const char* kTailLiveProperty = "tailLive"; // continuous tail analysis (saved with the session)

    const char* const kAlgorithmHelp[] = {
        "Room: small to large rooms, dense early reflections, short to medium decays.",
        "Chamber: hard-walled echo chamber, strong early reflections, smooth medium decays.",
        "Hall: concert-hall proportions, later early reflections, long smooth tails.",
        "Cathedral: very large volumes, sparse early field, very long tails.",
        "Plate: no room reflections, dense from its first milliseconds.",
        "Ambience: very small spaces, early reflections dominate, short tails.",
    };
} // namespace

ZygoteReverbEditor::ZygoteReverbEditor (ZygoteReverbProcessor& p)
    : AudioProcessorEditor (p),
      processor (p),
      presetBar (p.getPresetManager(), p.getValueTreeState()),
      algorithmSelector (p.getValueTreeState(), "algorithm", "Algorithm",
                         [] (int i, const juce::String&) { return juce::String (kAlgorithmHelp[juce::jlimit (0, 5, i)]); }),
      densityBox (p.getValueTreeState(), "quality", "Density", ui::parameterTooltip ("quality", "Density")),
      freezeToggle (p.getValueTreeState(), "freeze", "FREEZE", ui::parameterTooltip ("freeze", "Freeze")),
      bypassToggle (p.getValueTreeState(), "bypass", "BYPASS", "Bypasses the whole plug-in (20 ms crossfade)."),
      dryKnob (p.getValueTreeState(), "dry", "Dry", c::input, "Level of the unprocessed signal."),
      wetKnob (p.getValueTreeState(), "wet", "Wet", c::accent, "Level of the wet bus (every route sent to the output)."),
      widthKnob (p.getValueTreeState(), "width", "Width", c::accent, ui::parameterTooltip ("width", "Width")),
      outputKnob (p.getValueTreeState(), "outputGain", "Output", c::input, "Final output gain."),
      protectionToggle (p.getValueTreeState(), "protection", "PROTECTION", ui::parameterTooltip ("protection", "Output protection")),
      eqDisplay (p.getValueTreeState())
{
    auto& state = p.getValueTreeState();
    for (auto* comp : std::initializer_list<juce::Component*> { &presetBar, &algorithmSelector, &densityBox, &freezeToggle, &bypassToggle,
                                                                &decayDisplay, &earlyDisplay, &graphDisplay, &eqDisplay, &spectrumDisplay, &inMeter, &outMeter, &wetMeter,
                                                                &dryKnob, &wetKnob, &widthKnob, &outputKnob, &protectionToggle, &correlationMeter, &statusLabel })
        addAndMakeVisible (comp);

    statusLabel.setFont (ui::font (10.5f));
    statusLabel.setColour (juce::Label::textColourId, c::textSecondary);
    statusLabel.setJustificationType (juce::Justification::topLeft);

    const char* displayNames[] = { "DECAY", "EARLY", "GRAPH", "EQ", "SPECTRUM" };
    for (int i = 0; i < 5; ++i)
    {
        auto* b = displayTabs.add (new juce::TextButton (displayNames[i]));
        b->setClickingTogglesState (false);
        b->onClick = [this, i] { showDisplay (i); };
        addAndMakeVisible (b);
    }

    struct PanelDef
    {
        const char* tab;
        const char* group;
        juce::Colour colour;
    };
    const PanelDef defs[] = { { "REVERB", "Reverb", c::late },      { "SHAPE", "Shape", c::late },      { "EARLY", "Early", c::early },      { "DELAY", "Delay", c::delay },
                              { "PING-PONG", "PingPong", c::pingPong }, { "CHORUS", "Chorus", c::chorus }, { "FLANGER", "Flanger", c::flanger },
                              { "DIFFUSER", "Diffusion", c::diffusion }, { "CONVOLUTION", "Convolution", c::convolution },
                              { "EQ", "EQ", c::eqCurve }, { "SMART", "Smart", c::accent }, { "MOD", "Modulation", c::chorus },
                              { "ROUTING", "Routing", c::accent }, { "OUTPUT", "Output", c::input } };
    for (int i = 0; i < (int) std::size (defs); ++i)
    {
        auto* b = panelTabs.add (new juce::TextButton (defs[i].tab));
        b->setClickingTogglesState (false);
        b->setColour (juce::TextButton::buttonOnColourId, defs[i].colour.withAlpha (0.35f));
        b->onClick = [this, i] { showPanel (i); };
        addAndMakeVisible (b);
        juce::Component* panel = nullptr;
        if (juce::String (defs[i].group) == "Routing")
            panel = new ui::RoutingPanel (state);
        else if (juce::String (defs[i].group) == "EQ")
        {
            ui::EqPanelHost host;
            auto& analyzer = p.getTailAnalyzer();
            const auto currentValues = [&p] {
                std::array<float, kMaxParameters> v {};
                p.readHeard (v);
                return v;
            };
            // The IR in use while the convolution node is on (its tail is part of the sound).
            const auto convolutionOf = [&p] (const std::array<float, kMaxParameters>& v) {
                return v[(std::size_t) params::onConv] >= 0.5f ? p.getConvolutionManager().getLatest() : TailAnalyzer::Convolution {};
            };
            const auto currentHash = [currentValues, convolutionOf] {
                const auto v = currentValues();
                return TailAnalyzer::hashValues (v, convolutionOf (v));
            };
            host.startAnalysis = [&p, &analyzer, currentValues, convolutionOf] {
                const auto v = currentValues();
                return analyzer.request (v, p.getLastTempo(), p.getCurrentSampleRate(), convolutionOf (v));
            };
            host.getLive = [&state] { return juce::jlimit (0, 2, (int) state.state.getProperty (kTailLiveProperty, 0)); };
            host.setLive = [&p, &state] (int mode) {
                state.state.setProperty (kTailLiveProperty, mode, nullptr);
                p.getTailRecorder().setEnabled (mode == ui::EqPanelHost::LiveAudio);
            };
            p.getTailRecorder().setEnabled (host.getLive() == ui::EqPanelHost::LiveAudio);
            host.updateLive = [&p, &analyzer, currentHash, getLive = host.getLive, start = host.startAnalysis, last = std::uint64_t {},
                               since = juce::uint32 {}] () mutable {
                const int mode = getLive();
                if (mode == ui::EqPanelHost::LiveAudio)
                {
                    p.getTailRecorder().setEnabled (true); // (a loaded session may have changed the mode)
                    analyzer.requestRecorded (p.getTailRecorder(), currentHash());
                }
                if (mode != ui::EqPanelHost::LiveSetting)
                    return;
                const auto hash = currentHash();
                const auto now = juce::Time::getMillisecondCounter();
                if (hash != last)
                {
                    last = hash;
                    since = now;
                }
                if (now - since > 350 && ! analyzer.isBusy() && (hash != analyzer.getAnalysedHash() || analyzer.isFromAudio()))
                    start(); // the setting has rested: analyse it
            };
            host.isFromAudio = [&analyzer] { return analyzer.isFromAudio(); };
            host.isAnalysing = [&analyzer] { return analyzer.isBusy(); };
            host.analysisSerial = [&analyzer] { return analyzer.getSerial(); };
            host.analysisResult = [&analyzer] { return analyzer.getResult(); };
            host.settingHash = currentHash;
            host.analysedHash = [&analyzer] { return analyzer.getAnalysedHash(); };
            eqPanel = new ui::EqPanel (state, std::move (host));
            eqPanel->onAnalysis = [this] (const reverb::TailAnalysis& a, bool stale) { eqDisplay.setTailAnalysis (a, stale); };
            eqPanelIndex = i;
            eqPanel->onPageChange = [this] (int page) {
                if (page <= ui::EqPanel::Decay)
                    eqDisplay.setSelected ((ui::EqView) page);
                else if (page == ui::EqPanel::GraphicIn)
                    eqDisplay.setSelected (ui::EqView::Input);
                else if (page == ui::EqPanel::GraphicOut)
                    eqDisplay.setSelected (ui::EqView::Output);
            };
            panel = eqPanel;
        }
        else if (juce::String (defs[i].group) == "Shape")
            panel = shapePanel = new ui::ShapePanel (state);
        else if (juce::String (defs[i].group) == "Modulation")
            panel = new ui::ModulationPanel (
                state, [&p] (int slot) { return p.getModulation (slot); }, [&p] (int source) { return p.getModSource (source); });
        else if (juce::String (defs[i].group) == "Smart")
            panel = smartPanel = new ui::SmartPanel (state);
        else if (juce::String (defs[i].group) == "Convolution")
        {
            ui::ConvolutionPanelHost host;
            auto& manager = p.getConvolutionManager();
            host.getInfo = [&manager] { return manager.getInfo(); };
            host.getInfoSerial = [&manager] { return manager.getInfoSerial(); };
            host.setUserFile = [&manager] (const juce::File& f) { manager.setUserIrFile (f.getFullPathName()); };
            host.capture = [&p, &manager] (std::function<void (const juce::File&)> done) {
                std::array<float, kMaxParameters> values {};
                p.readHeard (values);
                manager.requestCapture (values, p.getLastTempo(), [done] (const juce::Result& r, const juce::File& file) {
                    done (r.wasOk() ? file : juce::File());
                });
            };
            panel = convolutionPanel = new ui::ConvolutionPanel (state, std::move (host));
        }
        else if (juce::String (defs[i].group) == "Reverb")
            panel = new ui::ModulePanel (state, "Reverb", defs[i].colour, { "algorithm", "quality", "freeze" });
        else if (juce::String (defs[i].group) == "Output")
            panel = new ui::ModulePanel (state, "Output", defs[i].colour, { "dry", "wet", "width", "outputGain", "bypass", "protection" });
        else
            panel = new ui::ModulePanel (state, defs[i].group, defs[i].colour);
        panels.add (panel);
        addChildComponent (panel);
    }

    eqDisplay.onSelect = [this] (ui::EqView v) {
        if (eqPanel != nullptr)
        {
            eqPanel->showPage ((int) v);
            showPanel (eqPanelIndex);
        }
    };
    eqDisplay.setSelected (ui::EqView::Output);

    // v0.5 undo / redo and A/B compare.
    {
        auto& history = processor.getEditHistory();
        presetBar.setEditHistory (&history);
        undoButton.setTooltip ("Undo the last edit (Ctrl+Z). Presets, A/B switches and every knob move are steps.");
        redoButton.setTooltip ("Redo (Ctrl+Y or Ctrl+Shift+Z).");
        slotA.setTooltip ("A/B compare: slot A. The other slot is kept with the session.");
        slotB.setTooltip ("A/B compare: slot B.");
        copyButton.setTooltip ("Copies the slot you are editing to the other one.");
        undoButton.onClick = [this] { processor.getEditHistory().undo(); refreshEditButtons(); };
        redoButton.onClick = [this] { processor.getEditHistory().redo(); refreshEditButtons(); };
        slotA.onClick = [this] { processor.getEditHistory().selectSlot (0); refreshEditButtons(); };
        slotB.onClick = [this] { processor.getEditHistory().selectSlot (1); refreshEditButtons(); };
        copyButton.onClick = [this] { processor.getEditHistory().copyToOtherSlot(); refreshEditButtons(); };
        for (auto* b : { &undoButton, &redoButton, &slotA, &slotB, &copyButton, &assistButton })
            addAndMakeVisible (b);
        assistButton.setTooltip ("Assistant: listens to your source for ten seconds, weighs thousands of settings on it and finds your taste "
                                 "from a few comparisons of two. The controls stay where they are until KEEP.");
        assistButton.onClick = [this] { showPage (currentPage == Page::Assistant ? Page::None : Page::Assistant); };
        spaceButton.setTooltip ("Drop a recording: the reverb, the delay and the modulation on it become settings of this plug-in.");
        spaceButton.onClick = [this] { showPage (currentPage == Page::Space ? Page::None : Page::Space); };
        addAndMakeVisible (spaceButton);
        slotA.setClickingTogglesState (false);
        slotB.setClickingTogglesState (false);
        morphSlider.setSliderStyle (juce::Slider::LinearHorizontal);
        morphSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 44, 18);
        morphSlider.setTooltip (ui::parameterTooltip ("abMorph", "A/B Morph"));
        morphSlider.setParameterMenu (state, "abMorph");
        addAndMakeVisible (morphSlider);
        morphLabel.setFont (ui::font (10.0f, true));
        morphLabel.setColour (juce::Label::textColourId, c::textMuted);
        morphLabel.setJustificationType (juce::Justification::centredRight);
        addAndMakeVisible (morphLabel);
        morphAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (processor.getValueTreeState(), "abMorph", morphSlider);
    }

    // Look-and-feel after the children exist, so every child picks it up.
    setLookAndFeel (&lookAndFeel);
    showDisplay (0);
    showPanel (0);
    // v0.5: resizable with fixed proportions, from 70 % to 200 %; the size is kept with the session.
    const float scale = juce::jlimit (0.7f, 2.0f, processor.getUiScale()); // (read before the limits resize us)
    setResizable (true, true);
    setResizeLimits (kBaseWidth * 7 / 10, kBaseHeight * 7 / 10, kBaseWidth * 2, kBaseHeight * 2);
    if (auto* sizeRule = getConstrainer())
        sizeRule->setFixedAspectRatio ((double) kBaseWidth / kBaseHeight);
    setSize (juce::roundToInt (kBaseWidth * scale), juce::roundToInt (kBaseHeight * scale));
    refreshModel (true);
    refreshEditButtons();
    startTimerHz (30);
}

void ZygoteReverbEditor::refreshEditButtons()
{
    auto& history = processor.getEditHistory();
    undoButton.setEnabled (history.canUndo());
    redoButton.setEnabled (history.canRedo());
    const int slot = history.getActiveSlot();
    slotA.setToggleState (slot == 0, juce::dontSendNotification);
    slotB.setToggleState (slot == 1, juce::dontSendNotification);
    copyButton.setButtonText (slot == 0 ? "A > B" : "B > A");
    seenHistory = history.getChangeCount();
    processor.refreshMorphTarget();
}

void ZygoteReverbEditor::showPage (Page page)
{
    if (page == Page::Space && spacePanel == nullptr)
    {
        spacePanel = std::make_unique<ui::SpacePanel> (processor.getValueTreeState(), processor.getSpaceTaker(), [this] { return processor.getLastTempo(); });
        addChildComponent (*spacePanel);
        spacePanel->setBounds (panelArea);
        spacePanel->setTransform (panels.getFirst()->getTransform());
    }
    if (page == Page::Assistant && assistantPanel == nullptr)
    {
        assistantPanel = std::make_unique<ui::AssistantPanel> (processor.getAssistant());
        addChildComponent (*assistantPanel);
        assistantPanel->setBounds (panelArea);
        assistantPanel->setTransform (panels.getFirst()->getTransform());
    }
    currentPage = page;
    if (spacePanel != nullptr)
        spacePanel->setVisible (page == Page::Space);
    if (assistantPanel != nullptr)
        assistantPanel->setVisible (page == Page::Assistant);
    spaceButton.setToggleState (page == Page::Space, juce::dontSendNotification);
    assistButton.setToggleState (page == Page::Assistant, juce::dontSendNotification);
    for (int i = 0; i < panels.size(); ++i)
    {
        panels[i]->setVisible (page == Page::None && i == currentPanel);
        panelTabs[i]->setToggleState (page == Page::None && i == currentPanel, juce::dontSendNotification);
    }
}

bool ZygoteReverbEditor::keyPressed (const juce::KeyPress& key)
{
    // With nothing to undo or redo here the key belongs to the host.
    const auto mods = key.getModifiers();
    const bool z = key.getKeyCode() == 'Z', redo = (z && mods.isShiftDown()) || key.getKeyCode() == 'Y';
    if (! mods.isCommandDown() || ! (z || redo))
        return false;
    auto& history = processor.getEditHistory();
    const bool done = redo ? history.redo() : history.undo();
    refreshEditButtons();
    return done;
}

ZygoteReverbEditor::~ZygoteReverbEditor()
{
    stopTimer();
    juce::PopupMenu::dismissAllActiveMenus(); // (they use this editor's look and its controls)
    processor.getEditHistory().commitOpenActions();
    presetBar.setEditHistory (nullptr);
    processor.getTailRecorder().setEnabled (false); // nobody reads the recordings any more
    spacePanel.reset();
    assistantPanel.reset();
    setLookAndFeel (nullptr);
}

void ZygoteReverbEditor::showDisplay (int index)
{
    currentDisplay = index;
    decayDisplay.setVisible (index == 0);
    earlyDisplay.setVisible (index == 1);
    graphDisplay.setVisible (index == 2);
    eqDisplay.setVisible (index == 3);
    spectrumDisplay.setVisible (index == 4);
    for (int i = 0; i < displayTabs.size(); ++i)
        displayTabs[i]->setToggleState (i == index, juce::dontSendNotification);
}

void ZygoteReverbEditor::showPanel (int index)
{
    if (index == eqPanelIndex && currentPanel != index)
        showDisplay (3); // the EQ panel edits what the EQ display draws
    currentPanel = index;
    showPage (Page::None);
}

void ZygoteReverbEditor::refreshModel (bool force)
{
    std::array<float, kMaxParameters> v {};
    processor.readOnTrial (v); // (the displays show what is heard)
    auto& meters = processor.getMeters();
    const int status = meters.stabilityStatus.load (std::memory_order_relaxed);
    const int mask = meters.cycleMask.load (std::memory_order_relaxed);
    const bool changed = force || ! haveValues || v != lastValues || status != model.stabilityStatus || mask != model.cycleMask;
    if (! changed)
        return;
    lastValues = v;
    haveValues = true;

    reverb::SpaceModel space;
    const double fs = processor.getCurrentSampleRate();
    model.settings = params::mapToEngine (v.data(), processor.getLastTempo(), fs, space);
    model.pattern = reverb::computeImageSources (model.settings.early.room);
    model.sampleRate = fs;
    model.mixingTimeS = space.mixingTimeS;
    model.stabilityStatus = status;
    model.cycleMask = mask;
    model.gainBound = meters.gainBound.load (std::memory_order_relaxed);
    model.marginDb = meters.marginDb.load (std::memory_order_relaxed);
    decayDisplay.setModel (model);
    earlyDisplay.setModel (model);
    graphDisplay.setModel (model);
    eqDisplay.setModel (model);
}

void ZygoteReverbEditor::timerCallback()
{
    auto& m = processor.getMeters();
    const float dt = 1.0f / 30.0f;
    const int inCh = m.numInputChannels.load (std::memory_order_relaxed);
    inMeter.push (MeterState::take (m.inputPeak[0]), MeterState::take (m.inputPeak[1]),
                  inCh, dt);
    outMeter.push (MeterState::take (m.outputPeak[0]), MeterState::take (m.outputPeak[1]),
                   2, dt);
    wetMeter.push (MeterState::take (m.wetPeak[0]), MeterState::take (m.wetPeak[1]), 2, dt);
    if (smartPanel != nullptr)
    {
        ui::SmartPanel::Activity a;
        a.duckDb = MeterState::take (m.duckDb);
        a.guardDb = MeterState::take (m.transientGuardDb);
        a.deEssDb = MeterState::take (m.deEssDb);
        a.lowMidDb = MeterState::take (m.lowMidDb);
        a.dampingDb = MeterState::take (m.dampingDb);
        a.sidechainConnected = m.sidechainConnected.load (std::memory_order_relaxed) != 0;
        a.sidechainMissing = m.sidechainMissing.load (std::memory_order_relaxed) != 0;
        a.sidechainPeak = MeterState::take (m.sidechainPeak);
        smartPanel->setActivity (a, dt);
    }

    if (processor.getEditHistory().getChangeCount() != seenHistory)
        refreshEditButtons();
    if (currentDisplay == 4)
        spectrumDisplay.update (processor.getSpectrumTap(), processor.getCurrentSampleRate(), dt);
    {
        double wet[3], out[3];
        for (int k = 0; k < 3; ++k)
        {
            wet[k] = m.wetSums[k].exchange (0.0, std::memory_order_relaxed);
            out[k] = m.outputSums[k].exchange (0.0, std::memory_order_relaxed);
        }
        correlationMeter.push (wet, out, dt);
    }
    if (++ticks % 3 == 0)
    {
        refreshModel (false);
        presetBar.update();
        const float guard = MeterState::take (m.guardReductionDb);
        const float protect = MeterState::take (m.protectionReductionDb);
        model.guardReductionDb = guard;
        juce::String s;
        // Three short lines (v0.5: the correlation has its own meters above).
        s << "Latency 0 samples  |  " << juce::String (processor.getLastTempo(), 1) << " BPM"
          << (m.paused.load (std::memory_order_relaxed) != 0 ? "  |  resting (0 % CPU)" : "") << "\n";
        s << "Cycle Guard " << (guard > 0.05f ? "-" + juce::String (guard, 1) + " dB" : juce::String ("idle"))
          << "  |  Protection " << (protect > 0.05f ? "-" + juce::String (protect, 1) + " dB" : juce::String ("idle"));
        juce::StringArray notes;
        if (processor.getAudition().isOn())
            notes.add ("A setting of the assistant is on trial");
        if (processor.isMidiFreezing())
            notes.add ("Frozen by MIDI");
        if (const float morph = processor.getMidiMorph(); morph >= 0.0f)
            notes.add ("Morph " + juce::String (juce::roundToInt (100.0f * morph)) + " % by MIDI");
        if (m.sidechainMissing.load (std::memory_order_relaxed) != 0)
            notes.add ("Ducking key: no sidechain, input used");
        if (! notes.isEmpty())
            s << "\n" << notes.joinIntoString ("  |  ");
        statusLabel.setText (s, juce::dontSendNotification);
        if (guard > 0.05f && currentDisplay == 2)
            graphDisplay.setModel (model);
    }
}

void ZygoteReverbEditor::paint (juce::Graphics& g)
{
    g.fillAll (c::background);
    g.addTransform (juce::AffineTransform::scale ((float) getWidth() / kBaseWidth)); // v0.5: drawn at the base size
    juce::ColourGradient vignette (juce::Colour (0xff1b1e23), (float) kBaseWidth * 0.5f, 0.0f, c::background, (float) kBaseWidth * 0.5f,
                                   (float) kBaseHeight, false);
    g.setGradientFill (vignette);
    g.fillRect (juce::Rectangle<int> (kBaseWidth, kBaseHeight));

    auto h = headerArea.toFloat();
    g.setColour (c::textPrimary);
    g.setFont (ui::displayFont (h.getHeight() * 0.46f));
    g.drawText ("ZYGOTE REVERB", h.withTrimmedLeft (18.0f), juce::Justification::centredLeft);
    const float titleW = juce::GlyphArrangement::getStringWidth (ui::displayFont (h.getHeight() * 0.46f), "ZYGOTE REVERB");
    g.setColour (c::textMuted);
    g.setFont (ui::font (h.getHeight() * 0.21f, true));
    g.drawText (juce::String (juce::CharPointer_UTF8 ("SPATIAL & TEMPORAL ENGINE  \xc2\xb7  ZUSTE")), h.withTrimmedLeft (30.0f + titleW),
                juce::Justification::centredLeft);
    g.setColour (c::panelEdge);
    g.drawHorizontalLine (headerArea.getBottom(), 0.0f, (float) kBaseWidth);

    ui::drawPanel (g, mainArea.toFloat());
}

void ZygoteReverbEditor::paintOverChildren (juce::Graphics& g)
{
    if (dropping == Drop::None)
        return;
    g.fillAll (c::background.withAlpha (0.72f));
    const float scale = (float) getWidth() / kBaseWidth;
    auto r = getLocalBounds().toFloat().reduced (24.0f * scale);
    const auto left = r.removeFromLeft (r.getWidth() * 0.5f - 12.0f * scale);
    r.removeFromLeft (24.0f * scale);
    auto half = [&] (juce::Rectangle<float> area, juce::Colour colour, const char* title, const char* text, bool lit) {
        g.setColour (colour.withAlpha (lit ? 0.22f : 0.06f));
        g.fillRoundedRectangle (area, 12.0f * scale);
        g.setColour (colour.withAlpha (lit ? 1.0f : 0.4f));
        g.drawRoundedRectangle (area, 12.0f * scale, (lit ? 3.0f : 1.5f) * scale);
        g.setFont (ui::displayFont (26.0f * scale));
        auto words = area.withSizeKeepingCentre (area.getWidth() - 40.0f * scale, 80.0f * scale);
        g.drawText (title, words.removeFromTop (40.0f * scale), juce::Justification::centred);
        g.setFont (ui::font (15.0f * scale));
        g.setColour (c::textSecondary);
        g.drawFittedText (text, words.toNearestInt(), juce::Justification::centredTop, 2);
    };
    half (left, c::convolution, "IMPULSE RESPONSE", "loads it into the CONVOLUTION", dropping == Drop::Impulse);
    half (r, c::accent, "TAKE THE SPACE", "finds the reverb, the delay and the modulation on this recording", dropping == Drop::Recording);
}

void ZygoteReverbEditor::filesDropped (const juce::StringArray& files, int x, int)
{
    const auto where = dropFor (files, x);
    setDropping (Drop::None);
    if (files.isEmpty())
        return;
    if (where == Drop::Impulse && convolutionPanel != nullptr)
    {
        convolutionPanel->loadFile (juce::File (files[0]));
        showPanel (panels.indexOf (convolutionPanel));
    }
    else if (where == Drop::Recording)
    {
        showPage (Page::Space);
        spacePanel->loadFile (juce::File (files[0]));
    }
}

void ZygoteReverbEditor::resized()
{
    // v0.5: every child is laid out at the base size and scaled with the window.
    const float scale = (float) getWidth() / kBaseWidth;
    processor.setUiScale (scale);
    for (auto* child : getChildren())
        if (dynamic_cast<juce::ResizableCornerComponent*> (child) == nullptr && dynamic_cast<juce::TooltipWindow*> (child) == nullptr)
            child->setTransform (juce::AffineTransform::scale (scale));
    auto r = juce::Rectangle<int> (kBaseWidth, kBaseHeight);
    headerArea = r.removeFromTop (56);
    {
        auto h = headerArea.reduced (12, 12);
        bypassToggle.setBounds (h.removeFromRight (96));
        h.removeFromRight (12);
        presetBar.setBounds (h.removeFromRight (520));
        h.removeFromRight (14);
        spaceButton.setBounds (h.removeFromRight (132));
    }
    r.reduce (12, 8);

    auto selectorRow = r.removeFromTop (34);
    freezeToggle.setBounds (selectorRow.removeFromRight (96).reduced (0, 4));
    selectorRow.removeFromRight (10);
    densityBox.setBounds (selectorRow.removeFromRight (190));
    selectorRow.removeFromRight (16);
    {
        // v0.5 edit controls: undo, redo, A, B, copy, morph.
        auto edit = selectorRow.removeFromRight (466).reduced (0, 4);
        undoButton.setBounds (edit.removeFromLeft (52));
        edit.removeFromLeft (4);
        redoButton.setBounds (edit.removeFromLeft (52));
        edit.removeFromLeft (12);
        slotA.setBounds (edit.removeFromLeft (30));
        edit.removeFromLeft (2);
        slotB.setBounds (edit.removeFromLeft (30));
        edit.removeFromLeft (4);
        copyButton.setBounds (edit.removeFromLeft (52));
        edit.removeFromLeft (6);
        assistButton.setBounds (edit.removeFromLeft (60));
        edit.removeFromLeft (6);
        morphLabel.setBounds (edit.removeFromLeft (46));
        morphSlider.setBounds (edit);
        selectorRow.removeFromRight (12);
    }
    algorithmSelector.setBounds (selectorRow);
    r.removeFromTop (8);

    mainArea = r.removeFromTop (350);
    auto m = mainArea.reduced (8);
    auto meters = m.removeFromLeft (120);
    const int mw = meters.getWidth() / 3;
    inMeter.setBounds (meters.removeFromLeft (mw).reduced (2, 0));
    wetMeter.setBounds (meters.removeFromLeft (mw).reduced (2, 0));
    outMeter.setBounds (meters.reduced (2, 0));
    m.removeFromLeft (8);

    auto right = m.removeFromRight (250);
    auto knobs = right.removeFromTop (220);
    const int kw = knobs.getWidth() / 2, kh = knobs.getHeight() / 2;
    dryKnob.setBounds (knobs.getX(), knobs.getY(), kw, kh);
    wetKnob.setBounds (knobs.getX() + kw, knobs.getY(), kw, kh);
    widthKnob.setBounds (knobs.getX(), knobs.getY() + kh, kw, kh);
    outputKnob.setBounds (knobs.getX() + kw, knobs.getY() + kh, kw, kh);
    right.removeFromTop (6);
    protectionToggle.setBounds (right.removeFromTop (24));
    right.removeFromTop (4);
    correlationMeter.setBounds (right.removeFromTop (34));
    right.removeFromTop (4);
    statusLabel.setBounds (right);
    m.removeFromRight (8);

    auto tabs = m.removeFromTop (26);
    const int tw = 90;
    for (int i = 0; i < displayTabs.size(); ++i)
        displayTabs[i]->setBounds (tabs.getX() + i * (tw + 6), tabs.getY(), tw, tabs.getHeight());
    m.removeFromTop (4);
    decayDisplay.setBounds (m);
    earlyDisplay.setBounds (m);
    graphDisplay.setBounds (m);
    eqDisplay.setBounds (m);
    spectrumDisplay.setBounds (m);

    r.removeFromTop (10);
    auto tabRow = r.removeFromTop (28);
    const int ptw = tabRow.getWidth() / juce::jmax (1, panelTabs.size());
    for (int i = 0; i < panelTabs.size(); ++i)
        panelTabs[i]->setBounds (tabRow.getX() + i * ptw, tabRow.getY(), ptw - 4, tabRow.getHeight());
    r.removeFromTop (6);
    panelArea = r;
    for (auto* panel : panels)
        panel->setBounds (r);
    for (auto* page : std::initializer_list<juce::Component*> { spacePanel.get(), assistantPanel.get() })
        if (page != nullptr)
            page->setBounds (r);
}

} // namespace zygote::reverb::plugin
