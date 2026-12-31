#include "Plugin/AssistantSession.h"

#include "DSP/Engine/ParameterMapping.h"
#include "Presets/PresetManager.h"

#include <algorithm>
#include <cmath>

namespace zygote::reverb::plugin
{
namespace
{
    constexpr const char* kAxisIds[] = { "much", "longer", "near", "bright" };
    constexpr double kEnough = 0.93; // settled: another question would not change what is heard
    constexpr int kAtOnce = 4;       // controls that move between two looks: no hand does that
} // namespace

AssistantSession::AssistantSession (juce::AudioProcessorValueTreeState& s, const SpectrumTap& t, EditHistory& h, Audition& trial, std::function<double()> fs, std::function<double()> bpm)
    : state (s), tap (t), history (h), audition (trial), sampleRate (std::move (fs)), tempo (std::move (bpm)), reader (s)
{
}

AssistantSession::~AssistantSession()
{
    audition.stop();
    stopping = true;
    wait();
}

void AssistantSession::wait()
{
    if (worker.joinable())
        worker.join();
}

juce::File AssistantSession::tasteFile()
{
    return presets::PresetManager::getRootDirectory().getChildFile ("Taste.json");
}

double AssistantSession::getListened() const noexcept
{
    return stage == Stage::Listening ? std::clamp ((double) recording.size() / (kListenSeconds * recordingRate), 0.0, 1.0) : 0.0;
}

std::vector<float> AssistantSession::valuesNow() const
{
    std::array<float, kMaxParameters> all {};
    reader.read (all);
    return { all.begin(), all.begin() + reader.size() };
}

bool AssistantSession::settingReplaced()
{
    if (a.values.empty())
        return false; // (nothing to compare yet: the first look after it counts from the start of the work)
    auto now = valuesNow();
    int moved = 0;
    for (const auto& [index, value] : a.values)
        moved += now[(std::size_t) index] != valuesSeen[(std::size_t) index] ? 1 : 0;
    valuesSeen = std::move (now);
    return moved >= kAtOnce;
}

void AssistantSession::setAudible (bool inSight)
{
    if (audible == inSight)
        return;
    audible = inSight;
    if (! audible)
        audition.stop();
    else
        hear (heard);
}

// --------------------------------------------------------------------------------------------- listening

void AssistantSession::listen()
{
    back();
    recording.clear();
    readPosition = -1;
    tap.appendSince (SpectrumTap::Input, readPosition, recording); // (sets the start)
    recording.clear();
    recordingRate = sampleRate ? sampleRate() : 48000.0;
    problem = {};
    stage = Stage::Listening;
    ++serial;
}

void AssistantSession::listenTo (std::vector<float> mono)
{
    listen();
    readPosition = -1; // (nothing more from the input)
    recording = std::move (mono);
    recording.resize (std::max (recording.size(), (std::size_t) std::ceil (kListenSeconds * recordingRate)), 0.0f);
}

void AssistantSession::update()
{
    if (stage == Stage::Listening)
    {
        if (readPosition >= 0)
        {
            if (sampleRate && sampleRate() != recordingRate)
                return listen(); // (what was heard so far runs at another speed)
            if ((double) tap.appendSince (SpectrumTap::Input, readPosition, recording) > recordingRate)
                recording.clear(); // (nobody collected it for a while, the window was closed: from here on)
        }
        if ((double) recording.size() < kListenSeconds * recordingRate)
            return;
        valuesBefore = valuesSeen = valuesNow();
        stage = Stage::Working;
        ++serial;
        begin ([this, mono = recording, fs = recordingRate, bpm = tempo ? tempo() : 120.0, now = valuesBefore] { return advisor.listen (mono, fs, bpm, now, &stopping); });
        return;
    }
    if (ready.exchange (false))
        fetch (work);
    if (stage != Stage::Idle && settingReplaced())
    {
        back();
        problem = "The setting has been replaced in the meantime. Press LISTEN to start again.";
    }
    else if (heard != Slot::Before && ! valuesSeen.empty() && valuesSeen[params::outputGain] != outputHeard)
        hear (heard); // (the user has moved Output: still at the same loudness)
}

void AssistantSession::begin (std::function<bool()> hearFirst)
{
    question = 0;
    start ([this, hearFirst = std::move (hearFirst), now = valuesBefore] (Work& w) {
        w.heard = hearFirst();
        w.profile = advisor.profile();
        if (! w.heard)
            return;
        // First the kind of space, both at the taste nobody has yet: what earlier sessions taught depends on the kind of source.
        w.characters = advisor.characters();
        w.a = advisor.propose ({}, w.characters[0], &stopping);
        w.b = advisor.propose ({}, w.characters[1], &stopping);
        w.before = advisor.judge (now, &stopping);
    });
}

void AssistantSession::setKind (const std::string& kind)
{
    if (stage != Stage::Comparing && stage != Stage::Found)
        return;
    hear (Slot::Before);
    stage = Stage::Working;
    ++serial;
    begin ([this, kind] {
        advisor.setKind (kind);
        return true;
    });
}

void AssistantSession::start (std::function<void (Work&)> task)
{
    wait();
    work = {};
    worker = std::thread ([this, task = std::move (task)] {
        try
        {
            task (work);
        }
        catch (const std::exception&) // (out of memory)
        {
            work = {};
        }
        work.weighed = advisor.settingsWeighed();
        if (! stopping)
            ready = true;
    });
}

void AssistantSession::fetch (Work& w)
{
    wait();
    weighed = w.weighed;
    ++serial;
    if (question == 0) // the recording has just been heard
    {
        profile = w.profile;
        if (! w.heard || ! w.a.valid || ! w.b.valid)
        {
            problem = w.heard ? "Something went wrong while the settings were worked out. Please try again."
                              : "Not enough was heard: at least one second above -60 dBFS is needed. Play the source and listen again.";
            stage = Stage::Idle;
            return;
        }
        before = w.before;
        characters = w.characters;
        algorithm = characters[0];
        loadTaste();
        question = 1;
        axis = -1;
    }
    a = w.a;
    b = w.b;
    if (! a.valid || ! b.valid)
    {
        back();
        problem = "Something went wrong while the settings were worked out. Please try again.";
        return;
    }
    stage = axis == -3 ? Stage::Found : Stage::Comparing;
    hear (Slot::A);
}

// --------------------------------------------------------------------------------------------- comparing

void AssistantSession::hear (Slot slot)
{
    if (stage != Stage::Comparing && stage != Stage::Found)
        return;
    heard = slot;
    ++serial;
    if (slot == Slot::Before || ! audible)
        return audition.stop(); // (the controls are the setting from before)
    const auto& p = getProposal (slot);
    auto values = p.values;
    // At equal loudness: the louder of two is taken for the better.
    auto own = valuesBefore;
    own[params::outputGain] = outputHeard = valuesNow()[params::outputGain];
    values.emplace_back (params::outputGain, outputHeard - (float) (p.togetherLu - before.togetherLu));
    for (auto& [index, value] : values)
        value = std::clamp (value, params::specs()[(std::size_t) index].min, params::specs()[(std::size_t) index].max);
    audition.play (values, own);
}

void AssistantSession::answer (int which)
{
    if (stage != Stage::Comparing)
        return;
    if (axis < 0)
        algorithm = which > TasteFinder::kAnswers / 2 ? b.algorithm : a.algorithm;
    else
        finder.answer (pair, which);
    if (question >= kMostQuestions || (axis >= 0 && finder.settled() > kEnough))
        finish();
    else
    {
        ++question;
        ask();
    }
}

void AssistantSession::ask()
{
    pair = finder.next();
    axis = pair.axis;
    stage = Stage::Working;
    ++serial;
    start ([this, q = pair, model = algorithm] (Work& w) {
        w.heard = true;
        w.a = advisor.propose (q.a, model, &stopping);
        w.b = advisor.propose (q.b, model, &stopping);
    });
}

void AssistantSession::finish()
{
    if (stage != Stage::Comparing)
        return;
    axis = -3;
    stage = Stage::Working;
    ++serial;
    start ([this, taste = finder.best(), model = algorithm] (Work& w) {
        w.heard = true;
        w.a = advisor.propose (taste, model, &stopping);
        w.b = w.a;
    });
}

void AssistantSession::keep()
{
    if (stage != Stage::Comparing && stage != Stage::Found)
        return;
    if (heard != Slot::Before)
    {
        if (finder.answers() >= 2) // (one answer is no taste)
            saveTaste();
        const auto now = valuesNow();
        const EditHistory::ScopedAction step (&history);
        for (const auto& [index, value] : getProposal (heard).values)
            if (now[(std::size_t) index] == valuesBefore[(std::size_t) index]) // (what the user has moved since is the user's, and was heard so)
                if (auto* p = state.getParameter (juce::String (params::specs()[(std::size_t) index].id)))
                    if (const float v = p->convertTo0to1 (value); std::abs (v - p->getValue()) > 1.0e-6f)
                    {
                        p->beginChangeGesture(); // (a host that writes automation records it)
                        p->setValueNotifyingHost (v);
                        p->endChangeGesture();
                    }
    }
    back();
}

void AssistantSession::back()
{
    audition.stop();
    stopping = true;
    wait();
    stopping = false;
    ready = false;
    a = b = {};
    heard = Slot::Before;
    stage = Stage::Idle;
    question = 0;
    axis = -1;
    problem = {};
    ++serial;
}

// --------------------------------------------------------------------------------------------- the taste, kept between sessions

void AssistantSession::loadTaste()
{
    Taste expected;
    known = 0;
    const auto all = juce::JSON::parse (tasteFile());
    if (const auto kind = all.getProperty (juce::Identifier (juce::String (profile.kind).replaceCharacter (' ', '_')), {}); kind.isObject())
    {
        known = juce::jlimit (0, 1000, (int) kind.getProperty ("sessions", 0));
        const double trust = known / (known + 1.0);
        for (std::size_t i = 0; i < Taste::kAxes; ++i)
            if (const double v = kind.getProperty (kAxisIds[i], 0.0); std::isfinite (v))
                expected.at[i] = trust * juce::jlimit (-Taste::kMost, Taste::kMost, v);
    }
    // The more sessions, the less far the next favourite is expected from the earlier ones; never nearer than half as far.
    const double near = std::max (0.5, 1.0 / std::sqrt (1.0 + 0.4 * known));
    finder.reset (expected, { 0.6 * near, 0.6 * near, 0.45 * near, 0.45 * near });
}

void AssistantSession::saveTaste()
{
    auto all = juce::JSON::parse (tasteFile());
    if (! all.isObject())
        all = juce::var (new juce::DynamicObject());
    const juce::Identifier id (juce::String (profile.kind).replaceCharacter (' ', '_'));
    const auto old = all.getProperty (id, {});
    const auto now = finder.best();
    const int sessions = old.isObject() ? juce::jlimit (0, 1000, (int) old.getProperty ("sessions", 0)) : 0; // (another window may have learnt meanwhile)
    const double weight = std::min (sessions, 4); // (tastes change: the last five count)
    auto* kind = new juce::DynamicObject();
    for (std::size_t i = 0; i < Taste::kAxes; ++i)
    {
        const double was = old.isObject() ? juce::jlimit (-Taste::kMost, Taste::kMost, (double) old.getProperty (kAxisIds[i], 0.0)) : 0.0;
        kind->setProperty (kAxisIds[i], std::round (1000.0 * (weight * was + now.at[i]) / (weight + 1.0)) / 1000.0);
    }
    kind->setProperty ("sessions", sessions + 1);
    all.getDynamicObject()->setProperty (id, juce::var (kind));
    const auto file = tasteFile();
    if (file.getParentDirectory().createDirectory().wasOk())
        file.replaceWithText (juce::JSON::toString (all));
}

void AssistantSession::forgetTaste()
{
    tasteFile().deleteFile();
    known = 0;
    ++serial;
    if (stage != Stage::Comparing && stage != Stage::Found)
        return;
    // What it had taught is in the questions already: they start over, for the same recording.
    audition.stop();
    stage = Stage::Working;
    begin ([] { return true; });
}
} // namespace zygote::reverb::plugin
