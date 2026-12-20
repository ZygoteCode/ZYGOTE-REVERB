#pragma once

#if defined(__SSE__) || defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 1)
 #include <xmmintrin.h>
 #define ZYGOTE_REVERB_HAS_SSE 1
#endif

namespace zygote::reverb
{
/** Sets flush-to-zero and denormals-are-zero for the lifetime of the object (x86/x64), restoring the
    previous control word afterwards. Recursive reverberators decay towards zero for seconds; without
    this, the decaying state enters the denormal range and the CPU cost can rise by orders of
    magnitude on some processors. */
class ScopedFlushDenormals
{
public:
    ScopedFlushDenormals() noexcept
    {
#if ZYGOTE_REVERB_HAS_SSE
        previous = _mm_getcsr();
        _mm_setcsr (previous | 0x8040u); // FTZ (bit 15) | DAZ (bit 6)
#endif
    }

    ~ScopedFlushDenormals()
    {
#if ZYGOTE_REVERB_HAS_SSE
        _mm_setcsr (previous);
#endif
    }

    ScopedFlushDenormals (const ScopedFlushDenormals&) = delete;
    ScopedFlushDenormals& operator= (const ScopedFlushDenormals&) = delete;

private:
#if ZYGOTE_REVERB_HAS_SSE
    unsigned int previous = 0;
#endif
};

} // namespace zygote::reverb
