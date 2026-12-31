// "Take the space" and the assistant inside the plug-in: files, threads, undo steps, the taste that is kept.
#include "Plugin/PluginProcessor.h"
#include "Presets/PresetManager.h"

#include "DSP/Core/Random.h"
#include "DSP/Engine/ParameterMapping.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>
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

/** With a setting on trial in place of the controls. */
std::vector<float> heardIn (ZygoteReverbProcessor& p)
{
    std::array<float, zygote::reverb::plugin::kMaxParameters> v {};
    p.readOnTrial (v);
    return { v.begin(), v.begin() + (std::ptrdiff_t) params::specs().size() };
}

/** As a knob does it: a gesture. */
void turn (ZygoteReverbProcessor& p, int index, float value)
{
    auto* q = p.getValueTreeState().getParameter (juce::String (params::specs()[(std::size_t) index].id));
    q->beginChangeGesture();
    q->setValueNotifyingHost (q->convertTo0to1 (value));
    q->endChangeGesture();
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

TEST_CASE ("Take the space: what is in force follows undo, presets and the user's own turns", "[plugin][space]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    const TempFolder folder;
    ZygoteReverbProcessor p;
    auto& taker = p.getSpaceTaker();
    auto& history = p.getEditHistory();
    taker.start (recordingWithReverb (folder.dir, true), true);
    while (taker.isBusy())
        juce::Thread::sleep (10);
    REQUIRE (taker.getResult() != nullptr);
    REQUIRE (taker.getResult()->plan.valid);
    auto apply = [&] { // (as the page does it)
        const zygote::reverb::plugin::EditHistory::ScopedAction step (&history);
        for (const auto& [index, value] : taker.apply (valuesOf (p)))
            turn (p, index, value);
    };
    turn (p, params::onConv, 1.0f);
    turn (p, params::wetLowCut, 90.0f);
    const auto before = valuesOf (p);
    REQUIRE_FALSE (taker.isApplied (before));
    apply();
    const auto after = valuesOf (p);
    REQUIRE (taker.isApplied (after));
    REQUIRE (after[params::onConv] == 0.0f); // (a second room on top of the copy)
    REQUIRE (after[params::wetLowCut] == 20.0f);

    // Undo takes it back, redo in force again.
    REQUIRE (history.undo());
    REQUIRE (same (valuesOf (p), before));
    REQUIRE_FALSE (taker.isApplied (valuesOf (p)));
    REQUIRE (history.redo());
    REQUIRE (same (valuesOf (p), after));
    REQUIRE (taker.isApplied (valuesOf (p)));

    // A part switched off goes back to what it was; what is turned meanwhile is what it goes back to the next time.
    taker.choice.tone = false;
    apply();
    REQUIRE (std::abs (valuesOf (p)[params::wetLowCut] - 90.0f) < 0.5f);
    REQUIRE (history.undo()); // (and undo takes the switch back as well)
    REQUIRE (taker.choice.tone);
    REQUIRE (same (valuesOf (p), after));
    REQUIRE (history.redo());
    REQUIRE_FALSE (taker.choice.tone);
    turn (p, params::wetLowCut, 150.0f);
    taker.choice.tone = true;
    apply();
    REQUIRE (valuesOf (p)[params::wetLowCut] == 20.0f);
    taker.choice.tone = false;
    apply();
    REQUIRE (std::abs (valuesOf (p)[params::wetLowCut] - 150.0f) < 0.5f);

    // Everything off and one part on again: the switches still act.
    taker.choice = { false, false, false, false, false, false, false };
    apply();
    REQUIRE (taker.isApplied (valuesOf (p)));
    taker.choice.tail = true;
    apply();
    REQUIRE (std::abs (valuesOf (p)[params::decay] - after[params::decay]) < 0.01f);

    // Wet, moved by hand, keeps its distance when a switch moves it: the reverb is as loud after as before.
    for (std::size_t k = 0; k < before.size(); ++k)
        turn (p, (int) k, before[k]);
    turn (p, params::onDelay, 1.0f);
    turn (p, params::sendIndex ((int) zygote::reverb::Node::Delay, zygote::reverb::kWetOutput), 100.0f);
    turn (p, params::wet, -2.0f);
    taker.choice = {};
    taker.choice.echo = false; // (the user's delay stays, and stays louder than the reverb of the recording)
    apply();
    auto now = valuesOf (p);
    REQUIRE (std::abs (now[params::wet] + 2.0f) < 0.06f);
    REQUIRE (now[params::lateLevel] < -2.0f);
    turn (p, params::wet, -5.0f);
    const float loud = valuesOf (p)[params::wet] + valuesOf (p)[params::lateLevel];
    taker.choice.echo = true;
    apply();
    now = valuesOf (p);
    REQUIRE (now[params::onDelay] == 0.0f);
    REQUIRE (std::abs (now[params::wet] + now[params::lateLevel] - loud) < 0.12f);

    // Another setting altogether: they only choose.
    for (std::size_t k = 0; k < before.size(); ++k)
        turn (p, (int) k, params::specs()[k].def);
    REQUIRE_FALSE (taker.isApplied (valuesOf (p)));

    // On a send Dry stays down.
    turn (p, params::dry, -60.0f);
    taker.choice = {};
    apply();
    REQUIRE (valuesOf (p)[params::dry] == -60.0f);
}

TEST_CASE ("Take the space: a file that promises more than it holds is read as far as it goes", "[plugin][space]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    const TempFolder folder;
    const auto file = folder.dir.getChildFile ("long.flac");
    {
        const auto x = drums (45.0);
        juce::AudioBuffer<float> all (1, (int) x.size());
        all.copyFrom (0, 0, x.data(), (int) x.size());
        std::unique_ptr<juce::OutputStream> stream (file.createOutputStream());
        juce::FlacAudioFormat flac;
        auto writer = flac.createWriterFor (stream, juce::AudioFormatWriterOptions().withSampleRate (48000.0).withNumChannels (1).withBitsPerSample (16));
        REQUIRE (writer != nullptr);
        REQUIRE (writer->writeFromAudioSampleBuffer (all, 0, all.getNumSamples()));
    }
    juce::MemoryBlock data;
    REQUIRE (file.loadFileAsData (data));
    REQUIRE (file.replaceWithData (data.getData(), data.getSize() * 3 / 4));
    const auto taken = SpaceTaker::analyse (file, false);
    INFO (taken->problem.toStdString());
    REQUIRE ((taken->problem.isEmpty() || taken->problem.startsWith ("No space")));
    REQUIRE (taken->findings.valid);
}

TEST_CASE ("Take the space: a silent file is called silent", "[plugin][space]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    const TempFolder folder;
    const auto file = folder.dir.getChildFile ("nothing.wav");
    {
        juce::AudioBuffer<float> all (2, 48000 * 6);
        all.clear();
        std::unique_ptr<juce::OutputStream> stream (file.createOutputStream());
        juce::WavAudioFormat wav;
        auto writer = wav.createWriterFor (stream, juce::AudioFormatWriterOptions().withSampleRate (48000.0).withNumChannels (2).withBitsPerSample (16));
        REQUIRE (writer != nullptr);
        REQUIRE (writer->writeFromAudioSampleBuffer (all, 0, all.getNumSamples()));
    }
    REQUIRE (SpaceTaker::analyse (file, true)->problem.contains ("silent"));
}

TEST_CASE ("The assistant compares at equal loudness without moving a control, and keeps in one undo step", "[plugin][assistant]")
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
    s.setAudible (true); // (the page is in sight)

    s.listenTo (drums (9.0));
    settle (s);
    REQUIRE (s.getProblem().isEmpty());
    REQUIRE (s.getStage() == AssistantSession::Stage::Comparing);
    REQUIRE (s.getProfile().kind == "drums");
    REQUIRE (s.getQuestion() == 1);
    REQUIRE (s.getAxis() == -1); // first the model
    REQUIRE (s.getHeard() == AssistantSession::Slot::A);
    REQUIRE ((int) std::lround (heardIn (p)[params::algorithm]) == s.getProposal (AssistantSession::Slot::A).algorithm);
    REQUIRE (same (valuesOf (p), before));
    s.hear (AssistantSession::Slot::B);
    REQUIRE ((int) std::lround (heardIn (p)[params::algorithm]) == s.getProposal (AssistantSession::Slot::B).algorithm);
    // Output is free meanwhile: the comparison goes on at equal loudness from where it stands.
    const float levelled = heardIn (p)[params::outputGain];
    turn (p, params::outputGain, before[params::outputGain] - 5.0f);
    s.update();
    REQUIRE (std::abs (heardIn (p)[params::outputGain] - (levelled - 5.0f)) < 0.01f);
    turn (p, params::outputGain, before[params::outputGain]);
    s.update();
    REQUIRE (std::abs (heardIn (p)[params::outputGain] - levelled) < 0.01f);
    const int turns = history.getNumUndoSteps() - steps; // (the user's own)
    while (history.getNumUndoSteps() > steps)
        history.undo();
    REQUIRE (turns <= 2);
    s.hear (AssistantSession::Slot::Before);
    REQUIRE (heardIn (p) == before);
    REQUIRE (history.getNumUndoSteps() == steps); // listening leaves no steps

    for (const int answer : { 1, 4, 3 })
    {
        s.answer (answer);
        settle (s);
        REQUIRE (s.getStage() == AssistantSession::Stage::Comparing);
        REQUIRE_FALSE (same (heardIn (p), before));
    }
    REQUIRE (s.getQuestion() == 4);
    s.back();
    REQUIRE (heardIn (p) == before);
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

    // The taste is remembered for this kind of source, and can be forgotten: then the questions start over.
    REQUIRE (AssistantSession::tasteFile().existsAsFile());
    s.listenTo (drums (9.0));
    settle (s);
    REQUIRE (s.getSessionsKnown() == 1);
    s.answer (3);
    settle (s);
    REQUIRE (s.getQuestion() == 2);
    s.forgetTaste();
    REQUIRE_FALSE (AssistantSession::tasteFile().existsAsFile());
    settle (s);
    REQUIRE (s.getStage() == AssistantSession::Stage::Comparing);
    REQUIRE (s.getQuestion() == 1);
    REQUIRE (s.getSessionsKnown() == 0);
    s.back();
}

