#include "DSP/Core/VectorKernelsImpl.h"

#include "DSP/Core/CpuFeatures.h"

namespace zygote::reverb
{
namespace
{
#if defined(ZYGOTE_SIMD_X64)
    constexpr VectorKernels kBaseline { &kernel::svfCascade<simd::Vec4Sse>, &kernel::complexMultiplyAdd<simd::FloatSse>,
                                         &kernel::butterflies<simd::FloatSse>, &kernel::fftFirstPass<simd::FloatSse>, &kernel::fftPass<simd::FloatSse>, &kernel::realSplit<simd::FloatSse>, &kernel::realMerge<simd::FloatSse>,
                                         &kernel::addScaled<simd::Vec4Sse>, &kernel::dotProduct<simd::Vec4Sse>, &kernel::tapPair<simd::FloatSse>, &kernel::fadeMultiplyAdd<simd::FloatSse>, &kernel::complexFir<simd::FloatSse>, &kernel::blendWeighted<simd::FloatSse>, "SSE2" };
#else
    constexpr VectorKernels kBaseline { &kernel::svfCascade<simd::Vec4Scalar>, &kernel::complexMultiplyAdd<simd::FloatScalar>,
                                         &kernel::butterflies<simd::FloatScalar>, &kernel::fftFirstPass<simd::FloatScalar>, &kernel::fftPass<simd::FloatScalar>, &kernel::realSplit<simd::FloatScalar>, &kernel::realMerge<simd::FloatScalar>,
                                         &kernel::addScaled<simd::Vec4Scalar>, &kernel::dotProduct<simd::Vec4Scalar>, &kernel::tapPair<simd::FloatScalar>, &kernel::fadeMultiplyAdd<simd::FloatScalar>, &kernel::complexFir<simd::FloatScalar>, &kernel::blendWeighted<simd::FloatScalar>, "scalar" };
#endif
} // namespace

const VectorKernels& vectorKernelsBaseline() noexcept { return kBaseline; }

const VectorKernels& vectorKernels() noexcept
{
    static const VectorKernels& best = vectorKernelsAvx2() != nullptr ? *vectorKernelsAvx2() : kBaseline;
    return best;
}

#if ! defined(ZYGOTE_HAS_AVX2_UNITS)
const VectorKernels* vectorKernelsAvx2() noexcept { return nullptr; }
#else
namespace detail { const VectorKernels* vectorKernelsAvx2Unit() noexcept; }
const VectorKernels* vectorKernelsAvx2() noexcept { return cpuHasAvx2() ? detail::vectorKernelsAvx2Unit() : nullptr; }
#endif

} // namespace zygote::reverb
