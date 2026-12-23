// Compiled with AVX2 enabled; called only after cpuHasAvx2() (see Core/Simd.h for the rules).
#include "DSP/Reverb/FDN/FdnKernelImpl.h"

namespace zygote::reverb
{
const FdnKernels* fdnKernelsAvx2() noexcept
{
    using V = simd::Vec4Avx;
    static const FdnKernels k { &kernel::readAndFilter<V>, &kernel::hadamard<V>, &kernel::addTap<V>, &kernel::mixDown<V>, &kernel::runChain<V>, "AVX2" };
    return &k;
}
} // namespace zygote::reverb
