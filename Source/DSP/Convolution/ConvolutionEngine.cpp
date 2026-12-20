#include "DSP/Convolution/ConvolutionEngine.h"

#include <algorithm>
#include <cmath>

namespace zygote::reverb
{
namespace
{
    constexpr double kFadeS = 0.050;
} // namespace

void ConvolutionEngine::prepare (double sampleRate)
{
    maxLength = ConvolutionPlan::maxIrSamples (sampleRate);
    for (int s = 0; s < kSegments; ++s)
    {
        auto& sh = shared[(std::size_t) s];
        sh.block = ConvolutionPlan::kBlock[s];
        sh.capacity = std::max (1, ConvolutionPlan::maxPartitions (s, maxLength));
        sh.fft.prepare ((int) std::lround (std::log2 (2.0 * sh.block)));
        sh.frame.assign ((std::size_t) (2 * sh.block), 0.0f);
        for (auto& f : sh.fdl)
            f.assign ((std::size_t) sh.capacity * (std::size_t) (sh.block + 1), {});
        for (auto& slot : slots)
        {
            auto& seg = slot.seg[(std::size_t) s];
            for (int c = 0; c < 2; ++c)
            {
                seg.acc[(std::size_t) c].assign ((std::size_t) (sh.block + 1), {});
                seg.current[(std::size_t) c].assign ((std::size_t) sh.block, 0.0f);
                seg.pending[(std::size_t) c].assign ((std::size_t) sh.block, 0.0f);
            }
        }
    }
    for (auto& h : history)
        h.assign ((std::size_t) kHistory, 0.0f);
    fadeStep = 1.0 / (kFadeS * sampleRate);
    // Kernels are built for one sample rate: a (re)prepared engine starts without one.
    for (int i = 0; i < 2; ++i)
    {
        slots[(std::size_t) i].kernel = nullptr;
        slotKernel[i].store (nullptr);
    }
    active = 0;
    incoming = -1;
    reset();
}

void ConvolutionEngine::clearSlot (Slot& slot) noexcept
{
    for (auto& seg : slot.seg)
    {
        for (int c = 0; c < 2; ++c)
        {
            std::fill (seg.acc[(std::size_t) c].begin(), seg.acc[(std::size_t) c].end(), std::complex<float> {});
            std::fill (seg.current[(std::size_t) c].begin(), seg.current[(std::size_t) c].end(), 0.0f);
            std::fill (seg.pending[(std::size_t) c].begin(), seg.pending[(std::size_t) c].end(), 0.0f);
        }
        seg.jobItem = seg.jobItems = 0;
        seg.jobActive = false;
        seg.leftDone = false;
        seg.boundaries = 0;
    }
}

void ConvolutionEngine::resetState() noexcept
{
    for (auto& sh : shared)
    {
        sh.fdlHead = 0;
        sh.counter = 0;
        sh.valid = 0;
        sh.windowEnd = 0;
        sh.fftPending = 0;
    }
    for (auto& h : history)
        std::fill (h.begin(), h.end(), 0.0f);
    historyPos = 0;
    for (auto& h : head)
        h.fill (0.0f);
    headPos = 0;
    for (auto& slot : slots)
        clearSlot (slot);
    inputSeen = false;
}

void ConvolutionEngine::reset() noexcept
{
    if (incoming >= 0)
    {
        // Nothing to fade from after a reset: the newest kernel takes over directly.
        slots[(std::size_t) active].kernel = nullptr;
        slotKernel[active].store (nullptr);
        active = incoming;
        incoming = -1;
    }
    resetState();
    fading = false;
    fade = 1.0;
    startGain = 1.0;
}

void ConvolutionEngine::setKernel (const ConvolutionKernel* kernel) noexcept
{
    if (kernel == getKernel())
        return;
    const bool idle = slots[(std::size_t) active].kernel == nullptr && incoming < 0;
    if (idle || ! inputSeen)
    {
        // Nothing audible to fade from: start from a cleared input state, exact from here on.
        // If input was already flowing, a 50 ms fade-in avoids a step.
        const bool fadeIn = inputSeen && kernel != nullptr;
        for (int i = 0; i < 2; ++i)
        {
            slots[(std::size_t) i].kernel = nullptr;
            slotKernel[i].store (nullptr);
        }
        resetState();
        active = 0;
        incoming = -1;
        fading = false;
        fade = 1.0;
        slots[0].kernel = kernel;
        slotKernel[0].store (kernel);
        startGain = fadeIn ? 0.0 : 1.0;
        return;
    }
    // Running: warm up in the other slot (a null kernel is silence), then crossfade.
    const int target = (incoming >= 0) ? incoming : 1 - active;
    clearSlot (slots[(std::size_t) target]);
    slots[(std::size_t) target].kernel = kernel;
    slotKernel[target].store (kernel);
    incoming = target;
    fading = false;
    fade = 0.0;
}

const ConvolutionKernel* ConvolutionEngine::getKernel() const noexcept
{
    return incoming >= 0 ? slots[(std::size_t) incoming].kernel : slots[(std::size_t) active].kernel;
}

bool ConvolutionEngine::isInUse (const ConvolutionKernel* kernel) const noexcept
{
    return kernel != nullptr && (slotKernel[0].load() == kernel || slotKernel[1].load() == kernel);
}

bool ConvolutionEngine::isWarm (const Slot& slot) const noexcept
{
    if (slot.kernel == nullptr)
        return true; // silence needs no warm-up
    // Segment 0 is valid after its first boundary; spread segments after their second (the job
    // started at the first one is installed at the second). Unused segments are always valid.
    for (int s = 0; s < kSegments; ++s)
    {
        if (slot.kernel->partitions[(std::size_t) s] == 0)
            continue;
        const int needed = ConvolutionPlan::kSpread[s] ? 2 : 1;
        if (slot.seg[(std::size_t) s].boundaries < needed)
            return false;
    }
    return true;
}

void ConvolutionEngine::slotOutput (const Slot& slot, double& outL, double& outR) const noexcept
{
    double y[2] = { 0.0, 0.0 };
    if (slot.kernel == nullptr)
    {
        outL = outR = 0.0;
        return;
    }
    for (const auto& path : slot.kernel->paths)
    {
        const float* x = head[(std::size_t) path.input].data() + headPos;
        const float* h = path.head.data();
        double acc = 0.0;
        for (int m = 0; m < kHead; ++m)
            acc += (double) h[m] * (double) x[m];
        y[path.output] += acc;
    }
    for (int s = 0; s < kSegments; ++s)
    {
        const int i = shared[(std::size_t) s].counter;
        y[0] += slot.seg[(std::size_t) s].current[0][(std::size_t) i];
        y[1] += slot.seg[(std::size_t) s].current[1][(std::size_t) i];
    }
    outL = y[0];
    outR = y[1];
}

void ConvolutionEngine::macItem (Slot& slot, int s, int item) noexcept
{
    const auto& sh = shared[(std::size_t) s];
    const int numPaths = (int) slot.kernel->paths.size();
    const int k = item / numPaths;           // partition
    if (k >= sh.valid)
        return;                              // input older than the last reset: zero
    const auto& path = slot.kernel->paths[(std::size_t) (item % numPaths)];
    const int B1 = sh.block + 1;
    const int ring = (sh.fdlHead - k + sh.capacity) % sh.capacity;
    const float* x = reinterpret_cast<const float*> (sh.fdl[(std::size_t) path.input].data() + (std::size_t) ring * (std::size_t) B1);
    const float* h = reinterpret_cast<const float*> (path.spectra[(std::size_t) s].data() + (std::size_t) k * (std::size_t) B1);
    float* a = reinterpret_cast<float*> (slot.seg[(std::size_t) s].acc[(std::size_t) path.output].data());
    for (int b = 0; b < B1; ++b)
    {
        const float xr = x[2 * b], xi = x[2 * b + 1], hr = h[2 * b], hi = h[2 * b + 1];
        a[2 * b] += xr * hr - xi * hi;
        a[2 * b + 1] += xr * hi + xi * hr;
    }
}

void ConvolutionEngine::finishChannel (Slot& slot, int s, int c, std::array<std::vector<float>, 2>& destination) noexcept
{
    auto& sh = shared[(std::size_t) s];
    auto& seg = slot.seg[(std::size_t) s];
    const int B = sh.block;
    sh.fft.inverse (seg.acc[(std::size_t) c].data(), sh.frame.data());
    std::copy (sh.frame.begin() + B, sh.frame.end(), destination[(std::size_t) c].begin()); // valid half (overlap-save)
    std::fill (seg.acc[(std::size_t) c].begin(), seg.acc[(std::size_t) c].end(), std::complex<float> {});
}

void ConvolutionEngine::inputFft (int s, int c, int windowEnd) noexcept
{
    auto& sh = shared[(std::size_t) s];
    const int B = sh.block, B1 = B + 1;
    const int start = windowEnd - 2 * B + 1; // the last 2B samples up to the boundary sample
    for (int i = 0; i < 2 * B; ++i)
        sh.frame[(std::size_t) i] = history[(std::size_t) c][(std::size_t) ((start + i) & (kHistory - 1))];
    sh.fft.forward (sh.frame.data(), sh.fdl[(std::size_t) c].data() + (std::size_t) sh.fdlHead * (std::size_t) B1);
}

void ConvolutionEngine::boundary (int s) noexcept
{
    auto& sh = shared[(std::size_t) s];
    sh.fdlHead = (sh.fdlHead + 1) % sh.capacity;
    if (! ConvolutionPlan::kSpread[s])
    {
        inputFft (s, 0, historyPos);
        inputFft (s, 1, historyPos);
        sh.valid = std::min (sh.valid + 1, sh.capacity);
    }
    else
    {
        sh.windowEnd = historyPos; // the input FFTs follow at B/32 and 2B/32
        sh.fftPending = 2;
    }

    for (auto& slot : slots)
    {
        if (slot.kernel == nullptr || slot.kernel->partitions[(std::size_t) s] == 0)
            continue;
        auto& seg = slot.seg[(std::size_t) s];
        // A kernel longer than this engine's capacity is cut at the capacity (never read past the FDL).
        const int items = std::min (slot.kernel->partitions[(std::size_t) s], sh.capacity) * (int) slot.kernel->paths.size();
        if (! ConvolutionPlan::kSpread[s])
        {
            for (int m = 0; m < items; ++m)
                macItem (slot, s, m);
            finishChannel (slot, s, 0, seg.current);
            finishChannel (slot, s, 1, seg.current);
        }
        else
        {
            // The block computed during the last period becomes audible; a new job starts.
            std::swap (seg.current, seg.pending);
            seg.jobActive = true;
            seg.leftDone = false;
            seg.jobItem = 0;
            seg.jobItems = items;
        }
        ++seg.boundaries;
    }
}

void ConvolutionEngine::process (double inL, double inR, double& outL, double& outR) noexcept
{
    if (slots[(std::size_t) active].kernel == nullptr && incoming < 0)
    {
        // Idle: no kernel, no work. A kernel installed later starts from a cleared state.
        outL = outR = 0.0;
        inputSeen = inputSeen || inL != 0.0 || inR != 0.0;
        return;
    }

    // 1. Input histories (circular for the FFT windows, mirrored for the head FIR).
    historyPos = (historyPos + 1) & (kHistory - 1);
    history[0][(std::size_t) historyPos] = (float) inL;
    history[1][(std::size_t) historyPos] = (float) inR;
    headPos = (headPos + kHead - 1) % kHead;
    head[0][(std::size_t) headPos] = head[0][(std::size_t) (headPos + kHead)] = (float) inL;
    head[1][(std::size_t) headPos] = head[1][(std::size_t) (headPos + kHead)] = (float) inR;
    inputSeen = inputSeen || inL != 0.0 || inR != 0.0;

    // 2. Output of the audible slot(s).
    outL = outR = 0.0;
    auto& act = slots[(std::size_t) active];
    slotOutput (act, outL, outR);
    if (incoming >= 0 && fading)
    {
        double nl = 0.0, nr = 0.0;
        slotOutput (slots[(std::size_t) incoming], nl, nr);
        outL += fade * (nl - outL);
        outR += fade * (nr - outR);
    }
    if (startGain < 1.0)
    {
        outL *= startGain;
        outR *= startGain;
        startGain = std::min (1.0, startGain + fadeStep);
    }

    // 3. Spread segments: input FFTs, multiply-accumulate items and output IFFTs at separate instants.
    for (int s = 0; s < kSegments; ++s)
    {
        if (! ConvolutionPlan::kSpread[s])
            continue;
        auto& sh = shared[(std::size_t) s];
        const int B = sh.block, position = sh.counter;
        if (sh.fftPending == 2 && position >= B / 32)
        {
            inputFft (s, 0, sh.windowEnd);
            sh.fftPending = 1;
        }
        else if (sh.fftPending == 1 && position >= 2 * B / 32)
        {
            inputFft (s, 1, sh.windowEnd);
            sh.fftPending = 0;
            sh.valid = std::min (sh.valid + 1, sh.capacity);
        }
        if (sh.fftPending != 0)
            continue; // the newest partition is not ready yet: no item runs before it
        const int macStart = 3 * B / 32, macSpan = 26 * B / 32, leftAt = 30 * B / 32, rightAt = 31 * B / 32;
        for (auto& slot : slots)
        {
            auto& seg = slot.seg[(std::size_t) s];
            if (slot.kernel == nullptr || ! seg.jobActive)
                continue;
            const long long M = std::max (1, seg.jobItems);
            while (seg.jobItem < seg.jobItems && macStart + ((long long) seg.jobItem * macSpan) / M <= position)
                macItem (slot, s, seg.jobItem++);
            if (! seg.leftDone && position >= leftAt)
            {
                while (seg.jobItem < seg.jobItems)
                    macItem (slot, s, seg.jobItem++);
                finishChannel (slot, s, 0, seg.pending);
                seg.leftDone = true;
            }
            else if (seg.leftDone && position >= rightAt)
            {
                finishChannel (slot, s, 1, seg.pending);
                seg.jobActive = false;
            }
        }
    }

    // 4. Block boundaries.
    for (int s = 0; s < kSegments; ++s)
    {
        auto& sh = shared[(std::size_t) s];
        if (++sh.counter == sh.block)
        {
            sh.counter = 0;
            boundary (s);
        }
    }

    // 5. Kernel switch: warm-up of the incoming slot, then a 50 ms crossfade.
    if (incoming >= 0)
    {
        if (! fading && isWarm (slots[(std::size_t) incoming]))
            fading = true;
        if (fading)
        {
            fade = std::min (1.0, fade + fadeStep);
            if (fade >= 1.0)
            {
                act.kernel = nullptr;
                slotKernel[active].store (nullptr);
                active = incoming;
                incoming = -1;
                fading = false;
            }
        }
    }
}

} // namespace zygote::reverb
