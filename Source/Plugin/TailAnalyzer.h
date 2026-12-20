#pragma once

#include "DSP/Analysis/TailAnalysis.h"
#include "Plugin/ParameterLayout.h"

#include <array>
#include <atomic>
#include <cstdint>
#include <mutex>
#include <thread>

namespace zygote::reverb::plugin
{
/** Renders the algorithmic impulse response of a setting (ConvolutionManager::renderCapture: wet
    bus only, convolution node off) and analyses its tail for persistent resonances on a worker
    thread (docs/SMART.md section 6). Nothing touches the audio thread. The GUI polls getSerial()
    and reads getResult(). */
class TailAnalyzer
{
public:
    TailAnalyzer() = default;
    ~TailAnalyzer();

    /** Message thread. Returns false (and does nothing) while an analysis is running. */
    bool request (const std::array<float, kMaxParameters>& values, double tempoBpm, double sampleRate);
    [[nodiscard]] bool isBusy() const noexcept { return busy.load (std::memory_order_acquire); }
    /** Incremented each time a result is published. */
    [[nodiscard]] std::uint64_t getSerial() const noexcept { return serial.load (std::memory_order_acquire); }
    [[nodiscard]] TailAnalysis getResult() const;
    /** Hash of the parameter values the published result was computed from. */
    [[nodiscard]] std::uint64_t getAnalysedHash() const noexcept { return analysedHash.load (std::memory_order_acquire); }
    /** FNV-1a hash of a set of parameter values (tells whether the setting changed since). */
    static std::uint64_t hashValues (const std::array<float, kMaxParameters>& values) noexcept;

    /** The work itself (tests and tools): render, then analyse. */
    static TailAnalysis analyse (const std::array<float, kMaxParameters>& values, double tempoBpm, double sampleRate);

private:
    std::thread worker;
    std::atomic<bool> busy { false };
    std::atomic<std::uint64_t> serial { 0 }, analysedHash { 0 };
    mutable std::mutex mutex;
    TailAnalysis result;

    TailAnalyzer (const TailAnalyzer&) = delete;
    TailAnalyzer& operator= (const TailAnalyzer&) = delete;
};

} // namespace zygote::reverb::plugin
