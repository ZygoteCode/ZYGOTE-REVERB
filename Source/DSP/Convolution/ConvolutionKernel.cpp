#include "DSP/Convolution/ConvolutionKernel.h"

#include "DSP/Core/Fft.h"

#include <algorithm>
#include <cmath>

namespace zygote::reverb
{
int ConvolutionPlan::maxIrSamples (double sampleRate) noexcept
{
    return std::clamp ((int) std::ceil (kMaxIrSeconds * sampleRate), kHeadTaps, kMaxIrSamples);
}

int ConvolutionPlan::partitions (int segment, int length) noexcept
{
    const int begin = kOffset[segment];
    const int end = (segment < kNumSegments - 1) ? std::min (length, kEnd[segment]) : length;
    if (end <= begin)
        return 0;
    return (end - begin + kBlock[segment] - 1) / kBlock[segment];
}

std::unique_ptr<ConvolutionKernel> buildConvolutionKernel (const std::vector<std::vector<float>>& channels, TrueStereoOrder order,
                                                          int maxLength)
{
    if (channels.empty() || channels[0].empty())
        return nullptr;
    const int numChannels = (int) channels.size();
    auto kernel = std::make_unique<ConvolutionKernel>();

    // Path table: (input, output, source channel).
    struct Route
    {
        int input, output, channel;
    };
    std::vector<Route> routes;
    if (numChannels >= 4)
    {
        kernel->trueStereo = true;
        if (order == TrueStereoOrder::LL_LR_RL_RR)
            routes = { { 0, 0, 0 }, { 0, 1, 1 }, { 1, 0, 2 }, { 1, 1, 3 } };
        else
            routes = { { 0, 0, 0 }, { 1, 0, 1 }, { 0, 1, 2 }, { 1, 1, 3 } };
    }
    else if (numChannels >= 2)
        routes = { { 0, 0, 0 }, { 1, 1, 1 } };
    else
        routes = { { 0, 0, 0 }, { 1, 1, 0 } };

    int length = 0;
    for (const auto& r : routes)
        length = std::max (length, (int) channels[(std::size_t) r.channel].size());
    length = std::min (length, std::clamp (maxLength, 1, ConvolutionPlan::kMaxIrSamples));
    kernel->length = length;
    for (int s = 0; s < ConvolutionPlan::kNumSegments; ++s)
        kernel->partitions[(std::size_t) s] = ConvolutionPlan::partitions (s, length);

    RealFft<float> ffts[ConvolutionPlan::kNumSegments];
    for (int s = 0; s < ConvolutionPlan::kNumSegments; ++s)
        ffts[s].prepare ((int) std::lround (std::log2 (2.0 * ConvolutionPlan::kBlock[s])));

    for (const auto& r : routes)
    {
        const auto& h = channels[(std::size_t) r.channel];
        auto tap = [&h, length] (int i) { return (i < (int) h.size() && i < length) ? h[(std::size_t) i] : 0.0f; };
        ConvolutionKernel::Path path;
        path.input = r.input;
        path.output = r.output;
        path.head.resize (ConvolutionPlan::kHeadTaps);
        for (int i = 0; i < ConvolutionPlan::kHeadTaps; ++i)
            path.head[(std::size_t) i] = tap (i);

        for (int s = 0; s < ConvolutionPlan::kNumSegments; ++s)
        {
            const int B = ConvolutionPlan::kBlock[s], P = kernel->partitions[(std::size_t) s];
            auto& spectra = path.spectra[(std::size_t) s];
            spectra.assign ((std::size_t) P * (std::size_t) (B + 1), {});
            std::vector<float> frame ((std::size_t) (2 * B));
            for (int k = 0; k < P; ++k)
            {
                // Partition k: taps [offset + k B, offset + (k+1) B), zero-padded to 2B.
                std::fill (frame.begin(), frame.end(), 0.0f);
                const int start = ConvolutionPlan::kOffset[s] + k * B;
                const int stop = (s < ConvolutionPlan::kNumSegments - 1) ? ConvolutionPlan::kEnd[s] : length;
                for (int i = 0; i < B && start + i < stop; ++i)
                    frame[(std::size_t) i] = tap (start + i);
                ffts[s].forward (frame.data(), spectra.data() + (std::size_t) k * (std::size_t) (B + 1));
            }
        }
        kernel->paths.push_back (std::move (path));
    }
    return kernel;
}

} // namespace zygote::reverb
