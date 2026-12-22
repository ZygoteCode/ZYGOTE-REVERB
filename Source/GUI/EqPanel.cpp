#include "GUI/EqPanel.h"

#include "DSP/Engine/ParameterSpecs.h"
#include "DSP/Eq/EqBand.h"
#include "DSP/Eq/GraphicEq.h"
#include "DSP/Reverb/FDN/FeedbackDelayNetwork.h"
#include "GUI/EqDisplay.h"
#include "GUI/Panels.h"

#include <algorithm>
#include <cstdint>
#include <iterator>

namespace zygote::ui
{
namespace
{
    namespace params = reverb::params;

    juce::String specId (int index) { return index >= 0 ? juce::String (params::specs()[(std::size_t) index].id) : juce::String(); }

    juce::String frequencyText (double f)
    {
        if (f >= 1000.0)
            return juce::String (f / 1000.0, f >= 10000.0 || std::fmod (f, 1000.0) == 0.0 ? 0 : 1) + "k";
        return juce::String (f, std::fmod (f, 1.0) == 0.0 ? 0 : 1);
    }

    /** Page title strip and explanation shared by every page. */
    void paintPageHeader (juce::Graphics& g, juce::Rectangle<int> r, juce::Colour colour, const juce::String& title, const juce::String& note)
    {
        g.setColour (colour);
        g.setFont (font (12.0f, true));
        g.drawText (title, r.removeFromLeft (190), juce::Justification::centredLeft);
        g.setColour (colours::textSecondary);
        g.setFont (font (11.0f));
        g.drawText (note, r, juce::Justification::centredLeft);
    }

    void styleBar (juce::Slider& s, juce::Colour colour, const juce::String& tip)
    {
        s.setSliderStyle (juce::Slider::LinearBar);
        s.setColour (juce::Slider::trackColourId, colour.withAlpha (0.35f));
        s.setColour (juce::Slider::textBoxTextColourId, colours::textPrimary);
        s.setColour (juce::Slider::textBoxOutlineColourId, colours::panelEdge);
        s.setTooltip (tip);
        s.setWantsKeyboardFocus (true);
        s.setVelocityModeParameters (0.8, 1, 0.05, true, juce::ModifierKeys::shiftModifier);
    }

