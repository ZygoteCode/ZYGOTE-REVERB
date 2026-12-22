#include "Plugin/TailAnalyzer.h"

#include "Plugin/ConvolutionManager.h"

#include <cstring>

namespace zygote::reverb::plugin
{
TailAnalyzer::~TailAnalyzer()
{
    stopping.store (true);
    if (worker.joinable())
        worker.join();
}

TailAnalysis TailAnalyzer::analyse (const std::array<float, kMaxParameters>& values, double tempoBpm, double sampleRate,
                                    const PreparedConvolution* convolution, const std::function<bool()>& cancelled)
{
    const auto ir = ConvolutionManager::renderCapture (values, tempoBpm, sampleRate, convolution, cancelled);
    return cancelled && cancelled() ? TailAnalysis {} : analyseTail (ir.channels, ir.sampleRate);
}

void TailAnalyzer::publish (TailAnalysis a, std::uint64_t hash, bool recorded)
{
    {
        const std::lock_guard<std::mutex> lock (mutex);
        result = std::move (a);
    }
    fromAudio.store (recorded, std::memory_order_release);
    analysedHash.store (hash, std::memory_order_release);
    serial.fetch_add (1, std::memory_order_acq_rel);
    busy.store (false, std::memory_order_release);
}

bool TailAnalyzer::request (const std::array<float, kMaxParameters>& values, double tempoBpm, double sampleRate, Convolution convolution)
{
    if (busy.load (std::memory_order_acquire))
        return false;
    if (worker.joinable())
        worker.join(); // the previous analysis has finished (busy is false)
    busy.store (true, std::memory_order_release);
    worker = std::thread ([this, values, tempoBpm, sampleRate, conv = std::move (convolution)] {
        TailAnalysis found;
        try
        {
            found = analyse (values, tempoBpm, sampleRate, conv.get(), [this] { return stopping.load(); });
        }
        catch (const std::exception&) // (out of memory: nothing found)
        {
        }
        publish (std::move (found), hashValues (values, conv), false);
    });
    return true;
}

bool TailAnalyzer::requestRecorded (TailRecorder& recorder, std::uint64_t settingHash)
{
    if (busy.load (std::memory_order_acquire))
        return false;
    std::vector<std::vector<float>> channels;
    double sampleRate = 48000.0;
    if (! recorder.take (channels, sampleRate))
        return false;
    if (worker.joinable())
        worker.join();
    busy.store (true, std::memory_order_release);
    worker = std::thread ([this, settingHash, sampleRate, tail = std::move (channels)] {
        TailAnalysis found;
        try
        {
            found = analyseTail (tail, sampleRate);
        }
        catch (const std::exception&)
        {
        }
        publish (std::move (found), settingHash, true);
    });
    return true;
}

std::uint64_t TailAnalyzer::hashValues (const std::array<float, kMaxParameters>& values, const Convolution& convolution) noexcept
{
    std::uint64_t h = 1469598103934665603ull;
    auto add = [&h] (std::uint64_t bits, int bytes) {
        for (int b = 0; b < bytes; ++b)
        {
            h ^= (bits >> (8 * b)) & 0xffu;
            h *= 1099511628211ull;
        }
    };
    for (float v : values)
    {
        std::uint32_t bits = 0;
        std::memcpy (&bits, &v, sizeof bits);
        add (bits, 4);
    }
    if (convolution != nullptr)
        add (convolution->serial, 8);
    return h;
}

TailAnalysis TailAnalyzer::getResult() const
{
    const std::lock_guard<std::mutex> lock (mutex);
    return result;
}

} // namespace zygote::reverb::plugin
