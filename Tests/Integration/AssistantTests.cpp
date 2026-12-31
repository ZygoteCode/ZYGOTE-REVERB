// "Take the space" and the assistant inside the plug-in: files, threads, undo steps, the taste that is kept.
#include "Plugin/PluginProcessor.h"
#include "Presets/PresetManager.h"

#include "DSP/Core/Random.h"
#include "DSP/Engine/ParameterMapping.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <vector>

using zygote::reverb::Taste;
using zygote::reverb::plugin::AssistantSession;
using zygote::reverb::plugin::SpaceTaker;
using zygote::reverb::plugin::ZygoteReverbProcessor;
namespace params = zygote::reverb::params;

namespace
{
struct TempFolder
{
    juce::File dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("zygote_reverb_test_assistant").getNonexistentSibling();
    TempFolder()
    {
        dir.createDirectory();
        zygote::presets::PresetManager::setRootDirectoryOverride (dir);
    }
    ~TempFolder()
    {
        zygote::presets::PresetManager::setRootDirectoryOverride ({});
        dir.deleteRecursively();
    }
};

std::vector<float> valuesOf (ZygoteReverbProcessor& p)
{
    std::vector<float> v;
    for (const auto& s : params::specs())
        v.push_back (p.getValueTreeState().getRawParameterValue (juce::String (s.id))->load());
    return v;
}

bool same (const std::vector<float>& a, const std::vector<float>& b)
{
    for (std::size_t i = 0; i < a.size(); ++i)
        if (std::abs (a[i] - b[i]) > 1.0e-3f * std::max (1.0f, std::abs (b[i])))
            return false;
    return a.size() == b.size();
}

std::vector<float> drums (double seconds)
{
    zygote::reverb::Random rng (5u);
    std::vector<float> x ((std::size_t) (seconds * 48000.0));
    for (std::size_t i = 0; i < x.size(); ++i)
    {
        const double at = (double) i / 48000.0, t = std::fmod (at, 0.25);
        const bool snare = (int) (at / 0.25) % 2 == 1;
        x[i] = (float) (std::exp (-t * (snare ? 28.0 : 18.0)) * (snare ? 0.3 * rng.nextBipolar() : 0.5 * std::sin (389.6 * t)));
    }
    return x;
}

/** Waits for the thread and fetches what it has done. */
void settle (AssistantSession& s)
{
    s.update();
    s.wait();
    s.update();
}

/** A drum loop through the plug-in's own reverb, as a file. */
juce::File recordingWithReverb (const juce::File& folder, bool reverb)
{
    auto p = std::make_unique<ZygoteReverbProcessor>();
    auto set = [&p] (const char* id, float v) {
        auto* q = p->getValueTreeState().getParameter (id);
        q->setValueNotifyingHost (q->convertTo0to1 (v));
    };
    set ("decay", 1.4f);
    set ("preDelay", 30.0f);
    set ("wet", reverb ? -9.0f : -60.0f);
    p->setPlayConfigDetails (2, 2, 48000.0, 480);
    p->prepareToPlay (48000.0, 480);
    const auto x = drums (8.0);
    juce::AudioBuffer<float> all (2, (int) x.size()), block (2, 480);
    juce::MidiBuffer midi;
    for (int at = 0; at + 480 <= all.getNumSamples(); at += 480)
    {
        for (int c = 0; c < 2; ++c)
            block.copyFrom (c, 0, x.data() + at, 480);
        p->processBlock (block, midi);
        for (int c = 0; c < 2; ++c)
            all.copyFrom (c, at, block, c, 0, 480);
    }
    const auto file = folder.getChildFile (reverb ? "wet.wav" : "dry.wav");
    std::unique_ptr<juce::OutputStream> stream (file.createOutputStream());
    juce::WavAudioFormat wav;
    auto writer = wav.createWriterFor (stream, juce::AudioFormatWriterOptions().withSampleRate (48000.0).withNumChannels (2).withBitsPerSample (24));
    REQUIRE (writer != nullptr);
    REQUIRE (writer->writeFromAudioSampleBuffer (all, 0, all.getNumSamples()));
    return file;
}
} // namespace

