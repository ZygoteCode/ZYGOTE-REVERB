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
// (CONVOLUTION panel), 3 assistant with what it says about a synthetic drum loop.

#include "Plugin/PluginEditor.h"
#include "Plugin/PluginProcessor.h"
#include "GUI/AssistantPanel.h"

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
    for (int i = 2; i < argc; ++i)
    {
        const juce::String a (argv[i]);
        if (a.containsChar ('='))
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
    int callOut = 0;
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

    // ~3 s: short percussive and tonal bursts so meters and the wet bus show activity.
    juce::AudioBuffer<float> buffer (2, block);
    juce::MidiBuffer midi;
    juce::Random rng (7);
    for (int b = 0; b < 300; ++b)
    {
        for (int i = 0; i < block; ++i)
        {
            const double t = (b * block + i) / fs;
            const double env = std::exp (-std::fmod (t, 0.75) * 9.0);
            const double v = env * (0.35 * std::sin (2.0 * juce::MathConstants<double>::pi * 220.0 * t)
                                    + 0.15 * (rng.nextFloat() * 2.0f - 1.0f));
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
        const char* const buttons[] = { "FIND", "BROWSE", "ASSIST" };
        auto* button = findChild<juce::TextButton> (*editor, buttons[juce::jlimit (1, 3, callOut) - 1]);
        if (button == nullptr || ! button->onClick)
            return 1;
        button->onClick();
        if (auto* assistant = findChild<zygote::ui::AssistantPanel> (*editor))
            assistant->analyse (drumLoop (fs));
    }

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