TEST_CASE ("Nothing outside learns of a comparison: sessions, renders, undo", "[plugin][assistant]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    const TempFolder folder;
    ZygoteReverbProcessor p, idle;
    for (auto* q : { &p, &idle })
    {
        q->setPlayConfigDetails (2, 2, 48000.0, 480);
        q->prepareToPlay (48000.0, 480);
        turn (*q, params::wet, -9.0f);
    }
    auto& s = p.getAssistant();
    auto& history = p.getEditHistory();
    const auto before = valuesOf (p);
    juce::MemoryBlock saved, during;
    p.getStateInformation (saved);
    s.setAudible (true);
    s.listenTo (drums (9.0));
    settle (s);
    REQUIRE (s.getStage() == AssistantSession::Stage::Comparing);
    REQUIRE_FALSE (same (heardIn (p), before));

    // A session saved in the middle holds the user's setting, and a render is made with it.
    p.getStateInformation (during);
    REQUIRE (during == saved);
    const auto x = drums (0.6);
    auto difference = [&] (bool render) {
        p.setNonRealtime (render);
        idle.setNonRealtime (render);
        for (auto* q : { &p, &idle })
            q->prepareToPlay (48000.0, 480);
        juce::AudioBuffer<float> a (2, 480), b (2, 480);
        juce::MidiBuffer midi;
        float most = 0.0f;
        for (std::size_t at = 0; at + 480 <= x.size(); at += 480)
        {
            for (int c = 0; c < 2; ++c)
            {
                a.copyFrom (c, 0, x.data() + at, 480);
                b.copyFrom (c, 0, x.data() + at, 480);
            }
            p.processBlock (a, midi);
            idle.processBlock (b, midi);
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < 480; ++i)
                    most = std::max (most, std::abs (a.getSample (c, i) - b.getSample (c, i)));
        }
        p.setNonRealtime (false);
        idle.setNonRealtime (false);
        return most;
    };
    REQUIRE (difference (true) == 0.0f);
    REQUIRE (difference (false) > 1.0e-3f); // (but it is heard)

    // Out of sight it is not heard either, and it waits.
    s.setAudible (false);
    REQUIRE (heardIn (p) == before);
    REQUIRE (difference (false) == 0.0f);
    s.setAudible (true);
    REQUIRE_FALSE (same (heardIn (p), before));

    // A control moved in the middle belongs to its user: heard at once, kept by KEEP, undone as it was moved.
    const int steps = history.getNumUndoSteps();
    turn (p, params::wet, -18.0f);
    s.update();
    REQUIRE (s.getStage() == AssistantSession::Stage::Comparing);
    REQUIRE (std::abs (heardIn (p)[params::wet] + 18.0f) < 0.01f);
    const auto wanted = s.getProposal (s.getHeard());
    REQUIRE (std::any_of (wanted.values.begin(), wanted.values.end(), [] (const auto& v) { return v.first == params::wet; }));
    s.keep();
    REQUIRE (std::abs (valuesOf (p)[params::wet] + 18.0f) < 0.01f);
    REQUIRE ((int) std::lround (valuesOf (p)[params::algorithm]) == wanted.algorithm);
    REQUIRE (history.getNumUndoSteps() == steps + 2);
    REQUIRE (history.undo());
    REQUIRE (std::abs (valuesOf (p)[params::wet] + 18.0f) < 0.01f);
    REQUIRE (history.undo());
    REQUIRE (same (valuesOf (p), before));
}

