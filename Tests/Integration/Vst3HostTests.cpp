// Loads the BUILT "ZYGOTE REVERB.vst3" through JUCE's VST3 hosting code (Steinberg interfaces), as a
// host would: identity, latency, parameters, bypass, processing at several rates, state.
#include <juce_audio_processors/juce_audio_processors.h>

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#ifndef ZYGOTE_VST3_PATH
 #error "ZYGOTE_VST3_PATH must point to the built .vst3 bundle"
#endif

namespace
{
std::unique_ptr<juce::AudioPluginInstance> loadPlugin (double fs, int block)
{
    juce::VST3PluginFormat format;
    juce::OwnedArray<juce::PluginDescription> types;
    format.findAllTypesForFile (types, ZYGOTE_VST3_PATH);
    REQUIRE (types.size() == 1);
    juce::String error;
    auto instance = format.createInstanceFromDescription (*types[0], fs, block, error);
    INFO ("error: " << error);
    REQUIRE (instance != nullptr);
    return instance;
}
} // namespace

TEST_CASE ("The built VST3 is discovered with the right identity", "[vst3]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    juce::VST3PluginFormat format;
    juce::OwnedArray<juce::PluginDescription> types;
    format.findAllTypesForFile (types, ZYGOTE_VST3_PATH);
    REQUIRE (types.size() == 1);
    CHECK (types[0]->name == "ZYGOTE REVERB");
    CHECK (types[0]->manufacturerName == "ZygoteCode");
    CHECK (types[0]->category.containsIgnoreCase ("Reverb"));
    CHECK (types[0]->version == ZYGOTE_VERSION);
    CHECK_FALSE (types[0]->isInstrument);
}

TEST_CASE ("The built VST3 processes audio in a VST3 host", "[vst3]")
{
    const double fs = GENERATE (44100.0, 48000.0, 96000.0, 192000.0);
    juce::ScopedJuceInitialiser_GUI juce;
    auto plugin = loadPlugin (fs, 512);
    CHECK (plugin->getBusCount (true) == 2); // main input and sidechain
    plugin->enableAllBuses();                // sidechain on: 4 input channels, 2 outputs
    plugin->setRateAndBufferSizeDetails (fs, 512);
    plugin->prepareToPlay (fs, 512);
    const int channels = std::max (plugin->getTotalNumInputChannels(), plugin->getTotalNumOutputChannels());
    CHECK (plugin->getTotalNumInputChannels() == 4);

    CHECK (plugin->getLatencySamples() == 0);
    CHECK (plugin->getParameters().size() >= 140);
    CHECK (plugin->getBypassParameter() != nullptr);
    CHECK (plugin->getTailLengthSeconds() > 1.0);

    juce::AudioBuffer<float> buffer (channels, 512);
    juce::MidiBuffer midi;
    juce::Random rng (3);
    double energyAfter = 0.0;
    bool finite = true;
    const int blocks = (int) (1.5 * fs / 512.0);
    for (int b = 0; b < blocks; ++b)
    {
        buffer.clear(); // sidechain channels (2, 3) silent
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 512; ++i)
                buffer.setSample (c, i, b < 4 ? 0.3f * (rng.nextFloat() * 2.0f - 1.0f) : 0.0f);
        plugin->processBlock (buffer, midi);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 512; ++i)
            {
                const float v = buffer.getSample (c, i);
                finite = finite && std::isfinite (v);
                if (b > blocks / 2)
                    energyAfter += (double) v * v;
            }
    }
    CHECK (finite);
    CHECK (energyAfter > 1.0e-6); // the reverb tail is still ringing after the burst
    plugin->releaseResources();
}

TEST_CASE ("The built VST3 restores its state", "[vst3]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    auto a = loadPlugin (48000.0, 512);
    juce::AudioProcessorParameter* decay = nullptr;
    for (auto* p : a->getParameters())
        if (p->getName (64) == "Decay")
            decay = p;
    REQUIRE (decay != nullptr);
    decay->setValueNotifyingHost (0.8f);
    juce::MemoryBlock state;
    a->getStateInformation (state);

    auto b = loadPlugin (48000.0, 512);
    b->setStateInformation (state.getData(), (int) state.getSize());
    for (auto* p : b->getParameters())
        if (p->getName (64) == "Decay")
            CHECK (std::abs (p->getValue() - 0.8f) < 1.0e-3f);
}
