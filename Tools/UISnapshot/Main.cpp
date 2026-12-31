// zygote_reverb_ui_snapshot - renders the plugin editor off-screen to a PNG after processing a short
// test signal, so the interface can be reviewed without a host.
//
//   zygote_reverb_ui_snapshot <out.png> [display 0..3] [panel 0..12] [routing preset 0..9]
//                             [conv mode 0..1] [conv source 0..12] [id=value ...]
//
// Arguments of the form id=value (plain parameter values) are applied after the positional ones,
// e.g. eqOutOn=1 eqOutB3On=1 eqOutB3Gain=6. Positional arguments may be given as -1 to skip.
// eqPage=N (not a parameter) opens page N of the EQ panel (0..10, EqPanel::PageIndex); analyse=1
// runs the tail analysis of the setting first (EQ panel, TAIL page); uiScale=S sizes the editor
// (0.7 .. 2, relative to 1200 x 800); callOut=N opens a call-out: 1 preset search, 2 IR browser
// (CONVOLUTION panel); page=N opens a page in place of the module panels: 1 the assistant, comparing two
// settings for a synthetic drum loop, 2 the same with the setting it found, 3 TAKE THE SPACE, empty, or
// with what it finds on take=<file> (which must be the last argument).
//
// With an output file that ends in .md it writes docs/CONTROL_REFERENCE.md instead: every control of
// every panel with its range, default and the help text shown in the plug-in.

#include "Plugin/PluginEditor.h"
#include "Plugin/PluginProcessor.h"
#include "GUI/AssistantPanel.h"
#include "GUI/Panels.h"
#include "GUI/SpacePanel.h"

#include "DSP/Routing/InteractionMatrix.h"

#include <cmath>
#include <cstdio>
#include <iterator>
#include <type_traits>
#include <utility>
#include <vector>

namespace
{
    /** The first component of a kind (and, for buttons, with a text) under a component. */
    template <typename T>
    T* findChild (juce::Component& parent, const juce::String& text = {})
    {
        for (auto* child : parent.getChildren())
        {
            if (auto* found = dynamic_cast<T*> (child))
            {
                if constexpr (std::is_same_v<T, juce::TextButton>)
                {
                    if (found->getButtonText() == text)
                        return found;
                }
                else
                    return found;
            }
            if (auto* found = findChild<T> (*child, text))
                return found;
        }
        return nullptr;
    }

