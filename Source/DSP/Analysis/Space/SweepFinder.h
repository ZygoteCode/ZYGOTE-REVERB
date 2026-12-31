#pragma once

#include "DSP/Analysis/Space/SpaceSignal.h"

#include <cmath>

namespace zygote::reverb::space
{
/** A short delay that moves with one LFO, found on a recording: a flanger or a classic chorus, y = x + mix v,
    v(t) = (x + feedback v)(t - d(t)), d = centre + depth lfo (rate t + phase), the right side `stereoPhase` ahead. */
struct Sweep
{
    bool present = false;
    bool triangle = false;       // else a sine
    bool central = false;        // only what is in the middle goes through it: a dry sound, and a room beside it (as Echo::central)
    double centreMs = 0.0, depthMs = 0.0, rateHz = 0.0;
    double phase = 0.0;          // of the left side at the start of the recording, cycles
    double stereoPhase = 0.0;    // cycles, -0.5 .. 0.5
    double mix = 0.0, feedback = 0.0;
    double simpler = 0.0;        // as in Echo
    double clearness = 0.0;      // how far its track stands out of the map, in units of the noise

    [[nodiscard]] bool found() const noexcept { return present; }
    /** Whether our plug-in makes it with its flanger, which takes the direct sound along, or with its chorus: short delays, and up to where the
        flanger reaches what only it can do, a copy upside down or a strong feedback. */
    [[nodiscard]] bool isFlanger() const noexcept { return centreMs < 6.0 || (centreMs <= 10.0 && (mix < 0.0 || std::abs (feedback) > 0.69)); }
};

/** Finds a chorus or a flanger (docs/SPACE.md section 4).

    1. The map. Short pieces of the whitened side signal are correlated with the middle signal up to 45 ms earlier: with a source in
       the middle the side holds nothing but the moving copies. Without a side the middle is correlated with itself. What stands
       still (pitch, room, the source's own shape) is taken away, every lag is measured in units of its own scatter.
    2. The track. A copy moved by an LFO draws a sine on this map of lag against time. The sum along every such sine is
           S(D, A, r, p) = sum_k C(t_k, D + A sin (2 pi r t_k + p)) = sum_n sum_q J_n (q A) C^(q, n r) e^(i q D + i n p) :
       after one two-dimensional transform of the map a small one per rate and depth gives every centre and every phase at once.
       (Pulsars in binary orbits are searched for with the same expansion.)
    3. Proof, as for the echo: the moving delay is undone, and the sound has to become simpler. First below 1.5 kHz, where the
       aim may be a fifth of a millisecond off, then up to 9 kHz. */
Sweep findSweep (const Recording& x, const Recording& white, Cancel cancel = nullptr);

/** The same sweep measured again on another recording: `start` gives its movement, mix and feedback are what is looked for. */
Sweep measuredSweep (const Recording& x, const Sweep& start);

/** Its mix as it is, not as it is heard beside a strong room: see trueLevel() of the echo. */
double trueMix (const Sweep& heard, const Recording& rest, const Recording& direct);

/** The recording without it. */
Recording withoutSweep (const Recording& x, const Sweep& s);
} // namespace zygote::reverb::space
