// Compiled with AVX2 enabled; called only after cpuHasAvx2() (see Core/Simd.h for the rules).
#include "DSP/Core/VectorKernelsImpl.h"

namespace zygote::reverb::detail
{
const VectorKernels* vectorKernelsAvx2Unit() noexcept
{
    static constexpr VectorKernels k { &kernel::svfCascade<simd::Vec4Avx>, &kernel::complexMultiplyAdd<simd::FloatAvx>,
                                         &kernel::butterflies<simd::FloatAvx>, &kernel::fftFirstPass<simd::FloatAvx>, &kernel::fftPass<simd::FloatAvx>, &kernel::realSplit<simd::FloatAvx>, &kernel::realMerge<simd::FloatAvx>,
                                         &kernel::addScaled<simd::Vec4Avx>, &kernel::dotProduct<simd::Vec4Avx>, &kernel::tapPair<simd::FloatAvx>, &kernel::fadeMultiplyAdd<simd::FloatAvx>, &kernel::complexFir<simd::FloatAvx>, &kernel::blendWeighted<simd::FloatAvx>, "AVX2" };
    return &k;
}
} // namespace zygote::reverb::detail