TEST_CASE ("A comparison ends when the setting under it is replaced", "[plugin][assistant]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    const TempFolder folder;
    ZygoteReverbProcessor p;
    p.setPlayConfigDetails (2, 2, 48000.0, 480);
    p.prepareToPlay (48000.0, 480);
    auto& s = p.getAssistant();
    auto& history = p.getEditHistory();
    s.setAudible (true);
    const int how = GENERATE (0, 1, 2);
    if (how == 0) // the other slot holds something else
    {
        history.copyToOtherSlot();
        for (const auto& [index, value] : { std::pair { (int) params::decay, 6.0f }, { (int) params::size, 90.0f }, { (int) params::wet, -20.0f }, { (int) params::preDelay, 80.0f }, { (int) params::highDecay, 1.0f } })
            turn (p, index, value);
    }
    juce::MemoryBlock other;
    {
        ZygoteReverbProcessor q;
        for (const auto& [index, value] : { std::pair { (int) params::decay, 9.0f }, { (int) params::size, 10.0f }, { (int) params::wet, -3.0f }, { (int) params::preDelay, 5.0f }, { (int) params::highDecay, 0.3f } })
            turn (q, index, value);
        q.getStateInformation (other);
    }
    s.listenTo (drums (9.0));
    s.update();
    if (how == 2) // while it still works out the first pair
        p.setStateInformation (other.getData(), (int) other.getSize());
    s.wait();
    s.update();
    if (how == 0)
        history.selectSlot (1);
    else if (how == 1)
        p.setStateInformation (other.getData(), (int) other.getSize());
    const auto now = valuesOf (p);
    s.update();
    REQUIRE (s.getStage() == AssistantSession::Stage::Idle);
    REQUIRE (s.getProblem().isNotEmpty());
    REQUIRE (heardIn (p) == now);
    REQUIRE (valuesOf (p) == now);
}