    /** docs/CONTROL_REFERENCE.md, from the parameters and the tooltips themselves. */
    juce::String controlReference (juce::AudioProcessorValueTreeState& state)
    {
        namespace params = zygote::reverb::params;
        struct Panel
        {
            const char* group;
            const char* title;
        };
        const Panel panels[] = { { "Reverb", "REVERB (with Algorithm, Density and FREEZE above)" },
                                 { "Shape", "SHAPE" }, { "Early", "EARLY" }, { "Delay", "DELAY" }, { "PingPong", "PING-PONG" }, { "Chorus", "CHORUS" },
                                 { "Flanger", "FLANGER" }, { "Diffusion", "DIFFUSER" }, { "Convolution", "CONVOLUTION" }, { "DecayEq", "EQ: DECAY page" },
                                 { "Smart", "SMART" }, { "Modulation", "MOD (and EQ: MODULATION page)" }, { "Output", "OUTPUT and the levels beside the display" },
                                 { "Routing", "ROUTING" } };
        juce::String out;
        out << "# ZYGOTE REVERB - Control reference\n\n"
               "Every control, with its range, its default and the help text shown in the plug-in. Written by "
               "`zygote_reverb_ui_snapshot docs/CONTROL_REFERENCE.md` from the plug-in itself. How to use them is in the "
               "[user manual](USER_MANUAL.md); the identifiers for hosts and preset files are in [PARAMETERS.md](PARAMETERS.md).\n\n"
               "On its own panel an effect's name is left out of the labels: *Delay Feedback* is *FEEDBACK* there.\n";
        const auto text = [] (const juce::RangedAudioParameter& p, float normalised) { return p.getText (normalised, 64).trim(); };
        const auto cell = [] (const juce::String& s) { return s.replace ("|", "\\|").replace ("\n", " "); };
        for (const auto& panel : panels)
        {
            out << "\n## " << panel.title << "\n\n| Control | Range | Default | What it does |\n|---|---|---|---|\n";
            for (const auto& s : params::specs())
            {
                const juce::String id (s.id);
                if (juce::String (s.group) != panel.group || id.startsWith ("snd_"))
                    continue;
                const auto* p = state.getParameter (id);
                if (p == nullptr)
                    continue;
                juce::String range, standard = text (*p, p->getDefaultValue());
                if (id.startsWith ("mod") && id.endsWith ("Dst"))
                {
                    range = "any continuous control";
                    standard = "none";
                }
                else if (const auto* choice = dynamic_cast<const juce::AudioParameterChoice*> (p))
                    range = choice->choices.contains ("1/8D") ? juce::String ("note values, 1/64 to 2/1") : choice->choices.joinIntoString (", ");
                else if (dynamic_cast<const juce::AudioParameterBool*> (p) != nullptr)
                {
                    range = "off, on";
                    standard = p->getDefaultValue() >= 0.5f ? "on" : "off";
                }
                else
                    range = text (*p, 0.0f) + " to " + text (*p, 1.0f);
                const juce::String name (s.name);
                auto help = zygote::ui::parameterTooltip (id, name);
                if (help == name)
                    help = {};
                out << "| **" << cell (name) << "** | " << cell (range) << " | " << cell (standard) << " | " << cell (help) << " |\n";
            }
        }
        out << "\n**Sends.** 72 controls *Send ... > ...*, 0 to 100 %: from the input or any effect to any other effect or to the output.\n"
               "\n## EQ: parametric pages\n\nINPUT, EARLY, LATE, DELAY (delay and ping-pong) and OUTPUT have eight bands each, FEEDBACK three. Every page has an "
               "**EQ ON** switch, every band:\n\n| Control | Range | Default |\n|---|---|---|\n";
        for (const char* field : { "On", "Type", "Freq", "Gain", "Q", "Stereo" })
            if (const auto* p = state.getParameter (juce::String ("eqInB1") + field))
            {
                juce::String range = text (*p, 0.0f) + " to " + text (*p, 1.0f), standard = text (*p, p->getDefaultValue());
                if (const auto* choice = dynamic_cast<const juce::AudioParameterChoice*> (p))
                    range = choice->choices.joinIntoString (", ");
                else if (dynamic_cast<const juce::AudioParameterBool*> (p) != nullptr)
                {
                    range = "off, on";
                    standard = "off";
                }
                out << "| **" << p->getName (64).fromLastOccurrenceOf (" ", false, false) << "** | " << range << " | " << standard << " |\n";
            }
        out << "\nThe default frequency differs from band to band.\n\n## EQ: GRAPHIC IN and GRAPHIC OUT\n\n**Bands** off, 10, 15 or 31; **Range** +-6, +-12 or +-18 dB; "
               "**Stereo** as above; one slider per band, from minus to plus the range. **FLAT** sets them all to 0 dB.\n";
        return out;
    }

    std::vector<float> drumLoop (double fs)
    {
        std::vector<float> out ((std::size_t) (8.0 * fs));
        juce::Random rng (3);
        for (std::size_t i = 0; i < out.size(); ++i)
        {
            const double t = std::fmod ((double) i / fs, 0.25);
            const bool snare = (int) ((double) i / fs / 0.25) % 2 == 1;
            const double env = std::exp (-t * (snare ? 28.0 : 18.0));
            out[i] = (float) (env * (snare ? 0.35 * (rng.nextFloat() * 2.0f - 1.0f) : 0.6 * std::sin (2.0 * juce::MathConstants<double>::pi * 62.0 * t)));
        }
        return out;
    }
} // namespace

