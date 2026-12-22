#include "DSP/Analysis/TailEstimate.h"

#include "DSP/Delay/FeedbackEq.h"
#include "DSP/Engine/ParameterMapping.h"

#include <cmath>
#include <limits>

namespace zygote::reverb
{
namespace
{
    /** Analogue second-order shelf with Q = 1 / sqrt 2 (the network's damping filters): share of its
        dB gain that is reached at `ratio` = f / f_c, for a high shelf and small gains. */
    double shelfShare (double ratio) noexcept
    {
        const double r4 = ratio * ratio * ratio * ratio;
        return r4 / (1.0 + r4);
    }

    /** dB gain of a decay bell at f, relative to its centre gain. */
    double bellShare (double f, double centre, double q) noexcept
    {
        const double x = f / centre - centre / f;
        return 1.0 / (1.0 + q * q * x * x);
    }

    /** A time control in seconds, or its note value while it follows the tempo. */
    double secondsOf (const float* v, int sync, int ms, int division, double tempoBpm, double longest) noexcept
    {
        const double s = v[sync] >= 0.5f ? params::noteDivisionBeats ((int) std::lround (v[division])) * 60.0 / std::clamp (tempoBpm, 20.0, 999.0)
                                         : v[ms] * 1.0e-3;
        return std::min (s, longest);
    }

    /** The longest pre-delay on a way to the tail. Until v0.4 the tail's share of the early reflections got it twice. */
    double preDelaySeconds (const float* v, double tempoBpm, bool early, bool late) noexcept
    {
        const double once = secondsOf (v, params::preDelaySync, params::preDelay, params::preDelayDiv, tempoBpm, 0.5);
        const int path = params::sendIndex ((int) Node::EarlyReflections, (int) Node::LateTail);
        return early && late && params::engineGeneration (v) <= 4 && path >= 0 && v[path] > 0.0f ? 2.0 * once : once;
    }

