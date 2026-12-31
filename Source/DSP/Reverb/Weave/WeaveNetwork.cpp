// Late field of v0.7: the memory, its hops, freeze and movement of the woven tail.
#include "DSP/Reverb/Weave/WeaveNetwork.h"

#include "DSP/Core/VectorKernels.h"

#include <algorithm>
#include <cstring>

namespace zygote::reverb
{
namespace
{
    constexpr double kLn10 = 2.302585092994046;
    constexpr double kFadeS = 0.030;              // from one beginning of the tail to the next
    constexpr double kMuteS = 0.025, kLevelS = 0.060;
    constexpr double kDeadNepers = 15.0;          // -130 dB: a block that has faded this far is forgotten
    constexpr float kSilent = 1.0e-9f;            // largest bin of a block that holds nothing
    constexpr double kLiftBendS = 0.020;          // the gain that holds the tail bends into its course over this time
    constexpr double kGovernorCeiling = 0.17;     // mean square of the output the Infinite mode grows to
    constexpr double kLeastGovernor = 0.85;
    constexpr double kFirstGrains = 0.01;         // share of the samples that sound at the very start with full grain
    constexpr double kLiftEndS = 0.040;           // it fades out over this time
    constexpr double kDesignWork = 175.0;         // of one bin, in complex multiplications: a decay time, three exponentials
    constexpr int kPiece = weave::Motion::kStep;
    constexpr double kPeakBetweenBins = 1.12, kHeadPartitions = 2.4; // gain bound

