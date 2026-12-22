#pragma once

#include "DSP/Analysis/TailAnalysis.h"
#include "DSP/Analysis/TailRecorder.h"
#include "DSP/Convolution/ConvolutionNode.h"
#include "Plugin/ParameterLayout.h"

#include <array>
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>

namespace zygote::reverb::plugin
{
/** Analyses tails for persistent resonances on a worker thread (docs/SMART.md section 6): the
    impulse response of a setting (ConvolutionManager::renderCapture: wet bus only, with the
    convolution node when its data is given), or a tail recorded from the audio (TailRecorder).
    Nothing touches the audio thread. The GUI polls getSerial() and reads getResult(). */
class TailAnalyzer
{
public:
    TailAnalyzer() = default;
    ~TailAnalyzer();

    using Convolution = std::shared_ptr<const PreparedConvolution>;

    /** Message thread. Returns false (and does nothing) while an analysis is running. */
    bool request (const std::array<float, kMaxParameters>& values, double tempoBpm, double sampleRate, Convolution convolution = {});
    /** Same for the last recorded tail; false also when there is no new recording. */
    bool requestRecorded (TailRecorder& recorder, std::uint64_t settingHash);
    /** True when the published result comes from recorded audio. */
    [[nodiscard]] bool isFromAudio() const noexcept { return fromAudio.load (std::memory_order_acquire); }
    [[nodiscard]] bool isBusy() const noexcept { return busy.load (std::memory_order_acquire); }
    /** Incremented each time a result is published. */
    [[nodiscard]] std::uint64_t getSerial() const noexcept { return serial.load (std::memory_order_acquire); }
    [[nodiscard]] TailAnalysis getResult() const;
    /** Hash of the parameter values the published result was computed from. */
    [[nodiscard]] std::uint64_t getAnalysedHash() const noexcept { return analysedHash.load (std::memory_order_acquire); }
    /** FNV-1a hash of a set of parameter values and of the IR in use (tells whether the setting
        changed since). */
    static std::uint64_t hashValues (const std::array<float, kMaxParameters>& values, const Convolution& convolution = {}) noexcept;

    /** The work itself (tests and tools): render, then analyse. */
    static TailAnalysis analyse (const std::array<float, kMaxParameters>& values, double tempoBpm, double sampleRate,
                                 const PreparedConvolution* convolution = nullptr, const std::function<bool()>& cancelled = {});

private:
    void publish (TailAnalysis a, std::uint64_t hash, bool recorded);

    std::thread worker;
    std::atomic<bool> fromAudio { false };
    std::atomic<bool> busy { false }, stopping { false };
    std::atomic<std::uint64_t> serial { 0 }, analysedHash { 0 };
    mutable std::mutex mutex;
    TailAnalysis result;

    TailAnalyzer (const TailAnalyzer&) = delete;
    TailAnalyzer& operator= (const TailAnalyzer&) = delete;
};

} // namespace zygote::reverb::plugin