    void fillChoices (juce::AudioProcessorValueTreeState& state, const juce::String& id, juce::ComboBox& box)
    {
        if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter (id)))
            box.addItemList (p->choices, 1);
    }

    //==============================================================================
    /** One parametric band: on, type, frequency, gain, Q, stereo mode. */
    class BandRow final : public juce::Component
    {
    public:
        BandRow (juce::AudioProcessorValueTreeState& s, int slot, int band, juce::Colour colour) : state (s)
        {
            using F = params::EqField;
            const auto id = [slot, band] (F f) { return specId (params::eqBandIndex (slot, band, f)); };
            typeId = id (F::Type);
            number.setText (juce::String (band + 1), juce::dontSendNotification);
            number.setFont (font (12.0f, true));
            number.setColour (juce::Label::textColourId, colour);
            number.setJustificationType (juce::Justification::centred);
            addAndMakeVisible (number);

            on.setTooltip ("Switches this band on or off (crossfaded).");
            on.setTitle ("Band " + juce::String (band + 1) + " on");
            on.setParameterMenu (state, id (F::On));
            addAndMakeVisible (on);
            onAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, id (F::On), on);

            fillChoices (state, typeId, type);
            type.setTooltip ("Filter type. Cuts (12 / 24 dB per octave) use Q as resonance; Tilt pivots around the frequency.");
            type.setTitle ("Band " + juce::String (band + 1) + " type");
            type.setParameterMenu (state, typeId);
            addAndMakeVisible (type);
            typeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (state, typeId, type);

            styleBar (freq, colour, "Band frequency (cut-off or centre). Also draggable in the EQ display.");
            styleBar (gain, colour, "Band gain (bell, shelves, tilt).");
            styleBar (q, colour, "Band Q (width of a bell or notch, resonance of a cut). Mouse wheel on the handle in the EQ display.");
            for (auto* sl : { &freq, &gain, &q })
                addAndMakeVisible (sl);
            freqAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, id (F::Freq), freq);
            gainAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, id (F::Gain), gain);
            qAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, id (F::Q), q);
            for (auto [sl, f] : { std::pair { &freq, F::Freq }, std::pair { &gain, F::Gain }, std::pair { &q, F::Q } })
                if (auto* p = state.getParameter (id (f)))
                {
                    sl->setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
                    sl->setParameterMenu (state, id (f));
                }

            fillChoices (state, id (F::Stereo), stereo);
            stereo.setTooltip ("What the band acts on: both channels, the mid or side component, or one channel.");
            stereo.setParameterMenu (state, id (F::Stereo));
            addAndMakeVisible (stereo);
            stereoAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (state, id (F::Stereo), stereo);
        }

        void refresh()
        {
            const auto t = (reverb::EqBandType) type.getSelectedItemIndex();
            const bool usesGain = reverb::eqTypeUsesGain (t);
            gain.setEnabled (usesGain);
            gain.setAlpha (usesGain ? 1.0f : 0.35f);
            const float a = on.getToggleState() ? 1.0f : 0.55f;
            for (auto* c : std::initializer_list<juce::Component*> { &type, &freq, &q, &stereo })
                c->setAlpha (a);
        }

        static void layoutColumns (juce::Rectangle<int> r, std::array<juce::Rectangle<int>, 7>& out)
        {
            const int w = r.getWidth();
            const int widths[] = { 26, 42, (int) (w * 0.15), (int) (w * 0.24), (int) (w * 0.18), (int) (w * 0.14) };
            for (int i = 0; i < 6; ++i)
                out[(std::size_t) i] = r.removeFromLeft (widths[i]).reduced (3, 1);
            out[6] = r.reduced (3, 1);
        }

        void resized() override
        {
            std::array<juce::Rectangle<int>, 7> c;
            layoutColumns (getLocalBounds(), c);
            number.setBounds (c[0]);
            on.setBounds (c[1]);
            type.setBounds (c[2]);
            freq.setBounds (c[3]);
            gain.setBounds (c[4]);
            q.setBounds (c[5]);
            stereo.setBounds (c[6]);
        }

    private:
        juce::AudioProcessorValueTreeState& state;
        juce::String typeId;
        juce::Label number;
        ParameterToggle on;
        ParameterCombo type, stereo;
        ParameterSlider freq, gain, q;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> onAttachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> typeAttachment, stereoAttachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> freqAttachment, gainAttachment, qAttachment;
    };

    //==============================================================================
    class RefreshablePage : public juce::Component
    {
    public:
        virtual void refresh() {}
    };

    /** Parametric EQ page of one location. */
    class ParametricPage final : public RefreshablePage
    {
    public:
        ParametricPage (juce::AudioProcessorValueTreeState& s, int slotIndex, juce::String note)
            : slot (slotIndex), colour (eqViewColour ((EqView) slotIndex)), explanation (std::move (note)),
              enable (s, specId (params::eqOnIndex (slotIndex)).toRawUTF8(), "EQ ON", "Switches this EQ on or off (crossfaded).")
        {
            addAndMakeVisible (enable);
            for (int b = 0; b < params::eqSlotBands (slot); ++b)
                addAndMakeVisible (rows.add (new BandRow (s, slot, b, colour)));
        }

        void refresh() override
        {
            for (auto* r : rows)
                r->refresh();
        }

        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds().reduced (10, 6);
            paintPageHeader (g, r.removeFromTop (20).withTrimmedLeft (90), colour,
                             juce::String (params::eqSlotName (slot)).toUpperCase() + " EQ", explanation);
            r.removeFromTop (4);
            std::array<juce::Rectangle<int>, 7> c;
            BandRow::layoutColumns (r.removeFromTop (16), c);
            g.setColour (colours::textMuted);
            g.setFont (font (10.0f, true));
            const char* heads[] = { "#", "ON", "TYPE", "FREQUENCY", "GAIN", "Q", "STEREO" };
            for (int i = 0; i < 7; ++i)
                g.drawText (heads[i], c[(std::size_t) i], i < 2 ? juce::Justification::centred : juce::Justification::centredLeft);
        }

        void resized() override
        {
            auto r = getLocalBounds().reduced (10, 6);
            enable.setBounds (r.getX(), r.getY(), 84, 20);
            r.removeFromTop (40);
            const int h = juce::jmin (28, r.getHeight() / juce::jmax (1, rows.size()));
            for (auto* row : rows)
                row->setBounds (r.removeFromTop (h));
        }

    private:
        int slot;
        juce::Colour colour;
        juce::String explanation;
        Toggle enable;
        juce::OwnedArray<BandRow> rows;
    };

    //==============================================================================
    /** Decay EQ: ten graphic T60 multipliers (octaves 31.5 Hz .. 16 kHz) and two parametric bands. */
    class DecayPage final : public RefreshablePage
    {
    public:
        explicit DecayPage (juce::AudioProcessorValueTreeState& s) : state (s)
        {
            const auto colour = eqViewColour (EqView::Decay);
            for (int k = 0; k < reverb::DecaySpec::kGraphicBands; ++k)
            {
                const juce::String id = juce::String ("decEq") + (k < 9 ? "0" : "") + juce::String (k + 1);
                auto* sl = sliders.add (new ParameterSlider (juce::Slider::LinearVertical, juce::Slider::TextBoxBelow));
                sl->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 48, 16);
                sl->setColour (juce::Slider::trackColourId, colour.withAlpha (0.6f));
                sl->setColour (juce::Slider::thumbColourId, colour);
                sl->setTooltip ("Decay time at " + frequencyText (reverb::DecaySpec::kGraphicCentres[k])
                                + " Hz as a multiple of the decay set in the Reverb panel (x1 = unchanged). "
                                  "Changes how long the band rings inside the late network, not its level.");
                sl->setTitle ("Decay " + frequencyText (reverb::DecaySpec::kGraphicCentres[k]) + " Hz");
                sl->setParameterMenu (state, id);
                addAndMakeVisible (sl);
                attachments.add (new juce::AudioProcessorValueTreeState::SliderAttachment (state, id, *sl));
                sl->setDoubleClickReturnValue (true, 1.0);
                auto* l = labels.add (new juce::Label ({}, frequencyText (reverb::DecaySpec::kGraphicCentres[k])));
                l->setFont (font (10.5f, true));
                l->setJustificationType (juce::Justification::centred);
                l->setColour (juce::Label::textColourId, colours::textSecondary);
                addAndMakeVisible (l);
            }
            for (int b = 0; b < reverb::DecaySpec::kParametricBands; ++b)
            {
                const juce::String base = "decB" + juce::String (b + 1);
                auto* t = bandOn.add (new ParameterToggle ("BAND " + juce::String (b + 1)));
                t->setParameterMenu (state, base + "On");
                t->setTooltip ("Parametric decay band: changes the decay time around one frequency.");
                addAndMakeVisible (t);
                buttonAttachments.add (new juce::AudioProcessorValueTreeState::ButtonAttachment (state, base + "On", *t));
                const char* fields[] = { "Freq", "Q", "Scale", "Rate" };
                const char* tips[] = { "Centre frequency of the decay band.", "Width of the decay band.",
                                       "Decay time multiplier at the centre of the band (x1 = unchanged).",
                                       "Change of the decay rate at the centre of the band, in dB per second (0 = unchanged, "
                                       "positive = dies faster). Keeps its effect when Decay changes." };
                for (int f = 0; f < 4; ++f)
                {
                    auto* sl = bandSliders.add (new ParameterSlider());
                    styleBar (*sl, colour, tips[f]);
                    sl->setParameterMenu (state, base + fields[f]);
                    addChildComponent (sl);
                    attachments.add (new juce::AudioProcessorValueTreeState::SliderAttachment (state, base + fields[f], *sl));
                }
            }
            // v0.5: the bands as a multiplier or as a change of decay rate (dB/s).
            if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter ("decBandUnit")))
                unitBox.addItemList (p->choices, 1);
            unitBox.setTooltip ("Multiplier: each band multiplies the decay time at its centre. Decay Rate: each band adds "
                                "dB per second to the decay rate, the same whatever the decay set in the Reverb panel.");
            unitBox.setParameterMenu (state, "decBandUnit");
            addAndMakeVisible (unitBox);
            unitAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (state, "decBandUnit", unitBox);
            refresh();
        }

        void refresh() override
        {
            const bool rate = unitBox.getSelectedItemIndex() == 1;
            for (int b = 0; b < bandOn.size(); ++b)
                for (int f = 0; f < 4; ++f)
                {
                    auto* sl = bandSliders[b * 4 + f];
                    sl->setAlpha (bandOn[b]->getToggleState() ? 1.0f : 0.5f);
                    sl->setVisible (f < 2 || (f == 2) != rate);
                }
            if (lastRate != (int) rate)
            {
                lastRate = (int) rate;
                repaint();
            }
        }

        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds().reduced (10, 6);
            paintPageHeader (g, r.removeFromTop (20), eqViewColour (EqView::Decay), "DECAY EQ",
                             "Decay time against frequency inside the late network (T60 multiplier): not an output EQ.");
            g.setColour (colours::textMuted);
            g.setFont (font (10.0f, true));
            g.drawText (unitBox.getSelectedItemIndex() == 1 ? "DECAY BANDS:  FREQUENCY  /  Q  /  RATE (dB/s)"
                                                             : "DECAY BANDS:  FREQUENCY  /  Q  /  MULTIPLIER",
                        bandArea.withHeight (14).withTrimmedRight (130), juce::Justification::centredLeft);
        }

        void resized() override
        {
            auto r = getLocalBounds().reduced (10, 6);
            r.removeFromTop (24);
            bandArea = r.removeFromRight (juce::jmin (420, r.getWidth() / 2));
            unitBox.setBounds (bandArea.getRight() - 126, bandArea.getY() - 3, 126, 18);
            auto bands = bandArea.withTrimmedTop (20);
            for (int b = 0; b < bandOn.size(); ++b)
            {
                auto row = bands.removeFromTop (30);
                bandOn[b]->setBounds (row.removeFromLeft (80).reduced (2));
                const int w = row.getWidth() / 3;
                for (int f = 0; f < 2; ++f)
                    bandSliders[b * 4 + f]->setBounds (row.removeFromLeft (w).reduced (3, 3));
                const auto last = row.removeFromLeft (w).reduced (3, 3);
                bandSliders[b * 4 + 2]->setBounds (last); // multiplier and rate share the place
                bandSliders[b * 4 + 3]->setBounds (last);
                bands.removeFromTop (6);
            }
            r.removeFromRight (16);
            const int n = sliders.size();
            const int w = r.getWidth() / juce::jmax (1, n);
            for (int k = 0; k < n; ++k)
            {
                auto col = r.withX (r.getX() + k * w).withWidth (w);
                labels[k]->setBounds (col.removeFromBottom (16));
                sliders[k]->setBounds (col.reduced (4, 0));
            }
        }

    private:
        juce::AudioProcessorValueTreeState& state;
        juce::OwnedArray<ParameterSlider> sliders, bandSliders;
        juce::OwnedArray<juce::Label> labels;
        juce::OwnedArray<ParameterToggle> bandOn;
        juce::OwnedArray<juce::AudioProcessorValueTreeState::SliderAttachment> attachments;
        juce::OwnedArray<juce::AudioProcessorValueTreeState::ButtonAttachment> buttonAttachments;
        ParameterCombo unitBox;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> unitAttachment;
        int lastRate = -1;
        juce::Rectangle<int> bandArea;
    };

    //==============================================================================
    /** Graphic EQ (input or output): size, range, stereo mode and 31 ISO sliders (unused slots dimmed). */
    class GraphicPage final : public RefreshablePage
    {
    public:
        GraphicPage (juce::AudioProcessorValueTreeState& s, int slotIndex)
            : state (s), slot (slotIndex),
              bandsBox (s, specId (params::geqIndex (slotIndex, params::GeqField::Bands)).toRawUTF8(), "Bands",
                        "Number of bands: 10 (octaves), 15 (2/3 octave) or 31 (1/3 octave), ISO 266 centres. Off bypasses the graphic EQ."),
              rangeBox (s, specId (params::geqIndex (slotIndex, params::GeqField::Range)).toRawUTF8(), "Range",
                        "Gain of a slider at full travel: +-6, +-12 or +-18 dB."),
              stereoBox (s, specId (params::geqIndex (slotIndex, params::GeqField::Stereo)).toRawUTF8(), "Stereo",
                         "What the graphic EQ acts on: both channels, mid, side, left or right.")
        {
            for (auto* c : std::initializer_list<juce::Component*> { &bandsBox, &rangeBox, &stereoBox })
                addAndMakeVisible (c);
            const auto colour = slot == 0 ? colours::input : colours::textPrimary;
            const auto& iso = reverb::GraphicEq::isoCentres();
            for (int i = 0; i < reverb::GraphicEq::kSlots; ++i)
            {
                auto* sl = sliders.add (new ParameterSlider (juce::Slider::LinearVertical, juce::Slider::NoTextBox));
                sl->setColour (juce::Slider::trackColourId, colour.withAlpha (0.5f));
                sl->setColour (juce::Slider::thumbColourId, colour);
                sl->setPopupDisplayEnabled (true, true, this);
                sl->textFromValueFunction = [this] (double v) { return juce::String (v / 100.0 * rangeDb(), 1) + " dB"; };
                sl->setTitle (frequencyText (iso[(std::size_t) i]) + " Hz");
                sl->setParameterMenu (state, specId (params::geqSliderIndex (slot, i)));
                sl->setTooltip (frequencyText (iso[(std::size_t) i]) + " Hz band. The bands are designed together, so the drawn curve "
                                "follows the sliders closely (within about 1 dB at +-12 dB).");
                addAndMakeVisible (sl);
                attachments.add (new juce::AudioProcessorValueTreeState::SliderAttachment (
                    state, specId (params::geqSliderIndex (slot, i)), *sl));
                sl->setDoubleClickReturnValue (true, 0.0);
                auto* l = labels.add (new juce::Label ({}, frequencyText (iso[(std::size_t) i])));
                l->setFont (font (9.5f));
                l->setJustificationType (juce::Justification::centred);
                l->setColour (juce::Label::textColourId, colours::textSecondary);
                addAndMakeVisible (l);
            }
            flatButton.setTooltip ("Sets every slider of this graphic EQ to 0 dB.");
            flatButton.onClick = [this] {
                const OneUndoStep step (state);
                for (int i = 0; i < reverb::GraphicEq::kSlots; ++i)
                    if (auto* p = state.getParameter (specId (params::geqSliderIndex (slot, i))))
                    {
                        p->beginChangeGesture();
                        p->setValueNotifyingHost (p->convertTo0to1 (0.0f));
                        p->endChangeGesture();
                    }
            };
            addAndMakeVisible (flatButton);
        }

        double rangeDb() const
        {
            const auto* v = state.getRawParameterValue (specId (params::geqIndex (slot, params::GeqField::Range)));
            return v != nullptr ? 6.0 * (1.0 + std::round (v->load())) : 12.0;
        }

        void refresh() override
        {
            const auto* v = state.getRawParameterValue (specId (params::geqIndex (slot, params::GeqField::Bands)));
            const int choice = v != nullptr ? (int) std::round (v->load()) : 0;
            const int bands = choice == 1 ? 10 : choice == 2 ? 15 : choice == 3 ? 31 : 0;
            for (int i = 0; i < sliders.size(); ++i)
            {
                const bool used = bands > 0 && reverb::GraphicEq::slotUsed (bands, i);
                sliders[i]->setEnabled (used);
                sliders[i]->setAlpha (used ? 1.0f : 0.22f);
                labels[i]->setAlpha (used ? 1.0f : 0.35f);
            }
        }

        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds().reduced (10, 6);
            paintPageHeader (g, r.removeFromTop (20).withTrimmedLeft (560), slot == 0 ? colours::input : colours::textPrimary,
                             slot == 0 ? "GRAPHIC EQ  (INPUT)" : "GRAPHIC EQ  (OUTPUT)",
                             slot == 0 ? "Before the parametric input EQ and every effect node." : "On the wet bus, before the parametric output EQ.");
        }

        void resized() override
        {
            auto r = getLocalBounds().reduced (10, 6);
            auto top = r.removeFromTop (40);
            bandsBox.setBounds (top.removeFromLeft (170));
            top.removeFromLeft (8);
            rangeBox.setBounds (top.removeFromLeft (150));
            top.removeFromLeft (8);
            stereoBox.setBounds (top.removeFromLeft (150));
            top.removeFromLeft (8);
            flatButton.setBounds (top.removeFromLeft (60).withTrimmedTop (16));
            r.removeFromTop (6);
            const int n = sliders.size();
            const int w = r.getWidth() / juce::jmax (1, n);
            for (int i = 0; i < n; ++i)
            {
                auto col = r.withX (r.getX() + i * w).withWidth (w);
                labels[i]->setBounds (col.removeFromBottom (14));
                sliders[i]->setBounds (col.reduced (2, 0));
            }
        }

    private:
        juce::AudioProcessorValueTreeState& state;
        int slot;
        ChoiceBox bandsBox, rangeBox, stereoBox;
        juce::TextButton flatButton { "FLAT" };
        juce::OwnedArray<ParameterSlider> sliders;
        juce::OwnedArray<juce::Label> labels;
        juce::OwnedArray<juce::AudioProcessorValueTreeState::SliderAttachment> attachments;
    };

    //==============================================================================
    /** Spectral tail analysis: findings and the two ways to act on one. */
    class TailPage final : public RefreshablePage
    {
    public:
        TailPage (juce::AudioProcessorValueTreeState& s, EqPanelHost h, std::function<void (const reverb::TailAnalysis&, bool)> notify)
            : state (s), host (std::move (h)), onResult (std::move (notify))
        {
            analyseButton.setTooltip ("Renders the impulse response of the current setting on a worker thread (wet bus, convolution node "
                                      "included) and looks for frequencies that ring louder or longer than their neighbourhood.");
            analyseButton.onClick = [this] { start(); };
            addAndMakeVisible (analyseButton);
            const char* names[] = { "LIVE OFF", "SETTING", "AUDIO" };
            const char* tips[] = { "Analyses only when you ask for it.",
                                   "Analyses the setting again each time it has changed.",
                                   "Records the tail that rings on whenever the input falls silent and analyses what was really heard." };
            for (int i = 0; i < 3; ++i)
            {
                auto* b = liveButtons.add (new juce::TextButton (names[i]));
                b->setTooltip (tips[i]);
                b->setColour (juce::TextButton::buttonOnColourId, colours::warning.withAlpha (0.35f));
                b->setConnectedEdges ((i > 0 ? juce::Button::ConnectedOnLeft : 0) | (i < 2 ? juce::Button::ConnectedOnRight : 0));
                b->onClick = [this, i] {
                    if (host.setLive)
                        host.setLive (i);
                    poll();
                };
                addAndMakeVisible (b);
            }
            for (int i = 0; i < reverb::TailAnalysis::kMaxResonances; ++i)
            {
                auto* c = cutButtons.add (new juce::TextButton ("CUT IN LATE EQ"));
                c->setTooltip ("Puts a narrow bell cut at this frequency in a free band of the late EQ (static: lowers the "
                               "region at every moment of the tail).");
                c->onClick = [this, i] { cutInLateEq (i); };
                auto* d = decayButtons.add (new juce::TextButton ("SHORTEN DECAY"));
                d->setTooltip ("Puts a free parametric decay band at this frequency, scaled so the region decays like its "
                               "neighbourhood (changes the decay time, not the level).");
                d->onClick = [this, i] { shortenDecay (i); };
                addChildComponent (c);
                addChildComponent (d);
            }
            status = "Looks for frequencies of the tail that ring louder or longer than their neighbourhood.";
        }

        void refresh() override { poll(); }

        void poll()
        {
            if (host.updateLive)
                host.updateLive();
            const int live = host.getLive ? host.getLive() : 0;
            for (int i = 0; i < liveButtons.size(); ++i)
                liveButtons[i]->setToggleState (i == live, juce::dontSendNotification);
            if (host.analysisSerial && host.analysisResult)
                if (const auto s = host.analysisSerial(); s != seenSerial)
                {
                    seenSerial = s;
                    result = host.analysisResult();
                    haveResult = true;
                    for (int i = 0; i < cutButtons.size(); ++i)
                    {
                        const bool used = i < (int) result.resonances.size();
                        cutButtons[i]->setVisible (used);
                        decayButtons[i]->setVisible (used);
                    }
                    action.clear();
                    describe();
                    stale = false;
                    if (onResult)
                        onResult (result, false);
                    resized();
                    repaint();
                }
            const bool busy = host.isAnalysing && host.isAnalysing();
            analyseButton.setEnabled (! busy);
            analyseButton.setButtonText (busy ? "ANALYSING..." : "ANALYSE TAIL");
            const bool nowStale = haveResult && host.settingHash && host.analysedHash && host.settingHash() != host.analysedHash();
            if (nowStale != stale)
            {
                stale = nowStale;
                describe();
                if (onResult)
                    onResult (result, stale);
                repaint();
            }
        }

        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds().reduced (10, 6);
            auto top = r.removeFromTop (24);
            top.removeFromLeft (400);
            g.setColour (colours::warning);
            g.setFont (font (12.0f, true));
            g.drawText ("TAIL ANALYSIS", top.removeFromLeft (120), juce::Justification::centredLeft);
            g.setColour (stale ? colours::warning.withAlpha (0.85f) : colours::textSecondary);
            g.setFont (font (11.0f));
            g.drawFittedText (status + (action.isNotEmpty() ? "  " + action : juce::String()), top, juce::Justification::centredLeft, 2);
            r.removeFromTop (6);
            if (! haveResult || result.resonances.empty())
                return;
            auto head = r.removeFromTop (16);
            const char* heads[] = { "#", "FREQUENCY", "INTENSITY", "DECAY T60", "REGION T60", "PERSISTENCE", "CONFIDENCE" };
            const int widths[] = { 28, 110, 100, 100, 100, 100, 150 };
            g.setColour (colours::textMuted);
            g.setFont (font (10.0f, true));
            {
                auto h = head;
                for (int i = 0; i < 7; ++i)
                    g.drawText (heads[i], h.removeFromLeft (widths[i]), juce::Justification::centredLeft);
            }
            for (std::size_t i = 0; i < result.resonances.size(); ++i)
            {
                const auto& res = result.resonances[i];
                auto row = r.removeFromTop (rowHeight);
                g.setColour (colours::textPrimary);
                g.setFont (font (11.5f, i == 0));
                const juce::String cells[] = { juce::String ((int) i + 1),
                                               res.freqHz >= 1000.0 ? juce::String (res.freqHz / 1000.0, 2) + " kHz" : juce::String (res.freqHz, 1) + " Hz",
                                               "+" + juce::String (res.intensityDb, 1) + " dB",
                                               juce::String (res.t60s, 2) + " s",
                                               juce::String (res.neighbourT60s, 2) + " s",
                                               juce::String (juce::roundToInt (100.0 * res.persistence)) + " %" };
                for (int c = 0; c < 6; ++c)
                    g.drawText (cells[c], row.removeFromLeft (widths[c]), juce::Justification::centredLeft);
                auto bar = row.removeFromLeft (widths[6]).reduced (0, 7).toFloat().withWidth ((float) widths[6] - 40.0f);
                g.setColour (colours::background);
                g.fillRoundedRectangle (bar, 2.0f);
                g.setColour (colours::warning.withAlpha (0.4f + 0.6f * (float) res.confidence));
                g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * (float) res.confidence), 2.0f);
                g.setColour (colours::textSecondary);
                g.setFont (font (10.0f));
                g.drawText (juce::String (juce::roundToInt (100.0 * res.confidence)) + " %", bar.withX (bar.getRight() + 4.0f).withWidth (36.0f).toNearestInt(),
                            juce::Justification::centredLeft);
            }
        }

        void resized() override
        {
            auto r = getLocalBounds().reduced (10, 6);
            auto top = r.removeFromTop (24);
            analyseButton.setBounds (top.removeFromLeft (140));
            top.removeFromLeft (10);
            for (auto* b : liveButtons)
                b->setBounds (top.removeFromLeft (78));
            r.removeFromTop (6 + 16);
            rowHeight = juce::jlimit (18, 26, r.getHeight() / reverb::TailAnalysis::kMaxResonances);
            for (int i = 0; i < cutButtons.size(); ++i)
            {
                auto row = r.removeFromTop (rowHeight);
                row.removeFromLeft (688);
                cutButtons[i]->setBounds (row.removeFromLeft (130).reduced (2, 1));
                decayButtons[i]->setBounds (row.removeFromLeft (130).reduced (2, 1));
            }
        }

    private:
        void start()
        {
            if (! host.startAnalysis)
            {
                status = "The analysis is not available here.";
            }
            else if (host.startAnalysis())
            {
                status = "Rendering and analysing the current setting...";
                action.clear();
            }
            repaint();
        }

        void describe()
        {
            if (! haveResult)
                return;
            juce::String s;
            if (result.tooShort)
                s = "The tail is too short to analyse (it must last well beyond the 80 ms mixing time).";
            else
            {
                s << (host.isFromAudio && host.isFromAudio() ? "Heard: " : "Setting: ") << juce::String (result.fromS, 2) << " - " << juce::String (result.toS, 2) << " s ("
                  << juce::String (result.resolutionHz, 1) << " Hz resolution): ";
                if (result.resonances.empty())
                    s << "no persistent resonance found.";
                else
                    s << (int) result.resonances.size() << (result.resonances.size() == 1 ? " persistent resonance." : " persistent resonances.");
            }
            if (stale)
                s << "  The setting has changed since.";
            status = s;
        }

        void setParameter (const juce::String& id, float plain)
        {
            if (auto* p = state.getParameter (id))
            {
                p->beginChangeGesture();
                p->setValueNotifyingHost (p->convertTo0to1 (plain));
                p->endChangeGesture();
            }
        }

        bool isOn (const juce::String& id) const
        {
            const auto* v = state.getRawParameterValue (id);
            return v != nullptr && v->load() > 0.5f;
        }

        static juce::String hz (double f) { return f >= 1000.0 ? juce::String (f / 1000.0, 2) + " kHz" : juce::String (f, 0) + " Hz"; }

        void cutInLateEq (int i)
        {
            if (i >= (int) result.resonances.size())
                return;
            using F = params::EqField;
            const auto& r = result.resonances[(std::size_t) i];
            const int slot = (int) params::EqSlot::Late;
            int band = -1;
            for (int b = 0; b < params::eqSlotBands (slot) && band < 0; ++b)
                if (! isOn (specId (params::eqBandIndex (slot, b, F::On))))
                    band = b;
            if (band < 0)
            {
                action = "The late EQ has no free band: switch one off first.";
                repaint();
                return;
            }
            const OneUndoStep step (state);
            const double gain = -std::clamp (0.5 * r.intensityDb, 3.0, 12.0);
            const double q = std::clamp (r.freqHz / std::max (r.widthHz, 1.0), 2.0, 16.0);
            setParameter (specId (params::eqBandIndex (slot, band, F::Type)), (float) (int) reverb::EqBandType::Bell);
            setParameter (specId (params::eqBandIndex (slot, band, F::Freq)), (float) r.freqHz);
            setParameter (specId (params::eqBandIndex (slot, band, F::Gain)), (float) gain);
            setParameter (specId (params::eqBandIndex (slot, band, F::Q)), (float) q);
            setParameter (specId (params::eqBandIndex (slot, band, F::Stereo)), 0.0f);
            setParameter (specId (params::eqBandIndex (slot, band, F::On)), 1.0f);
            setParameter (specId (params::eqOnIndex (slot)), 1.0f);
            action = "Late EQ band " + juce::String (band + 1) + ": bell " + juce::String (gain, 1) + " dB at " + hz (r.freqHz) + ", Q "
                     + juce::String (q, 1) + ".";
            repaint();
        }

        void shortenDecay (int i)
        {
            if (i >= (int) result.resonances.size())
                return;
            const auto& r = result.resonances[(std::size_t) i];
            int band = -1;
            for (int b = 0; b < reverb::DecaySpec::kParametricBands && band < 0; ++b)
                if (! isOn ("decB" + juce::String (b + 1) + "On"))
                    band = b;
            if (band < 0)
            {
                action = "Both parametric decay bands are in use: switch one off first.";
                repaint();
                return;
            }
            const OneUndoStep step (state);
            const double scale = std::clamp (r.neighbourT60s / std::max (r.t60s, 1.0e-3), 0.1, 1.0);
            const double q = std::clamp (r.freqHz / std::max (2.0 * r.widthHz, 1.0), 1.0, 12.0);
            const juce::String base = "decB" + juce::String (band + 1);
            setParameter (base + "Freq", (float) r.freqHz);
            setParameter (base + "Q", (float) q);
            setParameter (base + "Scale", (float) scale);
            if (const auto* unit = state.getRawParameterValue ("decBandUnit"); unit != nullptr && unit->load() >= 0.5f)
            {
                // Decay Rate bands: the same shortening as a change of decay rate at that frequency.
                const double rate = 60.0 / std::max (r.neighbourT60s, 1.0e-3) - 60.0 / std::max (r.t60s, 1.0e-3);
                setParameter (base + "Rate", (float) std::clamp (rate, 0.0, 240.0));
            }
            setParameter (base + "On", 1.0f);
            action = "Decay band " + juce::String (band + 1) + ": decay x" + juce::String (scale, 2) + " at " + hz (r.freqHz) + ", Q "
                     + juce::String (q, 1) + ".";
            repaint();
        }

        juce::AudioProcessorValueTreeState& state;
        EqPanelHost host;
        std::function<void (const reverb::TailAnalysis&, bool)> onResult;
        juce::TextButton analyseButton { "ANALYSE TAIL" };
        juce::OwnedArray<juce::TextButton> liveButtons, cutButtons, decayButtons;
        reverb::TailAnalysis result;
        bool haveResult = false, stale = false;
        std::uint64_t seenSerial = 0;
        juce::String status, action;
        int rowHeight = 22;
    };

    //==============================================================================
    /** Modulation EQ: depth of the chorus and flanger modulation below a crossover. */
    class ModulationPage final : public RefreshablePage
    {
    public:
        explicit ModulationPage (juce::AudioProcessorValueTreeState& s)
            : crossover (s, "modXover", "Crossover", colours::chorus, parameterTooltip ("modXover", "Mod Crossover")),
              lowDepth (s, "modLowDepth", "Low Depth", colours::chorus, parameterTooltip ("modLowDepth", "Low Depth"))
        {
            addAndMakeVisible (crossover);
            addAndMakeVisible (lowDepth);
        }

        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds().reduced (10, 6);
            paintPageHeader (g, r.removeFromTop (20), colours::chorus, "MODULATION EQ",
                             "Chorus and flanger modulation depth by frequency.");
            auto text = r.withTrimmedLeft (260).reduced (0, 10);
            g.setColour (colours::textSecondary);
            g.setFont (font (11.5f));
            g.drawFittedText ("Below the crossover the chorus modulation depth is scaled by Low Depth (Linkwitz-Riley split, the "
                              "bands sum flat), and the flanger blends its classic full-band comb with a comb that leaves the "
                              "bass unflanged. 100 % keeps the chorus and flanger exactly as in v0.2; lower values keep the low end "
                              "steady in pitch and phase while the top keeps moving.",
                              text, juce::Justification::topLeft, 6);
        }

        void resized() override
        {
            auto r = getLocalBounds().reduced (10, 6);
            r.removeFromTop (28);
            auto k = r.removeFromLeft (250).withHeight (juce::jmin (130, r.getHeight()));
            crossover.setBounds (k.removeFromLeft (125));
            lowDepth.setBounds (k);
        }

    private:
        Knob crossover, lowDepth;
    };
} // namespace

