#include "Plugin/SpaceTaker.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <algorithm>
#include <cmath>

namespace zygote::reverb::plugin
{
namespace
{
    constexpr double kMostSeconds = 30.0, kMostFile = 1200.0; // listened to; read of a file

    /** Reads the stretch of a file that is worth listening to. */
    juce::String read (const juce::File& file, std::vector<std::vector<float>>& channels, double& fs, double& from, space::Cancel cancel)
    {
        if (! file.existsAsFile())
            return "The file is not there: " + file.getFileName();
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        const std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
        if (reader == nullptr || reader->numChannels < 1 || ! (reader->sampleRate > 0.0) || reader->lengthInSamples <= 0)
            return "This is not an audio file the plug-in can read: " + file.getFileName();
        fs = reader->sampleRate;
        const int count = std::min ((int) reader->numChannels, 2);
        const auto length = std::min (reader->lengthInSamples, (juce::int64) (kMostFile * fs)), wanted = (juce::int64) (kMostSeconds * fs);
        juce::int64 start = 0;
        if (length > wanted)
        {
            // Levels of the whole file, then the best stretch of it.
            const int step = juce::jmax (1, (int) (0.02 * fs)), many = 256;
            juce::AudioBuffer<float> part (count, step * many);
            std::vector<double> level;
            for (juce::int64 at = 0; at + step <= length && ! space::cancelled (cancel); at += part.getNumSamples())
            {
                part.clear();
                if (! reader->read (part.getArrayOfWritePointers(), count, at, (int) std::min<juce::int64> (part.getNumSamples(), length - at)))
                    return "The file cannot be read to its end: " + file.getFileName();
                for (int k = 0; k < many && at + (k + 1) * step <= length; ++k)
                {
                    double e = 1.0e-12;
                    for (int c = 0; c < count; ++c)
                        for (int i = k * step; i < (k + 1) * step; ++i)
                            if (const float v = part.getSample (c, i); std::isfinite (v))
                                e += (double) v * v;
                    level.push_back (10.0 * std::log10 (e / step));
                }
            }
            start = (juce::int64) space::bestStretch (level, (std::size_t) (wanted / step)) * step;
        }
        const int samples = (int) std::min (wanted, length - start);
        juce::AudioBuffer<float> buffer (count, samples);
        if (! reader->read (buffer.getArrayOfWritePointers(), count, start, samples))
            return "The file cannot be read: " + file.getFileName();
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

SpaceTaker::Values SpaceTaker::changes (const Values& last, const Values& next, const std::vector<float>& before, const std::vector<float>& now)
{
    auto near = [] (float a, float b) { return std::abs (a - b) <= 1.0e-3f * std::max (1.0f, std::abs (b)); };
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