    /** Bit n set: node n is on, receives the input (directly or through other nodes) and reaches the
        wet output. Nodes without a route add nothing to the tail. */
    unsigned heardNodes (const float* v) noexcept
    {
        using namespace params;
        const int switches[kNumNodes] = { onEarly, onLate, onDelay, onPingPong, onChorus, onFlanger, onDiffusion, onConv };
        auto send = [v, &switches] (int from, int to) {
            const int i = sendIndex (from, to);
            return i >= 0 && v[i] > 0.0f && (from >= kNumNodes || v[switches[from]] >= 0.5f) && (to >= kNumNodes || v[switches[to]] >= 0.5f);
        };
        unsigned fed = 0, heard = 0;
        for (int pass = 0; pass < kNumNodes; ++pass)
            for (int n = 0; n < kNumNodes; ++n)
            {
                bool in = send (kInputSource, n), out = send (n, kWetOutput);
                for (int m = 0; m < kNumNodes; ++m)
                {
                    in = in || (m != n && ((fed >> m) & 1u) != 0u && send (m, n));
                    out = out || (m != n && ((heard >> m) & 1u) != 0u && send (n, m));
                }
                fed |= in ? 1u << n : 0u;
                heard |= out ? 1u << n : 0u;
            }
        return fed & heard;
    }
} // namespace

double longestDecaySeconds (const float* v) noexcept
{
    using namespace params;
    const double t60 = std::max ((double) v[decay], 0.05);
    const double low = std::clamp ((double) v[lowDecay], 0.1, 4.0), high = std::clamp ((double) v[highDecay], 0.05, 2.0);
    // Relative loss per second (1 = the mid band) at f: the shelves add loss in proportion.
    auto lossAt = [&] (double f) {
        const double lowShare = 1.0 - shelfShare (f / std::max ((double) v[lowCross], 20.0));
        const double highShare = shelfShare (f / std::max ((double) v[highCross], 20.0));
        return 1.0 + lowShare * (1.0 / low - 1.0) + highShare * (1.0 / high - 1.0);
    };

    DecaySpec spec;
    spec.t60Mid = t60;
    spec.t60Low = low * t60;
    spec.t60High = high * t60;
    spec.lowCrossoverHz = v[lowCross];
    spec.highCrossoverHz = v[highCross];
    params::applyDecayEq (v, spec); // (the parametric bands may be set in dB/s)
    double longest = 0.0; // times t60
    auto check = [&] (double f, double graphicScale) {
        double loss = lossAt (f) / std::max (graphicScale, 0.05);
        for (const auto& b : spec.bands)
            if (b.on)
                loss *= 1.0 + bellShare (f, b.freqHz, b.q) * (1.0 / std::clamp (b.scale, 0.05, 20.0) - 1.0);
        longest = std::max (longest, 1.0 / std::max (loss, 1.0e-3));
    };
    bool equalised = false;
    for (int k = 0; k < DecaySpec::kGraphicBands; ++k)
    {
        check (DecaySpec::kGraphicCentres[k], v[decEq01 + k]);
        equalised = equalised || v[decEq01 + k] != 1.0f;
    }
    for (int f : { (int) decB1Freq, (int) decB2Freq })
    {
        const double place = std::log2 (std::clamp ((double) v[f], 31.5, 16000.0) / 31.5);
        const int k = std::min (DecaySpec::kGraphicBands - 2, (int) place);
        check (v[f], std::max (v[decEq01 + k], v[decEq01 + k + 1]));
    }
    check (20.0, v[decEq01]);
    if (equalised)
        longest *= 1.1;

    // Slope k starts at L_k dB and falls 60 dB in T_k: it reaches -60 dB after T_k (60 + L_k) / 60.
    double stretch = 1.0;
    const int count = params::engineGeneration (v) <= 3 ? 1 : 1 + std::clamp ((int) std::lround (v[slopes]), 0, 2);
    const int slope[2][2] = { { slope2Time, slope2Level }, { slope3Time, slope3Level } };
    for (int k = 1; k < count; ++k)
        stretch = std::max (stretch, (double) v[slope[k - 1][0]] * (60.0 + v[slope[k - 1][1]]) / 60.0);
    return t60 * longest * stretch;
}

double estimateTailSeconds (const float* v, double tempoBpm, double convolutionTailS, FeedbackGains known) noexcept
{
    using namespace params;
    auto on = [v] (int i) { return v[i] >= 0.5f; };
    const unsigned heard = heardNodes (v);
    auto active = [heard] (Node n) { return ((heard >> (int) n) & 1u) != 0u; };
    const auto mode = (FreezeMode) std::clamp ((int) std::lround (v[freezeMode]), 0, (int) FreezeMode::Count - 1);
    const bool lateHeld = on (freeze) && active (Node::LateTail) && (mode == FreezeMode::Freeze || mode == FreezeMode::Infinite);
    if (lateHeld || (on (dlyFreeze) && active (Node::Delay)) || (on (ppFreeze) && active (Node::PingPong)))
        return std::numeric_limits<double>::infinity();

    double tails[4] {};
    if (active (Node::LateTail))
    {
        tails[0] = longestDecaySeconds (v);
        if (on (freeze) && mode == FreezeMode::NearInfinite)
            tails[0] = std::max (tails[0], FeedbackDelayNetwork::kNearInfiniteS);
    }
    // Repeats fall by 20 log10 (feedback) dB per period: time to -60 dB.
    auto echoes = [] (double period, double feedback) {
        return feedback > 0.001 ? period * std::max (1.0, std::log (1.0e-3) / std::log (std::min (feedback, 0.999))) : period;
    };
    auto period = [&] (int sync, int ms, int division, double longest) { return secondsOf (v, sync, ms, division, tempoBpm, longest); };
    // Loop gain at the frequency that rings longest: the feedback EQ may boost it, up to 0.98.
    auto loopGain = [&] (double knownGain, int feedback, int lowCut, int highCut) {
        const double fb = 0.01 * v[feedback];
        if (knownGain >= 0.0)
            return std::max (fb, std::min (0.98, knownGain));
        const auto eq = params::feedbackEqSettings (v);
        if (! eq.on || fb <= 0.0)
            return fb;
        const double peak = feedbackLoopPeak (eq, v[lowCut], v[highCut], 48000.0);
        return std::max (fb, std::min (0.98, fb * peak));
    };
    if (active (Node::Delay))
    {
        const double left = period (dlySync, dlyTimeL, dlyDivL, DelayEngine::kMaxTimeS);
        double longest = std::max (left, period (dlySync, dlyTimeR, dlyDivR, DelayEngine::kMaxTimeS));
        double gain = loopGain (known.delay, dlyFeedback, dlyLowCut, dlyHighCut);
        if (std::lround (v[dlyPitch]) != 0)
        {
            longest = std::max (longest, DelayEngine::kPitchDelayS); // no repeat can be shorter
            gain *= 0.866;                                           // the overlapping grains lose 1.25 dB and more
        }
        tails[1] = echoes (longest, gain) + (on (dlyReverse) ? longest : 0.0);
        if ((int) std::lround (v[dlyMode]) == 2 && v[dlyTap4] > 0.0f)
            tails[1] += 0.5 * left; // the tap at 3/2 of the time comes after the repeat
    }
    if (active (Node::PingPong))
    {
        const double hop = period (ppSync, ppTime, ppDiv, PingPongEngine::kMaxTimeS);
        tails[2] = echoes (hop, loopGain (known.pingPong, ppFeedback, ppLowCut, ppHighCut)) + hop * std::abs (0.01 * v[ppAsym]);
    }
    if (active (Node::Convolution))
        tails[3] = v[convPreDelay] * 1.0e-3 + convolutionTailS;

    double longest = 0.0, sum = 0.0;
    for (double t : tails)
    {
        longest = std::max (longest, t);
        sum += t;
    }
    const bool early = active (Node::EarlyReflections), late = active (Node::LateTail);
    const double reverbDelay = early || late ? preDelaySeconds (v, tempoBpm, early, late) + 0.15 : 0.0; // and the early reflections
    return std::min (kMaxTailSeconds, reverbDelay + longest + 0.5 * (sum - longest));
}

double longestTransitSeconds (const float* v, double tempoBpm, double convolutionTailS) noexcept
{
    using namespace params;
    const unsigned heard = heardNodes (v);
    auto active = [heard] (Node n) { return ((heard >> (int) n) & 1u) != 0u; };
    double sum = 0.0;
    if (active (Node::EarlyReflections) || active (Node::LateTail))
        sum += preDelaySeconds (v, tempoBpm, active (Node::EarlyReflections), active (Node::LateTail));
    if (active (Node::EarlyReflections))
        sum += 0.15;
    if (active (Node::LateTail))
        sum += 0.5; // onset, longest delay line and scattering
    if (active (Node::Delay))
    {
        const double longest = std::max (secondsOf (v, dlySync, dlyTimeL, dlyDivL, tempoBpm, DelayEngine::kMaxTimeS),
                                         secondsOf (v, dlySync, dlyTimeR, dlyDivR, tempoBpm, DelayEngine::kMaxTimeS));
        sum += (v[dlyReverse] >= 0.5f ? 2.0 : 1.5) * longest + 0.1; // (backwards: a chunk is recorded, then played; the last tap)
    }
    if (active (Node::PingPong))
        sum += secondsOf (v, ppSync, ppTime, ppDiv, tempoBpm, PingPongEngine::kMaxTimeS) * v[ppStages] * (1.0 + std::abs (0.01 * v[ppAsym]));
    if (active (Node::Chorus) || active (Node::Flanger) || active (Node::Diffusion))
        sum += 0.3;
    if (active (Node::Convolution))
        sum += v[convPreDelay] * 1.0e-3 + convolutionTailS;
    return sum;
}

double loopTailSeconds (double tailS, double lapS, double gainBound, bool throughReverb) noexcept
{
    if (! std::isfinite (tailS))
        return tailS;
    const double gain = throughReverb ? 0.25 * gainBound : gainBound;
    if (gain >= 0.999)
        return kMaxTailSeconds;
    return std::min (kMaxTailSeconds, tailS + lapS * std::max (1.0, std::log (1.0e-3) / std::log (std::max (gain, 1.0e-3))));
}

} // namespace zygote::reverb
