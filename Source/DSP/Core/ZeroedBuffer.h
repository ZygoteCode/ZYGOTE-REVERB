#pragma once

#include <cstddef>
#include <cstdlib>
#include <new>
#include <utility>

namespace zygote::reverb
{
/** Memory of plain numbers that starts at zero without being written: large blocks come from the
    system already cleared, so a part that is never used costs address space, not memory. */
template <typename T>
class ZeroedBuffer
{
public:
    ZeroedBuffer() = default;
    ZeroedBuffer (const ZeroedBuffer&) = delete;
    ZeroedBuffer& operator= (const ZeroedBuffer&) = delete;
    ZeroedBuffer (ZeroedBuffer&& o) noexcept : p (std::exchange (o.p, nullptr)), n (std::exchange (o.n, 0)) {}
    ZeroedBuffer& operator= (ZeroedBuffer&& o) noexcept
    {
        std::swap (p, o.p);
        std::swap (n, o.n);
        return *this;
    }
    ~ZeroedBuffer() { std::free (p); }

    void allocate (std::size_t count)
    {
        std::free (p);
        p = nullptr;
        n = 0;
        if (count == 0)
            return;
        p = static_cast<T*> (std::calloc (count, sizeof (T)));
        if (p == nullptr)
            throw std::bad_alloc();
        n = count;
    }
    [[nodiscard]] T* data() noexcept { return p; }
    [[nodiscard]] const T* data() const noexcept { return p; }
    [[nodiscard]] std::size_t size() const noexcept { return n; }
    [[nodiscard]] bool empty() const noexcept { return n == 0; }

private:
    T* p = nullptr;
    std::size_t n = 0;
};

} // namespace zygote::reverb
