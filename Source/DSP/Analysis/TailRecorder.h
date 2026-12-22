#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>
#include <vector>

namespace zygote::reverb
{
/** Records what is left ringing when the input falls silent: the real tail of the material that was
    just played, whatever is in the graph (convolution included). While the input is silent the
    output of the plug-in is the wet signal alone.

    The audio thread owns the buffer while the state is Waiting or Recording, the reader while it
    is Ready: one atomic hands it over, nothing blocks and nothing allocates. */
class TailRecorder
{
public:
    static constexpr double kMaxSeconds = 4.0, kMinSeconds = 0.6;

    /** Not while the audio thread runs. */
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        for (auto& c : data)
            c.assign ((std::size_t) std::ceil (kMaxSeconds * fs), 0.0f);
        length = 0;
        silence = 0.0;
        state.store (State::Waiting);
    }

    /** From the reader's thread. Switching on discards a recording that was finished before. */
    void setEnabled (bool shouldRecord) noexcept
    {
        if (shouldRecord && ! enabled.load (std::memory_order_relaxed))
        {
            auto finished = State::Ready;
            state.compare_exchange_strong (finished, State::Waiting, std::memory_order_acq_rel);
        }
        enabled.store (shouldRecord, std::memory_order_release);
    }

    /** Audio thread, after each block: the peak of the block's input and the output. */
    void process (float inputPeak, const float* left, const float* right, int n) noexcept
    {
        const auto s = state.load (std::memory_order_acquire);
        if (! enabled.load (std::memory_order_acquire) || s == State::Ready || data[0].empty())
        {
            silence = 0.0;
            if (s == State::Recording)
                state.store (State::Waiting, std::memory_order_relaxed); // switched off meanwhile
            return;
        }
        if (inputPeak > kSilence)
        {
            if (s == State::Recording)
                finish();
            silence = 0.0;
            return;
        }
        silence += n / fs;
        if (silence < 0.030)
            return;
        if (s == State::Waiting)
        {
            float peak = 0.0f;
            for (int i = 0; i < n; ++i)
                peak = std::max ({ peak, std::abs (left[i]), std::abs (right[i]) });
            if (peak < kAudible)
                return; // nothing rings
            length = 0;
            state.store (State::Recording, std::memory_order_relaxed);
        }
        const int room = (int) data[0].size() - length, m = std::min (n, room);
        std::copy (left, left + m, data[0].begin() + length);
        std::copy (right, right + m, data[1].begin() + length);
        length += m;
        if (length >= (int) data[0].size())
            finish();
    }

    /** Audio thread, when the engine starts to rest: the tail has died away, a recording is complete. */
    void endOfTail() noexcept
    {
        if (state.load (std::memory_order_acquire) == State::Recording)
            finish();
    }

    /** Any other thread (one reader): copies a finished recording and lets the next one start. */
    bool take (std::vector<std::vector<float>>& channels, double& sampleRate)
    {
        if (state.load (std::memory_order_acquire) != State::Ready)
            return false;
        channels.assign (2, {});
        for (std::size_t c = 0; c < 2; ++c)
            channels[c].assign (data[c].begin(), data[c].begin() + length);
        sampleRate = fs;
        state.store (State::Waiting, std::memory_order_release);
        return true;
    }

private:
    enum class State { Waiting, Recording, Ready };
    static constexpr float kSilence = 1.0e-4f; // -80 dBFS
    static constexpr float kAudible = 3.0e-3f; // -50 dBFS

    void finish() noexcept { state.store (length >= (int) (kMinSeconds * fs) ? State::Ready : State::Waiting, std::memory_order_release); }

    std::vector<float> data[2];
    int length = 0;
    double fs = 48000.0, silence = 0.0;
    std::atomic<bool> enabled { false };
    std::atomic<State> state { State::Waiting };
};
} // namespace zygote::reverb
