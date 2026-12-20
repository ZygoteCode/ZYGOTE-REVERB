#include "Plugin/TailAnalyzer.h"

#include "Plugin/ConvolutionManager.h"

#include <cstring>

namespace zygote::reverb::plugin
{
TailAnalyzer::~TailAnalyzer()
{
    if (worker.joinable())
        worker.join();
}

TailAnalysis TailAnalyzer::analyse (const std::array<float, kMaxParameters>& values, double tempoBpm, double sampleRate)
{
    const auto ir = ConvolutionManager::renderCapture (values, tempoBpm, sampleRate);
    return analyseTail (ir.channels, ir.sampleRate);
}

bool TailAnalyzer::request (const std::array<float, kMaxParameters>& values, double tempoBpm, double sampleRate)
{
    if (busy.load (std::memory_order_acquire))
        return false;
    if (worker.joinable())
        worker.join(); // the previous analysis has finished (busy is false)
    busy.store (true, std::memory_order_release);
    worker = std::thread ([this, values, tempoBpm, sampleRate] {
        auto a = analyse (values, tempoBpm, sampleRate);
        {
            const std::lock_guard<std::mutex> lock (mutex);
            result = std::move (a);
        }
        analysedHash.store (hashValues (values), std::memory_order_release);
        serial.fetch_add (1, std::memory_order_acq_rel);
        busy.store (false, std::memory_order_release);
    });
    return true;
}

std::uint64_t TailAnalyzer::hashValues (const std::array<float, kMaxParameters>& values) noexcept
{
    std::uint64_t h = 1469598103934665603ull;
    for (float v : values)
    {
        std::uint32_t bits = 0;
        std::memcpy (&bits, &v, sizeof bits);
        for (int b = 0; b < 4; ++b)
        {
            h ^= (bits >> (8 * b)) & 0xffu;
            h *= 1099511628211ull;
        }
    }
    return h;
}

TailAnalysis TailAnalyzer::getResult() const
{
    const std::lock_guard<std::mutex> lock (mutex);
    return result;
}

} // namespace zygote::reverb::plugin