EqPanel::EqPanel (juce::AudioProcessorValueTreeState& s, EqPanelHost host) : state (s)
{
    const char* names[] = { "INPUT", "EARLY", "LATE", "DELAY", "OUTPUT", "FEEDBACK", "DECAY", "GRAPHIC IN", "GRAPHIC OUT", "MODULATION", "TAIL" };
    static_assert (std::size (names) == (std::size_t) PageCount);
    for (int i = 0; i < PageCount; ++i)
    {
        auto* b = pageButtons.add (new juce::TextButton (names[i]));
        const auto colour = i <= Decay ? eqViewColour ((EqView) i)
                          : (i == Modulation ? colours::chorus : (i == Tail ? colours::warning : colours::input));
        b->setColour (juce::TextButton::buttonOnColourId, colour.withAlpha (0.35f));
        b->setClickingTogglesState (false);
        b->onClick = [this, i] {
            showPage (i);
            if (onPageChange)
                onPageChange (i);
        };
        addAndMakeVisible (b);
    }
    const char* notes[] = {
        "Before every effect node: shapes what enters the reverb, delays and modulation.",
        "On the early-reflection node output, after its level.",
        "On the late tail node output (static response: the decay EQ shapes the decay time).",
        "On the delay and ping-pong outputs (the feedback EQ is inside their loops).",
        "On the wet bus, after the graphic output EQ, before the ducking and the width control.",
        "Inside the delay and ping-pong feedback loops: each repeat passes once more. Feedback is limited so the loop stays stable.",
    };
    for (int slot = 0; slot < (int) params::EqSlot::Count; ++slot)
        pages.add (new ParametricPage (state, slot, notes[slot]));
    pages.add (new DecayPage (state));
    pages.add (new GraphicPage (state, 0));
    pages.add (new GraphicPage (state, 1));
    pages.add (new ModulationPage (state));
    tailPage = pages.add (new TailPage (state, std::move (host), [this] (const reverb::TailAnalysis& a, bool stale) {
        if (onAnalysis)
            onAnalysis (a, stale);
    }));
    for (auto* p : pages)
        addChildComponent (p);
    showPage (Output);
    startTimerHz (10);
}