TEST_CASE ("Take the space: from a file to the settings", "[plugin][space]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    const TempFolder folder;
    const auto wet = SpaceTaker::analyse (recordingWithReverb (folder.dir, true), true);
    REQUIRE (wet != nullptr);
    INFO (wet->problem.toStdString());
    REQUIRE (wet->problem.isEmpty());
    REQUIRE (wet->plan.valid);
    REQUIRE (wet->findings.reverberant);
    INFO ("decay " << wet->findings.room.t60[4] << " s, match " << wet->plan.match);
    REQUIRE (std::abs (wet->findings.room.t60[4] / 1.4 - 1.0) < 0.25);
    REQUIRE (wet->plan.match > 0.8);
    REQUIRE (wet->overview.size() > 100);

    const auto dry = SpaceTaker::analyse (recordingWithReverb (folder.dir, false), true);
    REQUIRE_FALSE (dry->plan.valid);
    REQUIRE (dry->problem.isNotEmpty());

    REQUIRE (SpaceTaker::analyse (folder.dir.getChildFile ("nothing.wav"), true)->problem.isNotEmpty());
    const auto text = folder.dir.getChildFile ("text.wav");
    text.replaceWithText ("this is no recording");
    REQUIRE (SpaceTaker::analyse (text, true)->problem.isNotEmpty());
}

TEST_CASE ("Take the space: a file given up does not hold anyone, and the last one counts", "[plugin][space]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    const TempFolder folder;
    const auto file = recordingWithReverb (folder.dir, true);
    SpaceTaker taker;
    REQUIRE_FALSE (taker.isBusy());
    REQUIRE (taker.getResult() == nullptr);
    taker.start (file, true);
    REQUIRE (taker.isBusy());
    const auto before = juce::Time::getMillisecondCounter();
    taker.start (folder.dir.getChildFile ("nothing.wav"), true); // while the first one runs
    REQUIRE (juce::Time::getMillisecondCounter() - before < 100u);
    for (int i = 0; i < 400 && taker.isBusy(); ++i)
        juce::Thread::sleep (10);
    REQUIRE (taker.getResult() != nullptr);
    REQUIRE (taker.getResult()->name == "nothing.wav");
    taker.start (file, false);
    taker.cancel();
    REQUIRE_FALSE (taker.isBusy());
    REQUIRE (taker.getResult()->name == "nothing.wav");
} // (its threads are joined here)

TEST_CASE ("Take the space: the switches undo what they no longer want and leave the user's own turns alone", "[plugin][space]")
{
    using Values = SpaceTaker::Values;
    const std::vector<float> before { 1.0f, 2.0f, 3.0f, 4.0f };
    std::vector<float> now = before;
    const Values first { { 0, 10.0f }, { 1, 20.0f }, { 2, 30.0f } }, second { { 0, 10.0f }, { 3, 40.0f } };
    REQUIRE (SpaceTaker::changes ({}, first, before, now) == first);
    now = { 10.0f, 20.0f, 30.0f, 4.0f };
    REQUIRE (SpaceTaker::changes (first, second, before, now) == Values { { 3, 40.0f }, { 1, 2.0f }, { 2, 3.0f } });
    now = { 11.0f, 20.0f, 35.0f, 4.0f }; // the user has turned 0 and 2 since
    REQUIRE (SpaceTaker::changes (first, second, before, now) == Values { { 3, 40.0f }, { 1, 2.0f } });
    now = before; // the user has undone it all
    REQUIRE (SpaceTaker::changes (first, first, before, now) == first);
}

