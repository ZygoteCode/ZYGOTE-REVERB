#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>

namespace zygote::reverb
{
/** v0.5 live analyser feed: the last kSize samples (mono) of the input, the wet bus and the output,
    written by the audio thread without locks and read by the editor (a read can mix samples of two
    blocks: fine for a display). */
class SpectrumTap
{
public:
    static constexpr int kSize = 32768; // power of two; 0.17 s at 192 kHz
    enum Signal
    {
        Input,
        Wet,
        Output,
        kSignals
    };

    template <typename T>
    void push (int signal, const T* l, const T* r, int n) noexcept
    {
        auto& ring = rings[(std::size_t) signal];
        auto w = written[(std::size_t) signal].load (std::memory_order_relaxed);
        for (int i = 0; i < n; ++i, ++w)
            ring[(std::size_t) (w & kMask)].store (0.5f * (float) (l[i] + (r != nullptr ? r[i] : l[i])), std::memory_order_relaxed);
        written[(std::size_t) signal].store (w, std::memory_order_release);
    }

    void pushSilence (int signal, int n) noexcept
    {
        auto& ring = rings[(std::size_t) signal];
        auto w = written[(std::size_t) signal].load (std::memory_order_relaxed);
        for (int i = 0; i < n; ++i, ++w)
            ring[(std::size_t) (w & kMask)].store (0.0f, std::memory_order_relaxed);
        written[(std::size_t) signal].store (w, std::memory_order_release);
    }

    /** v0.5 assistant: appends to `out` every sample written since `from` (at most kSize; a reader
        that falls behind loses the oldest) and moves `from` to the newest. Start with -1: nothing is appended.
        Returns how many were lost. */
    template <typename Vector>
    std::int64_t appendSince (int signal, std::int64_t& from, Vector& out) const
    {
        const auto& ring = rings[(std::size_t) signal];
        const auto w = written[(std::size_t) signal].load (std::memory_order_acquire);
        if (from >= 0)
            for (auto i = std::max (from, w - kSize); i < w; ++i)
                out.push_back (ring[(std::size_t) (i & kMask)].load (std::memory_order_relaxed));
        const auto lost = from >= 0 ? std::max<std::int64_t> (0, w - kSize - from) : 0;
        from = w;
        return lost;
    }

    /** Copies the newest `n` samples (oldest first). */
    void latest (int signal, float* out, int n) const noexcept
    {
        n = std::min (n, kSize);
        const auto& ring = rings[(std::size_t) signal];
        const auto w = written[(std::size_t) signal].load (std::memory_order_acquire);
        for (int i = 0; i < n; ++i)
            out[i] = ring[(std::size_t) ((w - n + i) & kMask)].load (std::memory_order_relaxed);
    }

private:
    static constexpr std::int64_t kMask = kSize - 1;
    std::array<std::array<std::atomic<float>, kSize>, kSignals> rings {};
    std::array<std::atomic<std::int64_t>, kSignals> written {}; // samples so far
};

} // namespace zygote::reverb
