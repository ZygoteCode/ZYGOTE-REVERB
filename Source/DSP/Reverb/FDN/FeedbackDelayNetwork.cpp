// Feedback delay network: preparation, structure and processing (the filters: FdnDesign.cpp).
#include "DSP/Reverb/FDN/FeedbackDelayNetwork.h"

#include "DSP/Reverb/FDN/FractionalInterpolator.h"

#include <cstring>

namespace zygote::reverb
{
namespace
{
    constexpr double kFreezeGain = 1.0 - 1.0e-6;
    constexpr double kFreezeFadeS = 0.050;
    constexpr double kMaxScatterS = 0.060; // v0.5 spreads up to 60 ms (v0.4 used at most 4 ms)
    constexpr double kStructureFadeS = 0.020;
    constexpr double kWarmS = 0.010; // v0.5: fade-in of a scattering branch once its delay has filled
    constexpr double kLengthFadeS = 0.020;
    constexpr double kLinesPerSecond = 3000.0; // decay-EQ designs while the network runs
    constexpr double kGovernorCeiling = 0.05;  // mean square per line held by the Infinite mode
    constexpr int kModInterval = 32;           // control period of the LFOs (as ControlRateLfo)
    constexpr int kSettledAge = 1 << 30;
    constexpr int kB = FeedbackDelayNetwork::kBlock;

