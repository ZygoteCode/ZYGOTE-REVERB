// Loads the BUILT "ZYGOTE REVERB.lv2" bundle through JUCE's LV2 hosting code (lilv), as a host would.
#include <juce_audio_processors/juce_audio_processors.h>

#include <catch2/catch_test_macros.hpp>

#include <cmath>

#ifndef ZYGOTE_LV2_FOLDER
 #error "ZYGOTE_LV2_FOLDER must hold the built .lv2 bundle"
#endif

TEST_CASE ("The built LV2 plug-in loads, processes audio and restores its state in an LV2 host", "[lv2]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    juce::LV2PluginFormat format;
    // (the folder also holds the linker's .lib and .exp files: lilv says that they are no bundles)
    const auto found = format.searchPathsForPlugins (juce::FileSearchPath (ZYGOTE_LV2_FOLDER), true, false);
    REQUIRE (found.size() == 1);
    juce::OwnedArray<juce::PluginDescription> types;
    format.findAllTypesForFile (types, found[0]);
    REQUIRE (types.size() == 1);
    CHECK (types[0]->name == "ZYGOTE REVERB");

    const double fs = 48000.0;
    auto create = [&] {
        juce::String error;
        auto instance = format.createInstanceFromDescription (*types[0], fs, 512, error);
        INFO ("error: " << error);
        REQUIRE (instance != nullptr);
        return instance;
    };
    auto plugin = create();
    plugin->setRateAndBufferSizeDetails (fs, 512);
    plugin->prepareToPlay (fs, 512);
    CHECK (plugin->getLatencySamples() == 0);
    CHECK (plugin->getParameters().size() >= 600);

    // Energy 0.9 .. 1.5 s after a burst of noise (what the host sees of the decay).
    bool finite = true;
    auto tail = [&] (juce::AudioPluginInstance& p) {
        p.releaseResources();
        p.setRateAndBufferSizeDetails (fs, 512);
        p.prepareToPlay (fs, 512);
        juce::AudioBuffer<float> buffer (std::max (p.getTotalNumInputChannels(), p.getTotalNumOutputChannels()), 512);
        juce::MidiBuffer midi;
        juce::Random rng (3);
        double energy = 0.0;
        for (int b = 0; b < 145; ++b)
        {
            buffer.clear();
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < 512; ++i)
                    buffer.setSample (c, i, b < 4 ? 0.3f * (rng.nextFloat() * 2.0f - 1.0f) : 0.0f);
            p.processBlock (buffer, midi);
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < 512; ++i)
                {
                    const float v = buffer.getSample (c, i);
                    finite = finite && std::isfinite (v);
                    if (b > 88)
                        energy += (double) v * v;
                }
        }
        return energy;
    };
    const double standard = tail (*plugin); // 2.5 s
    CHECK (finite);
    CHECK (standard > 1.0e-6);

    // A longer decay set by the host rings longer, and so does another instance with the same state.
    juce::AudioProcessorParameter* decay = nullptr;
    for (auto* q : plugin->getParameters())
        if (q->getName (64) == "Decay")
            decay = q;
    REQUIRE (decay != nullptr);
    decay->setValueNotifyingHost (0.8f);
    const double longer = tail (*plugin);
    CHECK (longer > 3.0 * standard);
    juce::MemoryBlock state;
    plugin->getStateInformation (state);
    auto other = create();
    other->setStateInformation (state.getData(), (int) state.getSize());
    const double restored = tail (*other);
    INFO ("standard " << standard << ", longer decay " << longer << ", restored " << restored);
    CHECK (std::abs (restored - longer) < 0.2 * longer);
}