TEST_CASE ("The assistant compares at equal loudness, keeps in one undo step and leaves no trace when sent back", "[plugin][assistant]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    const TempFolder folder;
    ZygoteReverbProcessor p;
    p.setPlayConfigDetails (2, 2, 48000.0, 480);
    p.prepareToPlay (48000.0, 480);
    auto& s = p.getAssistant();
    auto& history = p.getEditHistory();
    const auto before = valuesOf (p);
    const int steps = history.getNumUndoSteps();

    s.listenTo (drums (9.0));
    settle (s);
    REQUIRE (s.getProblem().isEmpty());
    REQUIRE (s.getStage() == AssistantSession::Stage::Comparing);
    REQUIRE (s.getProfile().kind == "drums");
    REQUIRE (s.getQuestion() == 1);
    REQUIRE (s.getAxis() == -1); // first the model
    REQUIRE (s.getHeard() == AssistantSession::Slot::A);
    const auto a = valuesOf (p);
    REQUIRE ((int) std::lround (a[params::algorithm]) == s.getProposal (AssistantSession::Slot::A).algorithm);
    s.hear (AssistantSession::Slot::B);
    REQUIRE ((int) std::lround (valuesOf (p)[params::algorithm]) == s.getProposal (AssistantSession::Slot::B).algorithm);
    s.hear (AssistantSession::Slot::Before);
    REQUIRE (same (valuesOf (p), before));
    REQUIRE (history.getNumUndoSteps() == steps); // listening leaves no steps

    for (const int answer : { 1, 4, 3 })
    {
        s.answer (answer);
        settle (s);
        REQUIRE (s.getStage() == AssistantSession::Stage::Comparing);
    }
    REQUIRE (s.getQuestion() == 4);
    s.back();
    REQUIRE (same (valuesOf (p), before));
    REQUIRE (history.getNumUndoSteps() == steps);
    REQUIRE_FALSE (AssistantSession::tasteFile().existsAsFile());

    // Once more, to the end.
    s.listenTo (drums (9.0));
    settle (s);
    for (const int answer : { 1, 4, 4 })
    {
        s.answer (answer);
        settle (s);
    }
    s.finish();
    settle (s);
    REQUIRE (s.getStage() == AssistantSession::Stage::Found);
    const auto wanted = s.getProposal (AssistantSession::Slot::A);
    REQUIRE (wanted.valid);
    s.keep();
    REQUIRE (s.getStage() == AssistantSession::Stage::Idle);
    const auto kept = valuesOf (p);
    for (const auto& [index, value] : wanted.values)
        REQUIRE (std::abs (kept[(std::size_t) index] - value) < 0.02f * std::max (1.0f, std::abs (value)));
    REQUIRE (kept[params::outputGain] == before[params::outputGain]); // (the loudness was levelled for the comparison only)
    REQUIRE (history.getNumUndoSteps() == steps + 1);
    REQUIRE (history.undo());
    REQUIRE (same (valuesOf (p), before));

    // The taste is remembered for this kind of source, and can be forgotten.
    REQUIRE (AssistantSession::tasteFile().existsAsFile());
    s.listenTo (drums (9.0));
    settle (s);
    REQUIRE (s.getSessionsKnown() == 1);
    s.forgetTaste();
    REQUIRE_FALSE (AssistantSession::tasteFile().existsAsFile());
    s.back();
}

TEST_CASE ("The assistant hears the input of the plug-in and says when there is none", "[plugin][assistant]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    const TempFolder folder;
    ZygoteReverbProcessor p;
    p.setPlayConfigDetails (2, 2, 48000.0, 480);
    p.prepareToPlay (48000.0, 480);
    auto& s = p.getAssistant();
    auto play = [&] (const std::vector<float>& x) {
        s.listen();
        juce::AudioBuffer<float> block (2, 480);
        juce::MidiBuffer midi;
        for (std::size_t at = 0; at + 480 <= x.size() && s.getStage() == AssistantSession::Stage::Listening; at += 480)
        {
            for (int c = 0; c < 2; ++c)
                block.copyFrom (c, 0, x.data() + at, 480);
            p.processBlock (block, midi);
            s.update();
        }
        s.wait();
        s.update();
    };
    play (std::vector<float> (48000 * 11, 0.0f));
    INFO ("heard " << 100.0 * s.getListened() << " % of what it needs");
    REQUIRE (s.getStage() == AssistantSession::Stage::Idle);
    REQUIRE (s.getProblem().isNotEmpty());
    play (drums (11.0));
    REQUIRE (s.getProblem().isEmpty());
    REQUIRE (s.getStage() == AssistantSession::Stage::Comparing);
} // (closed in the middle of a comparison)
