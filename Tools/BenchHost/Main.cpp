// zygote_reverb_bench - a small offline VST3 host for like-for-like measurements of ZYGOTE REVERB and of
// other reverb, delay and modulation plug-ins installed on the same machine (Research/Python/bench).
// It renders test signals through a plug-in and times it; nothing of the hosted plug-in is inspected or
// stored beyond its audio output and the parameter values it reports.
//
//   zygote_reverb_bench list <file.vst3> [--name text]
//   zygote_reverb_bench run  <file.vst3> [--name text] --in in.wav --out out.wav [--fs 48000] [--block 256]
//                        [--warm 1.0] [--set "Name=0.5"] [--text "Name=2.0 s"] [--at "1.5:Name=0.9"]
//                        [--attext "1.5:Name=2.0 s"] [--realtime 0|1] [--bpm 120]
//
// Parameters are found by name (case-insensitive) or by index ("#12"). --set takes a normalised value
// (0..1); --text searches the value whose displayed text matches: the same choice text for stepped
// parameters, the same number for continuous ones (time in seconds, frequency in hertz; "ms", "min" and
// "kHz" are converted). --at and --attext change a parameter at a time of the input, at the start of the
// block that contains it. The output WAV holds the main output (mono plug-ins are copied to both
// channels); one JSON line on stdout describes the run: process CPU time (all threads) per second of
// audio, block times, latency.
#include <juce_audio_processors/juce_audio_processors.h>

#include "../Common/WavReader.h"
#include "../Common/WavWriter.h"

#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #include <windows.h>
#endif

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

namespace
{
double processCpuSeconds()
{
#if JUCE_WINDOWS
    FILETIME created, exited, kernel, user;
    if (! GetProcessTimes (GetCurrentProcess(), &created, &exited, &kernel, &user))
        return 0.0;
    auto seconds = [] (FILETIME f) {
        ULARGE_INTEGER v;
        v.LowPart = f.dwLowDateTime;
        v.HighPart = f.dwHighDateTime;
        return (double) v.QuadPart * 1.0e-7;
    };
    return seconds (kernel) + seconds (user);
#else
    return (double) std::clock() / CLOCKS_PER_SEC;
#endif
}

void pump (int milliseconds)
{
    if (auto* mm = juce::MessageManager::getInstanceWithoutCreating())
        mm->runDispatchLoopUntil (milliseconds);
}

std::string jsonString (const juce::String& s)
{
    std::string out = "\"";
    for (auto c : s.toStdString())
    {
        if (c == '"' || c == '\\')
        {
            out += '\\';
            out += c;
        }
        else if ((unsigned char) c < 0x20)
            out += ' ';
        else
            out += c;
    }
    return out + "\"";
}

/** A playing transport at a fixed tempo, so that tempo-synced plug-ins behave as in a DAW. */
struct FixedPlayHead final : juce::AudioPlayHead
{
    double bpm = 120.0, fs = 48000.0;
    juce::int64 sample = 0;

    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setBpm (bpm);
        p.setTimeSignature (TimeSignature { 4, 4 });
        p.setTimeInSamples (sample);
        p.setTimeInSeconds ((double) sample / fs);
        const double ppq = (double) sample / fs * bpm / 60.0;
        p.setPpqPosition (ppq);
        p.setPpqPositionOfLastBarStart (std::floor (ppq / 4.0) * 4.0);
        p.setIsPlaying (true);
        return p;
    }
};

struct Quantity
{
    bool ok = false;
    double value = 0.0;
    juce::String unit;
};

/** The first number of a displayed value with its unit, time in seconds and frequency in hertz. */
Quantity parseQuantity (juce::String s)
{
    s = s.trim().replaceCharacter (',', '.');
    auto isDigit = [] (juce::juce_wchar c) { return c >= '0' && c <= '9'; };
    int i = 0;
    for (; i < s.length(); ++i)
    {
        const auto c = s[i];
        if (isDigit (c))
            break;
        if ((c == '-' || c == '+' || c == '.') && i + 1 < s.length() && (isDigit (s[i + 1]) || s[i + 1] == '.'))
            break;
    }
    if (i >= s.length())
        return {};
    int j = i + 1;
    while (j < s.length()
           && (isDigit (s[j]) || s[j] == '.' || s[j] == 'e' || s[j] == 'E'
               || ((s[j] == '-' || s[j] == '+') && (s[j - 1] == 'e' || s[j - 1] == 'E'))))
        ++j;
    Quantity q;
    q.ok = true;
    q.value = s.substring (i, j).getDoubleValue();
    const auto unit = s.substring (j).trim().toLowerCase();
    if (unit.startsWith ("ms"))
    {
        q.value *= 1.0e-3;
        q.unit = "s";
    }
    else if (unit.startsWith ("khz") || unit == "k")
    {
        q.value *= 1.0e3;
        q.unit = "hz";
    }
    else if (unit.startsWith ("hz"))
        q.unit = "hz";
    else if (unit.startsWith ("min"))
    {
        q.value *= 60.0;
        q.unit = "s";
    }
    else if (unit.startsWith ("sec") || unit == "s")
        q.unit = "s";
    else if (unit.startsWith ("%"))
        q.unit = "%";
    else if (unit.startsWith ("db"))
        q.unit = "db";
    else
        q.unit = unit;
    return q;
}