    float* raw (weave::Complex* x) noexcept { return reinterpret_cast<float*> (x); }
    const float* raw (const weave::Complex* x) noexcept { return reinterpret_cast<const float*> (x); }
} // namespace

// ============================================================================ beginning of the tail

void WeaveNetwork::Head::prepare (const weave::Tables& t, double sampleRate)
{
    tables = &t;
    kernels = &vectorKernels();
    unit = t.layout.unit;
    length = t.layout.head;
    firstCount = 2 * unit / kTick - 1;
    secondCount = length / unit - 2;
    int order = 0;
    while ((1 << order) < 2 * unit)
        ++order;
    firstFft.prepare (7);
    secondFft.prepare (order);
    for (auto& k : kernel)
    {
        k.first.assign ((std::size_t) firstCount * 2 * kTick, {});
        k.second.assign ((std::size_t) secondCount * 2 * (std::size_t) unit, {});
    }
    firstMemory.assign (kernel[0].first.size(), {});
    secondMemory.assign (kernel[0].second.size(), {});
    time.assign ((std::size_t) length, {});
    threshold.resize ((std::size_t) length);
    Random rng (0x475241494Eu);
    for (auto& v : threshold)
        v = (float) rng.nextUniform();
    frame.assign (2 * (std::size_t) unit, {});
    sum.assign (2 * (std::size_t) unit, {});
    fadeLength = std::max (1, (int) std::lround (kFadeS * sampleRate));
    empty = true;
    reset();
}

void WeaveNetwork::Head::reset() noexcept
{
    firstAt = secondAt = firstValid = secondValid = 0;
    ready.fill ({});
    if (isBusy())
        buildNow();
}

void WeaveNetwork::Head::build (int step) noexcept
{
    constexpr int kBands = weave::Tables::kHeadBands;
    auto& k = kernel[(std::size_t) (1 - active)];
    if (step == 0)
        std::fill (time.begin(), time.end(), Complex());
    if (step < kBands)
    {
        const Complex* band = tables->headBand (step);
        const double perSample = built.loss[(std::size_t) step], run = std::exp (-16.0 * perSample);
        float within[16];
        for (int i = 0; i < 16; ++i)
            within[i] = (float) std::exp (-perSample * i);
        double g = 1.0;
        for (int u = 0; u < length; u += 16, g *= run)
            for (int i = 0; i < 16; ++i)
                time[(std::size_t) (u + i)] += (float) g * within[i] * band[u + i];
        return;
    }
    step -= kBands;
    if (step == 0)
    {
        if (built.grain > 0.0) // fewer and louder samples at first
            for (int u = 0; u < length; ++u)
            {
                const double share = std::exp (std::log (kFirstGrains) * built.grain * (1.0 - (double) u / length));
                time[(std::size_t) u] = threshold[(std::size_t) u] < share ? time[(std::size_t) u] * (float) (1.0 / std::sqrt (share)) : Complex();
            }
        for (int u = 0; u < kTick; ++u)
            k.reversed[(std::size_t) (kTick - 1 - u)] = time[(std::size_t) u];
        return;
    }
    --step;
    if (step < (firstCount + 1) / 4)
    {
        for (int p = 4 * step; p < std::min (firstCount, 4 * step + 4); ++p)
        {
            Complex* s = k.first.data() + (std::ptrdiff_t) p * 2 * kTick;
            std::copy_n (time.data() + (std::ptrdiff_t) (p + 1) * kTick, kTick, s);
            std::fill_n (s + kTick, kTick, Complex());
            firstFft.forward (s);
        }
        return;
    }
    const int p = step - (firstCount + 1) / 4;
    Complex* s = k.second.data() + (std::ptrdiff_t) p * 2 * unit;
    std::copy_n (time.data() + (std::ptrdiff_t) (p + 2) * unit, unit, s);
    std::fill_n (s + unit, unit, Complex());
    secondFft.forward (s);
}

void WeaveNetwork::Head::buildNow() noexcept
{
    built = wanted;
    for (int s = 0; s < buildSteps(); ++s)
        build (s);
    active = 1 - active;
    building = -1;
    fadeEnd = 0;
    empty = false;
}

double WeaveNetwork::Head::weight (std::int64_t at) const noexcept // of the new kernel
{
    if (at < fadeStart)
        return 0.0;
    return at >= fadeEnd ? 1.0 : softStep ((double) (at - fadeStart) / fadeLength);
}

void WeaveNetwork::Head::near (const Complex* x, Complex* y, int first, int n, std::int64_t now) noexcept
{
    const auto& old = kernel[(std::size_t) active];
    const Complex* from = x - (kTick - 1);
    if (fadeEnd == 0 || now + first + n <= fadeStart)
        kernels->complexFir (raw (y), raw (from), raw (old.reversed.data()), kTick, n);
    else
    {
        alignas (32) std::array<Complex, kTick> a {}, b {};
        kernels->complexFir (raw (a.data()), raw (from), raw (old.reversed.data()), kTick, n);
        kernels->complexFir (raw (b.data()), raw (from), raw (kernel[(std::size_t) (1 - active)].reversed.data()), kTick, n);
        for (int i = 0; i < n; ++i)
            y[i] += a[(std::size_t) i] + (float) weight (now + first + i) * (b[(std::size_t) i] - a[(std::size_t) i]);
    }
    for (int i = 0; i < n; ++i)
        y[i] += ready[(std::size_t) (first + i)];
}

void WeaveNetwork::Head::tick (const Complex* input, int mask, std::int64_t now, Complex* ring, int ringMask, const UnitLift& lift) noexcept
{
    if (fadeEnd > 0 && now >= fadeEnd)
    {
        active = 1 - active;
        fadeEnd = 0;
    }
    // Which kernels are heard between `from` and `to`; the output of the partitions from the memory of one stage.
    auto render = [&] (const ComplexFft<float>& fft, const std::vector<Complex>& memory, int at, int valid, int count, bool second, std::int64_t from, int n, auto&& store) {
        const int size = 2 * n;
        const bool fading = fadeEnd > 0 && from + n > fadeStart, both = fading && from < fadeEnd;
        for (int part = 0; part < (both ? 2 : 1); ++part)
        {
            const int slot = both ? (part == 0 ? active : 1 - active) : (fading ? 1 - active : active);
            const auto& spectra = second ? kernel[(std::size_t) slot].second : kernel[(std::size_t) slot].first;
            std::fill_n (sum.begin(), size, Complex());
            for (int k = 0; k < std::min (count, valid); ++k)
                kernels->complexMultiplyAdd (raw (sum.data()), raw (memory.data() + (std::ptrdiff_t) ((at - k + count) % count) * size), raw (spectra.data() + (std::ptrdiff_t) k * size), size);
            fft.inverse (sum.data());
            for (int i = 0; i < n; ++i)
            {
                double g = 1.0 / size;
                if (both)
                    g *= part == 0 ? 1.0 - weight (from + i) : weight (from + i);
                store (i, sum[(std::size_t) (n + i)] * (float) g);
            }
        }
    };
    auto listen = [&] (const ComplexFft<float>& fft, std::vector<Complex>& memory, int& at, int& valid, int count, int n) {
        at = (at + 1) % count;
        valid = std::min (valid + 1, count);
        Complex* s = memory.data() + (std::ptrdiff_t) at * 2 * n;
        for (int i = 0; i < 2 * n; ++i)
            s[i] = input[(std::size_t) ((now - 2 * n + i) & mask)];
        fft.forward (s);
    };
    listen (firstFft, firstMemory, firstAt, firstValid, firstCount, kTick);
    ready.fill ({});
    render (firstFft, firstMemory, firstAt, firstValid, firstCount, false, now, kTick, [&] (int i, Complex v) { ready[(std::size_t) i] += v; });
    if (now % unit == 0)
    {
        listen (secondFft, secondMemory, secondAt, secondValid, secondCount, unit);
        render (secondFft, secondMemory, secondAt, secondValid, secondCount, true, now + unit, unit, [&] (int i, Complex v) {
            const auto k = (std::size_t) (i / kLiftStep);
            const double g = lift[k] + (lift[k + 1] - lift[k]) * (i % kLiftStep + 0.5) / kLiftStep;
            ring[(std::size_t) ((now + unit + i) & ringMask)] += v * (float) g;
        });
    }

    // The next kernel, a little at a time.
    if (building < 0 && fadeEnd == 0 && ! (wanted == built))
    {
        built = wanted;
        building = 0;
    }
    for (int s = unit > 256 ? 1 : 2; s > 0 && building >= 0; --s)
    {
        build (building++);
        if (building >= buildSteps())
        {
            building = -1;
            fadeStart = (now / unit + 2) * unit; // from there on both stages know it
            fadeEnd = fadeStart + fadeLength;
        }
    }
}

// ================================================================================== preparation

void WeaveNetwork::prepare (double sampleRate) { configure (sampleRate, true); }
void WeaveNetwork::prepareForDesign (double sampleRate) { configure (sampleRate, false); }

void WeaveNetwork::configure (double sampleRate, bool withSignal)
{
    fs = sampleRate;
    tables = weave::Tables::forRate (sampleRate);
    layout = tables->layout;
    boundDirty = true;
    kernels = &vectorKernels();
    const auto size = (std::size_t) layout.size;
    inputMask = ringMask = 2 * layout.size - 1;
    memory.allocate (withSignal ? (std::size_t) (kPartitions + 1) * size : 0);
    woven.allocate (withSignal ? (std::size_t) kPartitions * size : 0);
    input.allocate (withSignal ? 2 * size : 0);
    loopRing.allocate (withSignal ? 2 * size : 0);
    lateRing.allocate (withSignal ? 2 * size : 0);
    running = false;
    weightsDirty = true;
    held = false;
    if (! withSignal)
        return;
    wovenVersion.fill (-1);
    version = 0;
    for (auto* v : { &loss, &entry, &evenShare, &slopeShare })
        v->assign (2 * size, 1.0f);
    sum.assign (size, {});
    edge.resize ((std::size_t) layout.guard);
    for (int i = 0; i < layout.guard; ++i)
        edge[(std::size_t) i] = (float) softStep ((i + 0.5) / layout.guard);
    scratch.assign (size, {});
    loopBins.assign (size, {});
    transform.prepare (tables->fft);
    head.prepare (*tables, fs);
    level.setTimeConstant (kLevelS, fs);
    picture.setTimeConstant (kLevelS, fs);
    mute.setTime (kMuteS, fs);
    movement.prepare (fs);
    reset();
}

void WeaveNetwork::reset (bool clearMemory) noexcept
{
    if (memory.empty())
        return;
    if (clearMemory)
        forEachBuffer ([] (void* p, std::size_t bytes) { std::memset (p, 0, bytes); });
    alive.fill (false);
    faded.fill (0.0);
    enteredWith.fill (-1);
    recentLoss.fill (0.0);
    newest = 0;
    step = Step::Idle;
    workLeft = 0.0;
    now = 0;
    tickPosition = 0;
    loopUntil = 0;
    lastSound = -(1 << 30);
    nearLine.fill ({});
    held = false;
    lifts.fill ({});
    liftNow.fill (1.0);
    liftAhead.fill (1.0);
    governor = 1.0;
    outputPower = 0.0;
    weightsDirty = shapeDirty = true;
    running = false;
    level.snapToTarget();
    picture.snapToTarget();
    turnPicture();
    settle();
    head.reset();
    movement.reset (layoutSeed);
}

// ===================================================================================== settings

void WeaveNetwork::setStructure (const FdnStructure& s) noexcept
{
    structure = s;
    shapeDirty = true;
    // An impulse into one channel leaves with this mean square per sample in each output at time zero: the level of the
    // ring network of v0.6 (its taps give back section / (16 pass) of what goes through a section).
    const double w = 1.0 / std::sqrt (16.0 * std::max (s.passMs * 1.0e-3 * fs, 1.0));
    level.setTarget (w);
    picture.setTarget (s.weaveTurn);
    if (! running)
    {
        level.snapToTarget();
        picture.snapToTarget();
        turnPicture();
    }
}

void WeaveNetwork::turnPicture() noexcept
{
    pictureCos = std::cos (picture.value());
    pictureSin = std::sin (picture.value());
}

void WeaveNetwork::setLines (int lines) noexcept
{
    stages = lines <= 8 ? 3 : (lines <= 16 ? 5 : 7);
    movement.setStages (stages);
}

void WeaveNetwork::setDecay (const DecaySpec& spec) noexcept
{
    if (spec == decay)
        return;
    decay = spec;
    weightsDirty = shapeDirty = boundDirty = true;
}

void WeaveNetwork::setModulation (double depthSamples, double rateHz) noexcept { movement.setDelays (depthSamples, rateHz, ! running); }
void WeaveNetwork::setMotion (double depth01, double rateHz) noexcept { movement.setTurn (depth01, rateHz, ! running); }

double WeaveNetwork::lossToGiveBack() const noexcept
{
    // One gain for all frequencies: that of the middle, unless something else rings much longer (it would grow).
    return 3.0 * kLn10 / fs * std::min (1.0 / timeAt (1000.0), 1.25 / longestTime());
}

double WeaveNetwork::longestTime() const noexcept
{
    double t = timeAt (1000.0);
    for (const double hz : { 31.5, 63.0, 125.0, 250.0, 500.0, 2000.0, 4000.0, 8000.0, 16000.0 })
        t = std::max (t, timeAt (hz));
    for (const auto& b : decay.bands)
        if (b.on)
            t = std::max (t, timeAt (std::clamp (b.freqHz, 20.0, 20000.0)));
    return t;
}

void WeaveNetwork::updateShape() noexcept
{
    shapeDirty = false;
    Head::Shape s;
    s.grain = clamp01 (structure.weaveGrain);
    // Held: what has entered before the hold still decays in here until it has moved on (its output is lifted meanwhile).
    const bool level0 = held && now >= heldFrom;
    if (! level0)
        for (int b = 0; b < weave::Tables::kHeadBands; ++b)
            s.loss[(std::size_t) b] = 3.0 * kLn10 / (fs * timeAt (tables->headCentre[(std::size_t) b]));
    head.setShape (s);
}

void WeaveNetwork::settle() noexcept
{
    if (running || memory.empty())
        return;
    updateShape();
    if (head.isBusy())
        head.buildNow();
}

// =================================================================================== processing

void WeaveNetwork::process (const double* inL, const double* inR, double* outL, double* outR, int n) noexcept
{
    if (memory.empty()) // (prepared for its design only)
    {
        std::fill (outL, outL + n, 0.0);
        std::fill (outR, outR + n, 0.0);
        return;
    }
    if (! running)
        start();
    while (n > 0)
    {
        const int m = std::min (n, kTick - tickPosition);
        const std::int64_t at = now + tickPosition;

        // What enters: the input, unless it is muted, and what comes back from the end of the memory, turned by a
        // quarter: left goes on as right. One turn sounds different from the next, and nothing is lost.
        double l[kTick], r[kTick];
        if (at < loopUntil)
        {
            for (int i = 0; i < m; ++i)
            {
                const auto v = loopRing.data()[(std::size_t) ((at + i) & ringMask)];
                l[i] = -v.imag();
                r[i] = v.real();
            }
        }
        else
            for (int i = 0; i < m; ++i)
                l[i] = r[i] = 0.0;
        double loudest = 0.0;
        Complex* fresh = nearLine.data() + kTick + tickPosition;
        for (int i = 0; i < m; ++i)
        {
            const double g = 1.0 - mute.next();
            l[i] += g * inL[i];
            r[i] += g * inR[i];
            loudest = std::max ({ loudest, std::abs (l[i]), std::abs (r[i]) });
            fresh[i] = { (float) l[i], (float) r[i] };
            input.data()[(std::size_t) ((at + i) & inputMask)] = fresh[i];
        }
        if (loudest > 1.0e-9)
            lastSound = at + m;

        // The beginning of the tail, then its later parts from their rings.
        alignas (32) std::array<Complex, kTick> y {};
        head.near (fresh, y.data(), tickPosition, m, now);
        for (int i = 0; i < m; ++i)
        {
            const auto k = (std::size_t) ((tickPosition + i) / kNearLiftStep);
            const double g = liftNow[k] + (liftNow[k + 1] - liftNow[k]) * ((tickPosition + i) % kNearLiftStep + 0.5) / kNearLiftStep;
            l[i] = g * y[(std::size_t) i].real();
            r[i] = g * y[(std::size_t) i].imag();
        }
        readLate (l, r, tickPosition, m);
        for (int i = 0; i < m; ++i)
        {
            const double g = level.next();
            if (picture.isSmoothing())
            {
                (void) picture.next();
                turnPicture();
            }
            outL[i] = g * (pictureCos * l[i] - pictureSin * r[i]);
            outR[i] = g * (pictureSin * l[i] + pictureCos * r[i]);
            outputPower += 0.5 * (outL[i] * outL[i] + outR[i] * outR[i]);
        }
        inL += m;
        inR += m;
        outL += m;
        outR += m;
        n -= m;
        tickPosition += m;
        if (tickPosition == kTick)
            endTick();
    }
}

void WeaveNetwork::start() noexcept
{
    // The first sound after a reset. A hold that is on already begins with it: nothing is stored that could be held, a frozen
    // input stays shut (else the first tenth of a second would come in and never leave), an open one enters at its full level.
    held = wantsHold();
    heldFrom = 0;
    mute.snap (freezeOn && (freezeMode == FreezeMode::Freeze || freezeMode == FreezeMode::KillInput) ? 1.0 : 0.0);
    if (held)
    {
        shapeDirty = true;
        recentLoss.fill (0.0);
    }
    settle();
    movement.reset (layoutSeed);
    running = true;
}

double WeaveNetwork::liftAt (std::int64_t at) const noexcept
{
    // While a hold begins, what the beginning of the tail still loses is given back; when all of that has gone out, or the hold ends,
    // this fades out.
    double g = 1.0;
    const auto most = (std::int64_t) layout.head, over = (std::int64_t) std::lround (kLiftEndS * fs);
    for (const auto& l : lifts)
    {
        if (l.from < 0 || at <= l.from || l.perSample == 0.0)
            continue;
        const auto t = at - l.from;
        const double full = std::exp (l.perSample * liftCourse ((double) std::min (t, most)));
        const double left = (1.0 - softStep (std::clamp ((double) (t - most) / (double) over, 0.0, 1.0)))
                            * (l.until < 0 ? 1.0 : 1.0 - softStep (std::clamp ((double) (at - l.until) / (double) over, 0.0, 1.0)));
        g *= 1.0 + left * (full - 1.0);
    }
    return g;
}

double WeaveNetwork::liftCourse (double t) const noexcept
{
    // Time for which decay is given back, t samples after the start of a hold: t itself, but for a bend at either end of
    // the first 85 ms (a gain that starts at full slope is a corner, and a corner is a click).
    const double bend = kLiftBendS * fs, most = layout.head;
    auto rise = [] (double x) { return x >= 1.0 ? x - 0.5 : x <= 0.0 ? 0.0 : x * x * x * x * x * (7.0 + x * (-14.0 + x * (10.0 - 2.5 * x))); }; // integral of softStep
    return bend * (rise (t / bend) - rise ((t - (most - bend)) / bend));
}

void WeaveNetwork::endTick() noexcept
{
    std::copy_n (nearLine.data() + kTick, kTick, nearLine.data());
    now += kTick;
    tickPosition = 0;
    // (A freeze shuts the input as long as it holds, and one that is shut already stays so until the hold begins.)
    const bool shut = freezeMode == FreezeMode::Freeze ? held || (freezeOn && mute.getTarget() > 0.5) : freezeOn && freezeMode == FreezeMode::KillInput;
    mute.setTarget (shut ? 1.0 : 0.0);
    if (shapeDirty || (held && now >= heldFrom && now < heldFrom + kTick))
        updateShape();
    if (now % layout.unit == 0)
        fillLift (liftAhead, now + layout.unit, kLiftStep, layout.unit / kLiftStep + 1);
    head.tick (input.data(), inputMask, now, lateRing.data(), ringMask, liftAhead);

    const int inHop = (int) (now % layout.hop);
    if (inHop == 0)
        startHop();
    if (step != Step::Idle) // (ready a little before the end of the hop: the movement reads ahead, the farther the higher the rate)
        runHop ((layout.hop - inHop) / kTick - 1 - layout.unit / 256);
    fillLift (liftNow, now, kNearLiftStep, (int) liftNow.size());

    // What has been read is cleared, a little later: a movement that starts looks back.
    const std::int64_t done = now - layout.unit / 2 - kTick;
    for (int i = 0; i < kTick; ++i)
        lateRing.data()[(std::size_t) ((done + i) & ringMask)] = loopRing.data()[(std::size_t) ((done + i) & ringMask)] = {};
}

void WeaveNetwork::readLate (double* l, double* r, int first, int n) noexcept
{
    // The later part of the tail from its ring, through the movement if there is any. The chain is fed ahead of time
    // by what it takes, so the sound comes out where it belongs.
    const Complex* ring = lateRing.data();
    for (int done = 0; done < n;)
    {
        const int place = (first + done) % kPiece, m = std::min (n - done, kPiece - place);
        const std::int64_t at = now + first + done;
        std::array<Complex, kPiece> x;
        if (place == 0)
        {
            movement.hold (holdModulation && held);
            if (movement.step()) // the chain starts: it hears first what it would have heard
                for (int back = movement.memory(); back > 0;)
                {
                    const int k = std::min (back, kPiece);
                    for (int i = 0; i < k; ++i)
                        x[(std::size_t) i] = ring[(std::size_t) ((at + movement.lead() - back + i) & ringMask)];
                    movement.fill (x.data(), k);
                    back -= k;
                }
        }
        const std::int64_t from = at + (movement.delays() ? movement.lead() : 0);
        for (int i = 0; i < m; ++i)
            x[(std::size_t) i] = ring[(std::size_t) ((from + i) & ringMask)];
        if (movement.delays() || movement.turns())
            movement.process (x.data(), place, m);
        for (int i = 0; i < m; ++i)
        {
            l[done + i] += x[(std::size_t) i].real();
            r[done + i] += x[(std::size_t) i].imag();
        }
        done += m;
    }
}

// ------------------------------------------------------------------------------------ the memory

void WeaveNetwork::enterHold() noexcept
{
    held = shapeDirty = weightsDirty = true;
    if (freezeMode == FreezeMode::Infinite || freezeMode == FreezeMode::NearInfinite)
    {
        heldFrom = now; // (new sound keeps coming in: no lift, the level beginning at once)
        return;
    }
    // Outputs that are already on their way were made with the decay of their time: give it back from here on, never
    // more than they have lost (nothing right after a hold, little when the decay was just made shorter).
    heldFrom = now + layout.head;
    const double liftPerSample = std::min (lossToGiveBack(), *std::min_element (recentLoss.begin(), recentLoss.end()));
    lift = (lift + 1) % (int) lifts.size();
    lifts[(std::size_t) lift] = { now, -1, liftPerSample };
    // (They reach 85 ms and a little further; the new ones take over long before.)
    const int ahead = 2 * layout.size - 2 * layout.unit;
    for (int from = 0; from < ahead; from += kPiece)
    {
        auto gain = [this, liftPerSample] (double t) { return std::exp (std::min (9.0, liftPerSample * (t <= layout.head ? liftCourse (t) : liftCourse (layout.head) + t - layout.head))); };
        const double g0 = gain (from), g1 = gain (from + kPiece);
        for (int k = 0; k < kPiece; ++k)
        {
            const auto i = (std::size_t) ((now + from + k) & ringMask);
            const auto g = (float) (g0 + (g1 - g0) * (k + 0.5) / kPiece);
            lateRing.data()[i] *= g;
            loopRing.data()[i] *= g;
        }
    }
}

void WeaveNetwork::startHop() noexcept
{
    const bool hold = wantsHold();
    phase = Phase::Decay;
    if (hold && ! held)
    {
        enterHold();
        phase = Phase::FirstHeld;
    }
    else if (! hold && held)
    {
        held = false;
        if (auto& l = lifts[(std::size_t) lift]; l.from >= 0 && l.until < 0)
            l.until = now + 2 * layout.unit; // (that far the partitions have been played with it)
        weightsDirty = shapeDirty = true;
    }
    if (held && phase != Phase::FirstHeld)
    {
        phase = Phase::Held;
        heldLoss = freezeMode == FreezeMode::NearInfinite ? std::exp (-3.0 * kLn10 * layout.hop / (fs * 90.0)) : 1.0;
        if (freezeMode == FreezeMode::Infinite)
        {
            const double power = outputPower / layout.hop;
            governor = power > kGovernorCeiling ? std::max (kLeastGovernor, std::sqrt (kGovernorCeiling / power)) : 1.0;
            heldLoss *= governor;
        }
        weightsDirty = true;
    }
    outputPower = 0.0;
    std::rotate (recentLoss.begin(), recentLoss.begin() + 1, recentLoss.end());
    recentLoss.back() = held ? 0.0 : lossToGiveBack();

    newest = (newest + 1) % (kPartitions + 1);
    alive[(std::size_t) newest] = false;
    enteredWith[(std::size_t) newest] = held ? -1 : version + (weightsDirty ? 1 : 0);
    hopAt = now;
    hopStart = now - layout.hop - layout.ramp + layout.head - layout.guard;
    sounding = false;
    step = weightsDirty ? Step::Design : Step::Forward;
    stepAt = 0;
    if (step == Step::Forward)
        transform.beginForward (input.data(), inputMask, hopAt - layout.hop - layout.ramp, tables->window.data(), layout.hop + layout.ramp, slot (newest));

    // Work ahead, in complex multiplications.
    const double n = layout.size, fft = 2.0 * transform.workUnits();
    int living = 0;
    for (int p = 1; p < kPartitions; ++p)
        living += alive[(std::size_t) blockAt (p)] ? 1 : 0;
    workLeft = (weightsDirty ? (phase == Phase::Held ? 0.3 : 0.5 * kDesignWork) * n + 0.7 * n * (living + 1) : 0.0) + fft + 0.5 * n + 1.5 * n * (living + 1) + fft
               + (alive[(std::size_t) blockAt (kPartitions)] ? fft + n : 0.0);
}

void WeaveNetwork::designBins (int begin, int end) noexcept
{
    // x: loss of one hop in nepers. Inside a partition the decay e^(-x v), v = 0 .. 1, is its mean and its slope.
    const int n = layout.size;
    const double perHop = 3.0 * kLn10 * layout.hop / fs, ahead = (double) layout.head / layout.hop;
    for (int k = begin; k < end; ++k)
    {
        // (A hold gives back what the blocks have lost: that is in the weights they had, whatever the decay is now.)
        const double x = phase == Phase::FirstHeld ? -std::log ((double) loss[2 * (std::size_t) k]) : std::clamp (perHop / designed.time (k * fs / n, true), 1.0e-5, 40.0);
        double a, b, even = 1.0, slope = 0.0;
        if (phase == Phase::FirstHeld) // every block at the level it has just now, for good
        {
            a = std::exp (std::min (x * (ahead - 1.5), 9.0));
            b = std::exp (-0.5 * x);
        }
        else
        {
            a = std::exp (-x);
            b = std::exp (-x * ahead);
            even = -std::expm1 (-x) / x;
            slope = x < 0.02 ? -0.5 * x + 0.25 * x * x : 3.0 * (2.0 * (1.0 - a * (1.0 + x)) / (x * x) - even);
            if (k * fs / n > 20.0 && k * fs / n < 20000.0)
                slowest = std::min (slowest, x);
        }
        for (const int i : { k, k == 0 ? 0 : n - k })
        {
            const auto j = 2 * (std::size_t) i;
            loss[j] = loss[j + 1] = (float) a;
            entry[j] = entry[j + 1] = (float) b;
            evenShare[j] = evenShare[j + 1] = (float) even;
            slopeShare[j] = slopeShare[j + 1] = (float) slope;
        }
    }
}

void WeaveNetwork::runHop (int ticksLeft) noexcept
{
    double budget = ticksLeft <= 1 ? 1.0e30 : workLeft / ticksLeft;
    auto spend = [&] (double work) {
        budget -= work;
        workLeft = std::max (0.0, workLeft - work);
    };
    const int n = layout.size;
    while (step != Step::Idle && budget > 0.0)
        switch (step)
        {
            case Step::Design:
            {
                if (phase == Phase::Held)
                {
                    std::fill (loss.begin(), loss.end(), (float) heldLoss);
                    std::fill (entry.begin(), entry.end(), 1.0f);
                    stepAt = n;
                    spend (0.3 * n);
                }
                else
                {
                    if (stepAt == 0 && phase == Phase::Decay)
                    {
                        // One decay for all bins of this hop. What is set from now on is a matter for the next one.
                        slowest = 40.0;
                        designed = decay;
                        weightsDirty = false;
                    }
                    const int end = std::min (n / 2 + 1, stepAt + 64);
                    designBins (stepAt, end);
                    spend (kDesignWork * (end - stepAt));
                    stepAt = end;
                }
                if (stepAt < n / 2 + 1)
                    break;
                weightsDirty = weightsDirty || phase != Phase::Decay; // (a hold is over one day: the weights of the decay again)
                if (phase == Phase::Decay)
                    ++version;
                step = Step::Forward;
                stepAt = 0;
                transform.beginForward (input.data(), inputMask, hopAt - layout.hop - layout.ramp, tables->window.data(), layout.hop + layout.ramp, slot (newest));
                break;
            }
            case Step::Forward:
            {
                const int units = (int) std::min (1.0e6, 0.5 * budget) + 1;
                spend (2.0 * (units - transform.advance (units)));
                if (! transform.isBusy())
                    step = Step::Entry;
                break;
            }
            case Step::Entry:
            {
                Complex* x = slot (newest);
                float largest = 0.0f;
                for (int k = 0; k < n; ++k)
                {
                    x[k] *= entry[2 * (std::size_t) k];
                    largest = std::max ({ largest, std::abs (x[k].real()), std::abs (x[k].imag()) });
                }
                alive[(std::size_t) newest] = largest > kSilent && std::isfinite (largest);
                faded[(std::size_t) newest] = phase == Phase::Decay ? slowest * layout.head / layout.hop : (phase == Phase::FirstHeld ? 0.5 * slowest : 0.0);
                spend (0.5 * n);
                step = Step::Partitions;
                stepAt = 0;
                break;
            }
            case Step::Partitions:
            {
                const int p = stepAt++;
                if (p > kPartitions)
                {
                    step = Step::Inverse;
                    stepAt = 0;
                    break;
                }
                const int block = blockAt (p);
                if (! alive[(std::size_t) block])
                    break;
                Complex* x = slot (block);
                // A hold gives a block back what was taken from it ahead of time, if it entered with today's decay.
                bool lossless = p == 0 || (phase == Phase::Held && heldLoss == 1.0);
                if (phase == Phase::FirstHeld && enteredWith[(std::size_t) block] != version)
                    lossless = true;
                if (! lossless)
                    faded[(std::size_t) block] += phase == Phase::Decay ? slowest
                                                                        : (phase == Phase::FirstHeld ? -slowest * ((double) layout.head / layout.hop - 1.5) : -std::log (heldLoss));
                if (phase != Phase::Decay)
                    enteredWith[(std::size_t) block] = -1;
                if (faded[(std::size_t) block] > kDeadNepers)
                {
                    alive[(std::size_t) block] = false;
                    break;
                }
                if (p == kPartitions)
                {
                    startLoop (x, lossless);
                    step = Step::Loop;
                    spend (n);
                    break;
                }
                const Complex* c = tables->flatOf (p);
                if (phase == Phase::Decay)
                {
                    Complex* w = woven.data() + (std::ptrdiff_t) p * n;
                    if (wovenVersion[(std::size_t) p] != version)
                    {
                        kernels->blendWeighted (raw (w), raw (c), evenShare.data(), raw (tables->slopeOf (p)), slopeShare.data(), n);
                        wovenVersion[(std::size_t) p] = version;
                        spend (0.7 * n);
                    }
                    c = w;
                }
                if (! sounding)
                    std::fill (sum.begin(), sum.end(), Complex());
                sounding = true;
                if (lossless)
                    kernels->complexMultiplyAdd (raw (sum.data()), raw (x), raw (c), n);
                else
                    kernels->fadeMultiplyAdd (raw (x), loss.data(), raw (c), raw (sum.data()), n);
                spend (1.5 * n);
                break;
            }
            case Step::Loop:
            {
                const int units = (int) std::min (1.0e6, 0.5 * budget) + 1;
                spend (2.0 * (units - transform.advance (units)));
                if (! transform.isBusy())
                {
                    step = Step::Inverse;
                    stepAt = 0;
                }
                break;
            }
            case Step::Inverse:
            {
                if (! transform.isBusy())
                {
                    if (stepAt > 0 || ! sounding)
                    {
                        step = Step::Idle;
                        workLeft = 0.0;
                        break;
                    }
                    transform.beginInverse (sum.data(), scratch.data(), lateRing.data(), ringMask, hopStart, edge.data(), layout.guard);
                    ++stepAt;
                }
                const int units = (int) std::min (1.0e6, 0.5 * budget) + 1;
                spend (2.0 * (units - transform.advance (units)));
                break;
            }
            case Step::Idle:
                break;
        }
}

void WeaveNetwork::startLoop (const Complex* x, bool lossless) noexcept
{
    // The block that leaves the memory, one hop older, as sound again: it starts behind the guard of its frame like
    // everything else (a delay of G samples: 32 bins to a turn).
    const int n = layout.size, period = n / layout.guard;
    std::array<Complex, 64> turn;
    for (int k = 0; k < period; ++k)
        turn[(std::size_t) k] = { (float) std::cos (kTwoPi * k / period), (float) -std::sin (kTwoPi * k / period) };
    for (int k = 0; k < n; ++k)
        loopBins[(std::size_t) k] = x[k] * turn[(std::size_t) (k % period)] * (lossless ? 1.0f : loss[2 * (std::size_t) k]);
    transform.beginInverse (loopBins.data(), scratch.data(), loopRing.data(), ringMask, hopStart, edge.data(), layout.guard);
    loopUntil = hopStart + n;
}

// ---------------------------------------------------------------------------------------- queries

double WeaveNetwork::maxLoopGain() const noexcept
{
    if (wantsHold())
        return 1.0 - 1.0e-6;
    return std::min (0.9999, decayGainForT60 (layout.head + (double) kPartitions * layout.hop, longestTime(), fs));
}

double WeaveNetwork::gainBound() const noexcept
{
    // (Asked for with every block of the host: worked out once per hop at most, that is how often the decay can change what is stored.)
    const std::int64_t hop = running ? now / layout.hop : -1;
    if (boundDirty && (! running || hop != boundHop))
    {
        bound = computeBound();
        boundHop = hop;
        boundDirty = false;
    }
    return bound * level.getTarget();
}

double WeaveNetwork::computeBound() const noexcept
{
    // Per part of the spectrum: the partitions can at most add up in phase.
    constexpr int kBands = weave::Tables::kPeakBands;
    double worst = 0.0;
    const double perHop = 3.0 * kLn10 * layout.hop / fs;
    for (int b = 0; b < kBands; ++b)
    {
        double t = 0.0;
        for (const double within : { 0.0, 0.25, 0.5, 0.75, 1.0 })
            t = std::max (t, timeAt (std::max (10.0, (b + within) * 0.5 * fs / kBands)));
        if (b == 0)
            t = std::max (t, longestTime()); // narrow bands low down
        const double a = std::exp (-perHop / t);
        double g = std::pow (a, (double) layout.head / layout.hop), largest = 0.0, together = 0.0;
        for (int p = 0; p < kPartitions; ++p)
        {
            const double peak = tables->flatPeak[(std::size_t) (p * kBands + b)];
            largest = std::max (largest, peak);
            together += g * peak;
            g *= a;
        }
        worst = std::max (worst, (together + kHeadPartitions * largest) / (1.0 - std::min (g, 0.9999)));
    }
    return kPeakBetweenBins * worst;
}

bool WeaveNetwork::isSilent() const noexcept
{
    return now - lastSound > 2 * layout.size + layout.head && now > loopUntil && std::none_of (alive.begin(), alive.end(), [] (bool a) { return a; });
}

} // namespace zygote::reverb
