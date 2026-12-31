#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <utility>
#include <vector>

namespace zygote::reverb::plugin
{
/** Settings on trial (v0.7): heard in place of what some controls say, while the assistant has settings compared. The controls stay where
    they are, so a session saved meanwhile, an undo step or an automation knows nothing of the trial, and to end it leaves no trace. A
    control that moves meanwhile, by hand or by the host, belongs to its user again and is heard as it is.

    play() on the message thread, stop() on any, apply() on the audio thread and wherever else the setting that is heard is wanted. No
    locks: play() fills one table after the other, and a reader has long left the one that comes round again. */
class Audition
{
public:
    static constexpr int kMost = 64;

    /** `values` (index in params::specs(), plain value) instead of `own`, the values of all controls now. */
    void play (const std::vector<std::pair<int, float>>& values, const std::vector<float>& own) noexcept
    {
        next = (next + 1) % kTables;
        auto& t = tables[(std::size_t) next];
        const int count = std::min ((int) values.size(), kMost);
        for (int k = 0; k < count; ++k)
        {
            auto& e = t.entries[(std::size_t) k];
            const auto [index, value] = values[(std::size_t) k];
            e.index.store (index, std::memory_order_relaxed);
            e.own.store (own[(std::size_t) index], std::memory_order_relaxed);
            e.instead.store (value, std::memory_order_relaxed);
        }
        t.count.store (count, std::memory_order_relaxed);
        current.store (next, std::memory_order_release);
    }
    void stop() noexcept { current.store (-1, std::memory_order_release); }
    [[nodiscard]] bool isOn() const noexcept { return current.load (std::memory_order_acquire) >= 0; }

    /** Replaces the values of the controls that nobody has moved since. */
    void apply (float* values) const noexcept
    {
        const int now = current.load (std::memory_order_acquire);
        if (now < 0)
            return;
        const auto& t = tables[(std::size_t) now];
        for (int k = 0; k < t.count.load (std::memory_order_relaxed); ++k)
        {
            const auto& e = t.entries[(std::size_t) k];
            if (auto& v = values[e.index.load (std::memory_order_relaxed)]; v == e.own.load (std::memory_order_relaxed))
                v = e.instead.load (std::memory_order_relaxed);
        }
    }

private:
    struct Entry
    {
        std::atomic<int> index { 0 };
        std::atomic<float> own { 0.0f }, instead { 0.0f };
    };
    struct Table
    {
        std::atomic<int> count { 0 };
        std::array<Entry, (std::size_t) kMost> entries;
    };
    static constexpr int kTables = 8;
    std::array<Table, (std::size_t) kTables> tables;
    std::atomic<int> current { -1 };
    int next = 0;
};
} // namespace zygote::reverb::plugin
