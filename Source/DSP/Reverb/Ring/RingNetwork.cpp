// Late field of v0.6: preparation, configurations, transitions and processing of the ring network.
#include "DSP/Reverb/Ring/RingNetwork.h"

#include "DSP/Reverb/FDN/FractionalInterpolator.h"

#include <cstring>

namespace zygote::reverb
{
namespace
{
    constexpr double kFreezeGain = 1.0 - 1.0e-6;
    constexpr double kLoopLimit = 0.9995;
    constexpr double kMostAhead = 1.2589254117941673; // +2 dB
    constexpr double kFadeS = 0.030;        // from one configuration to the next ...
    constexpr double kLayoutFadeS = 0.100;  // ... when lines are added or dropped (these take their sound with them)
    constexpr double kFreezeFadeS = 0.060;
    constexpr double kShimmerFadeS = 0.040;
    constexpr double kRateGlideS = 0.060;
    constexpr double kLinesPerSecond = 3000.0;     // decay-EQ designs while the network runs
    constexpr std::size_t kClearPerBlock = 16384;  // bytes of a dropped line's memory
    constexpr double kGovernorCeiling = 0.05;      // mean square per line held by the Infinite mode
    constexpr int kModInterval = 32;               // control period of the LFOs
    constexpr double kEarlyTaps = 5.0, kEarlyTapsS = 0.100; // the first sections get this many times more taps, fading with time
    constexpr double kIrregular = 0.12, kTapJitter = 0.25;  // of the steps between the taps, and of their beginning
    constexpr double kApart = 0.12;                         // difference between the two sections of a layer
    constexpr int kB = RingNetwork::kBlock;
    constexpr double kMotionMaxRad = 0.25 * kPi;
    constexpr double kLn10 = 2.302585092994046;
    // Rate factors of the layers (incommensurate).
    constexpr double kMotionRatio[16] = { 1.00, 1.31, 0.77, 1.17, 0.89, 1.43, 0.69, 1.07, 0.83, 1.23, 0.73, 1.37, 0.95, 1.13, 0.81, 1.29 };

    /** Lines of each decay slope: all; halves; half, quarter, quarter. */
    int groupLayout (int lines, int slopes, int (&first)[3], int (&size)[3]) noexcept
    {
        const int groups = std::clamp (slopes, 1, 3);
        first[0] = 0;
        size[0] = groups == 1 ? lines : lines / 2;
        first[1] = lines / 2;
        size[1] = groups == 2 ? lines / 2 : lines / 4;
        first[2] = 3 * lines / 4;
        size[2] = lines / 4;
        return groups;
    }

