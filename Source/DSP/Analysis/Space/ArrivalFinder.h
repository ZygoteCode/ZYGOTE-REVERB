#pragma once

#include "DSP/Analysis/Space/SpaceSignal.h"

#include <array>

namespace zygote::reverb::space
{
/** When the room answers: how the energy of a reverberation is spread over the first 213 ms after the direct sound (354 Hz .. 5.7 kHz). */
struct Arrival
{
    static constexpr int kSteps = 40;
    static constexpr double kStepMs = 1000.0 * 256 / kRate; // step k lies (k + 1) kStepMs after the direct sound
    std::array<double, kSteps> energy {};                   // relative to one another
    bool fromSide = false;                                  // heard in the difference of the channels, else in the middle
    double clearness = 0.0;                                 // what the past explains over what the future does
};

/** Hears it by the arrow of time (docs/SPACE.md section 5).

    Every moment of the sound is predicted, bin by bin, from the 213 ms before it and from the 213 ms after it:
        z(t) = sum_l g(l) m(t - l),   l = -40 .. 40 ,
    weighted by the level z has at the time (maximum likelihood for a source whose level changes). m is the middle signal; z is the side
    signal, which holds next to nothing but the room when the source is in the middle, or without a side the middle itself. A sound that
    goes on or repeats itself is as like its future as its past. A room only follows, it never precedes. So |g(l)|^2 - |g(-l)|^2 is the
    room, whatever the source does. */
Arrival findArrival (const Recording& x, Cancel cancel = nullptr);
} // namespace zygote::reverb::space
