#include "Plugin/SpaceTaker.h"

#include "DSP/Engine/ParameterSpecs.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <algorithm>
#include <cmath>

namespace zygote::reverb::plugin
{
namespace
{
    constexpr double kMostSeconds = 30.0, kMostFile = 1200.0; // listened to; read of a file

    double energyOf (const juce::AudioBuffer<float>& x, int first, int count) noexcept
    {
        double e = 0.0;
        for (int c = 0; c < x.getNumChannels(); ++c)
            for (int i = first; i < first + count; ++i)
                if (const float v = x.getSample (c, i); std::isfinite (v))
                    e += (double) v * v;
        return e;
    }

    /** `samples` of a file from `start` on, read from its beginning without a jump. What cannot be read stays silent. */
    juce::AudioBuffer<float> inOrder (juce::AudioFormatReader& reader, int count, juce::int64 start, int samples, space::Cancel cancel)
    {
        juce::AudioBuffer<float> wanted (count, samples), part (count, 1 << 16);
        wanted.clear();
        for (juce::int64 at = 0; at < start + samples && ! space::cancelled (cancel); at += part.getNumSamples())
        {
            part.clear();
            const int n = (int) std::min<juce::int64> (part.getNumSamples(), start + samples - at);
            const bool more = reader.read (part.getArrayOfWritePointers(), count, at, n);
            const auto from = std::max (at, start), to = at + n;
            for (int c = 0; c < count && from < to; ++c)
                wanted.copyFrom (c, (int) (from - start), part, c, (int) (from - at), (int) (to - from));
            if (! more)
                break;
        }
        return wanted;
    }

