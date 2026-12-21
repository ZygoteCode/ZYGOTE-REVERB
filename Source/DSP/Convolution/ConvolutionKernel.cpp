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

ConvolutionPlan ConvolutionPlan::forRate (double sampleRate) noexcept
{
    ConvolutionPlan p;
    const int largest = sampleRate <= 50000.0 ? 8192 : (sampleRate <= 100000.0 ? 16384 : kMaxBlock);
    p.block[3] = largest;
    p.offset[3] = 2 * largest;
    return p;
}

int ConvolutionPlan::partitions (int segment, int length) const noexcept
{
    const auto s = (std::size_t) segment;
    const int last = std::min (length, end (segment));
    return last <= offset[s] ? 0 : (last - offset[s] + block[s] - 1) / block[s];
}

std::unique_ptr<ConvolutionKernel> buildConvolutionKernel (const std::vector<std::vector<float>>& channels, TrueStereoOrder order,
                                                          double sampleRate, int maxLength)
{
    if (channels.empty() || channels[0].empty())
        return nullptr;
    const int numChannels = (int) channels.size();
    auto kernel = std::make_unique<ConvolutionKernel>();
    const auto plan = ConvolutionPlan::forRate (sampleRate);
    kernel->plan = plan;
    if (maxLength <= 0)
        maxLength = ConvolutionPlan::maxIrSamples (sampleRate);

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
        kernel->partitions[(std::size_t) s] = plan.partitions (s, length);

    RealFft<float> ffts[ConvolutionPlan::kNumSegments];
    for (int s = 0; s < ConvolutionPlan::kNumSegments; ++s)
        if (kernel->partitions[(std::size_t) s] > 0)
            ffts[s].prepare ((int) std::lround (std::log2 (2.0 * plan.block[(std::size_t) s])));

    for (const auto& r : routes)
    {
        const auto& h = channels[(std::size_t) r.channel];
        auto tap = [&h, length] (int i) { return (i < (int) h.size() && i < length) ? h[(std::size_t) i] : 0.0f; };
        ConvolutionKernel::Path path;
        path.input = r.input;
        path.output = r.output;
        path.headReversed.resize (ConvolutionPlan::kHeadTaps);
        for (int i = 0; i < ConvolutionPlan::kHeadTaps; ++i)
            path.headReversed[(std::size_t) (ConvolutionPlan::kHeadTaps - 1 - i)] = tap (i);

        for (int s = 0; s < ConvolutionPlan::kNumSegments; ++s)
        {
            const int B = plan.block[(std::size_t) s], P = kernel->partitions[(std::size_t) s];
            auto& spectra = path.spectra[(std::size_t) s];
            spectra.assign ((std::size_t) P * (std::size_t) (B + 1), {});
            std::vector<float> frame ((std::size_t) (2 * B));
            for (int k = 0; k < P; ++k)
            {
                // Partition k: taps [offset + k B, offset + (k+1) B), zero-padded to 2B.
                std::fill (frame.begin(), frame.end(), 0.0f);
                const int start = plan.offset[(std::size_t) s] + k * B;
                const int stop = std::min (plan.end (s), length);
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
