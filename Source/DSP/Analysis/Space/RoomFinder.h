#pragma once

#include "DSP/Analysis/Space/ArrivalFinder.h"
#include "DSP/Analysis/Space/Ear.h"
#include "DSP/Analysis/Space/EchoFinder.h"

#include <array>

namespace zygote::reverb::space
{
/** The reverberation on a recording, octave by octave (63 Hz .. 16 kHz). */
struct Room
{
    static constexpr int kOctaves = Energies::kOctaves, kGroups = 3;
    /** The first 85 ms in three parts: 0 - 21, 21 - 53, 53 - 85 ms after the direct sound (centres of the frames). */
    static constexpr int kGroupStart[kGroups] { 1, 3, 6 }, kGroupEnd[kGroups] { 3, 6, 9 };

    std::array<double, kOctaves> t60 {};        // s
    std::array<double, kOctaves> tail {};       // energy after 85 ms over that of the direct sound
    std::array<std::array<double, kGroups>, kOctaves> early {}; // energy of the three parts, likewise
    std::array<double, kOctaves> bar {};        // error bar of ln t60
    std::array<double, kOctaves> heard {};      // 0 .. 1: how much of the octave there is to go by
    double width = 1.0;                         // side over middle of the reverberation (amplitude); 1: as wide as can be
    double wetDb = -100.0;                      // all of it over the direct sound, 125 Hz .. 8 kHz
    /** Share of the room's energy (500 Hz .. 4 kHz) in every step of Arrival and, last, after them. */
    static constexpr int kMoments = Arrival::kSteps + 1;
    std::array<double, kMoments> arrival {};
    double clearness = 0.0;                     // of the arrival
    double distance = 0.0;                      // between the law of decay and the recording, per moment and band
    bool neural = false;                        // heard by the ear, not by the rule

    /** All of an octave over its direct sound. */
    [[nodiscard]] double level (int octave) const noexcept
    {
        double e = tail[(std::size_t) octave];
        for (const double g : early[(std::size_t) octave])
            e += g;
        return e;
    }
};

/** Reads the reverberation (docs/SPACE.md section 5).

    The ear says how much of every moment is direct sound, s[n]. The rest must follow from it by the law of decay,
        y[n] = s[n] + sum_j p_j s[n - j] + r sum_k (1 - a) a^k s[n - 9 - k] + noise ,   a = 10^(-6 hop / T60) ,
    and T60, r and the first 85 ms are those that make y most likely (energies of diffuse sound scatter like a chi-square: the
    distance is that of Itakura and Saito). What the law then expects goes back to the ear, which listens once more.

    `echo`: one that withoutEcho() has taken off `x`. If the repeats had gone through the room like the rest, nothing of them is left. If echo
    and room stood side by side, the room was never in the echo, and the inverse gave it repeats of its own, which pass for a longer tail; their
    energy is known (energyThroughInverse), and the law allows for it. With `tellWiring` the likelier of the two is chosen and noted in `echo`.

    Without the ear (`neural` false, or a build without weights): in stereo the side signal, which holds the room and not the sources in the
    middle, is the witness. In mono a rule takes its place: the source either sounds, its level walking at random, or is silent, and every
    pair of decay time and level is weighed against that. Good for a voice, rough for the rest. */
Room findRoom (const Recording& x, bool neural, std::vector<float>* directShare = nullptr, Cancel cancel = nullptr, Echo* echo = nullptr, bool tellWiring = false);

/** The recording with every third of an octave turned down to its share of direct sound; `strict`: twice as far (in dB), so that next to
    nothing of the room is left and a little of the direct sound goes with it. */
Recording directSound (const Recording& x, const std::vector<float>& directShare, bool strict = false);
} // namespace zygote::reverb::space
