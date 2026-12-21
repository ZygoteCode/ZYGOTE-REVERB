#include "DSP/Core/CpuFeatures.h"

#if defined(_MSC_VER) && defined(_M_X64)
 #include <intrin.h>
#endif

namespace zygote::reverb
{
namespace
{
    bool detect() noexcept
    {
#if defined(_MSC_VER) && defined(_M_X64)
        int r[4] {};
        __cpuid (r, 0);
        if (r[0] < 7)
            return false;
        __cpuid (r, 1);
        const bool osxsave = (r[2] & (1 << 27)) != 0, avx = (r[2] & (1 << 28)) != 0;
        if (! osxsave || ! avx || (_xgetbv (0) & 0x6) != 0x6) // the OS must save the YMM registers
            return false;
        __cpuidex (r, 7, 0);
        return (r[1] & (1 << 5)) != 0;
#elif (defined(__GNUC__) || defined(__clang__)) && defined(__x86_64__)
        return __builtin_cpu_supports ("avx2");
#else
        return false;
#endif
    }
} // namespace

bool cpuHasAvx2() noexcept
{
    static const bool has = detect();
    return has;
}
} // namespace zygote::reverb
