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

    double longest = 0.0; // times t60
    auto check = [&] (double f, double graphicScale) {
        double loss = lossAt (f) / std::max (graphicScale, 0.05);
        const int bands[2][4] = { { decB1On, decB1Freq, decB1Q, decB1Scale }, { decB2On, decB2Freq, decB2Q, decB2Scale } };
        for (const auto& b : bands)
            if (v[b[0]] >= 0.5f)
                loss *= 1.0 + bellShare (f, v[b[1]], v[b[2]]) * (1.0 / std::clamp ((double) v[b[3]], 0.05, 20.0) - 1.0);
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
    const int count = (v[engine] >= 0.5f) ? 1 : 1 + std::clamp ((int) std::lround (v[slopes]), 0, 2);
    const int slope[2][2] = { { slope2Time, slope2Level }, { slope3Time, slope3Level } };
    for (int k = 1; k < count; ++k)
        stretch = std::max (stretch, (double) v[slope[k - 1][0]] * (60.0 + v[slope[k - 1][1]]) / 60.0);
    return t60 * longest * stretch;
}

double estimateTailSeconds (const float* v, double tempoBpm, double convolutionTailS) noexcept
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
    auto period = [&] (int sync, int ms, int division, double longest) {
        const double s = on (sync) ? noteDivisionBeats ((int) std::lround (v[division])) * 60.0 / std::clamp (tempoBpm, 20.0, 999.0)
                                   : v[ms] * 1.0e-3;
        return std::min (s, longest);
    };
    // Loop gain at the frequency that rings longest: the feedback EQ may boost it, up to 0.98.
    auto loopGain = [&] (int feedback, int lowCut, int highCut) {
        const double fb = 0.01 * v[feedback];
        const auto eq = params::feedbackEqSettings (v);
        if (! eq.on || fb <= 0.0)
            return fb;
        const double peak = feedbackLoopPeak (eq, v[lowCut], v[highCut], 48000.0);
        return std::max (fb, std::min (0.98, fb * peak));
    };
    if (active (Node::Delay))
    {
        const double left = period (dlySync, dlyTimeL, dlyDivL, DelayEngine::kMaxTimeS);
        const double longest = std::max (left, period (dlySync, dlyTimeR, dlyDivR, DelayEngine::kMaxTimeS));
        tails[1] = echoes (longest, loopGain (dlyFeedback, dlyLowCut, dlyHighCut)) + (on (dlyReverse) ? longest : 0.0);
        if ((int) std::lround (v[dlyMode]) == 2 && v[dlyTap4] > 0.0f)
            tails[1] += 0.5 * left; // the tap at 3/2 of the time comes after the repeat
    }
    if (active (Node::PingPong))
    {
        const double hop = period (ppSync, ppTime, ppDiv, PingPongEngine::kMaxTimeS);
        tails[2] = echoes (hop, loopGain (ppFeedback, ppLowCut, ppHighCut)) + hop * std::abs (0.01 * v[ppAsym]);
    }
    if (active (Node::Convolution))
        tails[3] = v[convPreDelay] * 1.0e-3 + convolutionTailS;

    double longest = 0.0, sum = 0.0;
    for (double t : tails)
    {
        longest = std::max (longest, t);
        sum += t;
    }
    const double reverbDelay = (active (Node::LateTail) || active (Node::EarlyReflections)) ? v[preDelay] * 1.0e-3 + 0.15 : 0.0; // and the early reflections
    return std::min (kMaxTailSeconds, reverbDelay + longest + 0.5 * (sum - longest));
}

} // namespace zygote::reverb