    /** Groups of the slopes: all lines; halves; half, quarter, quarter. */
    int groupLayout (int lines, int slopes, int (&first)[3], int (&size)[3]) noexcept
    {
        const int groups = lines < 8 ? 1 : std::clamp (slopes, 1, 3);
        first[0] = 0;
        size[0] = groups == 1 ? lines : lines / 2;
        first[1] = lines / 2;
        size[1] = groups == 2 ? lines / 2 : lines / 4;
        first[2] = 3 * lines / 4;
        size[2] = lines / 4;
        return groups;
    }
    // v0.5 motion: rate factors of the pairs (incommensurate) and the largest turn (a full exchange
    // of the two lines' outputs at the extremes).
    constexpr double kMotionRatio[16] = { 1.00, 1.31, 0.77, 1.17, 0.89, 1.43, 0.69, 1.07, 0.83, 1.23, 0.73, 1.37, 0.95, 1.13, 0.81, 1.29 };
    constexpr double kMotionMaxRad = 0.25 * kPi;
    constexpr double kMotionGlideS = 0.050;
} // namespace

// ---------------------------------------------------------------------------------- preparation

void FeedbackDelayNetwork::prepare (double sampleRate, double maxDelaySeconds) { configure (sampleRate, maxDelaySeconds, true); }
void FeedbackDelayNetwork::prepareForDesign (double sampleRate, double maxDelaySeconds) { configure (sampleRate, maxDelaySeconds, false); }

void FeedbackDelayNetwork::configure (double sampleRate, double maxDelaySeconds, bool withSignal)
{
    fs = sampleRate;
    kernels = &fdnKernels();
    maxDelaySamples = (int) std::ceil (maxDelaySeconds * fs) + 8;
    ringSize = nextPowerOfTwo (std::max (4 * kB, maxDelaySamples + kB + FdnBlock::kTaps));
    ring.assign (withSignal ? (std::size_t) kMaxLines * (std::size_t) (ringSize + FdnBlock::kGuard) : 0, 0.0);
    block.mask = ringSize - 1;
    block.table = interpolator::table().data();
    (void) interpolator::averageLossDb (true, 0.0); // builds the static curves off the audio thread

    scatterSize = nextPowerOfTwo ((int) std::ceil (kMaxScatterS * fs) + kB + 1);
    for (auto& m : mixers)
        m.ring.assign (withSignal ? (std::size_t) (kMaxLines * (scatterSize + kB)) : 0, 0.0);
    mixerFadeStep = 1.0 / (kStructureFadeS * fs);
    lengthFadeStep = 1.0 / (kLengthFadeS * fs);
    freezeStep = 1.0 / (kFreezeFadeS * fs);
    aGovernor = onePoleCoefficient (0.25, fs / kB);
    shimmerStep = kB / (0.050 * fs);
    designInterval = std::max (1, (int) std::lround (fs / (kB * kLinesPerSecond)));

    for (auto& l : lfos)
    {
        l.prepare (fs / kModInterval);
        l.setShape (LfoShape::SmoothRandom);
    }
    {
        double q[DecaySpec::kGraphicBands];
        GraphicEq::bandQs (DecaySpec::kGraphicCentres, DecaySpec::kGraphicBands, fs, q);
        decayDesigner.prepare (DecaySpec::kGraphicCentres, q, DecaySpec::kGraphicBands, fs);
    }
    auto gridPoint = [] (double t) {
        GridPoint p;
        p.p1 = t * t / (1.0 + t * t); // sin^2 (w/2)
        p.p0 = 1.0 - p.p1;
        p.p2 = 4.0 * p.p0 * p.p1;
        return p;
    };
    grid.clear();
    gridTan.clear();
    for (double f = 20.0; f < 0.5 * fs; f *= 1.05)
    {
        gridTan.push_back (std::tan (kPi * f / fs));
        grid.push_back (gridPoint (gridTan.back()));
    }
    gridPower.assign (grid.size(), 0.0);
    for (int j = 0; j < decayDesigner.points(); ++j)
    {
        designPoint[(std::size_t) j] = gridPoint (decayDesigner.pointTangent (j));
        designFrequency[(std::size_t) j] = std::atan (decayDesigner.pointTangent (j)) / kPi; // cycles per sample
    }
    for (std::size_t k = 0; k < voices.size(); ++k)
    {
        voices[k].prepare (fs, 0.055 + 0.005 * (double) k);
        voices[k].setPhase (0.618034 * (double) k);
    }

    running = false;
    Random places (0x7A95u);
    for (auto& line : taps)
        for (std::size_t k = 0; k < line.size(); ++k)
        {
            // One tap in each of the first K - 1 parts of the line, anywhere in it.
            line[k].place = places.nextUniform();
            for (double& sign : line[k].sign)
                sign = places.nextUniform() < 0.5 ? -1.0 : 1.0;
        }
    for (int e = 0; e < FdnBlock::kMaxStages; ++e)
        for (int i = 0; i < kMaxLines; ++i)
            clearStage (e, i);
    for (auto& l : lines)
        l.stages = l.stagesRunning = 0;
    setSeed (0x2E7E4Bu);
    configureMixer (mixers[(std::size_t) activeMixer]);
    assignLengths();
    updateGainVectors();
    voicesTuned = false;
    setShimmer (shimmer); // sets the voices for this rate and designs the filters
    reset();
}

void FeedbackDelayNetwork::reset (bool clearMemory) noexcept
{
    if (clearMemory && ! ring.empty()) // (empty: prepareForDesign())
        forEachBuffer ([] (void* p, std::size_t bytes) { std::memset (p, 0, bytes); });
    for (std::size_t k = 0; k < motionPhase.size(); ++k)
    {
        motionPhase[k] = std::fmod (2.0 * kPi * 0.618034 * (double) k, 2.0 * kPi);
        const double theta = kMotionMaxRad * motionNow * std::sin (motionPhase[k]);
        motionCos[k] = std::cos (theta);
        motionSin[k] = std::sin (theta);
    }
    linesUsed = numLines;
    for (auto* s : { &block.low, &block.high })
    {
        std::fill (std::begin (s->s1), std::end (s->s1), 0.0);
        std::fill (std::begin (s->s2), std::end (s->s2), 0.0);
    }
    for (auto& s : block.stage)
    {
        std::fill (std::begin (s.ic1), std::end (s.ic1), 0.0);
        std::fill (std::begin (s.ic2), std::end (s.ic2), 0.0);
    }
    mixerFade = 1.0;
    for (auto& v : voices)
        clearMemory ? v.reset() : v.restart();
    for (int c = 0; c < 2; ++c)
    {
        std::fill (std::begin (inBlock[c]), std::end (inBlock[c]), 0.0);
        std::fill (std::begin (outBlock[c]), std::end (outBlock[c]), 0.0);
    }
    activeLines = numLines;
    drain = 0;
    const bool newMixer = mixerPending; // a change was waiting for a crossfade that is cut off here
    if (newMixer)
        configureMixer (mixers[(std::size_t) activeMixer]);
    mixerPending = false;
    position = 0;
    writeIndex = 0;
    running = false;
    modDepthNow = modDepth;
    if (reseed || structure.seededStart)
        restartModulators();
    updateGainVectors(); // no lines left to drain, gains at their targets
    lengthFade = 1.0;
    tapFade = 1.0;
    if (lengthsPending)
    {
        lengthsPending = false;
        assignLengths();
        designRemaining = numLines;
        tapsPending = true;
    }
    if (tapsPending)
        updateTaps();
    for (auto& l : lines)
    {
        l.age = kSettledAge;
        l.previousLength = l.length;
    }
    if (newMixer)
        setDecay (decay); // the scattering delays are part of the line lengths
    if (glide < 1.0 || glideLeft < 1.0)
        designRemaining = numLines;
    glide = glideLeft = 1.0;
    settleDesign();
    if (designRemaining > 0)
        designAll();
    for (int i = 0; i < numLines; ++i)
        snapFilters (i);
    updateStageCount();
    filtersFading = false;
    freezeMix = (freezeOn && freezeMode != FreezeMode::KillInput) ? 1.0 : 0.0;
    muteMix = (freezeOn && (freezeMode == FreezeMode::Freeze || freezeMode == FreezeMode::KillInput)) ? 1.0 : 0.0;
    governor = 1.0;
    heldPower = 0.0;
    for (int k = 0; k < (int) voices.size(); ++k)
    {
        voiceAmount[(std::size_t) k] = clamp01 (shimmer.amount * (numLines / 4) - k);
        voiceIdle[(std::size_t) k] = false; // its memory is empty
    }
    updateHoldGains();
}

void FeedbackDelayNetwork::setSeed (std::uint64_t seed) noexcept
{
    reseed = reseed || (running && seed != modSeed);
    modSeed = seed;
    if (! running)
        restartModulators();
}

void FeedbackDelayNetwork::restartModulators() noexcept
{
    reseed = false;
    Random r (modSeed);
    for (std::size_t i = 0; i < lfos.size(); ++i)
    {
        lfos[i].setSeed (r.nextUInt() | ((std::uint64_t) r.nextUInt() << 32));
        lfos[i].reset (r.nextUniform());
        modCurrent[i] = structure.seededStart ? lfos[i].value() : lfos[i].next();
        modStep[i] = 0.0;
    }
    modCounter = 0;
}

// ------------------------------------------------------------------------------------ structure

int FeedbackDelayNetwork::supportedLines (int n) noexcept
{
    int p = 4;
    while (p < n && p < kMaxLines)
        p <<= 1;
    return p;
}

void FeedbackDelayNetwork::setNumLines (int n) noexcept
{
    const int p = supportedLines (n);
    if (p == numLines)
        return;
    if (running)
    {
        for (int i = activeLines; i < p; ++i) // newly switched-on lines: silent until fresh content arrives
        {
            lines[(std::size_t) i].age = 0;
            std::fill (std::begin (block.y[i]), std::end (block.y[i]), 0.0);
            for (int c = 0; c < 2; ++c)
                outGain[c][(std::size_t) i] = inGain[c][(std::size_t) i] = 0.0;
        }
        // Lines switched off keep sounding until they are empty: they are fed nothing any more.
        double longest = 0.0;
        for (int i = p; i < std::max (activeLines, numLines); ++i)
            longest = std::max (longest, lines[(std::size_t) i].length);
        // Two matrix fades (one may be pending); v0.5 fades last longer and its scattering branches
        // still hold the old matrix's sound for up to their longest delay.
        const double scatter = structure.scatteredInput ? std::min (structure.scatterMs * 1.0e-3, kMaxScatterS) * fs : 0.0;
        const double fade = structure.scatteredInput ? (kStructureFadeS + kWarmS) * fs + scatter : kStructureFadeS * fs;
        // A fade of an earlier structure may still be running (up to 90 ms with long scattering delays), and
        // its matrix holds sound for as long as its own longest delay.
        const double before = mixerFade < 1.0 ? (1.0 - mixerFade) / mixerFadeStep : 0.0;
        const double held = std::max ({ scatter, (double) mixers[0].longest, (double) mixers[1].longest });
        if (p < numLines)
            drain = (int) (longest + std::max (modDepth, modDepthNow)) + 3 * kB + FdnBlock::kTaps + (int) (std::max (before, fade) + fade + held);
        activeLines = std::max (activeLines, p);
    }
    else
    {
        activeLines = p;
        drain = 0;
    }
    numLines = p;
    designCursor = 0;
    changeMixer();
    assignLengths();
    updateGainVectors();
}

void FeedbackDelayNetwork::changeMixer() noexcept
{
    if (! running)
    {
        configureMixer (mixers[(std::size_t) activeMixer]);
        mixerFade = 1.0;
        return;
    }
    if (mixerFade < 1.0)
    {
        if (mixers[(std::size_t) activeMixer].fresh)
            configureMixer (mixers[(std::size_t) activeMixer]); // several changes in one go: not heard yet
        else
            mixerPending = true; // a crossfade is running: the newest matrix follows it
        return;
    }
    activeMixer = 1 - activeMixer;
    auto& m = mixers[(std::size_t) activeMixer];
    // No clearing (up to 4 MB at 192 kHz in one block): mix() reads only what the new matrix wrote
    // since it was configured, exactly as from a cleared ring.
    configureMixer (m);
    mixerFade = 0.0;
    // v0.5 (long scattering delays): the crossfade lasts until every branch of the new matrix has
    // filled and faded in.
    mixerFadeStep = m.gated ? 1.0 / ((kStructureFadeS + kWarmS) * fs + m.longest) : 1.0 / (kStructureFadeS * fs);
}

void FeedbackDelayNetwork::setDelayLengths (const double* samples, int count) noexcept
{
    const double top = (double) (maxDelaySamples - 4) - modDepth;
    for (int i = 0; i < std::min (count, kMaxLines); ++i)
        nominal[(std::size_t) i] = std::clamp (samples[i], kMinDelay, top);
    if (supportedLines (count) != numLines)
        setNumLines (count);
    else
    {
        assignLengths();
        if (structure.lengthWeightedInput)
            updateGainVectors(); // (the input gains follow the lengths)
    }
}

void FeedbackDelayNetwork::assignLengths() noexcept
{
    const bool again = running && lengthFade == 0.0; // several changes in one go: not heard yet
    if (running && lengthFade < 1.0 && ! again)
    {
        lengthsPending = true; // a crossfade is running: the newest lengths follow it
        return;
    }
    // Each group gets lengths from the whole range: with ascending nominal lengths, group 1 takes
    // the even ones, groups 2 and 3 share the odd ones.
    int first[3], size[3];
    const int groups = groupLayout (numLines, structure.slopes, first, size);
    if (! again) // every line fades from where it is, also those that keep their length
        for (auto& l : lines)
            l.previousLength = l.length;
    bool changed = false;
    for (int g = 0; g < groups; ++g)
        for (int k = 0; k < size[g]; ++k)
        {
            const int i = first[g] + k;
            const int source = groups == 1 ? i : (g == 0 ? 2 * k : (groups == 2 ? 2 * k + 1 : 4 * k + (g == 1 ? 1 : 3)));
            auto& l = lines[(std::size_t) i];
            l.slope = g;
            l.length = nominal[(std::size_t) source];
            changed = changed || l.length != l.previousLength;
        }
    lengthFade = (running && changed) ? 0.0 : 1.0;
}

void FeedbackDelayNetwork::setStructure (const FdnStructure& s) noexcept
{
    if (s == structure)
        return;
    const bool mixing = s.scatterMs != structure.scatterMs || s.slopes != structure.slopes;
    structure = s;
    block.polyphase = s.polyphase;
    if (! running) // (while running, endBlock() glides them)
    {
        directNow = s.scatteredInput ? std::sqrt (clamp01 (s.directInput)) : 1.0;
        spreadNow = s.scatteredInput ? std::sqrt (1.0 - clamp01 (s.directInput)) : 0.0;
    }
    if (mixing)
        changeMixer();
    assignLengths();
    updateGainVectors();
}

void FeedbackDelayNetwork::configureMixer (Mixer& m) noexcept
{
    int first[3], size[3];
    m.lines = numLines;
    m.groups = groupLayout (numLines, structure.slopes, first, size);
    m.longest = std::clamp ((int) std::lround (structure.scatterMs * 1.0e-3 * fs), 0, (int) (kMaxScatterS * fs));
    Random rng (0x5CA77E2u);
    for (int g = 0; g < m.groups; ++g)
    {
        const int f = first[g], n = size[g];
        m.first[(std::size_t) g] = f;
        m.size[(std::size_t) g] = n;
        // Delays spread over [0, longest] in random order, a random target line and sign for each.
        int order[kMaxLines], target[kMaxLines];
        for (int k = 0; k < n; ++k)
            order[k] = target[k] = k;
        for (int k = n - 1; k > 0; --k)
        {
            std::swap (order[k], order[rng.nextInt (k + 1)]);
            std::swap (target[k], target[rng.nextInt (k + 1)]);
        }
        for (int k = 0; k < n; ++k)
        {
            const double spread = (order[k] + 0.5 * rng.nextUniform()) / (n - 0.5);
            m.delay[(std::size_t) (f + k)] = (int) std::lround (spread * m.longest);
            m.target[(std::size_t) (f + k)] = f + target[k];
            m.sign[(std::size_t) (f + k)] = rng.nextUniform() < 0.5 ? -1.0 : 1.0;
            m.gain[(std::size_t) (f + k)] = m.wantedGain[(std::size_t) (f + k)] = 1.0;
        }
    }
    m.write = 0;
    m.age = 0;
    m.gated = structure.scatteredInput;
    m.fresh = true;
    m.gliding = false;
    m.peakGain.fill (1.0);
}

void FeedbackDelayNetwork::updateGainVectors() noexcept
{
    // Input: left feeds the even rows of a Hadamard pattern, right the odd ones; output: two
    // orthogonal rows, Hadamard with fixed signs (orthogonal within every group too). Scaled so
    // that a unit impulse injects unit energy per channel; a group's output gain restores the level
    // its share of the lines would lose, times the level of its slope.
    const int n = numLines;
    int first[3], size[3];
    const int groups = groupLayout (n, structure.slopes, first, size);
    const double inScale = std::sqrt ((double) n / (n / 2));
    for (int g = 0; g < groups; ++g)
        for (int i = first[g]; i < first[g] + size[g]; ++i)
        {
            inTarget[0][(std::size_t) i] = (i % 2 == 0) ? inScale * hadamardEntry (1, i, n) : 0.0;
            inTarget[1][(std::size_t) i] = (i % 2 == 1) ? inScale * hadamardEntry (2, i, n) : 0.0;
            double level = 1.0;
            if (groups > 1)
            {
                const double db = structure.slopeLevelDb[(std::size_t) g];
                level = std::sqrt ((double) n / size[g]) * (db <= -119.0 ? 0.0 : dbToAmplitude (db));
            }
            level /= std::sqrt ((double) std::clamp (structure.outputTaps, 1, FdnStructure::kMaxTaps));
            if (structure.levelled)
                level *= std::sqrt (n / 16.0); // the stored energy spreads over n lines
            level *= structure.outputScale;
            level *= outputSign (size[g], i - first[g]);
            outTarget[0][(std::size_t) i] = level * hadamardEntry (n / 2 + 1, i, n);
            outTarget[1][(std::size_t) i] = level * hadamardEntry (n / 2 + 2, i, n);
        }
    // v0.5 (lengthWeightedInput): each line takes input energy in proportion to its length, so the
    // first passes leave the network at the level of the steady state. With equal shares the short
    // lines give theirs back first and the first tens of ms are mean(L) mean(1/L) too loud (+0.4 dB
    // for lengths from 20 to 65 ms). The energy of each channel stays 1.
    if (structure.lengthWeightedInput)
        for (int c = 0; c < 2; ++c)
        {
            double sum = 0.0, weighted = 0.0;
            for (int i = 0; i < n; ++i)
            {
                const double b = inTarget[c][(std::size_t) i];
                sum += b * b;
                weighted += b * b * lines[(std::size_t) i].length;
            }
            if (weighted > 0.0)
                for (int i = 0; i < n; ++i)
                    inTarget[c][(std::size_t) i] *= std::sqrt (lines[(std::size_t) i].length * sum / weighted);
        }
    // v0.5 input of the mixing matrix (scatteredInput): every branch gets 1 / sqrt n of each channel,
    // signs from a fixed pseudo-random pattern, the two channels orthogonal (unit energy each).
    constexpr std::uint64_t kSpreadSigns = 0xB1E4D63A59C27F15ull;
    for (int i = 0; i < kMaxLines; ++i)
    {
        int group = 0;
        while (group + 1 < groups && i >= first[group + 1])
            ++group;
        const double sign = ((kSpreadSigns >> (i % 64)) & 1u) != 0 ? 1.0 : -1.0;
        const double scale = i < n ? spreadLevel[(std::size_t) group] / std::sqrt ((double) n) : 0.0; // (setDecay)
        spreadTarget[0][(std::size_t) i] = sign * scale;
        spreadTarget[1][(std::size_t) i] = (i % 2 == 0 ? sign : -sign) * scale;
    }
    for (int i = n; i < kMaxLines; ++i)
        for (int c = 0; c < 2; ++c)
        {
            inTarget[c][(std::size_t) i] = 0.0;
            outTarget[c][(std::size_t) i] = (running && i < activeLines) ? outGain[c][(std::size_t) i] : 0.0; // draining
        }
    if (running)
    {
        gainFade = fadeRestart (gainFade);
        return;
    }
    gainFade = 1.0;
    for (int c = 0; c < 2; ++c)
    {
        outGain[c] = outTarget[c];
        inGain[c] = inTarget[c];
        inputSpread[c] = spreadTarget[c];
    }
}

void FeedbackDelayNetwork::setModulation (double depthSamples, double rateHz) noexcept
{
    modDepth = std::clamp (depthSamples, 0.0, 200.0);
    if (! running)
        modDepthNow = modDepth;
    Random spread (0x6D0Du);
    for (auto& l : lfos)
        l.setRate (rateHz * (0.8 + 0.4 * spread.nextUniform())); // decorrelated rates
}

void FeedbackDelayNetwork::setMotion (double depth01, double rateHz) noexcept
{
    motionTarget = clamp01 (depth01);
    if (! running)
        motionNow = motionTarget;
    const double rate = std::clamp (rateHz, 0.01, 10.0);
    for (std::size_t k = 0; k < motionStep.size(); ++k)
        motionStep[k] = 2.0 * kPi * rate * kMotionRatio[k] * kB / fs;
}

void FeedbackDelayNetwork::applyMotion (double (*y)[FdnBlock::kSamples]) noexcept
{
    if (motionNow == 0.0 && motionTarget == 0.0)
        return;
    const double step = kB / (kMotionGlideS * fs);
    motionNow = motionNow < motionTarget ? std::min (motionTarget, motionNow + step) : std::max (motionTarget, motionNow - step);
    // Pairs (2k, 2k + 1): both lines always belong to the same decay group (four lines form one group,
    // from eight on every group has an even size). Lines that are still draining go on turning.
    for (int i = 0; i + 1 < activeLines; i += 2)
    {
        const auto k = (std::size_t) (i / 2);
        double phase = motionPhase[k] + motionStep[k];
        if (phase > 2.0 * kPi)
            phase -= 2.0 * kPi;
        motionPhase[k] = phase;
        const double theta = kMotionMaxRad * motionNow * std::sin (phase);
        const double c0 = motionCos[k], s0 = motionSin[k], c1 = std::cos (theta), s1 = std::sin (theta);
        motionCos[k] = c1;
        motionSin[k] = s1;
        for (int s = 0; s < kB; ++s)
        {
            // Linear between the block ends, put back on the unit circle (one Newton step): the
            // rotation stays orthogonal to rounding, so a held tail keeps its energy.
            const double t = (s + 1.0) / kB;
            double cs = c0 + t * (c1 - c0), sn = s0 + t * (s1 - s0);
            const double r = 1.5 - 0.5 * (cs * cs + sn * sn);
            cs *= r;
            sn *= r;
            const double a = y[i][s], b = y[i + 1][s];
            y[i][s] = cs * a - sn * b;
            y[i + 1][s] = sn * a + cs * b;
        }
    }
}

void FeedbackDelayNetwork::setFreezeMode (FreezeMode m) noexcept
{
    if (m == freezeMode)
        return;
    freezeMode = m;
    governor = 1.0;
    updateHoldGains();
}

void FeedbackDelayNetwork::updateHoldGains() noexcept
{
    for (int i = 0; i < kMaxLines; ++i)
        block.holdGain[i] = (freezeMode == FreezeMode::NearInfinite)
                                ? std::min (kFreezeGain, decayGainForT60 (effectiveLength (i), kNearInfiniteS, fs))
                                : kFreezeGain * governor;
}

void FeedbackDelayNetwork::setShimmer (const ShimmerSettings& s) noexcept
{
    const bool voicing = s.semitones != shimmer.semitones || s.cutoffHz != shimmer.cutoffHz || ! voicesTuned;
    const bool amount = s.amount != shimmer.amount;
    if (! voicing && ! amount)
        return;
    shimmer = s;
    shimmer.amount = clamp01 (s.amount);
    voicesTuned = true;
    if (voicing)
        for (auto& v : voices)
        {
            v.setRatio (std::exp2 (std::clamp (s.semitones, -24.0, 24.0) / 12.0));
            v.setCutoff (s.cutoffHz);
        }
    setDecay (decay); // the shifted path is longer and has its own mean loss
}

void FeedbackDelayNetwork::updateTaps() noexcept
{
    // Tap k of K - 1 lies in the k-th K-th of its line; it carries the decay due after that delay.
    // While the network runs the taps crossfade to their new places and gains (20 ms).
    const bool again = running && tapFade == 0.0; // several changes in one go: not heard yet
    if (running && tapFade < 1.0 && ! again)
    {
        tapsPending = true;
        return;
    }
    tapsPending = false;
    const int extra = std::clamp (structure.outputTaps, 1, FdnStructure::kMaxTaps) - 1;
    if (! again)
    {
        tapsBefore = tapsNow;
        for (auto& line : taps)
            for (auto& t : line)
            {
                t.previousDelay = t.delay;
                t.previousGain = t.gain;
            }
    }
    tapsNow = extra;
    bool changed = tapsNow != tapsBefore;
    for (int i = 0; i < numLines; ++i)
    {
        const auto& l = lines[(std::size_t) i];
        const double t60 = std::max (decay.t60Mid * slopeRatio (l.slope), 0.01);
        for (int k = 0; k < extra; ++k)
        {
            auto& t = taps[(std::size_t) i][(std::size_t) k];
            t.delay = std::max (kB, (int) std::lround (l.length * (k + t.place) / (extra + 1)));
            t.gain = decayGainForT60 (t.delay, t60, fs);
            changed = changed || t.delay != t.previousDelay || t.gain != t.previousGain;
        }
    }
    tapFade = (running && changed) ? 0.0 : 1.0;
}

void FeedbackDelayNetwork::addTaps (double freezeBefore) noexcept
{
    double* const out[2] = { outBlock[0], outBlock[1] };
    const double after = std::min (1.0, tapFade + kB * lengthFadeStep), fade0 = smoothStep (tapFade), fade1 = smoothStep (after);
    for (int i = 0; i < activeLines; ++i)
    {
        const auto ui = (std::size_t) i;
        const auto& l = lines[ui];
        for (int k = 0; k < std::max (tapsNow, fade0 < 1.0 ? tapsBefore : 0); ++k)
        {
            const auto& t = taps[ui][(std::size_t) k];
            const double sign[2] = { t.sign[0] * outGain[0][ui], t.sign[1] * outGain[1][ui] };
            const double signBefore[2] = { t.sign[0] * outBefore[0][ui], t.sign[1] * outBefore[1][ui] };
            auto add = [&] (int delay, double gain, double from, double to) {
                if (l.age < delay + kB || (from == 0.0 && to == 0.0))
                    return; // (young line: switched on recently, stale content)
                const double g0 = from * (gain + freezeBefore * (1.0 - gain)), g1 = to * (gain + freezeMix * (1.0 - gain));
                const double* x = block.buffer[i] + ((writeIndex - delay + 1) & block.mask);
                if (gainFade < 1.0) // the output gains move too: linear from g0 x old to g1 x new
                {
                    kernels->addTap (x, g0, -g0 / kB, signBefore, out);
                    kernels->addTap (x, 0.0, g1 / kB, sign, out);
                }
                else
                {
                    kernels->addTap (x, g0, (g1 - g0) / kB, sign, out);
                }
            };
            if (k < tapsNow)
                add (t.delay, t.gain, fade0, fade1);
            if (k < tapsBefore && fade0 < 1.0)
                add (t.previousDelay, t.previousGain, 1.0 - fade0, 1.0 - fade1);
        }
    }
    tapFade = after;
    if (after >= 1.0 && tapsPending)
        updateTaps();
}

// ----------------------------------------------------------------------------------- processing

bool FeedbackDelayNetwork::isSilent (const Line& l) const noexcept
{
    // Switched on recently: what the reads reach was written before that.
    return l.age < (int) (std::max (l.length, l.previousLength) + std::max (modDepth, modDepthNow)) + 2 * kB + FdnBlock::kTaps;
}

void FeedbackDelayNetwork::beginBlock() noexcept
{
    running = true;
    auto& b = block;
    if (activeLines > numLines && (drain -= kB) <= 0)
    {
        for (int i = numLines; i < activeLines; ++i)
            for (int c = 0; c < 2; ++c)
                outGain[c][(std::size_t) i] = outTarget[c][(std::size_t) i] = 0.0;
        activeLines = numLines;
    }
    const int n = activeLines;
    linesUsed = std::max (linesUsed, n);
    b.lines = n;
    b.write = writeIndex;
    for (int i = 0; i < n; ++i)
        b.buffer[i] = ring.data() + (std::ptrdiff_t) i * (ringSize + FdnBlock::kGuard);

    if (glide < 1.0)
    {
        const double after = std::min (1.0, glide + glideStep);
        glideLeft *= 1.0 - fadeShare (glide, after);
        glide = after;
        designRemaining = numLines; // every line again and again on the way, and once more at its end
    }
    if (designRemaining > 0 && --designCountdown <= 0)
    {
        if (glideLeft < 1.0)
            advanceDesign();
        designCountdown = designInterval;
        designCursor = designCursor < numLines ? designCursor : 0;
        designLine (designCursor++);
        --designRemaining;
        updateStageCount();
    }
    if (filtersFading)
        fadeFilters();

    // Freeze: hold[] crossfades the filters to the lossless loop, inputGain[] mutes the input.
    const double holdTarget = (freezeOn && freezeMode != FreezeMode::KillInput) ? 1.0 : 0.0;
    const double muteTarget = (freezeOn && (freezeMode == FreezeMode::Freeze || freezeMode == FreezeMode::KillInput)) ? 1.0 : 0.0;
    auto ramp = [this] (double& x, double target) {
        if (x < target)
            x = std::min (target, x + freezeStep);
        else if (x > target)
            x = std::max (target, x - freezeStep);
    };
    b.holding = freezeMix > 0.0 || holdTarget > 0.0;
    const double freezeBefore = freezeMix;
    for (int s = 0; s < kB; ++s)
    {
        ramp (freezeMix, holdTarget);
        ramp (muteMix, muteTarget);
        b.hold[s] = freezeMix;
        inputGain[s] = 1.0 - muteMix;
    }

    // Read positions: length + smooth random modulation (control-rate targets, linear in between).
    const double depthBefore = modDepthNow;
    modDepthNow += kB * lengthFadeStep * (modDepth - modDepthNow);
    if (std::abs (modDepth - modDepthNow) < 1.0e-6)
        modDepthNow = modDepth;
    const bool still = (modDepthNow <= 0.0 && depthBefore <= 0.0) || (holdModulation && freezeMix >= 1.0);
    const double lo = kMinDelay - 2.0, hi = (double) maxDelaySamples - 4.0;
    b.crossfading = lengthFade < 1.0;
    for (int s = 0; s < kB; ++s)
    {
        if (! still)
        {
            if (modCounter == 0)
            {
                for (int i = 0; i < n; ++i)
                    modStep[(std::size_t) i] = (lfos[(std::size_t) i].next() - modCurrent[(std::size_t) i]) / kModInterval;
                modCounter = kModInterval;
            }
            --modCounter;
            for (int i = 0; i < n; ++i)
                modCurrent[(std::size_t) i] += modStep[(std::size_t) i];
        }
        const double depth = depthBefore + (modDepthNow - depthBefore) * (s + 1) / kB;
        double* p = b.position[s];
        if (b.crossfading)
        {
            double* q = b.positionB[s];
            for (int i = 0; i < n; ++i)
            {
                const double offset = depth * modCurrent[(std::size_t) i];
                p[i] = std::clamp (lines[(std::size_t) i].previousLength + offset, lo, hi);
                q[i] = std::clamp (lines[(std::size_t) i].length + offset, lo, hi);
            }
            lengthFade = std::min (1.0, lengthFade + lengthFadeStep);
            b.fade[s] = smoothStep (lengthFade);
        }
        else
        {
            for (int i = 0; i < n; ++i)
                p[i] = std::clamp (lines[(std::size_t) i].length + depth * modCurrent[(std::size_t) i], lo, hi);
        }
    }

    kernels->readAndFilter (b);

    if (b.crossfading && lengthFade >= 1.0)
    {
        for (auto& l : lines)
            l.previousLength = l.length;
        if (lengthsPending)
        {
            lengthsPending = false;
            assignLengths();
            setDecay (decay);
        }
    }
    for (int i = 0; i < n; ++i)
    {
        if (isSilent (lines[(std::size_t) i]))
        {
            std::fill (std::begin (b.y[i]), std::end (b.y[i]), 0.0); // switched on recently: stale content
            b.low.s1[i] = b.low.s2[i] = b.high.s1[i] = b.high.s2[i] = 0.0;
            for (int e = 0; e < b.stages; ++e)
                b.stage[e].ic1[i] = b.stage[e].ic2[i] = 0.0;
        }
    }

    for (std::size_t k = (std::size_t) n / 4; k < voices.size(); ++k)
        voiceIdle[k] = true; // the lines of these voices are switched off
    for (int k = 0; k < n / 4; ++k)
    {
        double& now = voiceAmount[(std::size_t) k];
        const double wanted = clamp01 (shimmer.amount * (numLines / 4) - k);
        bool& idle = voiceIdle[(std::size_t) k];
        if (now <= 0.0 && shimmer.amount <= 0.0)
        {
            idle = true;
            continue;
        }
        if (idle)
            voices[(std::size_t) k].restart();
        idle = false;
        now = now < wanted ? std::min (wanted, now + shimmerStep) : std::max (wanted, now - shimmerStep);
        // A held loop has to be lossless, and the shifted path is not: frozen, the voices only listen.
        if (const double amount = now * (1.0 - freezeMix); amount > 0.0)
            voices[(std::size_t) k].process (b.y[4 * k + 1], kB, amount);
        else
            voices[(std::size_t) k].listen (b.y[4 * k + 1], kB); // ready to fade in
    }

    for (int c = 0; c < 2; ++c)
        kernels->mixDown (b.y, outGain[c].data(), n, outBlock[c]);
    if (gainFade < 1.0)
        fadeOutputGains();
    if (tapsNow > 0 || tapFade < 1.0)
        addTaps (freezeBefore);
}

void FeedbackDelayNetwork::fadeOutputGains() noexcept
{
    // 20 ms from the old to the new output gains, linear within the block.
    std::array<double, kMaxLines> step {};
    const double share = fadeShare (gainFade, gainFade + kB * lengthFadeStep);
    for (int c = 0; c < 2; ++c)
    {
        outBefore[c] = outGain[c];
        for (std::size_t i = 0; i < (std::size_t) activeLines; ++i)
            step[i] = share * (outTarget[c][i] - outGain[c][i]);
        alignas (32) double extra[kB];
        kernels->mixDown (block.y, step.data(), activeLines, extra);
        for (int s = 0; s < kB; ++s)
            outBlock[c][s] += extra[s] * (s + 1) / kB;
        for (std::size_t i = 0; i < (std::size_t) activeLines; ++i)
            outGain[c][i] += step[i];
    }
}

void FeedbackDelayNetwork::mix (Mixer& m, double (*x)[kBlock], const double (*input)[kBlock]) noexcept
{
    m.fresh = false;
    auto transform = [&] (double (*v)[kBlock]) {
        for (int g = 0; g < m.groups; ++g)
        {
            const int n = m.size[(std::size_t) g];
            kernels->hadamard (v, m.first[(std::size_t) g], n, 1.0 / std::sqrt ((double) n));
        }
    };
    auto inject = [&] {
        if (input == nullptr)
            return;
        for (int i = 0; i < m.lines; ++i)
        {
            const auto ui = (std::size_t) i;
            const double a = inputSpread[0][ui], b = inputSpread[1][ui], da = spreadStep[0][ui], db = spreadStep[1][ui];
            for (int s = 0; s < kB; ++s)
            {
                const double t = (s + 1.0) / kB;
                x[i][s] += (a + t * da) * input[0][s] + (b + t * db) * input[1][s];
            }
        }
    };
    if (m.longest <= 0)
    {
        if (matrix == FeedbackMatrixType::Hadamard)
        {
            transform (x);
            inject();
            return;
        }
        double column[kMaxLines];
        for (int g = 0; g < m.groups; ++g)
            for (int s = 0; s < kB; ++s)
            {
                const int f = m.first[(std::size_t) g], n = m.size[(std::size_t) g];
                for (int i = 0; i < n; ++i)
                    column[i] = x[f + i][s];
                applyHouseholder (column, n);
                for (int i = 0; i < n; ++i)
                    x[f + i][s] = column[i];
            }
        inject();
        return;
    }
    if (m.gliding)
    {
        m.gliding = false;
        for (std::size_t i = 0; i < (std::size_t) m.lines; ++i)
        {
            const double distance = m.wantedGain[i] - m.gain[i];
            m.gain[i] = std::abs (distance) < 1.0e-9 ? m.wantedGain[i] : m.gain[i] + kB * lengthFadeStep * distance;
            m.gliding = m.gliding || m.gain[i] != m.wantedGain[i];
        }
    }
    // x <- H P D(z) H x  (+ the spread input before D(z), v0.5)
    transform (x);
    inject();
    alignas (32) double z[kMaxLines][kBlock];
    const int mask = scatterSize - 1;
    for (int i = 0; i < m.lines; ++i)
    {
        const auto j = (std::size_t) i;
        // The ring holds whole blocks; its first block is mirrored after its end, so every read is
        // contiguous.
        double* r = m.ring.data() + (std::ptrdiff_t) i * (scatterSize + kB);
        double* out = z[m.target[j]];
        const double gain = m.gain[j], sign = m.sign[j];
        std::memcpy (r + m.write, x[i], sizeof (double) * kB);
        if (m.write == 0)
            std::memcpy (r + scatterSize, x[i], sizeof (double) * kB);
        const double* d = r + ((m.write - m.delay[j]) & mask);
        // Reads of what this matrix wrote since it was configured: sample s is valid from
        // age + s >= delay. Before that the branch is silent, as with a cleared ring; v0.5 matrices
        // also fade each branch in over kWarmS once it is valid (no step when a long branch starts).
        const int valid = m.delay[j] - m.age; // first valid sample of this block
        const int warm = m.gated ? (int) (kWarmS * fs) : 0;
        if (valid > 0 || (m.gated && m.age - m.delay[j] < warm))
        {
            for (int s = 0; s < kB; ++s)
            {
                const double w = s < valid ? 0.0 : (m.gated ? smoothStep (std::min (1.0, (s - valid + 1.0) / warm)) : 1.0);
                const double g = block.holding ? gain + block.hold[s] * (1.0 - gain) : gain;
                out[s] = sign * g * (s < valid ? 0.0 : w * d[s]);
            }
            continue;
        }
        if (block.holding)
            for (int s = 0; s < kB; ++s) // lossless while frozen: the compensation gain goes to 1
                out[s] = sign * (gain + block.hold[s] * (1.0 - gain)) * d[s];
        else
            for (int s = 0; s < kB; ++s)
                out[s] = sign * gain * d[s];
    }
    m.write = (m.write + kB) & mask;
    m.age = std::min (m.age + kB, 1 << 30);
    transform (z);
    std::memcpy (x, z, sizeof (double) * kB * (std::size_t) m.lines);
}

void FeedbackDelayNetwork::process (const double* inL, const double* inR, double* outL, double* outR, int n) noexcept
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

void FeedbackDelayNetwork::feedBack (Mixer& m, double (*x)[kBlock], const double (*input)[kBlock]) noexcept
{
    mix (m, x, input);
    for (int i = m.lines; i < activeLines; ++i) // lines that are not part of this matrix get nothing
        std::fill (x[i], x[i] + kB, 0.0);
}

void FeedbackDelayNetwork::endBlock() noexcept
{
    const int n = activeLines;
    auto* y = block.y;
    if (freezeOn && freezeMode == FreezeMode::Infinite)
    {
        // Energy governor: new input keeps entering a lossless loop, so the loop gain gives way as
        // the stored energy passes the ceiling. It only ever reduces the gain.
        double power = 0.0;
        for (int i = 0; i < n; ++i)
            for (int s = 0; s < kB; ++s)
                power += y[i][s] * y[i][s];
        power /= numLines * kB;
        heldPower = power + aGovernor * (heldPower - power);
        governor = heldPower > kGovernorCeiling ? std::max (0.7, std::sqrt (kGovernorCeiling / heldPower)) : 1.0;
        for (int i = 0; i < n; ++i)
            block.holdGain[i] = kFreezeGain * governor;
    }

    // Input gains fade together with the output gains (gainFade), linear within the block.
    const bool gliding = gainFade < 1.0;
    const double gainAfter = std::min (1.0, gainFade + kB * lengthFadeStep), share = fadeShare (gainFade, gainAfter);

    // v0.5 (FdnStructure::scatteredInput): the input enters every branch of the mixing matrix before
    // its scattering delays, so its first pass is spread like every later one and the tail does not
    // start with a louder first pass. Its weights glide with the other gains (a step would be a
    // broadband click that then reverberates).
    // The two shares glide over 20 ms when the structure changes (e.g. from Classic 0.4 to Current).
    const double directBefore = directNow, spreadBefore = spreadNow;
    {
        const double step = kB * lengthFadeStep;
        const double wantedDirect = structure.scatteredInput ? std::sqrt (clamp01 (structure.directInput)) : 1.0;
        const double wantedSpread = structure.scatteredInput ? std::sqrt (1.0 - clamp01 (structure.directInput)) : 0.0;
        directNow = directNow < wantedDirect ? std::min (wantedDirect, directNow + step) : std::max (wantedDirect, directNow - step);
        spreadNow = spreadNow < wantedSpread ? std::min (wantedSpread, spreadNow + step) : std::max (wantedSpread, spreadNow - step);
    }
    const bool scatteredInput = spreadBefore > 0.0 || spreadNow > 0.0;
    alignas (32) double injected[2][kBlock];
    if (scatteredInput)
    {
        for (int c = 0; c < 2; ++c)
        {
            for (int s = 0; s < kB; ++s)
                injected[c][s] = (spreadBefore + (s + 1.0) / kB * (spreadNow - spreadBefore)) * inputGain[s] * inBlock[c][s];
            for (int i = 0; i < kMaxLines; ++i)
                spreadStep[c][(std::size_t) i] = gliding ? share * (spreadTarget[c][(std::size_t) i] - inputSpread[c][(std::size_t) i]) : 0.0;
        }
    }
    const double (*input)[kBlock] = scatteredInput ? injected : nullptr;

    applyMotion (y); // v0.5 (off: nothing)

    if (mixerFade < 1.0)
    {
        alignas (32) double old[kMaxLines][kBlock];
        std::memcpy (old, y, sizeof (old));
        feedBack (mixers[(std::size_t) (1 - activeMixer)], old, input);
        feedBack (mixers[(std::size_t) activeMixer], y, input);
        for (int s = 0; s < kB; ++s)
        {
            mixerFade = std::min (1.0, mixerFade + mixerFadeStep);
            const double f = smoothStep (mixerFade);
            for (int i = 0; i < n; ++i)
                y[i][s] = old[i][s] + f * (y[i][s] - old[i][s]); // convex: still passive
        }
        if (mixerFade >= 1.0 && mixerPending)
        {
            mixerPending = false;
            changeMixer();
            setDecay (decay); // the scattering delays are part of the line lengths
        }
    }
    else
    {
        feedBack (mixers[(std::size_t) activeMixer], y, input);
    }
    if (scatteredInput && gliding)
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < kMaxLines; ++i)
                inputSpread[c][(std::size_t) i] += spreadStep[c][(std::size_t) i];

