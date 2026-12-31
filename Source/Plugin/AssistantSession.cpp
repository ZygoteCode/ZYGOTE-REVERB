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
} // namespace

AssistantSession::AssistantSession (juce::AudioProcessorValueTreeState& s, const SpectrumTap& t, EditHistory& h, std::function<double()> fs, std::function<double()> bpm)
    : state (s), tap (t), history (h), sampleRate (std::move (fs)), tempo (std::move (bpm))
{
}

AssistantSession::~AssistantSession()
{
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
    std::vector<float> v;
    for (const auto& s : params::specs())
    {
        const auto* p = state.getRawParameterValue (juce::String (s.id));
        v.push_back (p != nullptr ? p->load() : s.def);
    }
    return v;
}

void AssistantSession::set (const std::vector<std::pair<int, float>>& values)
{
    for (const auto& [index, value] : values)
        if (auto* p = state.getParameter (juce::String (params::specs()[(std::size_t) index].id)))
            if (const float v = p->convertTo0to1 (value); std::abs (v - p->getValue()) > 1.0e-6f)
                p->setValueNotifyingHost (v);
}

// --------------------------------------------------------------------------------------------- listening

void AssistantSession::listen()
{
    if (stage == Stage::Comparing || stage == Stage::Found)
        back();
    stopping = true;
    wait();
    stopping = false;
    ready = false;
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
            tap.appendSince (SpectrumTap::Input, readPosition, recording);
        if ((double) recording.size() < kListenSeconds * recordingRate)
            return;
        valuesBefore = valuesNow();
        stage = Stage::Working;
        ++serial;
        begin ([this, mono = recording, fs = recordingRate, bpm = tempo ? tempo() : 120.0, now = valuesBefore] { return advisor.listen (mono, fs, bpm, now, &stopping); });
        return;
    }
    if (ready.exchange (false))
        fetch (work);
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
        problem = "Something went wrong while the settings were worked out. Please try again.";
        back();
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
    const EditHistory::ScopedIgnore quietly (&history);
    const auto& p = getProposal (slot);
    std::vector<std::pair<int, float>> values;
    for (const auto& [index, value] : a.values) // (every proposal sets the same controls)
        values.emplace_back (index, valuesBefore[(std::size_t) index]);
    if (slot != Slot::Before)
        for (const auto& [index, value] : p.values)
            for (auto& [i, v] : values)
                if (i == index)
                    v = value;
    // At equal loudness: the louder of two is taken for the better.
    values.emplace_back (params::outputGain, valuesBefore[params::outputGain] - (slot == Slot::Before ? 0.0f : (float) (p.togetherLu - before.togetherLu)));
    set (values);
    ++serial;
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
    const auto values = heard == Slot::Before ? std::vector<std::pair<int, float>> {} : getProposal (heard).values;
    if (heard != Slot::Before && finder.answers() >= 2) // (one answer is no taste)
        saveTaste();
    back();
    if (values.empty())
        return;
    const EditHistory::ScopedAction step (&history);
    set (values);
}

void AssistantSession::back()
{
    stopping = true;
    wait();
    stopping = false;
    ready = false;
    if (! valuesBefore.empty() && ! a.values.empty())
    {
        const EditHistory::ScopedIgnore quietly (&history);
        std::vector<std::pair<int, float>> values { { params::outputGain, valuesBefore[params::outputGain] } };
        for (const auto& [index, value] : a.values)
            values.emplace_back (index, valuesBefore[(std::size_t) index]);
        set (values);
    }
    a = b = {};
    heard = Slot::Before;
    stage = Stage::Idle;
    question = 0;
    axis = -1;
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
    const double weight = std::min (known, 4); // (tastes change: the last five count)
    auto* kind = new juce::DynamicObject();
    for (std::size_t i = 0; i < Taste::kAxes; ++i)
    {
        const double was = old.isObject() ? (double) old.getProperty (kAxisIds[i], 0.0) : 0.0;
        kind->setProperty (kAxisIds[i], std::round (1000.0 * (weight * was + now.at[i]) / (weight + 1.0)) / 1000.0);
    }
    kind->setProperty ("sessions", known + 1);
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
}
} // namespace zygote::reverb::plugin