TEST_CASE ("Listening can be given up, and starts again when the sample rate changes", "[plugin][assistant]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    const TempFolder folder;
    ZygoteReverbProcessor p;
    p.setPlayConfigDetails (2, 2, 48000.0, 480);
    p.prepareToPlay (48000.0, 480);
    auto& s = p.getAssistant();
    s.setAudible (true);
    const auto before = valuesOf (p);
    const auto x = drums (4.0);
    juce::AudioBuffer<float> block (2, 480);
    juce::MidiBuffer midi;
    auto play = [&] (bool collect) {
        for (std::size_t at = 0; at + 480 <= x.size(); at += 480)
        {
            for (int c = 0; c < 2; ++c)
                block.copyFrom (c, 0, x.data() + at, 480);
            p.processBlock (block, midi);
            if (collect)
                s.update();
        }
    };
    s.listen();
    play (true);
    REQUIRE (s.getListened() > 0.35);
    play (false); // nobody collects: the window is closed
    s.update();
    REQUIRE (s.getStage() == AssistantSession::Stage::Listening);
    REQUIRE (s.getListened() < 0.1);
    play (true);
    p.setPlayConfigDetails (2, 2, 96000.0, 480);
    p.prepareToPlay (96000.0, 480);
    s.update();
    REQUIRE (s.getStage() == AssistantSession::Stage::Listening);
    REQUIRE (s.getListened() < 0.01);
    s.back();
    REQUIRE (s.getStage() == AssistantSession::Stage::Idle);
    s.listenTo (drums (9.0));
    s.update();
    REQUIRE (s.getStage() == AssistantSession::Stage::Working);
    s.back(); // (in the middle of the work)
    s.update();
    REQUIRE (s.getStage() == AssistantSession::Stage::Idle);
    REQUIRE (heardIn (p) == before);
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