EqPanel::~EqPanel() { stopTimer(); }

void EqPanel::showPage (int index)
{
    page = juce::jlimit (0, PageCount - 1, index);
    for (int i = 0; i < pages.size(); ++i)
    {
        pages[i]->setVisible (i == page);
        pageButtons[i]->setToggleState (i == page, juce::dontSendNotification);
    }
    timerCallback();
}

void EqPanel::timerCallback()
{
    if (auto* p = dynamic_cast<RefreshablePage*> (pages[page]))
        p->refresh();
    if (pages[page] != tailPage)
        if (auto* t = dynamic_cast<TailPage*> (tailPage))
            t->poll(); // results arrive whichever page is shown
}

void EqPanel::paint (juce::Graphics& g)
{
    drawPanel (g, getLocalBounds().toFloat());
    g.setColour (colours::eqCurve.withAlpha (0.8f));
    g.fillRect (getLocalBounds().toFloat().removeFromTop (2.0f).reduced (8.0f, 0.0f));
}

void EqPanel::resized()
{
    auto r = getLocalBounds().reduced (8, 6);
    auto buttons = r.removeFromTop (24);
    const int w = buttons.getWidth() / PageCount;
    for (int i = 0; i < pageButtons.size(); ++i)
        pageButtons[i]->setBounds (buttons.getX() + i * w, buttons.getY(), w - 4, buttons.getHeight());
    r.removeFromTop (2);
    for (auto* p : pages)
        p->setBounds (r);
}

} // namespace zygote::ui