juce::AudioProcessorParameter* findParameter (juce::AudioPluginInstance& plugin, const juce::String& key)
{
    const auto& params = plugin.getParameters();
    if (key.startsWithChar ('#'))
    {
        const int index = key.substring (1).getIntValue();
        return juce::isPositiveAndBelow (index, params.size()) ? params[index] : nullptr;
    }
    for (auto* p : params)
        if (p->getName (256).trim().equalsIgnoreCase (key.trim()))
            return p;
    return nullptr;
}

/** Some plug-ins report the text of their current value whatever value is asked for: their texts are
    read by setting the value, letting JUCE pass it to the edit controller (60 Hz timer) and reading the
    current text. */
bool textIgnoresValue (juce::AudioProcessorParameter& p)
{
    const auto a = p.getText (0.0f, 256), b = p.getText (1.0f, 256);
    return a == b && a == p.getText (0.5f, 256);
}

juce::String textAt (juce::AudioProcessorParameter& p, float v, bool slow)
{
    if (! slow)
        return p.getText (v, 256);
    p.setValue (v);
    pump (25);
    return p.getCurrentValueAsText();
}

/** The normalised value whose displayed text matches the target (see the header). The parameter keeps
    its value. */
bool valueForText (juce::AudioProcessorParameter& p, const juce::String& target, float& result)
{
    const juce::String wanted = target.trim();
    const bool slow = textIgnoresValue (p);
    const float original = p.getValue();
    struct Restore
    {
        juce::AudioProcessorParameter& p;
        float value;
        bool slow;
        ~Restore()
        {
            if (slow)
            {
                p.setValue (value);
                pump (25);
            }
        }
    } restore { p, original, slow };

    const auto q = parseQuantity (wanted);
    if (p.isDiscrete() || p.isBoolean() || ! q.ok)
    {
        // Stepped parameters, and continuous ones that show names: match the text.
        const int n = (p.isDiscrete() || p.isBoolean()) ? juce::jlimit (2, slow ? 400 : 100000, p.getNumSteps()) : (slow ? 201 : 2001);
        std::vector<juce::String> texts ((std::size_t) n);
        for (int k = 0; k < n; ++k)
            texts[(std::size_t) k] = textAt (p, (float) k / (float) (n - 1), slow).trim();
        int best = -1;
        for (int k = 0; k < n && best < 0; ++k)
            if (texts[(std::size_t) k].equalsIgnoreCase (wanted))
                best = k;
        for (int k = 0; k < n && best < 0; ++k)
            if (texts[(std::size_t) k].startsWithIgnoreCase (wanted))
                best = k;
        if (best < 0 && q.ok)
        {
            double bestError = 1.0e300;
            for (int k = 0; k < n; ++k)
            {
                const auto v = parseQuantity (texts[(std::size_t) k]);
                if (v.ok && std::abs (v.value - q.value) < bestError)
                {
                    bestError = std::abs (v.value - q.value);
                    best = k;
                }
            }
        }
        if (best < 0)
            return false;
        // For a continuous parameter showing names, take the middle of the matching run.
        int last = best;
        if (! (p.isDiscrete() || p.isBoolean()))
            while (last + 1 < n && texts[(std::size_t) last + 1] == texts[(std::size_t) best])
                ++last;
        result = (float) (best + last) / (2.0f * (float) (n - 1));
        return true;
    }
    auto at = [&p, slow] (float v) { return parseQuantity (textAt (p, v, slow)); };
    // Coarse scan for the closest point, then bisection inside the bracket around it.
    const int scan = slow ? 100 : 400;
    std::vector<double> values (scan + 1, std::nan (""));
    int best = -1;
    double bestError = 1.0e300;
    for (int k = 0; k <= scan; ++k)
    {
        const auto v = at ((float) k / scan);
        if (! v.ok)
            continue;
        values[(std::size_t) k] = v.value;
        if (std::abs (v.value - q.value) < bestError)
        {
            bestError = std::abs (v.value - q.value);
            best = k;
        }
    }
    if (best < 0)
        return false;
    float lo = (float) std::max (0, best - 1) / scan, hi = (float) std::min (scan, best + 1) / scan;
    for (int it = 0; it < (slow ? 16 : 40); ++it)
    {
        const float mid = 0.5f * (lo + hi);
        const auto a = at (lo), m = at (mid);
        if (! a.ok || ! m.ok)
            break;
        // Keep the half whose ends bracket the target; otherwise move towards the closer end.
        if ((a.value - q.value) * (m.value - q.value) <= 0.0)
            hi = mid;
        else
            lo = mid;
    }
    const float candidate = 0.5f * (lo + hi);
    const auto c = at (candidate);
    result = (c.ok && std::abs (c.value - q.value) <= bestError) ? candidate : (float) best / scan;
    return true;
}

