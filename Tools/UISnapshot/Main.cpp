// zygote_reverb_ui_snapshot - renders the plugin editor off-screen to a PNG after processing a short
// test signal, so the interface can be reviewed without a host.
//
//   zygote_reverb_ui_snapshot <out.png> [display 0..2] [panel 0..9] [routing preset 0..9]
//                             [conv mode 0..1] [conv source 0..12]

#include "Plugin/PluginEditor.h"
#include "Plugin/PluginProcessor.h"

#include "DSP/Routing/InteractionMatrix.h"

#include <cmath>
#include <cstdio>
#include <iterator>

int main (int argc, char** argv)
{
    if (argc < 2)
    {
        std::printf ("usage: zygote_reverb_ui_snapshot <out.png> [display] [panel] [routing preset]\n");
        return 2;
    }
    const juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]));
    const int display = argc >= 3 ? std::atoi (argv[2]) : 0;
    const int panel = argc >= 4 ? std::atoi (argv[3]) : 0;
    const int routingPreset = argc >= 5 ? std::atoi (argv[4]) : -1;
    const int convMode = argc >= 6 ? std::atoi (argv[5]) : -1;
    const int convSource = argc >= 7 ? std::atoi (argv[6]) : -1;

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
