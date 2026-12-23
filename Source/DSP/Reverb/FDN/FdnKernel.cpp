#include "DSP/Reverb/FDN/FdnKernel.h"

#include "DSP/Core/CpuFeatures.h"
#include "DSP/Reverb/FDN/FdnKernelImpl.h"

namespace zygote::reverb
{
const FdnKernels& fdnKernelsBaseline() noexcept
{
#if defined(ZYGOTE_SIMD_X64)
    using V = simd::Vec4Sse;
    static const FdnKernels k { &kernel::readAndFilter<V>, &kernel::hadamard<V>, &kernel::addTap<V>, &kernel::mixDown<V>, &kernel::runChain<V>, "SSE2" };
#else
    using V = simd::Vec4Scalar;
    static const FdnKernels k { &kernel::readAndFilter<V>, &kernel::hadamard<V>, &kernel::addTap<V>, &kernel::mixDown<V>, &kernel::runChain<V>, "scalar" };
#endif
    return k;
}

#if ! defined(ZYGOTE_HAS_AVX2_UNITS)
const FdnKernels* fdnKernelsAvx2() noexcept { return nullptr; }
#endif

const FdnKernels& fdnKernels() noexcept
{
    static const FdnKernels& best = (cpuHasAvx2() && fdnKernelsAvx2() != nullptr) ? *fdnKernelsAvx2() : fdnKernelsBaseline();
    return best;
}
} // namespace zygote::reverb