int main (int argc, char** argv)
{
    if (argc < 2)
    {
        std::printf ("usage: zygote_reverb_ui_snapshot <out.png> [display] [panel] [routing preset]\n");
        return 2;
    }
    const juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]));
    std::vector<int> positional;
    std::vector<std::pair<juce::String, float>> overrides;
    juce::String take;
    for (int i = 2; i < argc; ++i)
    {
        const juce::String a (argv[i]);
        if (a.startsWith ("take="))
            take = a.fromFirstOccurrenceOf ("=", false, false);
        else if (a.containsChar ('='))
            overrides.emplace_back (a.upToFirstOccurrenceOf ("=", false, false), a.fromFirstOccurrenceOf ("=", false, false).getFloatValue());
        else
            positional.push_back (a.getIntValue());
    }
    auto arg = [&positional] (std::size_t k, int fallback) { return k < positional.size() ? positional[k] : fallback; };
    const int display = std::max (0, arg (0, 0));
    const int panel = std::max (0, arg (1, 0));
    const int routingPreset = arg (2, -1);
    const int convMode = arg (3, -1);
    const int convSource = arg (4, -1);

    juce::ScopedJuceInitialiser_GUI juceInit;
    zygote::reverb::plugin::ZygoteReverbProcessor processor;
    auto& state = processor.getValueTreeState();
    auto set = [&state] (const juce::String& id, float plain) {
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (plain));
    };
    if (out.hasFileExtension ("md"))
    {
        if (! out.replaceWithText (controlReference (state), false, false, "\n"))
            return 1;
        std::printf ("wrote %s\n", out.getFullPathName().toRawUTF8());
        return 0;
    }
    if (routingPreset >= 0)
    {
        const auto m = zygote::reverb::makeRoutingPreset ((zygote::reverb::RoutingPreset) routingPreset);
        const auto& table = zygote::reverb::params::specs();
        for (int s = 0; s <= zygote::reverb::kNumNodes; ++s)
            for (int d = 0; d <= zygote::reverb::kNumNodes; ++d)
                if (const int idx = zygote::reverb::params::sendIndex (s, d); idx >= 0)
                    set (juce::String (table[(std::size_t) idx].id), (float) (100.0 * m.send (s, d)));
        const char* switches[] = { "onEarly", "onLate", "onDelay", "onPingPong", "onChorus", "onFlanger", "onDiffusion", "onConv" };
        static_assert (std::size (switches) == (std::size_t) zygote::reverb::kNumNodes);
        for (int n = 0; n < zygote::reverb::kNumNodes; ++n)
            set (switches[n], m.enabled[(std::size_t) n] ? 1.0f : 0.0f);
    }
    if (convMode >= 0)
        set ("convMode", (float) convMode);
    if (convSource >= 0)
        set ("convSource", (float) convSource);
    int eqPage = -1;
    bool analyse = false;
    int callOut = 0, page = 0;
    for (const auto& [id, value] : overrides)
    {
        if (id == "eqPage")
        {
            eqPage = (int) value;
            continue;
        }
        if (id == "analyse")
        {
            analyse = value > 0.5f;
            continue;
        }
        if (id == "uiScale") // v0.5: editor size relative to 1200 x 800
        {
            processor.setUiScale (value);
            continue;
        }
        if (id == "callOut")
        {
            callOut = (int) value;
            continue;
        }
        if (id == "page")
        {
            page = (int) value;
            continue;
        }
        if (state.getParameter (id) == nullptr)
        {
            std::printf ("unknown parameter: %s\n", id.toRawUTF8());
            return 2;
        }
        set (id, value);
    }

    const double fs = 48000.0;
    const int block = 480;
    processor.setPlayConfigDetails (2, 2, fs, block);
    processor.prepareToPlay (fs, block);
    processor.getConvolutionManager().waitUntilIdle (30000); // IR built before the first block

    std::unique_ptr<juce::AudioProcessorEditor> base (processor.createEditorAndMakeActive());
    auto* editor = dynamic_cast<zygote::reverb::plugin::ZygoteReverbEditor*> (base.get());
    if (editor == nullptr)
        return 1;
    editor->showView (display, panel);
    if (eqPage >= 0)
        editor->showEqPage (eqPage);

    // ~3 s: short struck chords so meters and the wet bus show activity.
    juce::AudioBuffer<float> buffer (2, block);
    juce::MidiBuffer midi;
    juce::Random rng (7);
    for (int b = 0; b < 300; ++b)
    {
        for (int i = 0; i < block; ++i)
        {
            const double t = (b * block + i) / fs;
            const double env = std::exp (-std::fmod (t, 0.75) * 9.0);
            double v = 0.18 * (rng.nextFloat() * 2.0f - 1.0f);
            for (const double hz : { 146.8, 220.0, 277.2, 329.6, 440.0, 659.3 }) // (a chord: the correlation of a single tone is chance)
                v += 0.09 * std::sin (2.0 * juce::MathConstants<double>::pi * hz * t);
            v *= env;
            buffer.setSample (0, i, (float) v);
            buffer.setSample (1, i, (float) (0.8 * v));
        }
        processor.processBlock (buffer, midi);
        if (b % 3 == 0)
            editor->refreshNow();
    }
    if (analyse)
    {
        std::array<float, zygote::reverb::plugin::kMaxParameters> values {};
        processor.readParameters (values);
        auto& analyzer = processor.getTailAnalyzer();
        analyzer.request (values, processor.getLastTempo(), fs);
        while (analyzer.isBusy())
            juce::Thread::sleep (20);
        const auto result = analyzer.getResult();
        std::printf ("tail analysis: %d frames, %d resonances\n", result.frames, (int) result.resonances.size());
        for (const auto& r : result.resonances)
            std::printf ("  %.1f Hz  +%.1f dB  T60 %.2f s (region %.2f s)  persistence %.2f  confidence %.2f\n", r.freqHz, r.intensityDb,
                         r.t60s, r.neighbourT60s, r.persistence, r.confidence);
    }
    editor->refreshNow();
    if (callOut > 0)
    {
        const char* const buttons[] = { "FIND", "BROWSE" };
        auto* button = findChild<juce::TextButton> (*editor, buttons[juce::jlimit (1, 2, callOut) - 1]);
        if (button == nullptr || ! button->onClick)
            return 1;
        button->onClick();
    }
    using Page = zygote::reverb::plugin::ZygoteReverbEditor::Page;
    if (page == 1 || page == 2)
    {
        auto& session = processor.getAssistant();
        editor->showPage (Page::Assistant);
        session.listenTo (drumLoop (fs));
        auto finished = [&session] {
            session.update();
            session.wait();
            session.update();
        };
        finished();
        for (const int answer : { 1, 3, 4, 1 })
        {
            if (page == 1 && session.getQuestion() >= 3)
                break;
            session.answer (answer);
            finished();
        }
        if (page == 2)
        {
            session.finish();
            finished();
        }
        if (auto* panelShown = findChild<zygote::ui::AssistantPanel> (*editor))
            panelShown->refresh();
        std::printf ("assistant: %s, %lld settings weighed, question %d\n", session.getProfile().kind.c_str(), session.getSettingsWeighed(), session.getQuestion());
    }
    else if (page == 3)
    {
        editor->showPage (Page::Space);
        auto* spacePanel = findChild<zygote::ui::SpacePanel> (*editor);
        if (spacePanel == nullptr)
            return 1;
        if (take.isNotEmpty())
        {
            spacePanel->loadFile (juce::File::getCurrentWorkingDirectory().getChildFile (take));
            while (processor.getSpaceTaker().isBusy())
                juce::Thread::sleep (50);
        }
        spacePanel->refresh();
    }

    editor->refreshNow();
    const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
    out.deleteFile();
    juce::FileOutputStream stream (out);
    juce::PNGImageFormat png;
    if (! stream.openedOk() || ! png.writeImageToStream (image, stream))
        return 1;
    std::printf ("wrote %s (%dx%d)\n", out.getFullPathName().toRawUTF8(), image.getWidth(), image.getHeight());
    base.reset();
    return 0;
}
