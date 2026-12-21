#pragma once

#include "DSP/Core/MathUtils.h"

#include <vector>

namespace zygote::reverb
{
/** Circular delay line with a power-of-two buffer (index wrap by mask). Capacity is fixed in
    prepare(), the only place that allocates. Delay 0 is the sample pushed last.

    Fractional reads (docs/MATHEMATICAL_MODEL.md section 2), with d = i + f, 0 <= f < 1:
      linear      (1 - f) x[i] + f x[i+1]                         d >= 0
      hermite     4-point 3rd-order Hermite (Catmull-Rom form)     d >= 1
      lagrange3   4-point 3rd-order Lagrange                       d >= 1
    where x[k] is the sample k pushes ago. Hermite and Lagrange need one sample newer than the
    interpolation interval, hence the 1-sample minimum delay. Sample type T is float for long
    effect buffers (memory) and double for recirculating reverb lines (precision). */
template <typename T>
class DelayLine
{
public:
    void prepare (int maxDelaySamples)
    {
        const int size = nextPowerOfTwo (std::max (4, maxDelaySamples + 4));
        buffer.assign ((std::size_t) size, T (0));
        mask = size - 1;
        write = 0;
        maxDelay = maxDelaySamples;
    }

    /** `clearMemory` false: the caller has already cleared the buffer (forEachBuffer). */
    void reset (bool clearMemory = true) noexcept
    {
        if (clearMemory)
            std::fill (buffer.begin(), buffer.end(), T (0));
        write = 0;
    }

    /** f(pointer, bytes) for the memory a reset has to clear, so that it can be done in slices. */
    template <typename F>
    void forEachBuffer (F&& f) noexcept
    {
        f ((void*) buffer.data(), buffer.size() * sizeof (T));
    }

    void push (double x) noexcept
    {
        write = (write + 1) & mask;
        buffer[(std::size_t) write] = (T) x;
    }

    /** Pushes n samples; afterwards delay d of sample i of the block is read (n - 1 - i + d). */
    template <typename S>
    void push (const S* x, int n) noexcept
    {
        for (int i = 0; i < n; ++i)
            buffer[(std::size_t) ((write + 1 + i) & mask)] = (T) x[i];
        write = (write + n) & mask;
    }

    /** Calls f(x, i, count) for the pieces of the last n samples delayed by d (sample i of the
        block is x[0] of its piece): at most two pieces, contiguous in memory. */
    template <typename F>
    void forEachPiece (int d, int n, F&& f) const noexcept
    {
        const int start = (write - n + 1 - d) & mask, first = std::min (n, (int) buffer.size() - start);
        f (buffer.data() + start, 0, first);
        if (first < n)
            f (buffer.data(), first, n - first);
    }

    [[nodiscard]] double read (int d) const noexcept { return (double) buffer[(std::size_t) ((write - d) & mask)]; }

    [[nodiscard]] double readLinear (double d) const noexcept
    {
        const int i = (int) d;
        const double f = d - i;
        const double x0 = read (i), x1 = read (i + 1);
        return x0 + f * (x1 - x0);
    }

    [[nodiscard]] double readHermite (double d) const noexcept
    {
        const int i = (int) d;
        const double f = d - i;
        const double xm1 = read (i - 1), x0 = read (i), x1 = read (i + 1), x2 = read (i + 2);
        const double c1 = 0.5 * (x1 - xm1);
        const double c2 = xm1 - 2.5 * x0 + 2.0 * x1 - 0.5 * x2;
        const double c3 = 0.5 * (x2 - xm1) + 1.5 * (x0 - x1);
        return ((c3 * f + c2) * f + c1) * f + x0;
    }

    [[nodiscard]] double readLagrange3 (double d) const noexcept
    {
        const int i = (int) d;
        const double f = d - i;
        const double xm1 = read (i - 1), x0 = read (i), x1 = read (i + 1), x2 = read (i + 2);
        const double fm1 = f - 1.0, fm2 = f - 2.0, fp1 = f + 1.0;
        return -f * fm1 * fm2 / 6.0 * xm1 + fp1 * fm1 * fm2 / 2.0 * x0 - fp1 * f * fm2 / 2.0 * x1
               + fp1 * f * fm1 / 6.0 * x2;
    }

    [[nodiscard]] int getMaxDelay() const noexcept { return maxDelay; }
    [[nodiscard]] std::size_t getBufferSize() const noexcept { return buffer.size(); }

private:
    std::vector<T> buffer;
    int mask = 0, write = 0, maxDelay = 0;
};

} // namespace zygote::reverb
