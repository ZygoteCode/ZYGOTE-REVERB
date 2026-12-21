#include "DSP/Convolution/ConvolutionEngine.h"

#include "DSP/Core/VectorKernels.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace zygote::reverb
{
namespace
{
    constexpr double kFadeS = 0.050;
    constexpr int kEverything = std::numeric_limits<int>::max();

    float* asFloats (std::complex<float>* p) noexcept { return reinterpret_cast<float*> (p); }
    const float* asFloats (const std::complex<float>* p) noexcept { return reinterpret_cast<const float*> (p); }
} // namespace

void ConvolutionEngine::prepare (double sampleRate)
{
    kernels = &vectorKernels();
    plan = ConvolutionPlan::forRate (sampleRate);
    maxLength = ConvolutionPlan::maxIrSamples (sampleRate);
    for (int s = 0; s < kSegments; ++s)
    {
        auto& sh = shared[(std::size_t) s];
        sh.block = plan.block[(std::size_t) s];
        sh.ticks = sh.block / kTick;
        sh.capacity = std::max (1, plan.partitions (s, maxLength));
        sh.fft.prepare ((int) std::lround (std::log2 (2.0 * sh.block)));
        if (ConvolutionPlan::kSpread[s])
            sh.forward.prepare (sh.fft);
        for (auto& f : sh.fdl)
            f.assign ((std::size_t) sh.capacity * (std::size_t) (sh.block + 1), {});
        for (auto& slot : slots)
        {
            auto& seg = slot.seg[(std::size_t) s];
            if (ConvolutionPlan::kSpread[s])
                seg.inverse.prepare (sh.fft);
            for (int c = 0; c < 2; ++c)
            {
                seg.acc[(std::size_t) c].assign ((std::size_t) (sh.block + 1), {});
                seg.current[(std::size_t) c].assign ((std::size_t) sh.block, 0.0f);
                seg.pending[(std::size_t) c].assign ((std::size_t) sh.block, 0.0f);
            }
        }
    }
    // The input windows are read in slices during the first ticks after a boundary: twice the
    // longest window keeps their samples in the ring that long.
    const int size = 4 * plan.block[kSegments - 1];
    historyMask = size - 1;
    for (auto& h : history)
        h.assign ((std::size_t) size, 0.0f);
    frame.assign ((std::size_t) (2 * plan.block[0]), 0.0f);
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

void ConvolutionEngine::clearSlot (Slot& slot, bool clearMemory) noexcept
{
    for (auto& seg : slot.seg)
    {
        for (int c = 0; c < 2 && clearMemory; ++c)
        {
            std::fill (seg.current[(std::size_t) c].begin(), seg.current[(std::size_t) c].end(), 0.0f);
            std::fill (seg.pending[(std::size_t) c].begin(), seg.pending[(std::size_t) c].end(), 0.0f);
        }
        seg.jobItem = seg.jobItems = 0;
        seg.jobActive = false;
        seg.boundaries = 0;
    }
}

void ConvolutionEngine::resetState (bool clearMemory) noexcept
{
    for (auto& sh : shared)
    {
        sh.fdlHead = 0;
        sh.tick = 0;
        sh.valid = 0;
        sh.windowEnd = 0;
        sh.fed = false;
    }
    if (clearMemory)
        for (auto& h : history)
            std::fill (h.begin(), h.end(), 0.0f);
    historyPos = 0;
    for (auto& l : line)
        l.fill (0.0f);
    tickPos = 0;
    for (auto& slot : slots)
        clearSlot (slot, clearMemory);
    inputSeen = false;
}

void ConvolutionEngine::reset (bool clearMemory) noexcept
{
    if (incoming >= 0)
    {
        // Nothing to fade from after a reset: the newest kernel takes over directly.
        slots[(std::size_t) active].kernel = nullptr;
        slotKernel[active].store (nullptr);
        active = incoming;
        incoming = -1;
    }
    resetState (clearMemory);
    fading = false;
    fade = 1.0;
    startGain = 1.0;
}

void ConvolutionEngine::setKernel (const ConvolutionKernel* kernel) noexcept
{
    if (kernel == getKernel() || (kernel != nullptr && ! (kernel->plan == plan)))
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

int ConvolutionEngine::partitionsOf (const Slot& slot, int s) const noexcept
{
    // A kernel longer than this engine's capacity is cut at the capacity (never read past the FDL).
    return slot.kernel == nullptr ? 0 : std::min (slot.kernel->partitions[(std::size_t) s], shared[(std::size_t) s].capacity);
}

bool ConvolutionEngine::isWarm (const Slot& slot) const noexcept
{
    // Segment 0 is valid after its first boundary; spread segments after their second (the job
    // started at the first one is installed at the second). Unused segments, and a null kernel
    // (silence), need no warm-up.
    for (int s = 0; s < kSegments; ++s)
        if (partitionsOf (slot, s) > 0 && slot.seg[(std::size_t) s].boundaries < (ConvolutionPlan::kSpread[s] ? 2 : 1))
            return false;
    return true;
}

void ConvolutionEngine::slotOutput (const Slot& slot, double* outL, double* outR, int n) const noexcept
{
    double* const out[2] = { outL, outR };
    std::fill (outL, outL + n, 0.0);
    std::fill (outR, outR + n, 0.0);
    if (slot.kernel == nullptr)
        return;
    for (const auto& path : slot.kernel->paths)
    {
        const float* x = line[(std::size_t) path.input].data() + tickPos;
        double* y = out[path.output];
        for (int i = 0; i < n; ++i)
            y[i] += kernels->dotProduct (path.headReversed.data(), x + i, kHead);
    }
    for (int s = 0; s < kSegments; ++s)
    {
        if (partitionsOf (slot, s) == 0)
            continue;
        const int at = shared[(std::size_t) s].tick * kTick + tickPos;
        for (int c = 0; c < 2; ++c)
        {
            const float* x = slot.seg[(std::size_t) s].current[(std::size_t) c].data() + at;
            for (int i = 0; i < n; ++i)
                out[c][i] += x[i];
        }
    }
}

void ConvolutionEngine::multiplyAdd (Slot& slot, int s, int partition, int path, int firstBin, int bins) noexcept
{
    const auto& sh = shared[(std::size_t) s];
    if (partition >= sh.valid)
        return; // input older than the last reset: zero
    const auto& p = slot.kernel->paths[(std::size_t) path];
    const auto B1 = (std::size_t) (sh.block + 1);
    const auto ring = (std::size_t) ((sh.fdlHead - partition + sh.capacity) % sh.capacity);
    kernels->complexMultiplyAdd (asFloats (slot.seg[(std::size_t) s].acc[(std::size_t) p.output].data() + firstBin),
                                 asFloats (sh.fdl[(std::size_t) p.input].data() + ring * B1 + firstBin),
                                 asFloats (p.spectra[(std::size_t) s].data() + (std::size_t) partition * B1 + firstBin), bins);
}

void ConvolutionEngine::runItems (Slot& slot, int s, int until) noexcept
{
    // Items run slice by slice of the spectra, over all partitions and paths in each slice, so the
    // accumulator slice stays in the first-level cache.
    auto& seg = slot.seg[(std::size_t) s];
    const int B1 = shared[(std::size_t) s].block + 1, paths = (int) slot.kernel->paths.size();
    const int perSlice = partitionsOf (slot, s) * paths;
    for (; seg.jobItem < until; ++seg.jobItem)
    {
        const int slice = seg.jobItem / perSlice, item = seg.jobItem % perSlice;
        const int first = slice * kBinsPerItem, bins = std::min (kBinsPerItem, B1 - first);
        if (item == 0)
            for (auto& a : seg.acc)
                std::fill (a.begin() + first, a.begin() + first + bins, std::complex<float> {});
        multiplyAdd (slot, s, item / paths, item % paths, first, bins);
    }
}

void ConvolutionEngine::shortSegment() noexcept
{
    auto& sh = shared[0];
    const int B = sh.block, B1 = B + 1;
    sh.fdlHead = (sh.fdlHead + 1) % sh.capacity;
    const int start = historyPos - 2 * B + 1; // the last 2B samples
    for (int c = 0; c < 2; ++c)
    {
        for (int i = 0; i < 2 * B; ++i)
            frame[(std::size_t) i] = history[(std::size_t) c][(std::size_t) ((start + i) & historyMask)];
        sh.fft.forward (frame.data(), sh.fdl[(std::size_t) c].data() + (std::size_t) sh.fdlHead * (std::size_t) B1);
    }
    sh.valid = std::min (sh.valid + 1, sh.capacity);
    for (auto& slot : slots)
    {
        const int partitions = partitionsOf (slot, 0);
        if (partitions == 0)
            continue;
        auto& seg = slot.seg[0];
        seg.jobItem = 0;
        runItems (slot, 0, partitions * (int) slot.kernel->paths.size()); // one slice: B + 1 < kBinsPerItem
        for (int c = 0; c < 2; ++c)
        {
            sh.fft.inverse (seg.acc[(std::size_t) c].data(), frame.data());
            std::copy (frame.begin() + B, frame.end(), seg.current[(std::size_t) c].begin()); // valid half (overlap-save)
        }
        ++seg.boundaries;
    }
}

void ConvolutionEngine::boundary (int s) noexcept
{
    auto& sh = shared[(std::size_t) s];
    sh.fdlHead = (sh.fdlHead + 1) % sh.capacity;
    sh.windowEnd = historyPos;
    sh.fed = true;
    for (auto& slot : slots)
    {
        const int partitions = partitionsOf (slot, s);
        if (partitions == 0)
            continue;
        // The block computed during the last period becomes audible; a new job starts.
        auto& seg = slot.seg[(std::size_t) s];
        std::swap (seg.current, seg.pending);
        seg.jobActive = true;
        seg.jobItem = 0;
        seg.jobItems = partitions * (int) slot.kernel->paths.size() * ((sh.block + 1 + kBinsPerItem - 1) / kBinsPerItem);
        ++seg.boundaries;
    }
}

void ConvolutionEngine::spreadWork (int s) noexcept
{
    auto& sh = shared[(std::size_t) s];
    if (! sh.fed)
        return;
    const int S = sh.slice(), t = sh.tick;
    const int units = (sh.forward.workUnits() + S - 1) / S;
    if (t < 2 * S)
    {
        // Input FFTs of the window that ended at the boundary: left, then right.
        const int c = t / S;
        if (t % S == 0)
            sh.forward.beginForward (history[(std::size_t) c].data(), historyMask, sh.windowEnd - 2 * sh.block + 1,
                                     sh.fdl[(std::size_t) c].data() + (std::size_t) sh.fdlHead * (std::size_t) (sh.block + 1));
        sh.forward.advance (t % S == S - 1 ? kEverything : units);
        if (t == 2 * S - 1)
            sh.valid = std::min (sh.valid + 1, sh.capacity);
        return;
    }
    const int macTicks = sh.ticks - 4 * S;
    for (auto& slot : slots)
    {
        auto& seg = slot.seg[(std::size_t) s];
        if (slot.kernel == nullptr || ! seg.jobActive)
            continue;
        if (t < sh.ticks - 2 * S)
        {
            runItems (slot, s, (int) ((long long) seg.jobItems * (t - 2 * S + 1) / macTicks));
            continue;
        }
        const int c = (t - (sh.ticks - 2 * S)) / S, step = (t - (sh.ticks - 2 * S)) % S;
        if (step == 0)
            seg.inverse.beginInverse (seg.acc[(std::size_t) c].data(), seg.pending[(std::size_t) c].data());
        seg.inverse.advance (step == S - 1 ? kEverything : units);
        if (t == sh.ticks - 1)
            seg.jobActive = false;
    }
}

void ConvolutionEngine::tick() noexcept
{
    tickPos = 0;
    for (auto& l : line)
        std::copy (l.begin() + kTick, l.begin() + kTick + kHead - 1, l.begin());
    shortSegment();
    for (int s = 1; s < kSegments; ++s)
    {
        auto& sh = shared[(std::size_t) s];
        if (++sh.tick == sh.ticks)
        {
            sh.tick = 0;
            boundary (s);
        }
        spreadWork (s);
    }
    if (incoming >= 0 && ! fading && isWarm (slots[(std::size_t) incoming]))
        fading = true;
}

void ConvolutionEngine::process (const double* inL, const double* inR, double* outL, double* outR, int numSamples) noexcept
{
    const double* const in[2] = { inL, inR };
    if (slots[(std::size_t) active].kernel == nullptr && incoming < 0)
    {
        // Idle: no kernel, no work. A kernel installed later starts from a cleared state.
        for (int i = 0; i < numSamples; ++i)
        {
            inputSeen = inputSeen || inL[i] != 0.0 || inR[i] != 0.0;
            outL[i] = outR[i] = 0.0;
        }
        return;
    }
    for (int done = 0; done < numSamples;)
    {
        const int n = std::min (numSamples - done, kTick - tickPos);
        for (int c = 0; c < 2; ++c)
        {
            const double* x = in[c] + done;
            float* l = line[(std::size_t) c].data() + (kHead - 1) + tickPos;
            auto& h = history[(std::size_t) c];
            for (int i = 0; i < n; ++i)
            {
                l[i] = (float) x[i];
                h[(std::size_t) ((historyPos + 1 + i) & historyMask)] = l[i];
                inputSeen = inputSeen || x[i] != 0.0;
            }
        }
        double* const oL = outL + done;
        double* const oR = outR + done;
        slotOutput (slots[(std::size_t) active], oL, oR, n);
        if (incoming >= 0 && fading)
        {
            double nl[kTick], nr[kTick];
            slotOutput (slots[(std::size_t) incoming], nl, nr, n);
            for (int i = 0; i < n; ++i)
            {
                oL[i] = fade < 1.0 ? oL[i] + fade * (nl[i] - oL[i]) : nl[i];
                oR[i] = fade < 1.0 ? oR[i] + fade * (nr[i] - oR[i]) : nr[i];
                fade = std::min (1.0, fade + fadeStep);
            }
            if (fade >= 1.0)
            {
                slots[(std::size_t) active].kernel = nullptr;
                slotKernel[active].store (nullptr);
                active = incoming;
                incoming = -1;
                fading = false;
            }
        }
        for (int i = 0; i < n && startGain < 1.0; ++i)
        {
            oL[i] *= startGain;
            oR[i] *= startGain;
            startGain = std::min (1.0, startGain + fadeStep);
        }
        historyPos = (historyPos + n) & historyMask;
        tickPos += n;
        done += n;
        if (tickPos == kTick)
            tick();
    }
}

} // namespace zygote::reverb
