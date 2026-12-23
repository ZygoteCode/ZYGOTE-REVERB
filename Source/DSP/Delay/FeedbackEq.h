#pragma once

#include "DSP/Eq/ParametricEq.h"

#include <algorithm>
#include <cmath>

namespace zygote::reverb
{
/** Largest gain over frequency of a delay feedback path: feedback EQ times the TPT one-pole high
    cut and low cut (|LP| = 1/sqrt(1 + x^2), |HP| = x'/sqrt(1 + x'^2), x = tan(w/2)/tan(pi fc/fs)),
    with the narrow peaks of the bands found by ParametricEqCurve::peak(). Above 0 dB a margin of
    min(0.5 dB, peak) stays on top; at or below 0 dB none is needed (the cuts, shelves, notches and
    band passes used without boost never exceed unity), so the feedback ceiling of 0.98 is unchanged
    unless something boosts. With loop gain fb * peak < 1 the feedback loop stays a contraction
    (docs/EQ.md section 6). */
[[nodiscard]] inline double feedbackLoopPeak (const ParametricEqSettings& eq, double lowCutHz, double highCutHz, double fs) noexcept
{
    const double gHigh = std::tan (kPi * std::clamp (highCutHz, 10.0, 0.45 * fs) / fs);
    const double gLow = std::tan (kPi * std::clamp (lowCutHz, 1.0, 0.45 * fs) / fs);
    const double worst = ParametricEqCurve (eq, fs).peak ([&] (double t) {
        const double xl = t / gHigh, xh = t / gLow;
        return (1.0 / std::sqrt (1.0 + xl * xl)) * (xh / std::sqrt (1.0 + xh * xh));
    });
    const double peakDb = amplitudeToDb (worst);
    return peakDb <= 0.0 ? worst : dbToAmplitude (peakDb + std::min (0.5, peakDb));
}

/** Mean time the one-pole cuts in a feedback loop take to glide to a new place. */
inline constexpr double kLoopCutS = 0.020;

/** Gain of a feedback loop while the path in it changes (v0.6). A path that never amplifies by more than P takes any
    gain up to 0.98 / P. While the feedback EQ crossfades from A to B the path is (1 - x) A + x B, bounded by
    (1 - x) P_A + x P_B. With the gains g_A <= 0.98 / P_A and g_B <= 0.98 / P_B,

        1 / g = (1 - x) / g_A + x / g_B      gives      g ((1 - x) P_A + x P_B) <= 0.98

    at every sample, however long the crossfade is and however often the EQ changes. While a cut glides the path may
    reach the peak of the EQ alone: the gain goes to what that allows in the same way, ahead of the cut, and comes back
    once the cut has arrived. At rest the gain is min (feedback, 0.98 / P) to the last bit.

    (When the feedback and the EQ moved on courses of their own, their product passed 1 for a moment: settings that
    kept changing let the loop grow without end. A gain that is the smaller of two curves has a corner where they
    cross: a click.) */
class LoopGain
{
public:
    static constexpr double kMost = 0.98;
    /** Largest gain for a path with this peak. */
    [[nodiscard]] static double limit (double peak) noexcept { return std::min (kMost, kMost / std::max (peak, 1.0e-6)); }

    void prepare (double sampleRate) noexcept
    {
        for (State* s : { &before, &now })
            for (SoftSmoother* g : { &s->rest, &s->open })
                g->setTimeConstant (0.020, sampleRate);
        cutting.setTimeConstant (0.25 * kLoopCutS, sampleRate); // (a cut that opens lets through most of a band early on its way)
        cutTime = (int) std::ceil (5.0 * kLoopCutS * sampleRate);
    }
    /** What the feedback control asks for. */
    void setFeedback (double f) noexcept
    {
        feedback = f;
        before.aim (f);
        now.aim (f);
    }
    /** The newest settings of the path.
        @param restPeak  its largest gain
        @param openPeak  that of the EQ alone, wherever the cuts are */
    void setPath (double restPeak, double openPeak, bool eqChanges, bool cutsMove) noexcept
    {
        newestRest = limit (restPeak);
        newestOpen = limit (openPeak);
        waiting = waiting || eqChanges;
        if (cutsMove)
        {
            cutsLeft = cutTime;
            arrived = false;
        }
    }
    /** Straight to the settings (nothing has been heard yet). @param changesTaken  of the EQ, as below */
    void arrive (unsigned changesTaken) noexcept
    {
        now.restLimit = newestRest;
        now.openLimit = newestOpen;
        now.aim (feedback);
        now.rest.snapToTarget();
        now.open.snapToTarget();
        seen = changesTaken;
        waiting = false;
        arrived = true;
        cutsLeft = 0;
        cutting.snap (0.0);
    }
    /** Once per sample, after the EQ. @param changesTaken, share  ParametricEq::changesTaken(), ParametricEq::share() */
    [[nodiscard]] double next (unsigned changesTaken, double share) noexcept
    {
        if (changesTaken != seen)
        {
            // The EQ has begun to crossfade to the newest settings: their gain goes on from the one that plays, as far as
            // they allow it. (It keeps its motion: a band that changes all the time must not hold the feedback up.)
            seen = changesTaken;
            waiting = false;
            before = now;
            now.openLimit = newestOpen;
            now.restLimit = arrived ? newestRest : newestOpen; // (the peak at rest is that of the cuts at their new places)
            now.rest.limitTo (now.restLimit);
            now.open.limitTo (now.openLimit);
            now.aim (feedback);
        }
        cutting.setTarget (cutsLeft > 0 ? 1.0 : 0.0);
        if (cutsLeft > 0)
            --cutsLeft;
        const double cut = cutting.next();
        if (! arrived && cut == 1.0) // nothing of the gains at rest is heard now: they change to those of the new cuts
        {
            arrived = true;
            before.settle (before.openLimit, feedback);
            now.settle (waiting ? now.openLimit : newestRest, feedback);
        }
        const double b = now.next (cut);
        return share >= 1.0 ? b : mix (before.next (cut), b, share);
    }

private:
    /** Harmonic crossfade. */
    [[nodiscard]] static double mix (double a, double b, double x) noexcept
    {
        if (x <= 0.0 || x >= 1.0)
            return x <= 0.0 ? a : b;
        return a * b > 0.0 ? a * b / ((1.0 - x) * b + x * a) : 0.0;
    }
    struct State // of the EQ: what it allows with the cuts at rest, and wherever they are
    {
        double restLimit = kMost, openLimit = kMost;
        SoftSmoother rest, open;

        void aim (double f) noexcept
        {
            rest.setTarget (std::min (f, restLimit));
            open.setTarget (std::min (f, openLimit));
        }
        void settle (double limitAtRest, double f) noexcept
        {
            restLimit = limitAtRest;
            rest.snap (std::min (f, restLimit));
        }
        [[nodiscard]] double next (double cut) noexcept
        {
            const double a = rest.next(), b = open.next();
            return mix (a, b, cut);
        }
    };

    State before, now;
    SoftSmoother cutting; // 0: the cuts are at rest, 1: they may be anywhere
    double feedback = 0.0, newestRest = kMost, newestOpen = kMost;
    unsigned seen = 0;
    int cutsLeft = 0, cutTime = 3840;
    bool waiting = false, arrived = true;
};

} // namespace zygote::reverb