    void setShelf (FdnBlock::Shelf& s, std::size_t i, const BiquadCoefficients& c) noexcept
    {
        s.b0[i] = c.b0;
        s.b1[i] = c.b1;
        s.b2[i] = c.b2;
        s.a1[i] = c.a1;
        s.a2[i] = c.a2;
    }
} // namespace

// ---------------------------------------------------------------------------------- preparation

void RingNetwork::prepare (double sampleRate, double maxDelaySeconds) { configure (sampleRate, maxDelaySeconds, true); }
void RingNetwork::prepareForDesign (double sampleRate, double maxDelaySeconds) { configure (sampleRate, maxDelaySeconds, false); }

void RingNetwork::configure (double sampleRate, double maxDelaySeconds, bool withSignal)
{
    fs = sampleRate;
    kernels = &fdnKernels();
    maxLineDelay = (int) std::ceil (maxDelaySeconds * fs) + 8;
    lineSize = nextPowerOfTwo (std::max (4 * kB, maxLineDelay + kB + FdnBlock::kTaps));
    storeSize = nextPowerOfTwo ((int) std::ceil (kMaxStoreS * fs) + 2 * kB);
    lineMemory.allocate (withSignal ? (std::size_t) kMaxLines * (std::size_t) (lineSize + FdnBlock::kGuard) : 0);
    storeMemory.allocate (withSignal ? (std::size_t) kMaxLines * (std::size_t) (storeSize + kB) : 0);
    designer.prepare (fs);
    (void) interpolator::averageLossDb (true, 0.0); // builds the static curves off the audio thread
    for (auto& v : voices)
    {
        v.block.mask = lineSize - 1;
        v.block.table = interpolator::table().data();
        v.block.polyphase = true;
    }
    Random spread (0x6D0Du);
    for (std::size_t i = 0; i < lfos.size(); ++i)
    {
        lfos[i].prepare (fs / kModInterval);
        lfos[i].setShape (LfoShape::SmoothRandom);
        rateSpread[i] = 0.8 + 0.4 * spread.nextUniform(); // decorrelated rates
    }
    modRateNow.setTimeConstant (kRateGlideS, fs / kModInterval);
    motionRateNow.setTimeConstant (kRateGlideS, fs / kB);
    freezeStep = 1.0 / (kFreezeFadeS * fs);
    aGovernor = onePoleCoefficient (0.25, fs / kB);
    governor.setTimeConstant (0.060, fs);
    for (std::size_t k = 0; k < shifters.size(); ++k)
    {
        shifters[k].prepare (fs, 0.055 + 0.005 * (double) k);
        shifters[k].setPhase (0.618034 * (double) k);
        shifters[k].setSoft (true);
        shifterAmount[k].setTimeConstant (kShimmerFadeS, fs);
    }
    shiftersTuned = false;
    running = false;
    stale = true;
    pending = false;
    stage = Stage::Idle;
    linesUsed = 0; // (the memory is new, hence silent)
    setShimmer (shimmer);
    reset();
}

void RingNetwork::reset (bool clearMemory) noexcept
{
    if (clearMemory && ! lineMemory.empty())
        forEachBuffer ([] (void* p, std::size_t bytes) { std::memset (p, 0, bytes); });
    if (stale || pending || building || stage != Stage::Idle)
        buildNow();
    running = false;
    for (auto& v : voices)
        clearFilters (v);
    for (int c = 0; c < 2; ++c)
    {
        std::fill (std::begin (inBlock[c]), std::end (inBlock[c]), 0.0);
        std::fill (std::begin (outBlock[c]), std::end (outBlock[c]), 0.0);
    }
    position = 0;
    writeIndex = lineSize - 1; // the first block is written at 0
    storeWrite = 0;
    linesUsed = wantedLines;
    cleanFrom = wantedLines;
    cleaned = 0;
    restartModulators();
    holdFade = (freezeOn && freezeMode != FreezeMode::KillInput) ? 1.0 : 0.0;
    muteFade = (freezeOn && (freezeMode == FreezeMode::Freeze || freezeMode == FreezeMode::KillInput)) ? 1.0 : 0.0;
    holdGoal = holdFade;
    muteGoal = muteFade;
    governor.snap (1.0);
    heldPower = 0.0;
    for (int k = 0; k < (int) shifters.size(); ++k)
    {
        clearMemory ? shifters[(std::size_t) k].reset() : shifters[(std::size_t) k].restart();
        shifterAmount[(std::size_t) k].snap (k < wantedLines / 4 ? shimmerShare (k, wantedLines) : 0.0);
        shifterIdle[(std::size_t) k] = false; // its memory is empty
    }
}

void RingNetwork::restartModulators() noexcept
{
    // The same course after every reset: a render repeats itself to the last bit.
    modRateNow.snap (modRate);
    motionRateNow.snap (motionRate);
    Random r (layoutSeed);
    for (std::size_t i = 0; i < lfos.size(); ++i)
    {
        lfos[i].setRate (modRate * rateSpread[i]);
        const std::uint64_t low = r.nextUInt(), high = r.nextUInt();
        lfos[i].setSeed (low | (high << 32));
        lfos[i].reset (r.nextUniform());
        modCurrent[i] = lfos[i].value();
        modStep[i] = 0.0;
    }
    modCounter = 0;
    for (std::size_t k = 0; k < motionPhase.size(); ++k)
    {
        motionPhase[k] = std::fmod (2.0 * kPi * 0.618034 * (double) k, 2.0 * kPi);
        motionSin0[k] = motionSin1[k] = std::sin (motionPhase[k]);
    }
}

// ------------------------------------------------------------------------------------- settings

void RingNetwork::changed() noexcept
{
    if (running || building)
        pending = true;
    else
        stale = true; // built by setDecay(), settle(), prepareSome(), reset() or the first block
}

void RingNetwork::setDelayLengths (const double* samples, int count) noexcept
{
    const int n = supportedLines (count);
    bool same = n == wantedLines;
    for (int i = 0; i < n; ++i)
    {
        const double length = samples[std::min (i, count - 1)];
        same = same && nominal[(std::size_t) i] == length;
        nominal[(std::size_t) i] = length;
    }
    wantedLines = n;
    if (! same)
        changed();
}

void RingNetwork::setStructure (const FdnStructure& s) noexcept
{
    if (s == structure)
        return;
    structure = s;
    changed();
}

void RingNetwork::setSeed (std::uint64_t seed) noexcept
{
    if (seed == layoutSeed)
        return;
    layoutSeed = seed;
    changed();
}

void RingNetwork::setDecay (const DecaySpec& spec) noexcept
{
    if (! (spec == decay))
    {
        decay = spec;
        changed();
    }
    settle();
}

void RingNetwork::setModulation (double depthSamples, double rateHz) noexcept
{
    modRate = rateHz;
    modRateNow.setTarget (rateHz);
    const double depth = std::clamp (depthSamples, 0.0, 400.0);
    if (depth == modDepth)
        return;
    modDepth = depth;
    changed();
}

void RingNetwork::setMotion (double depth01, double rateHz) noexcept
{
    motionRate = std::clamp (rateHz, 0.01, 10.0);
    motionRateNow.setTarget (motionRate);
    if (clamp01 (depth01) == motion)
        return;
    motion = clamp01 (depth01);
    changed();
}

void RingNetwork::setShimmer (const ShimmerSettings& s) noexcept
{
    ShimmerSettings wanted = s;
    wanted.amount = clamp01 (s.amount);
    if (wanted == shimmer && shiftersTuned)
        return;
    const bool voicing = wanted.semitones != shimmer.semitones || wanted.cutoffHz != shimmer.cutoffHz || ! shiftersTuned;
    shimmer = wanted;
    shiftersTuned = true;
    if (voicing)
        for (auto& v : shifters)
        {
            v.setRatio (std::exp2 (std::clamp (s.semitones, -24.0, 24.0) / 12.0));
            v.setCutoff (s.cutoffHz);
        }
    changed(); // the shifted path is longer and has its own mean loss
}

void RingNetwork::settle() noexcept
{
    if (! running && stale && ! inSlices)
        buildNow();
}

int RingNetwork::linesDue (const Voice& v, int samples) noexcept
{
    if (! v.spec.hasDecayEq())
        return v.lines;
    designShare += kLinesPerSecond * samples / fs; // as many per second at any sample rate
    const int due = (int) designShare;
    designShare -= due;
    return due;
}

bool RingNetwork::prepareSome (int samples) noexcept
{
    auto& v = voices[(std::size_t) active];
    if (! building)
    {
        if (running || ! stale)
        {
            inSlices = false;
            return true;
        }
        layOut (v);
        stale = false;
        building = true; // (what is set from here on waits, as in a network that runs)
        designCursor = 0;
        designShare = 0.0;
    }
    for (int due = linesDue (v, samples); due > 0 && designCursor < v.lines; --due)
        designLine (v, designCursor++);
    if (designCursor < v.lines)
        return false;
    updateBound (v);
    building = inSlices = false;
    return true;
}

void RingNetwork::setFreezeMode (FreezeMode m) noexcept
{
    if (m == freezeMode)
        return;
    const bool losses = m == FreezeMode::NearInfinite || freezeMode == FreezeMode::NearInfinite;
    freezeMode = m;
    if (losses) // the held loop has another gain
        changed();
}

double RingNetwork::slopeRatio (int slope) const noexcept
{
    return structure.slopes > 1 ? std::clamp (structure.slopeTime[(std::size_t) slope], 0.02, 50.0) : 1.0;
}

// -------------------------------------------------------------------------------- configurations

void RingNetwork::layOut (Voice& v) const noexcept
{
    const int n = wantedLines;
    int first[3], size[3];
    const int groups = groupLayout (n, structure.slopes, first, size);
    v.lines = v.block.lines = v.chain.lines = n;
    v.spec = decay;
    v.modDepth = modDepth;
    v.motion = motion;
    v.nearInfinite = freezeMode == FreezeMode::NearInfinite;
    const double reference = std::max (structure.passMs * 1.0e-3 * fs, 1.0);
    const double longestStore = std::min (kMaxStoreS * fs, (double) (storeSize - 2 * kB));
    const double storeLo = std::clamp (structure.storeMinMs * 1.0e-3 * fs, (double) kB + 1.0, longestStore);
    const double storeHi = std::clamp (structure.storeMaxMs * 1.0e-3 * fs, storeLo, longestStore);
    const double wantedG = std::clamp (structure.allpass, 0.0, 0.95);
    Random rng (layoutSeed ^ 0x52494E47u);
    auto sign = [&rng] { return rng.nextUniform() < 0.5 ? -1.0 : 1.0; };
    for (auto& gains : v.in)
        gains.fill (0.0);
    v.numTaps = 0;
    const int tapBudget = n >= 32 ? kMaxTaps : (n >= 16 ? 96 : 64);
    for (int group = 0; group < groups; ++group)
    {
        const int f = first[group], count = size[group];
        const double ratio = slopeRatio (group);
        // Each group takes its share of the input energy; the short end of its chain is where it enters.
        for (int c = 0; c < 2; ++c)
            v.in[c][(std::size_t) (f + c)] = std::sqrt ((double) count / n);
        double total = 0.0;
        for (int k = 0; k < count; ++k)
        {
            const auto i = (std::size_t) (f + k);
            // Every group gets lengths from the whole range: the first takes the even ones, the others share the odd ones.
            const int source = groups == 1 ? k : (group == 0 ? 2 * k : (groups == 2 ? 2 * k + 1 : 4 * k + (group == 1 ? 1 : 3)));
            v.slope[i] = group;
            v.ratio[i] = ratio;
            v.feeds[i] = f + (k + kLanes) % count;
            v.length[i] = std::clamp (nominal[(std::size_t) source], kMinDelay, (double) (maxLineDelay - 4) - modDepth);
            const double place = std::clamp ((k + 0.7 * (rng.nextUniform() - 0.5)) / (count - 1), 0.0, 1.0);
            v.store[i] = (int) std::lround (storeLo * std::pow (storeHi / storeLo, place)) | 1;
        }
        for (int k = 0; k + 1 < count; k += kLanes)
        {
            // Both sections of a layer take nearly the same time, so that their taps can stand at the same steps, but
            // not quite: sounds that arrived together would leave by one lane only.
            const auto i = (std::size_t) (f + k), j = i + 1;
            const double mean = 0.5 * (v.store[i] + v.store[j]), section = 0.5 * (v.length[i] + v.length[j]) + mean;
            const double apart = kApart * (0.6 + 0.8 * rng.nextUniform());
            const double side = sign(); // (after `apart`: the seeds were chosen with this order)
            const double half = 0.5 * (v.length[j] - v.length[i] + side * apart * section);
            const double most = std::min (longestStore, std::max (mean, 2.0 * mean - storeLo));
            v.store[i] = (int) std::lround (std::clamp (mean + half, storeLo, most)) | 1;
            v.store[j] = (int) std::lround (std::clamp (mean - half, storeLo, most)) | 1;
        }
        for (int k = 0; k < count; ++k)
        {
            const auto i = (std::size_t) (f + k);
            v.storeDecay[i].design (decay, ratio, v.store[i], v.length[i] + v.store[i], fs);
            total += v.length[i] + v.store[i];
        }
        double level = 1.0;
        if (groups > 1)
        {
            const double db = structure.slopeLevelDb[(std::size_t) group];
            level = db <= -119.0 ? 0.0 : dbToAmplitude (db);
        }
        // The energy a tail returns is (sum of the squared tap weights) x T60 / (length of the chain).
        const double energy = level * level * total * n / (count * 16.0 * reference);
        for (int k = 0; k < count; ++k)
        {
            const auto i = (std::size_t) (f + k);
            const double s = sign(), flip = sign();
            // (its echoes, g apart by the delay of the all-pass, may not outlast a band that the decay EQ shortens)
            double g = wantedG;
            if (decay.hasDecayEq())
                for (const double hz : DecaySpec::kGraphicCentres)
                    if (hz > 50.0 && hz < 12000.0)
                        g = std::min (g, dbToAmplitude (-60.0 * v.store[i] / (fs * decay.time (hz) * ratio) - v.storeDecay[i].lossDb (hz, fs)));
            const double t = std::sqrt (1.0 - g * g);
            v.chain.through[i] = flip * s * g;
            v.chain.stored[i] = flip * t;
            v.chain.keep[i] = t;
            v.chain.back[i] = -s * g;
            v.chain.gain[i] = v.storeDecay[i].gain;
            setShelf (v.chain.tone, i, v.storeDecay[i].tone);

            v.pass[i] = v.length[i] + v.store[i];
            v.extraGain[i] = 1.0;
            if (i % 4 == 1 && shimmer.amount > 0.0) // the second lane of every other layer
            {
                const auto voice = i / 4;
                const double share = shimmerShare ((int) voice, n);
                v.pass[i] += share * shifters[voice].meanDelay();
                v.extraGain[i] = dbToAmplitude (-share * shifters[voice].meanLossDb());
            }
            v.block.holdGain[i] = v.nearInfinite ? std::min (kFreezeGain, decayGainForT60 (v.pass[i], kNearInfiniteS, fs)) : kFreezeGain;
        }
        placeTaps (v, f, count, tapBudget * count / n, energy, rng);
    }
    shadeTaps (v);
}

void RingNetwork::updateBound (Voice& v) const noexcept
{
    // For each decay group: P = largest gain from the first layer to layer k; the taps of a layer add up to at most
    // sqrt (sum over its lanes of (sum of their weights)^2). Every tap feeds the sum or the difference of the
    // channels, never both, so the two are bounded separately.
    double total[2] {};
    for (int first = 0; first < v.lines;)
    {
        const int group = v.slope[(std::size_t) first];
        double reach = 1.0, sums[2] {};
        int i = first;
        for (; i < v.lines && v.slope[(std::size_t) i] == group; i += kLanes)
        {
            double through = 0.0, memory = 0.0, squares[2] {};
            for (int lane = 0; lane < kLanes; ++lane)
            {
                const auto j = (std::size_t) (i + lane);
                const double g = std::abs (v.chain.back[j]), a = v.storeDecay[j].largestGain();
                through = std::max (through, v.loopGain[j] * (a + g) / (1.0 + a * g));
                memory = std::sqrt (1.0 - g * g) / std::max (1.0 - a * g, 1.0e-6); // of the all-pass, from its input
                double weights[2] {};
                for (int k = 0; k < v.numTaps; ++k)
                    if (const auto& tap = v.taps[(std::size_t) k]; tap.line == i + lane)
                        weights[tap.gain[0] * tap.gain[1] >= 0.0 ? 0 : 1] += (tap.stored ? v.loopGain[j] * memory : 1.0) * (tap.shade >= 0 ? v.shades[(std::size_t) tap.shade].most : 1.0) * std::max (std::abs (tap.gain[0]), std::abs (tap.gain[1]));
                for (int side = 0; side < 2; ++side)
                    squares[side] += weights[side] * weights[side];
            }
            for (int side = 0; side < 2; ++side)
                sums[side] += reach * std::sqrt (squares[side]);
            reach *= through;
        }
        const double share = v.in[0][(std::size_t) first] / std::max (1.0 - reach, 1.0e-6);
        for (int side = 0; side < 2; ++side)
            total[side] += share * sums[side];
        first = i;
    }
    v.bound = std::sqrt (2.0 * (total[0] * total[0] + total[1] * total[1])); // (a tap of weight w carries sqrt 2 w into one of them)
}

void RingNetwork::placeTaps (Voice& v, int first, int count, int budget, double energy, Random& rng) const noexcept
{
    // Taps per section, a power of two and the same in both lanes. The next doubling goes where a tap stands for the
    // longest time; the first tens of ms get more, so that the response is dense at once.
    const int layers = count / kLanes;
    std::array<int, kMaxLines / kLanes> taps {};
    std::array<double, kMaxLines / kLanes> priority {};
    double whole = 0.0;
    int left = budget / kLanes;
    for (int k = 0; k < layers; ++k)
    {
        const auto i = (std::size_t) (first + kLanes * k);
        const double section = 0.5 * (v.length[i] + v.store[i] + v.length[i + 1] + v.store[i + 1]);
        taps[(std::size_t) k] = 2;
        left -= 2;
        priority[(std::size_t) k] = section * (1.0 + kEarlyTaps * std::exp (-(whole + 0.5 * section) / (kEarlyTapsS * fs)));
        whole += section;
    }
    for (;;)
    {
        int best = -1;
        for (int k = 0; k < layers; ++k)
            if (const int now = taps[(std::size_t) k]; now <= left && now < kMostSteps && (best < 0 || priority[(std::size_t) k] / now > priority[(std::size_t) best] / taps[(std::size_t) best]))
                best = k;
        if (best < 0)
            break;
        left -= taps[(std::size_t) best];
        taps[(std::size_t) best] *= 2;
    }

    auto coin = [&rng] { return rng.nextUniform() < 0.5 ? -1.0 : 1.0; };
    for (int k = 0; k < layers; ++k)
    {
        const int line = first + kLanes * k, n = taps[(std::size_t) k];
        const int length[kLanes] = { (int) v.length[(std::size_t) line], (int) v.length[(std::size_t) line + 1] };
        const int section[kLanes] = { length[0] + v.store[(std::size_t) line], length[1] + v.store[(std::size_t) line + 1] };

        // Signs A and B of the two lanes after Golay, with free delays: A <- A + z^-D B, B <- A - z^-D B keeps
        // |A|^2 + |B|^2 flat over frequency for any D, so what two taps of one lane have in common the taps of the
        // other lane take away again. The delays double from step to step, a little off so that no period stands out.
        double x[kLanes][kMostSteps] { { 1.0 }, { 1.0 } };
        int place[kMostSteps] {}, span = 0;
        const double step = (double) std::min (section[0], section[1]) / n;
        for (int m = 1; m < n; m *= 2)
        {
            const int delay = std::max (1, (int) std::lround (m * step * (1.0 + kIrregular * rng.nextBipolar())));
            for (int j = 0; j < m; ++j)
            {
                x[0][m + j] = x[1][j];
                x[1][m + j] = -x[1][j];
                x[1][j] = x[0][j];
                place[m + j] = place[j] + delay;
            }
            span += delay;
        }
        const double flip[kLanes] = { coin(), coin() }, other = coin();
        const double w = std::sqrt (energy * 0.5 * (section[0] + section[1]) / (n * kLanes * whole));
        for (int lane = 0; lane < kLanes; ++lane)
        {
            const auto i = (std::size_t) (line + lane);
            const auto& store = v.storeDecay[i];
            const double t60 = store.t60Mid;
            // In the middle of the section, give or take a little; earlier where the decay is so short that the energy
            // of the time a tap stands for lies at its beginning. A tap in the memory of the all-pass needs a whole block.
            const double loss = 6.0 * kLn10 * step / (t60 * fs), early = step * (0.5 + std::log (-std::expm1 (-loss) / loss) / loss);
            int begin = (int) std::lround (0.5 * (section[lane] - span) - early + kTapJitter * step * (rng.nextUniform() - 0.5));
            auto tooEarly = [&] {
                for (int j = 0; j < n; ++j)
                    if (const int at = begin + place[j]; at < kB || (at > length[lane] && at < length[lane] + kB))
                        return true;
                return false;
            };
            for (int moves = 0; moves < 2 * kB && tooEarly(); ++moves)
                ++begin;
            begin = std::clamp (begin, kB, std::max (kB, section[lane] - span));
            // Taps take off the decay that is due at their place, at the middle of the spectrum. (What lies behind the
            // filter of the line has lost what the whole pass asks for except the share of the memory. Where a stretched
            // band has cut that share, the taps give it back up to 2 dB: right for the other bands, too much for that one.)
            const double ahead = std::min (store.gain / decayGainForT60 (v.store[i], t60, fs), kMostAhead);
            for (int j = 0; j < n; ++j)
            {
                // The other channel hears the same places with the signs of the other lane, read backwards: at every
                // moment the products of the two channels cancel between the lanes.
                const double sign[2] = { flip[lane] * x[lane][j], other * flip[1 - lane] * x[1 - lane][n - 1 - j] };
                const int at = begin + place[j];
                auto& tap = v.taps[(std::size_t) v.numTaps++];
                tap.line = line + lane;
                tap.stored = at > length[lane];
                tap.delay = tap.stored ? std::clamp (at - length[lane], kB, v.store[i]) : at;
                const double g = (tap.stored ? ahead : 1.0) * decayGainForT60 (tap.delay, t60, fs);
                for (int c = 0; c < 2; ++c)
                {
                    tap.held[c] = w * sign[c];
                    tap.gain[c] = g * tap.held[c];
                }
            }
        }
    }
}

void RingNetwork::shadeTaps (Voice& v) const noexcept
{
    // At a tap the sound is up to 300 ms older than when it left the last filter. The gain of the tap takes off the
    // decay of the mids since then; what lows and highs lose more or less than the mids needs a filter. Five groups
    // by age: the first as it is, the others through the two shelves of their mean age. (Where a shelf boosts it
    // takes the lowest age of the group: no tap ever gives back more than is due.) The groups lie where the taps
    // that can be heard are: a few rounds of k-means, weighted with their energy.
    double age[kMaxTaps], power[kMaxTaps], sum = 0.0, mean = 0.0, square = 0.0;
    for (int k = 0; k < v.numTaps; ++k)
    {
        const auto& t = v.taps[(std::size_t) k];
        age[k] = t.delay / v.ratio[(std::size_t) t.line];
        power[k] = t.gain[0] * t.gain[0] + 1.0e-30;
        sum += power[k];
        mean += power[k] * age[k];
        square += power[k] * age[k] * age[k];
    }
    mean /= sum;
    const double reach = mean + 2.0 * std::sqrt (std::max (0.0, square / sum - mean * mean));
    double centre[1 + kShades], youngest[1 + kShades];
    for (int g = 0; g <= kShades; ++g)
        centre[g] = reach * g / kShades;
    for (int round = 0; round < 6; ++round)
    {
        double total[1 + kShades] {}, moment[1 + kShades] {};
        std::fill (std::begin (youngest), std::end (youngest), 1.0e30);
        for (int k = 0; k < v.numTaps; ++k)
        {
            int best = 0;
            for (int g = 1; g <= kShades; ++g)
                if (std::abs (age[k] - centre[g]) < std::abs (age[k] - centre[best]))
                    best = g;
            v.taps[(std::size_t) k].shade = best - 1;
            total[best] += power[k];
            moment[best] += power[k] * age[k];
            youngest[best] = std::min (youngest[best], age[k]);
        }
        for (int g = 1; g <= kShades; ++g)
            if (total[g] > 0.0)
                centre[g] = moment[g] / total[g];
    }
    StoreDecay times;
    times.setTimes (decay, 1.0);
    const double low = -60.0 / fs * (1.0 / times.t60Low - 1.0 / times.t60Mid), high = -60.0 / fs * (1.0 / times.t60High - 1.0 / times.t60Mid); // dB per sample
    for (int g = 0; g < kShades; ++g)
    {
        const double at = centre[g + 1], least = std::min (at, youngest[g + 1]);
        const double lowDb = low * (low > 0.0 ? least : at), highDb = high * (high > 0.0 ? least : at);
        v.shades[(std::size_t) g].tone = StoreDecay::shelves (decay, lowDb, highDb, fs);
        v.shades[(std::size_t) g].most = dbToAmplitude (std::max ({ 0.0, lowDb, highDb }));
    }
}

void RingNetwork::designLine (Voice& v, int line) noexcept
{
    const auto i = (std::size_t) line;
    auto& f = v.filter[i];
    designer.design (v.spec, v.pass[i], v.ratio[i], v.extraGain[i], v.modDepth > 0.0, f, &v.storeDecay[i]);
    if (f.gain * f.peak > kLoopLimit)
        f.gain = kLoopLimit / f.peak;
    v.loopGain[i] = f.gain * f.peak;

    auto& b = v.block;
    b.gain[i] = f.gain;
    setShelf (b.low, i, f.low);
    setShelf (b.high, i, f.high);
    b.stages = f.stages; // (the same for every line)
    for (std::size_t e = 0; e < (std::size_t) f.stages; ++e)
    {
        const auto& c = f.stage[e];
        auto& s = b.stage[e];
        s.a1[i] = c.a1;
        s.a2[i] = c.a2;
        s.a3[i] = c.a3;
        s.m0[i] = c.m0;
        s.m1[i] = c.m1;
        s.m2[i] = c.m2;
    }
}

void RingNetwork::buildNow() noexcept
{
    stage = Stage::Idle;
    pending = stale = building = inSlices = false;
    fade = 1.0;
    auto& v = voices[(std::size_t) active];
    layOut (v);
    for (int i = 0; i < v.lines; ++i)
        designLine (v, i);
    updateBound (v);
}

void RingNetwork::advance() noexcept
{
    if (stage == Stage::Fading && fade >= 1.0)
    {
        const int before = voices[(std::size_t) active].lines;
        active = 1 - active;
        stage = Stage::Idle;
        const int now = voices[(std::size_t) active].lines;
        if (now < before)
            cleaned = 0;
    }
    if (stage == Stage::Idle && pending && (wantedLines <= voices[(std::size_t) active].lines || cleanFrom <= voices[(std::size_t) active].lines))
    {
        pending = false;
        layOut (voices[(std::size_t) (1 - active)]);
        designCursor = 0;
        designShare = 0.0;
        stage = Stage::Designing;
    }
    if (stage == Stage::Designing)
    {
        auto& v = voices[(std::size_t) (1 - active)];
        for (int due = linesDue (v, kB); due > 0 && designCursor < v.lines; --due)
            designLine (v, designCursor++);
        if (designCursor >= v.lines)
        {
            updateBound (v);
            startFade();
        }
    }
}

void RingNetwork::startFade() noexcept
{
    const auto& a = voices[(std::size_t) active];
    auto& b = voices[(std::size_t) (1 - active)];
    stage = Stage::Fading;
    fade = 0.0;
    fadeStep = 1.0 / ((a.lines != b.lines ? kLayoutFadeS : kFadeS) * fs);
    linesUsed = std::max (linesUsed, b.lines);
    cleanFrom = std::max (cleanFrom, b.lines);
    // The new filters start empty: only then does each of them give back no more energy than it takes, whatever
    // the two designs look like (with the states of the old ones a band that is boosted by 40 dB would boost what
    // is left in them). Their onset lies where the crossfade has no weight yet.
    clearFilters (b);
}

void RingNetwork::clearFilters (Voice& v) noexcept
{
    for (auto* s : { &v.block.low, &v.block.high, &v.chain.tone })
    {
        std::fill (std::begin (s->s1), std::end (s->s1), 0.0);
        std::fill (std::begin (s->s2), std::end (s->s2), 0.0);
    }
    for (auto& f : v.shades)
        f.s1[0] = f.s1[1] = f.s2[0] = f.s2[1] = 0.0;
    for (auto& s : v.block.stage)
    {
        std::fill (std::begin (s.ic1), std::end (s.ic1), 0.0);
        std::fill (std::begin (s.ic2), std::end (s.ic2), 0.0);
    }
}

void RingNetwork::cleanLines() noexcept
{
    // Lines that were dropped still hold their sound: cleared a little per block, before they are used again.
    const int from = std::max (voices[(std::size_t) active].lines, stage != Stage::Idle ? voices[(std::size_t) (1 - active)].lines : 0);
    if (cleanFrom <= from)
        return;
    const std::size_t lineBytes = (std::size_t) (lineSize + FdnBlock::kGuard) * sizeof (double), storeBytes = (std::size_t) (storeSize + kB) * sizeof (double);
    const int line = cleanFrom - 1;
    std::size_t budget = kClearPerBlock;
    if (cleaned < lineBytes)
    {
        const std::size_t part = std::min (budget, lineBytes - cleaned);
        std::memset (reinterpret_cast<char*> (lineMemory.data()) + (std::size_t) line * lineBytes + cleaned, 0, part);
        cleaned += part;
        budget -= part;
    }
    if (cleaned >= lineBytes && budget > 0)
    {
        const std::size_t done = cleaned - lineBytes, part = std::min (budget, storeBytes - done);
        std::memset (reinterpret_cast<char*> (storeMemory.data()) + (std::size_t) line * storeBytes + done, 0, part);
        cleaned += part;
    }
    if (cleaned >= lineBytes + storeBytes)
    {
        --cleanFrom;
        cleaned = 0;
    }
}

// ----------------------------------------------------------------------------------- processing

void RingNetwork::readLines (Voice& v) noexcept
{
    auto& b = v.block;
    b.write = writeIndex;
    const double lo = kMinDelay - 2.0, hi = (double) maxLineDelay - 4.0;
    for (int i = 0; i < v.lines; ++i)
        b.buffer[i] = lineMemory.data() + (std::ptrdiff_t) i * (lineSize + FdnBlock::kGuard);
    for (int s = 0; s < kB; ++s)
        for (int i = 0; i < v.lines; ++i)
            b.position[s][i] = std::clamp (v.length[(std::size_t) i] + v.modDepth * offset[s][i], lo, hi);
    kernels->readAndFilter (b);
}

void RingNetwork::addOutputs (Voice& v, Signal* out, bool held) const noexcept
{
    alignas (32) double shaded[kShades][2][kB] {};
    for (int c = 0; c < 2; ++c)
        std::fill (out[c], out[c] + kB, 0.0);
    double* sum[1 + kShades][2] = { { out[0], out[1] } };
    for (int g = 0; g < kShades; ++g)
        for (int c = 0; c < 2; ++c)
            sum[1 + g][c] = shaded[g][c];
    for (int j = 0; j < v.numTaps; ++j)
    {
        const auto& t = v.taps[(std::size_t) j];
        const double* x = t.stored ? storeMemory.data() + (std::ptrdiff_t) t.line * (storeSize + kB) + ((storeWrite - t.delay) & (storeSize - 1))
                                   : lineMemory.data() + (std::ptrdiff_t) t.line * (lineSize + FdnBlock::kGuard) + ((writeIndex - t.delay + 1) & (lineSize - 1));
        kernels->addTap (x, 1.0, 0.0, held ? t.held : t.gain, sum[held ? 0 : 1 + t.shade]);
    }
    if (held) // (nothing has decayed)
        return;
    for (int g = 0; g < kShades; ++g)
    {
        auto& f = v.shades[(std::size_t) g];
        for (int c = 0; c < 2; ++c)
            for (int s = 0; s < kB; ++s)
            {
                const double x = shaded[g][c][s], y = f.tone.b0 * x + f.s1[c];
                f.s1[c] = f.tone.b1 * x - f.tone.a1 * y + f.s2[c];
                f.s2[c] = f.tone.b2 * x - f.tone.a2 * y;
                out[c][s] += y;
            }
    }
}

void RingNetwork::beginBlock() noexcept
{
    if (stale || building)
        buildNow();
    if (! running)
        restartModulators(); // (seed and rates may have changed since the last reset)
    running = true;
    advance();
    // A configuration built at rest may have more lines than the last reset knew of: from here on they hold sound.
    linesUsed = std::max (linesUsed, voices[(std::size_t) active].lines);
    cleanFrom = std::max (cleanFrom, voices[(std::size_t) active].lines);
    cleanLines();
    const bool fading = stage == Stage::Fading;
    if (fading)
        for (double& m : mixNow)
        {
            fade = std::min (1.0, fade + fadeStep);
            m = softStep (fade);
        }
    auto& a = voices[(std::size_t) active];
    auto& b = voices[(std::size_t) (1 - active)];
    const int n = std::max (a.lines, fading ? b.lines : 0);

    // Freeze: hold[] takes the filters and the all-pass memories to the lossless loop, inputGain[] mutes the
    // input. A course that has begun runs to its end before it turns back.
    const double holdTarget = (freezeOn && freezeMode != FreezeMode::KillInput) ? 1.0 : 0.0;
    const double muteTarget = (freezeOn && (freezeMode == FreezeMode::Freeze || freezeMode == FreezeMode::KillInput)) ? 1.0 : 0.0;
    auto turn = [] (double& goal, double now, double wanted) {
        if (now == goal)
            goal = wanted;
    };
    turn (holdGoal, holdFade, holdTarget);
    turn (muteGoal, muteFade, muteTarget);
    auto ramp = [this] (double& x, double goal) { x = goal > x ? std::min (goal, x + freezeStep) : std::max (goal, x - freezeStep); };
    const bool holding = holdFade > 0.0 || holdGoal > 0.0;
    const double heldBefore = holdFade;
    for (int s = 0; s < kB; ++s)
    {
        ramp (holdFade, holdGoal);
        ramp (muteFade, muteGoal);
        a.block.hold[s] = softStep (holdFade);
        inputGain[s] = 1.0 - softStep (muteFade);
    }
    a.block.holding = a.chain.holding = holding;
    if (holding)
        std::memcpy (a.chain.hold, a.block.hold, sizeof a.block.hold);
    if (fading)
    {
        b.block.holding = b.chain.holding = holding;
        std::memcpy (b.block.hold, a.block.hold, sizeof a.block.hold);
        std::memcpy (b.chain.hold, a.block.hold, sizeof a.block.hold);
    }

    // Modulation: one control-rate LFO per line, linear in between; both configurations share it.
    if ((a.modDepth > 0.0 || (fading && b.modDepth > 0.0)) && ! (holdModulation && heldBefore >= 1.0))
        for (int s = 0; s < kB; ++s)
        {
            if (modCounter == 0)
            {
                if (modRateNow.isSmoothing())
                {
                    const double rate = modRateNow.next();
                    for (std::size_t i = 0; i < lfos.size(); ++i)
                        lfos[i].setRate (rate * rateSpread[i]);
                }
                for (std::size_t i = 0; i < (std::size_t) n; ++i)
                    modStep[i] = (lfos[i].next() - modCurrent[i]) / kModInterval;
                modCounter = kModInterval;
            }
            --modCounter;
            for (std::size_t i = 0; i < (std::size_t) n; ++i)
                offset[s][i] = modCurrent[i] += modStep[i];
        }
    else
        for (auto& row : offset)
            std::copy (modCurrent.begin(), modCurrent.end(), row);

    readLines (a);
    auto* y = a.block.y;
    if (fading)
    {
        readLines (b);
        for (int i = 0; i < n; ++i)
            for (int s = 0; s < kB; ++s)
            {
                const double from = i < a.lines ? y[i][s] : 0.0, to = i < b.lines ? b.block.y[i][s] : 0.0;
                y[i][s] = from + mixNow[s] * (to - from);
            }
    }

    // Energy governor of the Infinite mode: new input keeps entering a lossless loop, so the loop gain gives way
    // as the stored energy passes the ceiling (endBlock()). It only ever reduces the gain.
    if (governor.isSmoothing() || governor.value() != 1.0)
    {
        double gain[kB];
        for (int s = 0; s < kB; ++s)
            gain[s] = 1.0 + a.block.hold[s] * (governor.next() - 1.0);
        for (int i = 0; i < n; ++i)
            for (int s = 0; s < kB; ++s)
                y[i][s] *= gain[s];
    }

    // Shimmer: the second lane of every other layer goes through a pitch shifter.
    const int voiced = target().lines;
    for (int k = 0; k < (int) shifters.size(); ++k)
    {
        const auto uk = (std::size_t) k;
        auto& amount = shifterAmount[uk];
        amount.setTarget (k < voiced / 4 ? shimmerShare (k, voiced) : 0.0);
        if (4 * k >= n || (shimmer.amount <= 0.0 && ! amount.isSmoothing()))
        {
            shifterIdle[uk] = true;
            continue;
        }
        if (shifterIdle[uk])
            shifters[uk].restart();
        shifterIdle[uk] = false;
        if (! amount.isSmoothing() && (amount.value() == 0.0 || heldBefore >= 1.0))
        {
            shifters[uk].listen (y[4 * k + 1], kB); // ready to fade in; a held loop has to be lossless
            continue;
        }
        double share[kB];
        for (int s = 0; s < kB; ++s)
            share[s] = amount.next() * (1.0 - a.block.hold[s]);
        shifters[uk].process (y[4 * k + 1], kB, share);
    }

    // Outputs. Frozen, the taps no longer take off the decay their place in the line stands for.
    auto render = [&] (Voice& v, Signal* out) {
        addOutputs (v, out, heldBefore >= 1.0 && holdFade >= 1.0);
        if (holding && ! (heldBefore >= 1.0 && holdFade >= 1.0))
        {
            alignas (32) double held[2][kBlock];
            addOutputs (v, held, true);
            for (int c = 0; c < 2; ++c)
                for (int s = 0; s < kB; ++s)
                    out[c][s] += a.block.hold[s] * (held[c][s] - out[c][s]);
        }
    };
    render (a, outBlock);
    if (fading)
    {
        alignas (32) double to[2][kBlock];
        render (b, to);
        for (int c = 0; c < 2; ++c)
            for (int s = 0; s < kB; ++s)
                outBlock[c][s] += mixNow[s] * (to[c][s] - outBlock[c][s]);
    }
}

const RingNetwork::Signal* RingNetwork::turnLanes (const Voice& v, const Signal* y, Signal* turned) const noexcept
{
    if (v.motion <= 0.0)
        return y;
    for (int i = 0; i + 1 < v.lines; i += kLanes)
    {
        const auto k = (std::size_t) (i / kLanes);
        const double from = kMotionMaxRad * v.motion * motionSin0[k], to = kMotionMaxRad * v.motion * motionSin1[k];
        const double c0 = std::cos (from), s0 = std::sin (from), dc = std::cos (to) - c0, ds = std::sin (to) - s0;
        for (int s = 0; s < kB; ++s)
        {
            // Linear between the ends of the block, put back on the unit circle (one Newton step): the
            // rotation stays orthogonal to rounding, so a held tail keeps its energy.
            const double t = (s + 1.0) / kB;
            double cs = c0 + t * dc, sn = s0 + t * ds;
            const double r = 1.5 - 0.5 * (cs * cs + sn * sn);
            cs *= r;
            sn *= r;
            const double p = y[i][s], q = y[i + 1][s];
            turned[i][s] = cs * p - sn * q;
            turned[i + 1][s] = sn * p + cs * q;
        }
    }
    return turned;
}

void RingNetwork::runChain (Voice& v, const Signal* y) noexcept
{
    for (int i = 0; i < v.lines; ++i)
        v.chain.read[i] = storeMemory.data() + (std::ptrdiff_t) i * (storeSize + kB) + ((storeWrite - v.store[(std::size_t) i]) & (storeSize - 1));
    kernels->runChain (y, v.chain);
}

void RingNetwork::endBlock() noexcept
{
    const bool fading = stage == Stage::Fading;
    auto& a = voices[(std::size_t) active];
    auto& b = voices[(std::size_t) (1 - active)];
    const int n = std::max (a.lines, fading ? b.lines : 0);
    const auto* y = a.block.y;
    if (freezeOn && freezeMode == FreezeMode::Infinite)
    {
        double power = 0.0;
        for (int i = 0; i < n; ++i)
            for (int s = 0; s < kB; ++s)
                power += y[i][s] * y[i][s];
        power /= n * kB;
        heldPower = power + aGovernor * (heldPower - power);
        governor.setTarget (heldPower > kGovernorCeiling ? std::max (0.7, std::sqrt (kGovernorCeiling / heldPower)) : 1.0);
    }
    else
    {
        governor.setTarget (1.0);
        heldPower = 0.0;
    }

    if (a.motion > 0.0 || (fading && b.motion > 0.0))
    {
        const double rate = motionRateNow.next();
        for (std::size_t k = 0; k < motionPhase.size(); ++k)
        {
            motionPhase[k] += 2.0 * kPi * rate * kMotionRatio[k] * kB / fs;
            if (motionPhase[k] > 2.0 * kPi)
                motionPhase[k] -= 2.0 * kPi;
            motionSin0[k] = motionSin1[k];
            motionSin1[k] = std::sin (motionPhase[k]);
        }
    }

    // All-passes and lanes, then every layer feeds the next one; the input enters the first.
    alignas (32) double turned[kMaxLines][kBlock], u[2][kBlock];
    for (int c = 0; c < 2; ++c)
        for (int s = 0; s < kB; ++s)
            u[c][s] = inputGain[s] * inBlock[c][s];
    auto feed = [&u] (const Voice& v, int i, double* x) { // what line feeds[i] receives
        const auto to = (std::size_t) v.feeds[(std::size_t) i];
        const double l = v.in[0][to], r = v.in[1][to];
        const double* z = v.chain.out[i];
        if (l == 0.0 && r == 0.0)
            std::memcpy (x, z, sizeof (double) * kB);
        else
            for (int s = 0; s < kB; ++s)
                x[s] = z[s] + l * u[0][s] + r * u[1][s];
    };
    const int at = (writeIndex + 1) & (lineSize - 1); // a multiple of the block size: no wrap inside a block
    double* const lines = lineMemory.data();
    double* const stores = storeMemory.data();
    runChain (a, turnLanes (a, y, turned));
    if (! fading)
    {
        for (int i = 0; i < n; ++i)
        {
            feed (a, i, lines + (std::ptrdiff_t) a.feeds[(std::size_t) i] * (lineSize + FdnBlock::kGuard) + at);
            std::memcpy (stores + (std::ptrdiff_t) i * (storeSize + kB) + storeWrite, a.chain.next[i], sizeof (double) * kB);
        }
    }
    else
    {
        runChain (b, turnLanes (b, y, turned));
        alignas (32) double from[kMaxLines][kBlock], to[kMaxLines][kBlock];
        for (int i = 0; i < n; ++i)
        {
            if (i < a.lines)
                feed (a, i, from[a.feeds[(std::size_t) i]]);
            else
                std::fill (from[i], from[i] + kB, 0.0);
            if (i < b.lines)
                feed (b, i, to[b.feeds[(std::size_t) i]]);
            else
                std::fill (to[i], to[i] + kB, 0.0);
        }
        for (int i = 0; i < n; ++i)
        {
            double* x = lines + (std::ptrdiff_t) i * (lineSize + FdnBlock::kGuard) + at;
            double* w = stores + (std::ptrdiff_t) i * (storeSize + kB) + storeWrite;
            for (int s = 0; s < kB; ++s)
            {
                const double p = i < a.lines ? a.chain.next[i][s] : 0.0, q = i < b.lines ? b.chain.next[i][s] : 0.0;
                x[s] = from[i][s] + mixNow[s] * (to[i][s] - from[i][s]);
                w[s] = p + mixNow[s] * (q - p);
            }
        }
    }
    // The end of each ring mirrors its beginning, so every read is contiguous.
    if (at == 0)
        for (int i = 0; i < n; ++i)
        {
            double* x = lines + (std::ptrdiff_t) i * (lineSize + FdnBlock::kGuard);
            std::memcpy (x + lineSize, x, sizeof (double) * FdnBlock::kGuard);
        }
    if (storeWrite == 0)
        for (int i = 0; i < n; ++i)
        {
            double* w = stores + (std::ptrdiff_t) i * (storeSize + kB);
            std::memcpy (w + storeSize, w, sizeof (double) * kB);
        }
    writeIndex = (writeIndex + kB) & (lineSize - 1);
    storeWrite = (storeWrite + kB) & (storeSize - 1);
}

void RingNetwork::process (const double* inL, const double* inR, double* outL, double* outR, int n) noexcept
{
    for (int done = 0; done < n;)
    {
        if (position == 0)
            beginBlock();
        const int m = std::min (n - done, kB - position);
        for (int i = 0; i < m; ++i)
        {
            const double l = inL[done + i], r = inR[done + i];
            outL[done + i] = outBlock[0][position + i];
            outR[done + i] = outBlock[1][position + i];
            inBlock[0][position + i] = l;
            inBlock[1][position + i] = r;
        }
        position += m;
        done += m;
        if (position == kB)
        {
            endBlock();
            position = 0;
        }
    }
}

// -------------------------------------------------------------------------------------- queries

double RingNetwork::maxLoopGain() const noexcept
{
    double worst = 0.0;
    for (const auto* v : { &voices[(std::size_t) active], &target() })
        for (std::size_t i = 0; i < (std::size_t) v->lines; ++i)
            worst = std::max ({ worst, v->loopGain[i], v->storeDecay[i].largestGain() });
    return worst;
}

double RingNetwork::gainBound() const noexcept
{
    return stage == Stage::Fading ? std::max (voices[(std::size_t) active].bound, target().bound) : voices[(std::size_t) active].bound;
}

double RingNetwork::lineLoopGainDb (int line, double freqHz) const noexcept
{
    const auto& v = target();
    const auto i = (std::size_t) std::clamp (line, 0, v.lines - 1);
    return v.filter[i].responseDb (freqHz, fs) + v.storeDecay[i].lossDb (freqHz, fs);
}

double RingNetwork::reverberationTime (double freqHz, int slope) const noexcept
{
    // Every path crosses the sections of its chain in turn, so the group decays at the ratio of the summed
    // losses to the summed delays.
    const auto& v = target();
    double loss = 0.0, length = 0.0;
    const double read = v.modDepth > 0.0 ? interpolator::averageLossDb (true, freqHz / fs) : 0.0;
    for (int i = 0; i < v.lines; ++i)
        if (v.slope[(std::size_t) i] == slope)
        {
            loss += lineLoopGainDb (i, freqHz) + read;
            length += v.pass[(std::size_t) i];
        }
    return loss < -1.0e-9 ? std::min (-60.0 * length / (fs * loss), 1000.0) : 1000.0;
}

} // namespace zygote::reverb