    /** Reads the stretch of a file that is worth listening to. The length of an MP3 without a table of its frames is an estimate, and a file cut
        short promises more than it holds: it is read as far as it goes, and what is missing stays silent. */
    juce::String read (const juce::File& file, std::vector<std::vector<float>>& channels, double& fs, double& from, space::Cancel cancel)
    {
        if (! file.existsAsFile())
            return "The file is not there: " + file.getFileName();
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
        if (reader == nullptr || reader->numChannels < 1 || ! (reader->sampleRate > 0.0) || reader->lengthInSamples <= 0)
            return "This is not an audio file the plug-in can read: " + file.getFileName();
        fs = reader->sampleRate;
        const int count = std::min ((int) reader->numChannels, 2);
        const auto wanted = (juce::int64) (kMostSeconds * fs), length = std::min (reader->lengthInSamples, (juce::int64) (kMostFile * fs));
        juce::int64 start = 0;
        double expected = 0.0; // energy of the stretch as it was when the file was read from end to end
        if (length > wanted)
        {
            // Levels of the whole file, then the best stretch of it.
            const int step = juce::jmax (1, (int) (0.02 * fs)), many = 256;
            juce::AudioBuffer<float> part (count, step * many);
            std::vector<double> level;
            bool more = true;
            for (juce::int64 at = 0; more && at + step <= length && ! space::cancelled (cancel); at += part.getNumSamples())
            {
                part.clear();
                more = reader->read (part.getArrayOfWritePointers(), count, at, (int) std::min<juce::int64> (part.getNumSamples(), length - at));
                for (int k = 0; k < many && at + (k + 1) * step <= length; ++k)
                    level.push_back (10.0 * std::log10 (energyOf (part, k * step, step) / step + 1.0e-12));
            }
            const auto best = space::bestStretch (level, (std::size_t) (wanted / step));
            start = (juce::int64) best * step;
            for (std::size_t k = best; k < std::min (level.size(), best + (std::size_t) (wanted / step)); ++k)
                expected += (std::pow (10.0, 0.1 * level[k]) - 1.0e-12) * step;
        }
        if (space::cancelled (cancel))
            return {};
        int samples = (int) std::min (wanted, length - start);
        juce::AudioBuffer<float> buffer (count, samples);
        buffer.clear();
        (void) reader->read (buffer.getArrayOfWritePointers(), count, start, samples);
        if (energyOf (buffer, 0, samples) < 0.5 * expected) // (a decoder that has met the end too early may not find its way back)
            if (reader.reset (formats.createReaderFor (file)); reader != nullptr)
                buffer = inOrder (*reader, count, start, samples, cancel);
        // Nothing but zeros at the end is no recording any more.
        const bool silent = energyOf (buffer, 0, samples) <= 0.0;
        while (! silent && samples > (int) fs && energyOf (buffer, samples - (int) (0.25 * fs), (int) (0.25 * fs)) <= 0.0)
            samples -= (int) (0.25 * fs);
        channels.clear();
        for (int c = 0; c < count; ++c)
            channels.emplace_back (buffer.getReadPointer (c), buffer.getReadPointer (c) + samples);
        from = (double) start / fs;
        return {};
    }
} // namespace

std::shared_ptr<TakenSpace> SpaceTaker::analyse (const juce::File& file, bool neural, space::Cancel cancel, const space::Progress& progress)
{
    auto taken = std::make_shared<TakenSpace>();
    taken->name = file.getFileName();
    taken->neural = neural;
    std::vector<std::vector<float>> channels;
    double fs = 0.0;
    if (progress)
        progress (0.0, "Reading the file");
    taken->problem = read (file, channels, fs, taken->from, cancel);
    if (taken->problem.isNotEmpty() || space::cancelled (cancel))
        return taken;
    constexpr int kColumns = 480;
    taken->overview.assign ((std::size_t) kColumns, 0.0f);
    float loudest = 1.0e-9f;
    for (const auto& c : channels)
        for (std::size_t i = 0; i < c.size(); ++i)
            if (const float v = std::abs (c[i]); std::isfinite (v))
            {
                auto& peak = taken->overview[std::min ((std::size_t) kColumns - 1, i * (std::size_t) kColumns / c.size())];
                peak = std::max (peak, v);
                loudest = std::max (loudest, v);
            }
    for (float& v : taken->overview)
        v /= loudest;
    space::SpaceFinder finder;
    space::Options options;
    options.neural = neural;
    options.mostSeconds = kMostSeconds;
    taken->findings = finder.listen (channels, fs, options, cancel, progress);
    if (! taken->findings.valid)
        taken->problem = taken->findings.problem;
    else if (! taken->findings.reverberant && ! taken->findings.echo.found() && ! taken->findings.sweep.found())
        taken->problem = "No space to take was heard: the recording sounds dry.";
    else
    {
        taken->plan = finder.plan (cancel, progress);
        taken->findings = finder.findings();
    }
    return taken;
}

SpaceTaker::~SpaceTaker()
{
    tidy (true);
}

void SpaceTaker::tidy (bool wait)
{
    for (auto& j : jobs)
        j->stop = true;
    for (auto it = jobs.begin(); it != jobs.end();)
        if (wait || (*it)->finished.load (std::memory_order_acquire))
        {
            if ((*it)->thread.joinable())
                (*it)->thread.join();
            it = jobs.erase (it);
        }
        else
            ++it;
}

void SpaceTaker::start (const juce::File& file, bool neural)
{
    tidy (false);
    auto job = std::make_shared<Job>();
    job->progress.words = "Reading the file";
    jobs.push_back (job);
    serial.fetch_add (1, std::memory_order_acq_rel);
    job->thread = std::thread ([this, job, file, neural] {
        std::shared_ptr<TakenSpace> taken;
        try
        {
            taken = analyse (file, neural, &job->stop, [&job] (double done, const char* words) {
                const std::lock_guard<std::mutex> lock (job->mutex);
                job->progress.done = done;
                job->progress.words = words;
            });
        }
        catch (const std::exception&) // (out of memory)
        {
            taken = std::make_shared<TakenSpace>();
            taken->name = file.getFileName();
            taken->problem = "There was not enough memory for this recording.";
        }
        if (! job->stop.load())
        {
            static std::atomic<std::int64_t> count { 0 };
            taken->number = ++count;
            const std::lock_guard<std::mutex> lock (mutex);
            result = taken;
        }
        job->finished.store (true, std::memory_order_release);
        serial.fetch_add (1, std::memory_order_acq_rel);
    });
}

void SpaceTaker::cancel()
{
    tidy (false);
    serial.fetch_add (1, std::memory_order_acq_rel);
}

bool SpaceTaker::isBusy() const
{
    return ! jobs.empty() && ! jobs.back()->stop.load() && ! jobs.back()->finished.load (std::memory_order_acquire);
}

SpaceTaker::Progress SpaceTaker::getProgress() const
{
    if (jobs.empty())
        return {};
    const std::lock_guard<std::mutex> lock (jobs.back()->mutex);
    return jobs.back()->progress;
}

std::shared_ptr<const TakenSpace> SpaceTaker::getResult() const
{
    const std::lock_guard<std::mutex> lock (mutex);
    return result;
}

namespace
{
    bool near (float a, float b) noexcept { return std::abs (a - b) <= 1.0e-3f * std::max (1.0f, std::abs (b)); }
    std::array<bool*, 7> partsOf (space::Choice& c) noexcept { return { &c.space, &c.tail, &c.tone, &c.width, &c.level, &c.echo, &c.sweep }; }
} // namespace

SpaceTaker::Values SpaceTaker::chosenOf (const TakenSpace& t, const std::vector<float>& own) const
{
    auto values = space::SpaceFinder::values (t.findings, t.plan, choice, own.size() == params::specs().size() ? &own : nullptr);
    for (auto& [index, value] : values)
        if (index == params::wet)
            value = juce::jlimit (params::specs()[params::wet].min, params::specs()[params::wet].max, value + applied.trim);
    return values;
}

SpaceTaker::Values SpaceTaker::apply (const std::vector<float>& now)
{
    const auto taken = getResult();
    if (taken == nullptr || ! taken->plan.valid)
        return {};
    if (! isApplied (now))
    {
        applied.before = now;
        applied.values.clear();
        applied.trim = 0.0f;
    }
    // Wet carries every part, and their levels are set against it. Where the user has moved it since, it keeps its distance when a switch moves it.
    for (auto& [index, value] : applied.values)
        if (index == params::wet && ! near (now[params::wet], value) && ! near (now[params::wet], applied.before[params::wet]))
        {
            applied.trim += now[params::wet] - value;
            value = now[params::wet];
        }
    applied.own = now; // without what has been applied
    for (const auto& [index, value] : applied.values)
        applied.own[(std::size_t) index] = applied.before[(std::size_t) index];
    auto next = chosenOf (*taken, applied.own);
    // A part that comes back in finds the controls as the user has left them meanwhile: that is what goes back when it is switched off again.
    for (const auto& [index, value] : next)
        if (std::none_of (applied.values.begin(), applied.values.end(), [i = index] (const auto& v) { return v.first == i; }))
            applied.before[(std::size_t) index] = now[(std::size_t) index];
    auto out = changes (applied.values, next, applied.before, now);
    applied.of = taken;
    applied.choice = choice;
    applied.values = std::move (next);
    applied.active = true;
    return out;
}

bool SpaceTaker::isApplied (const std::vector<float>& now) const
{
    if (! applied.active || applied.of == nullptr || applied.of != getResult())
        return false;
    // Of what it has changed most is still there.
    int changed = 0, there = 0;
    for (const auto& [index, value] : applied.values)
        if (! near (applied.before[(std::size_t) index], value))
        {
            ++changed;
            there += near (now[(std::size_t) index], value) ? 1 : 0;
        }
    return 2 * there >= changed;
}

juce::String SpaceTaker::describe() const
{
    if (! applied.active || applied.of == nullptr)
        return {};
    juce::String s (juce::String ((juce::int64) applied.of->number) + ":");
    auto c = applied.choice;
    for (const bool* part : partsOf (c))
        s << (*part ? "1" : "0");
    return s;
}

void SpaceTaker::restore (const juce::String& description)
{
    const auto parts = description.fromFirstOccurrenceOf (":", false, false);
    applied.active = applied.of != nullptr && (std::int64_t) description.upToFirstOccurrenceOf (":", false, false).getLargeIntValue() == applied.of->number && parts.length() == 7;
    if (applied.active)
    {
        int i = 0;
        for (bool* part : partsOf (choice))
            *part = parts[i++] == '1';
        applied.choice = choice;
        applied.values = chosenOf (*applied.of, applied.own);
    }
    serial.fetch_add (1, std::memory_order_acq_rel);
}

SpaceTaker::Values SpaceTaker::changes (const Values& last, const Values& next, const std::vector<float>& before, const std::vector<float>& now)
{
    auto lastOf = [&last] (int index) {
        return std::find_if (last.begin(), last.end(), [index] (const auto& v) { return v.first == index; });
    };
    // Turned by the user since: neither what was applied nor what was there before.
    auto turned = [&] (int index) {
        const auto was = lastOf (index);
        return was != last.end() && ! near (now[(std::size_t) index], was->second) && ! near (now[(std::size_t) index], before[(std::size_t) index]);
    };
    Values out;
    for (const auto& [index, value] : next)
        if (! turned (index) && ! near (now[(std::size_t) index], value))
            out.emplace_back (index, value);
    for (const auto& [index, value] : last)
        if (std::none_of (next.begin(), next.end(), [i = index] (const auto& v) { return v.first == i; }) && ! turned (index) && ! near (now[(std::size_t) index], before[(std::size_t) index]))
            out.emplace_back (index, before[(std::size_t) index]);
    return out;
}
} // namespace zygote::reverb::plugin