struct Change
{
    double time = 0.0;
    juce::AudioProcessorParameter* parameter = nullptr;
    float value = 0.0f;
};

void printParameterList (juce::AudioPluginInstance& plugin)
{
    std::printf ("{\"plugin\": %s, \"vendor\": %s, \"version\": %s, \"parameters\": [\n",
                 jsonString (plugin.getName()).c_str(), jsonString (plugin.getPluginDescription().manufacturerName).c_str(),
                 jsonString (plugin.getPluginDescription().version).c_str());
    const auto& params = plugin.getParameters();
    for (int i = 0; i < params.size(); ++i)
    {
        auto* p = params[i];
        const bool slow = textIgnoresValue (*p);
        const float original = p->getValue();
        const auto current = p->getCurrentValueAsText();
        const auto t0 = textAt (*p, 0.0f, slow), t50 = textAt (*p, 0.5f, slow), t100 = textAt (*p, 1.0f, slow);
        if (slow)
        {
            p->setValue (original);
            pump (25);
        }
        std::printf ("  {\"index\": %d, \"name\": %s, \"label\": %s, \"value\": %.6f, \"text\": %s, \"discrete\": %s, "
                     "\"steps\": %d, \"automatable\": %s, \"at0\": %s, \"at50\": %s, \"at100\": %s}%s\n",
                     i, jsonString (p->getName (256)).c_str(), jsonString (p->getLabel()).c_str(), original,
                     jsonString (current).c_str(), (p->isDiscrete() || p->isBoolean()) ? "true" : "false",
                     (p->isDiscrete() || p->isBoolean()) ? p->getNumSteps() : 0, p->isAutomatable() ? "true" : "false",
                     jsonString (t0).c_str(), jsonString (t50).c_str(), jsonString (t100).c_str(), i + 1 < params.size() ? "," : "");
    }
    std::printf ("]}\n");
}
} // namespace

