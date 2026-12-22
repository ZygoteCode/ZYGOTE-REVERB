#include "Plugin/ConvolutionManager.h"

#include "DSP/Analysis/TailEstimate.h"
#include "DSP/Convolution/IrRecipe.h"
#include "DSP/Engine/ParameterMapping.h"
#include "DSP/Engine/ZusteEngine.h"
#include "Presets/PresetManager.h"

#include <cmath>

namespace zygote::reverb::plugin
{
namespace
{
    constexpr int kPollMs = 40;
    constexpr juce::uint32 kSettleMs = 120;
    constexpr double kMaxFileSeconds = 12.0; // 10 s of IR plus room for leading silence / start offset

    juce::String describeChannels (int n)
    {
        return n == 1 ? "mono" : n == 2 ? "stereo" : n == 4 ? "true stereo" : juce::String (n) + " channels";
    }
} // namespace

ConvolutionManager::ConvolutionManager (Settings settings, InUseQuery query)
    : juce::Thread ("ZYGOTE REVERB IR builder"), readSettings (std::move (settings)), inUse (std::move (query))
{
    (void) numIrSources(); // static table initialised here, not on the audio thread
    // Normal priority: on Windows Priority::low is THREAD_PRIORITY_LOWEST, which normal-priority
    // threads of other processes can starve for tens of seconds when every core is busy (seen in
    // the preset regression test while other builds ran). The audio thread is real-time anyway.
    startThread (juce::Thread::Priority::normal);
}

ConvolutionManager::~ConvolutionManager()
{
    stopThread (-1); // every long step looks at threadShouldExit(); a thread that is killed would take the host with it
    pending.store (nullptr);
    owned.clear();
}

void ConvolutionManager::acknowledge (const PreparedConvolution* installed) noexcept
{
    if (installed != nullptr)
        installedSerial.store (installed->serial, std::memory_order_release);
}

void ConvolutionManager::setSampleRate (double fs)
{
    sampleRate.store (fs);
    notify();
}

void ConvolutionManager::setUserIrFile (const juce::String& path)
{
    {
        const std::lock_guard<std::mutex> lock (fileMutex);
        userFile = path;
    }
    notify();
}

juce::String ConvolutionManager::getUserIrFile() const
{
    const std::lock_guard<std::mutex> lock (fileMutex);
    return userFile;
}

void ConvolutionManager::requestCapture (const std::array<float, kMaxParameters>& values, double tempo,
                                         std::function<void (const juce::Result&, const juce::File&)> onDone)
{
    auto request = std::make_unique<CaptureRequest>();
    request->values = values;
    request->tempo = tempo;
    request->onDone = std::move (onDone);
    {
        const std::lock_guard<std::mutex> lock (captureMutex);
        captureRequest = std::move (request);
    }
    notify();
}

ui::IrInfo ConvolutionManager::getInfo() const
{
    const std::lock_guard<std::mutex> lock (infoMutex);
    return info;
}

double ConvolutionManager::getTailSeconds (double hybridDecayScale) const
{
    const std::lock_guard<std::mutex> lock (infoMutex);
    if (! info.hasIr)
        return 0.0;
    if (info.mode == ConvolutionMode::Hybrid)
        return info.tail.splitS + info.tail.longestDecay() * std::clamp (hybridDecayScale, 0.1, 10.0);
    return info.lengthS;
}

bool ConvolutionManager::waitUntilIdle (int timeoutMs)
{
    const auto start = juce::Time::getMillisecondCounter();
    const auto mine = ++requests;
    notify();
    while (juce::Time::getMillisecondCounter() - start < (juce::uint32) timeoutMs)
    {
        if ((std::int32_t) (answered.load() - mine) >= 0)
            return true;
        juce::Thread::sleep (5);
    }
    return false;
}

juce::File ConvolutionManager::getCaptureDirectory()
{
    return presets::PresetManager::getRootDirectory().getChildFile ("IR Captures");
}

void ConvolutionManager::setInfo (ui::IrInfo i)
{
    const std::lock_guard<std::mutex> lock (infoMutex);
    i.serial = info.serial + 1;
    info = std::move (i);
    infoSerial.store (info.serial, std::memory_order_release);
}

void ConvolutionManager::setStatus (bool busy, bool error, const juce::String& message)
{
    const std::lock_guard<std::mutex> lock (infoMutex);
    info.busy = busy;
    info.error = error;
    info.message = message;
    ++info.serial;
    infoSerial.store (info.serial, std::memory_order_release);
}

// ----------------------------------------------------------------------------------------------

ConvolutionManager::Key ConvolutionManager::desiredKey (const std::array<float, kMaxParameters>& v, const juce::String& otherFile) const
{
    Key k;
    k.recipe = params::irRecipe (v.data());
    k.spec = params::convolutionBuildSpec (v.data());
    k.sampleRate = sampleRate.load();
    if (k.recipe.uses (0))
    {
        k.file = otherFile.isNotEmpty() ? otherFile : getUserIrFile();
        if (k.file.isNotEmpty())
            k.fileTime = juce::File (k.file).getLastModificationTime().toMilliseconds();
    }
    return k;
}

void ConvolutionManager::run()
{
    while (! threadShouldExit())
    {
        wait (kPollMs);
        if (threadShouldExit())
            break;
        const auto seen = requests.load();
        collectGarbage();
        handleCapture();

        std::array<float, kMaxParameters> v {};
        const auto otherFile = readSettings (v);
        const bool enabled = v[(std::size_t) params::onConv] >= 0.5f;
        everEnabled = everEnabled || enabled;
        const auto key = desiredKey (v, otherFile);
        if (! (key.sampleRate > 0.0) || ! everEnabled || (haveBuilt && key == builtKey))
        {
            answered.store (seen);
            continue;
        }
        const auto now = juce::Time::getMillisecondCounter();
        if (! (key == wantedKey))
        {
            wantedKey = key; // wait until the parameters settle (knob drags)
            wantedSince = now;
            continue;
        }
        if (now - wantedSince < kSettleMs)
            continue;
        try
        {
            build (key);
        }
        catch (const std::exception&) // out of memory: the last response stays
        {
            setStatus (false, true, "Not enough memory for this IR.");
            builtKey = key;
            haveBuilt = true;
        }
    }
}

void ConvolutionManager::build (const Key& key)
{
    const double fs = key.sampleRate;
    juce::String problem;
    // One source of the recipe: the user's file (cached until it changes) or a generated IR (the
    // last two are cached, so moving the morph slider only morphs).
    auto fetch = [&] (int source) -> IrData {
        if (source != 0)
        {
            const auto settings = settingsForSource (key.recipe, source);
            for (auto& c : generated)
                if (c.source == source && c.sampleRate == fs && c.settings == settings)
                {
                    c.used = ++generatedCounter;
                    return c.ir;
                }
            setStatus (true, false, "Generating " + juce::String (irSourceNames()[(std::size_t) source]) + "...");
            auto made = generateIrSource (source, settings, fs, [this] { return threadShouldExit(); });
            if (threadShouldExit())
                return {};
            auto& oldest = generated[0].used <= generated[1].used ? generated[0] : generated[1];
            oldest = { source, fs, settings, std::move (made), ++generatedCounter };
            return oldest.ir;
        }
        if (key.file.isEmpty())
        {
            problem = "No IR file loaded: load a WAV / AIFF / FLAC file or choose a built-in IR.";
            return {};
        }
        if (cachedFileKey.file != key.file || cachedFileKey.fileTime != key.fileTime || cachedFile.length() == 0)
        {
            const juce::File file (key.file);
            setStatus (true, false, "Loading " + file.getFileName() + "...");
            IrData loaded;
            if (const auto r = loadIrFile (file, loaded); r.failed())
            {
                problem = r.getErrorMessage();
                return {};
            }
            cachedFileKey = key;
            cachedFile = std::move (loaded);
        }
        return cachedFile;
    };
    auto nameOf = [&] (int source) {
        if (source != 0)
            return juce::String (irSourceNames()[(std::size_t) source]) + (key.recipe.morph > 0.0 ? "" : source >= springSource() ? " (modelled)" : " (synthetic)");
        return key.file.isEmpty() ? juce::String ("User IR File") : juce::File (key.file).getFileName();
    };
    const auto& recipe = key.recipe;
    IrData ir = fetch (recipe.sourceA);
    juce::String name = nameOf (recipe.sourceA);
    const double fileRate = ir.sampleRate;
    const int channels = (int) ir.channels.size();
    if (recipe.morph > 0.0 && problem.isEmpty())
    {
        const auto other = fetch (recipe.sourceB);
        name = nameOf (recipe.sourceA) + " > " + nameOf (recipe.sourceB) + ", " + juce::String (juce::roundToInt (100.0 * recipe.morph)) + " %";
        if (problem.isEmpty())
        {
            setStatus (true, false, "Morphing " + name + "...");
            ir = morphIrSources (ir, other, recipe.morph, fs);
        }
    }

    if (threadShouldExit())
        return; // the plug-in is closing: do not keep the host waiting
    std::unique_ptr<PreparedConvolution> p;
    if (problem.isEmpty())
    {
        setStatus (true, false, "Preparing " + name + "...");
        p = prepareConvolution (ir, key.spec, fs, [this] { return threadShouldExit(); });
        if (threadShouldExit())
            return;
        if (p == nullptr)
            problem = "The IR is empty after trimming (check IR Start / IR Length).";
    }
    const bool ok = p != nullptr;
    if (! ok)
    {
        p = std::make_unique<PreparedConvolution>(); // no kernel: the node goes silent (faded)
        p->sampleRate = fs;
    }
    p->serial = ++serialCounter;

    ui::IrInfo i;
    i.hasIr = ok;
    i.error = ! ok && recipe.uses (0) && key.file.isNotEmpty();
    i.sourceName = name;
    i.channels = channels;
    i.fileSampleRate = fileRate;
    i.sampleRate = fs;
    if (ok)
    {
        i.lengthS = p->irLengthS;
        i.mode = p->mode;
        i.analysis = p->analysis;
        i.tail = p->tail;
        i.kernelGainBound = p->kernelGainBound;
        i.envelopeDb = p->envelopeDb;
        i.tailEnvelopeDb = p->tailEnvelopeDb;
        juce::String m;
        m << describeChannels (channels);
        if (recipe.morph > 0.0)
            m << ", designed between two IRs (envelopes and decay times in between)";
        else if (std::abs (fileRate - fs) > 0.5)
            m << ", resampled " << juce::String (fileRate / 1000.0, 1) << " -> " << juce::String (fs / 1000.0, 1) << " kHz";
        m << (p->mode == ConvolutionMode::Hybrid ? ".  Hybrid: IR to " + juce::String ((int) std::lround (p->tail.splitS * 1000.0))
                                                         + " ms, then a matched algorithmic tail."
                                                   : ".  Full convolution, zero latency.");
        i.message = m;
    }
    else
    {
        i.message = problem;
    }
    publish (std::move (p));
    setInfo (std::move (i));
    builtKey = key;
    haveBuilt = true;
}

std::shared_ptr<const PreparedConvolution> ConvolutionManager::getLatest() const
{
    const std::lock_guard<std::mutex> lock (infoMutex);
    return latest;
}

void ConvolutionManager::publish (std::unique_ptr<PreparedConvolution> p)
{
    const auto* raw = p.get();
    const std::lock_guard<std::mutex> ownedLock (ownedMutex);
    owned.push_back (std::move (p));
    {
        const std::lock_guard<std::mutex> lock (infoMutex);
        latest = owned.back();
    }
    if (const auto* previous = pending.exchange (raw, std::memory_order_acq_rel); previous != nullptr)
    {
        // Never taken by the audio thread: safe to free now, unless prepareToPlay() installed it.
        const auto installed = installedSerial.load (std::memory_order_acquire);
        owned.erase (std::remove_if (owned.begin(), owned.end(),
                                     [&] (const auto& o) { return o.get() == previous && o->serial > installed && ! inUse (o.get()); }),
                     owned.end());
    }
}

void ConvolutionManager::collectGarbage()
{
    const std::lock_guard<std::mutex> ownedLock (ownedMutex);
    const auto installed = installedSerial.load (std::memory_order_acquire);
    const auto* waiting = pending.load (std::memory_order_acquire);
    owned.erase (std::remove_if (owned.begin(), owned.end(),
                                 [&] (const std::shared_ptr<const PreparedConvolution>& o) {
                                     return o.get() != waiting && o->serial < installed && ! inUse (o.get());
                                 }),
                 owned.end());
}

void ConvolutionManager::handleCapture()
{
    std::unique_ptr<CaptureRequest> request;
    {
        const std::lock_guard<std::mutex> lock (captureMutex);
        request = std::move (captureRequest);
    }
    if (request == nullptr)
        return;
    const double fs = sampleRate.load() > 0.0 ? sampleRate.load() : 48000.0;
    setStatus (true, false, "Capturing the current reverb...");
    auto result = juce::Result::ok();
    IrData ir;
    try
    {
        ir = renderCapture (request->values, request->tempo, fs, nullptr, [this] { return threadShouldExit(); });
    }
    catch (const std::exception&)
    {
        result = juce::Result::fail ("not enough memory");
    }
    if (threadShouldExit())
        return;
    const auto folder = getCaptureDirectory();
    auto file = folder.getChildFile ("Capture " + juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H%M%S") + ".wav")
                    .getNonexistentSibling();
    if (result.wasOk())
        result = folder.createDirectory();
    if (result.wasOk())
        result = writeIrFile (file, ir);
    setStatus (false, result.failed(), result.wasOk() ? "Captured: " + file.getFileName() : "Capture failed: " + result.getErrorMessage());
    if (request->onDone)
    {
        auto done = std::move (request->onDone);
        juce::MessageManager::callAsync ([done, result, file] { done (result, file); });
    }
}

// ----------------------------------------------------------------------------------------------

juce::Result ConvolutionManager::loadIrFile (const juce::File& file, IrData& out)
{
    if (! file.existsAsFile())
        return juce::Result::fail ("File not found: " + file.getFullPathName());
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> r (formats.createReaderFor (file));
    if (r == nullptr)
        return juce::Result::fail ("Unsupported or unreadable audio file: " + file.getFileName());
    const int fileChannels = (int) r->numChannels;
    if (fileChannels < 1 || ! (r->sampleRate > 0.0))
        return juce::Result::fail ("Invalid audio file: " + file.getFileName());
    const auto maxLength = (juce::int64) std::ceil (kMaxFileSeconds * r->sampleRate);
    const int length = (int) std::min (r->lengthInSamples, maxLength);
    if (length <= 0)
        return juce::Result::fail ("Empty audio file: " + file.getFileName());
    const int used = fileChannels >= 4 ? 4 : std::min (fileChannels, 2);
    juce::AudioBuffer<float> buffer (fileChannels, length);
    if (! r->read (buffer.getArrayOfWritePointers(), fileChannels, 0, length))
        return juce::Result::fail ("Could not read " + file.getFileName());
    out.sampleRate = r->sampleRate;
    out.channels.assign ((std::size_t) used, std::vector<float> ((std::size_t) length));
    for (int c = 0; c < used; ++c)
    {
        const float* src = buffer.getReadPointer (c);
        for (int i = 0; i < length; ++i)
            out.channels[(std::size_t) c][(std::size_t) i] = std::isfinite (src[i]) ? src[i] : 0.0f;
    }
    return juce::Result::ok();
}

juce::Result ConvolutionManager::writeIrFile (const juce::File& file, const IrData& ir)
{
    if (ir.channels.empty() || ir.length() == 0)
        return juce::Result::fail ("Nothing to write");
    file.deleteFile();
    auto fileStream = file.createOutputStream();
    if (fileStream == nullptr || fileStream->failedToOpen())
        return juce::Result::fail ("Cannot write " + file.getFullPathName());
    std::unique_ptr<juce::OutputStream> stream (std::move (fileStream));
    juce::WavAudioFormat wav;
    const auto options = juce::AudioFormatWriterOptions()
                             .withSampleRate (ir.sampleRate)
                             .withNumChannels ((int) ir.channels.size())
                             .withBitsPerSample (32)
                             .withSampleFormat (juce::AudioFormatWriterOptions::SampleFormat::floatingPoint);
    auto writer = wav.createWriterFor (stream, options);
    if (writer == nullptr)
        return juce::Result::fail ("WAV writer refused the format");
    std::vector<const float*> pointers;
    for (const auto& c : ir.channels)
        pointers.push_back (c.data());
    if (! writer->writeFromFloatArrays (pointers.data(), (int) pointers.size(), ir.length()))
        return juce::Result::fail ("Write error: " + file.getFullPathName());
    return juce::Result::ok();
}

IrData ConvolutionManager::renderCapture (const std::array<float, kMaxParameters>& values, double tempo, double fs,
                                          const PreparedConvolution* conv, const std::function<bool()>& cancelled)
{
    auto v = values;
    if (conv == nullptr || conv->kernel == nullptr || std::abs (conv->sampleRate - fs) > 0.5)
        conv = nullptr;
    if (conv == nullptr)
        v[(std::size_t) params::onConv] = 0.0f; // the algorithmic part only
    for (int held : { (int) params::freeze, (int) params::dlyFreeze, (int) params::ppFreeze })
        v[(std::size_t) held] = 0.0f; // the response of the space, not of a held (and muted) tail
    auto settings = params::mapToEngine (v.data(), tempo, fs);
    // The intelligent controls react to the level of a signal, not to an impulse: a full-scale
    // click would drive them to their limits and the response would carry their gain reduction.
    settings.smart = {};
    settings.delay.duckRangeDb = 0.0;
    settings.dryDb = -120.0;
    settings.wetDb = 0.0;
    settings.inputGainDb = 0.0;
    settings.outputGainDb = 0.0;
    settings.outputProtection = false;

    double convTail = 0.0;
    if (conv != nullptr)
        convTail = conv->mode == ConvolutionMode::Hybrid ? conv->tail.splitS + conv->tail.longestDecay() * std::clamp (settings.conv.tailDecayScale, 0.1, 10.0)
                                                         : conv->irLengthS;
    double tail = estimateTailSeconds (v.data(), tempo, convTail);
    {
        auto probe = std::make_unique<ZusteEngine>(); // (its stability report: effects that feed each other ring longer)
        probe->setSettings (settings);
        probe->prepare (fs, 64);
        const auto& report = probe->getTelemetry().stability;
        if (report.status != StabilityReport::Status::Acyclic)
            tail = loopTailSeconds (tail, longestTransitSeconds (v.data(), tempo, convTail), report.gainBound,
                                    report.inCycle[(std::size_t) Node::LateTail] || report.inCycle[(std::size_t) Node::Convolution]);
    }
    const int length = std::min (ConvolutionPlan::maxIrSamples (fs), (int) std::ceil ((tail + 0.3) * fs));
    IrData ir;
    ir.sampleRate = fs;
    ir.channels.assign (4, std::vector<float> ((std::size_t) length, 0.0f));
    for (int side = 0; side < 2; ++side)
    {
        auto enginePtr = std::make_unique<ZusteEngine>();
        auto& engine = *enginePtr;
        engine.setSettings (settings);
        engine.prepare (fs, 4096);
        engine.setConvolution (conv);
        engine.reset();
        std::vector<float> l ((std::size_t) length, 0.0f), r ((std::size_t) length, 0.0f);
        (side == 0 ? l : r)[0] = 1.0f;
        for (int offset = 0; offset < length; offset += 4096)
        {
            if (cancelled && cancelled())
                return {};
            engine.setSettings (settings);
            engine.process (l.data() + offset, r.data() + offset, std::min (4096, length - offset));
        }
        ir.channels[(std::size_t) (2 * side)] = std::move (l);     // LL or RL
        ir.channels[(std::size_t) (2 * side + 1)] = std::move (r); // LR or RR
    }
    // Trim below -100 dB of the peak, with a 10 ms fade.
    float peak = 0.0f;
    for (const auto& c : ir.channels)
        for (float x : c)
            peak = std::max (peak, std::abs (x));
    int last = 0;
    for (const auto& c : ir.channels)
        for (int i = length - 1; i > last; --i)
            if (std::abs (c[(std::size_t) i]) > peak * 1.0e-5f)
            {
                last = i;
                break;
            }
    const int keep = std::min (length, last + 1 + (int) std::lround (0.01 * fs));
    const int fade = std::min (keep, (int) std::lround (0.01 * fs));
    for (auto& c : ir.channels)
    {
        c.resize ((std::size_t) keep);
        for (int i = 0; i < fade; ++i)
            c[(std::size_t) (keep - fade + i)] *= (float) (0.5 + 0.5 * std::cos (kPi * (i + 1) / (double) fade));
    }
    return ir;
}

} // namespace zygote::reverb::plugin
