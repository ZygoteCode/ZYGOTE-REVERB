#pragma once

#include <algorithm>
#include <cstddef>
#include <cstring>

namespace zygote::reverb
{
/** Memory cleared per processed sample when an effect is switched off. Delay memories hold tens of
    megabytes, and clearing them at once would take longer than a short audio block. */
inline constexpr std::size_t kClearBytesPerSample = 2048;

/** Clears the memory listed by forEachBuffer (f) - f (pointer, bytes) for every buffer - from byte
    `done` on, at most `budget` bytes. Returns true when all of it is clean: `done` is then 0 again
    and `budget` holds what was not needed. */
template <typename ForEachBuffer>
bool clearSlice (std::size_t& done, std::size_t& budget, ForEachBuffer&& forEachBuffer) noexcept
{
    const std::size_t from = done, to = done + budget;
    std::size_t start = 0; // of the present buffer within all of them
    forEachBuffer ([&] (void* p, std::size_t bytes) {
        const std::size_t a = std::max (from, start), b = std::min (to, start + bytes);
        if (a < b)
            std::memset (static_cast<char*> (p) + (a - start), 0, b - a);
        start += bytes;
    });
    if (to < start)
    {
        done = to;
        budget = 0;
        return false;
    }
    done = 0;
    budget = to - start;
    return true;
}
} // namespace zygote::reverb