int main (int argc, char** argv)
{
    if (argc < 3)
    {
        std::printf ("usage: zygote_reverb_bench list|run <file.vst3> [options]\n");
        return 2;
    }
    const juce::String command = argv[1];
    const juce::String file = argv[2];
    juce::String name, in, out;
    double fs = 48000.0, warm = 1.0, bpm = 120.0;
    int block = 256;
    bool realtime = true;
    std::vector<std::pair<juce::String, juce::String>> sets, texts, ats, attexts;
    for (int i = 3; i < argc; ++i)
    {
        const juce::String a = argv[i];
        const bool more = i + 1 < argc;
        if (a == "--name" && more) name = argv[++i];
        else if (a == "--in" && more) in = argv[++i];
        else if (a == "--out" && more) out = argv[++i];
        else if (a == "--fs" && more) fs = juce::String (argv[++i]).getDoubleValue();
        else if (a == "--block" && more) block = juce::jmax (1, juce::String (argv[++i]).getIntValue());
        else if (a == "--warm" && more) warm = juce::String (argv[++i]).getDoubleValue();
        else if (a == "--bpm" && more) bpm = juce::String (argv[++i]).getDoubleValue();
        else if (a == "--realtime" && more) realtime = juce::String (argv[++i]).getIntValue() != 0;
        else if ((a == "--set" || a == "--text" || a == "--at" || a == "--attext") && more)
        {
            const juce::String spec = argv[++i];
            const auto split = spec.lastIndexOfChar ('=');
            if (split < 0)
            {
                std::fprintf (stderr, "expected Name=value in '%s'\n", spec.toRawUTF8());
                return 2;
            }
            auto& list = a == "--set" ? sets : a == "--text" ? texts : a == "--at" ? ats : attexts;
            list.emplace_back (spec.substring (0, split), spec.substring (split + 1));
        }
        else
        {
            std::fprintf (stderr, "unknown argument '%s'\n", a.toRawUTF8());
            return 2;
        }
    }

    juce::ScopedJuceInitialiser_GUI juceInit;
    juce::VST3PluginFormat format;
    juce::OwnedArray<juce::PluginDescription> types;
    format.findAllTypesForFile (types, file);
    const juce::PluginDescription* type = nullptr;
    for (auto* t : types)
        if (type == nullptr && (name.isEmpty() || t->name.containsIgnoreCase (name)))
            type = t;
    if (type == nullptr)
    {
        std::printf ("{\"error\": \"no plug-in found\", \"types\": %d}\n", types.size());
        return 3;
    }
    juce::String error;
    auto plugin = format.createInstanceFromDescription (*type, fs, block, error);
    if (plugin == nullptr)
    {
        std::printf ("{\"error\": %s}\n", jsonString (error).c_str());
        return 3;
    }
    pump (200);

    if (command == "list")
    {
        printParameterList (*plugin);
        plugin.reset();
        pump (50);
        return 0;
    }
    if (command != "run" || in.isEmpty() || out.isEmpty())
    {
        std::fprintf (stderr, "run needs --in and --out\n");
        return 2;
    }

    std::vector<std::vector<float>> input;
    double inputRate = 0.0;
    if (! zygote::tools::readWav (in.toStdString(), input, inputRate) || input.empty())
    {
        std::printf ("{\"error\": \"cannot read the input\"}\n");
        return 3;
    }
    if (std::abs (inputRate - fs) > 0.5)
        std::fprintf (stderr, "note: input rate %.0f differs from --fs %.0f\n", inputRate, fs);

    // Main buses in stereo, every other bus (sidechains, extra outputs) off.
    auto layout = plugin->getBusesLayout();
    for (int i = 0; i < layout.inputBuses.size(); ++i)
        layout.inputBuses.getReference (i) = i == 0 ? juce::AudioChannelSet::stereo() : juce::AudioChannelSet::disabled();
    for (int i = 0; i < layout.outputBuses.size(); ++i)
        layout.outputBuses.getReference (i) = i == 0 ? juce::AudioChannelSet::stereo() : juce::AudioChannelSet::disabled();
    const bool stereoLayout = plugin->setBusesLayout (layout);

    FixedPlayHead head;
    head.bpm = bpm;
    head.fs = fs;
    plugin->setPlayHead (&head);
    plugin->setNonRealtime (! realtime);
    plugin->setRateAndBufferSizeDetails (fs, block);

    std::vector<std::pair<juce::AudioProcessorParameter*, float>> initial;
    std::vector<Change> changes;
    auto resolve = [&] (const juce::String& key, const juce::String& value, bool isText, float& result) -> juce::AudioProcessorParameter* {
        auto* p = findParameter (*plugin, key);
        if (p == nullptr)
        {
            std::printf ("{\"error\": %s}\n", jsonString ("unknown parameter " + key).c_str());
            return nullptr;
        }
        if (isText)
        {
            if (! valueForText (*p, value, result))
            {
                std::printf ("{\"error\": %s}\n", jsonString ("no value of " + key + " shows " + value).c_str());
                return nullptr;
            }
        }
        else
            result = juce::jlimit (0.0f, 1.0f, (float) value.getDoubleValue());
        return p;
    };
    for (auto [list, isText] : { std::pair { &sets, false }, std::pair { &texts, true } })
        for (const auto& [key, value] : *list)
        {
            float v = 0.0f;
            auto* p = resolve (key, value, isText, v);
            if (p == nullptr)
                return 3;
            initial.emplace_back (p, v);
        }
    for (auto [list, isText] : { std::pair { &ats, false }, std::pair { &attexts, true } })
        for (const auto& [spec, value] : *list)
        {
            const auto colon = spec.indexOfChar (':');
            float v = 0.0f;
            auto* p = resolve (spec.substring (colon + 1), value, isText, v);
            if (colon < 0 || p == nullptr)
                return 3;
            changes.push_back ({ spec.substring (0, colon).getDoubleValue(), p, v });
        }
    std::sort (changes.begin(), changes.end(), [] (const Change& a, const Change& b) { return a.time < b.time; });

    auto applyInitial = [&] {
        for (auto& [p, v] : initial)
            p->setValueNotifyingHost (v);
    };
    applyInitial();
    plugin->prepareToPlay (fs, block);
    applyInitial();
    pump (100);

    const int inChannels = plugin->getTotalNumInputChannels();
    const int outChannels = plugin->getTotalNumOutputChannels();
    juce::AudioBuffer<float> buffer (juce::jmax (1, juce::jmax (inChannels, outChannels)), block);
    juce::MidiBuffer midi;

    // Warm-up in silence (not recorded): parameter smoothing and start-up fades settle.
    const auto warmBlocks = (int) std::ceil (warm * fs / block);
    for (int b = 0; b < warmBlocks; ++b)
    {
        buffer.clear();
        plugin->processBlock (buffer, midi);
        midi.clear();
        head.sample += block;
        if (b % 64 == 63)
            pump (1);
    }

    const auto length = input[0].size();
    std::vector<std::vector<float>> output (2, std::vector<float> (length, 0.0f));
    std::vector<double> blockTimes;
    blockTimes.reserve (length / (std::size_t) block + 1);
    std::size_t nextChange = 0;
    const double cpuStart = processCpuSeconds();
    const auto wallStart = juce::Time::getHighResolutionTicks();
    for (std::size_t offset = 0; offset < length; offset += (std::size_t) block)
    {
        const int n = (int) std::min ((std::size_t) block, length - offset);
        const double blockEnd = (double) (offset + (std::size_t) n) / fs;
        while (nextChange < changes.size() && changes[nextChange].time < blockEnd)
        {
            changes[nextChange].parameter->setValueNotifyingHost (changes[nextChange].value);
            ++nextChange;
        }
        buffer.setSize (buffer.getNumChannels(), n, false, false, true);
        buffer.clear();
        for (int c = 0; c < inChannels && c < buffer.getNumChannels(); ++c)
        {
            const auto& source = input[(std::size_t) std::min (c, (int) input.size() - 1)];
            buffer.copyFrom (c, 0, source.data() + offset, n);
        }
        const auto t0 = juce::Time::getHighResolutionTicks();
        plugin->processBlock (buffer, midi);
        blockTimes.push_back (juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0));
        midi.clear();
        head.sample += n;
        for (int c = 0; c < 2; ++c)
        {
            const int sourceChannel = juce::jmin (c, juce::jmax (0, outChannels - 1));
            std::copy_n (buffer.getReadPointer (sourceChannel), n, output[(std::size_t) c].data() + offset);
        }
    }
    const double wall = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - wallStart);
    const double cpu = processCpuSeconds() - cpuStart;
    const double audio = (double) length / fs;
    const int latency = plugin->getLatencySamples();
    const double reportedTail = plugin->getTailLengthSeconds();
    const double tail = std::isfinite (reportedTail) ? reportedTail : -1.0; // JSON has no infinity: -1 = endless

    std::vector<double> sorted = blockTimes;
    std::sort (sorted.begin(), sorted.end());
    auto percentile = [&sorted] (double q) {
        return sorted.empty() ? 0.0 : sorted[(std::size_t) std::min ((double) sorted.size() - 1.0, q * (double) sorted.size())];
    };
    const double blockSeconds = block / fs;

    juce::String applied;
    for (auto& [p, v] : initial)
        applied << (applied.isEmpty() ? "" : ", ") << "{\"name\": " << jsonString (p->getName (256)).c_str()
                << ", \"value\": " << juce::String (v, 6) << ", \"text\": " << jsonString (p->getCurrentValueAsText()).c_str() << "}";

    plugin->releaseResources();
    plugin.reset();
    pump (50);

    bool finite = true;
    for (const auto& c : output)
        for (float v : c)
            finite = finite && std::isfinite (v);
    if (! zygote::tools::writeWavFloat (out.toStdString(), output, (int) fs))
    {
        std::printf ("{\"error\": \"cannot write the output\"}\n");
        return 1;
    }
    std::printf ("{\"plugin\": %s, \"version\": %s, \"fs\": %.0f, \"block\": %d, \"inputs\": %d, \"outputs\": %d, "
                 "\"stereoLayout\": %s, \"latency\": %d, \"tail\": %.3f, \"cpuPercent\": %.3f, \"wallPercent\": %.3f, "
                 "\"blockP50\": %.3f, \"blockP99\": %.3f, \"blockMax\": %.3f, \"finite\": %s, \"set\": [%s]}\n",
                 jsonString (type->name).c_str(), jsonString (type->version).c_str(), fs, block, inChannels, outChannels,
                 stereoLayout ? "true" : "false", latency, tail, 100.0 * cpu / audio, 100.0 * wall / audio,
                 100.0 * percentile (0.5) / blockSeconds, 100.0 * percentile (0.99) / blockSeconds,
                 100.0 * (sorted.empty() ? 0.0 : sorted.back()) / blockSeconds, finite ? "true" : "false", applied.toRawUTF8());
    return 0;
}
