#pragma once

#include <algorithm>
#include <array>
#include <atomic>

namespace zygote::reverb
{
/** v0.5 live analyser feed: the last kSize samples (mono) of the input, the wet bus and the output,
    written by the audio thread without locks and read by the editor (a read can mix samples of two
    blocks: fine for a display). */
class SpectrumTap
{
public:
    static constexpr int kSize = 8192; // power of two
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
        int w = write[(std::size_t) signal].load (std::memory_order_relaxed);
        for (int i = 0; i < n; ++i)
        {
            ring[(std::size_t) w].store (0.5f * (float) (l[i] + (r != nullptr ? r[i] : l[i])), std::memory_order_relaxed);
            w = (w + 1) & (kSize - 1);
        }
        write[(std::size_t) signal].store (w, std::memory_order_release);
    }

    /** v0.5 assistant: appends to `out` every sample written since `from` (at most kSize; a reader
        that falls behind loses the oldest) and moves `from` to the newest. */
    template <typename Vector>
    void appendSince (int signal, int& from, Vector& out) const
    {
        const auto& ring = rings[(std::size_t) signal];
        const int w = write[(std::size_t) signal].load (std::memory_order_acquire);
        int count = (w - from) & (kSize - 1);
        if (from < 0)
            count = 0;
        for (int i = 0; i < count; ++i)
            out.push_back (ring[(std::size_t) ((w - count + i) & (kSize - 1))].load (std::memory_order_relaxed));
        from = w;
    }

    /** Copies the newest `n` samples (oldest first). */
    void latest (int signal, float* out, int n) const noexcept
    {
        n = std::min (n, kSize);
        const auto& ring = rings[(std::size_t) signal];
        const int w = write[(std::size_t) signal].load (std::memory_order_acquire);
        for (int i = 0; i < n; ++i)
            out[i] = ring[(std::size_t) ((w - n + i) & (kSize - 1))].load (std::memory_order_relaxed);
    }

private:
    std::array<std::array<std::atomic<float>, kSize>, kSignals> rings {};
    std::array<std::atomic<int>, kSignals> write {};
};

} // namespace zygote::reverb
