#pragma once

#include <vector>

namespace zygote::reverb
{
/** An energy decay made of up to three exponentials, E(t) = sum_k 10^(L_k / 10) 10^(-6 t / T_k):
    what the late network can do with its decay slopes. */
struct DecaySlopes
{
    int count = 1;
    double t60[3] { 2.0, 2.0, 2.0 };
    double levelDb[3] { 0.0, -120.0, -120.0 }; // the loudest at t = 0 comes first, at 0 dB

    /** Level at time t in dB relative to the start. */
    [[nodiscard]] double at (double seconds) const noexcept;
};

/** Closest decay with at most `maxSlopes` slopes to a curve drawn by hand (dB over seconds, times
    ascending). Sums of exponentials are convex on a dB scale, so a drawn hump or a sudden stop can
    only be approximated: show the result, not the drawing. Weighted non-negative least squares on
    a grid of decay times, then a local refinement; a further slope is only used if it brings the
    curve at least 0.3 dB (and 15 %) closer. Message thread (a few milliseconds). */
DecaySlopes fitDecaySlopes (const std::vector<double>& seconds, const std::vector<double>& levelDb, int maxSlopes = 3);

/** RMS distance in dB between a decay (free overall level) and a curve. */
double decayDistanceDb (const DecaySlopes& d, const std::vector<double>& seconds, const std::vector<double>& levelDb);

} // namespace zygote::reverb