    const int first = (writeIndex + 1) & block.mask;
    const bool plain = first >= FdnBlock::kGuard && first + kB <= ringSize;
    for (int i = 0; i < n; ++i)
    {
        auto& l = lines[(std::size_t) i];
        double* r = ring.data() + (std::ptrdiff_t) i * (ringSize + FdnBlock::kGuard);
        const double gl = inGain[0][(std::size_t) i], gr = inGain[1][(std::size_t) i];
        if (scatteredInput)
        {
            // Part of the input (directInput) still enters the lines themselves, so the tail starts
            // at once instead of building up over the scattering delays.
            const auto ui = (std::size_t) i;
            const double dl = gliding ? share * (inTarget[0][ui] - gl) : 0.0, dr = gliding ? share * (inTarget[1][ui] - gr) : 0.0;
            for (int s = 0; s < kB; ++s)
            {
                const double t = (s + 1.0) / kB;
                const double direct = directBefore + t * (directNow - directBefore);
                const int k = (first + s) & block.mask;
                r[k] = y[i][s] + inputGain[s] * direct * ((gl + t * dl) * inBlock[0][s] + (gr + t * dr) * inBlock[1][s]);
                if (k < FdnBlock::kGuard)
                    r[ringSize + k] = r[k];
            }
            inGain[0][ui] = gl + dl;
            inGain[1][ui] = gr + dr;
        }
        else if (gliding)
        {
            const auto ui = (std::size_t) i;
            const double dl = share * (inTarget[0][ui] - gl), dr = share * (inTarget[1][ui] - gr);
            for (int s = 0; s < kB; ++s)
            {
                const double t = (s + 1.0) / kB;
                const int at = (first + s) & block.mask;
                r[at] = y[i][s] + inputGain[s] * ((gl + t * dl) * inBlock[0][s] + (gr + t * dr) * inBlock[1][s]);
                if (at < FdnBlock::kGuard)
                    r[ringSize + at] = r[at];
            }
            inGain[0][ui] = gl + dl;
            inGain[1][ui] = gr + dr;
        }
        else if (plain)
        {
            double* w = r + first;
            for (int s = 0; s < kB; ++s)
                w[s] = y[i][s] + inputGain[s] * (gl * inBlock[0][s] + gr * inBlock[1][s]);
        }
        else
        {
            for (int s = 0; s < kB; ++s)
            {
                const int k = (first + s) & block.mask;
                r[k] = y[i][s] + inputGain[s] * (gl * inBlock[0][s] + gr * inBlock[1][s]);
                if (k < FdnBlock::kGuard)
                    r[ringSize + k] = r[k]; // the end of the ring mirrors its beginning
            }
        }
        if (l.age < kSettledAge)
            l.age += kB;
    }
    writeIndex = (writeIndex + kB) & block.mask;
    if (gliding && (gainFade = gainAfter) >= 1.0)
        for (int c = 0; c < 2; ++c)
        {
            outGain[c] = outTarget[c];
            inGain[c] = inTarget[c];
            inputSpread[c] = spreadTarget[c];
        }
}

} // namespace zygote::reverb
