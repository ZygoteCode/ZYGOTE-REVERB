#pragma once

#include "DSP/Analysis/Space/SpaceSignal.h"

namespace zygote::reverb::space
{
/** Energies of a recording in third octaves, every 10.7 ms: what the ear and the law of decay work on. Band 0 is 44 to 88 Hz, then thirds
    of the octaves around 125 Hz .. 16 kHz. */
struct Energies
{
    static constexpr int kSize = 2048, kHop = 512, kBands = 25, kOctaves = 9;
    int frames = 0;
    std::vector<float> middle, side; // [frame][band]

    static Energies of (const Recording& x);
    [[nodiscard]] std::vector<char> cuts() const; // cutsOf()
    [[nodiscard]] static int octaveOf (int band) noexcept { return band == 0 ? 0 : 1 + (band - 1) / 3; } // 0: 63 Hz .. 8: 16 kHz
    [[nodiscard]] static double edge (int band) noexcept { return band == 0 ? 44.2 : 88.4 * std::exp2 ((band - 1) / 3.0); }
    /** First and last + 1 bin of a band. */
    [[nodiscard]] static int firstBin (int band) noexcept { return (int) std::ceil (edge (band) * kSize / kRate); }
    [[nodiscard]] static int endBin (int band) noexcept { return std::max (firstBin (band + 1), firstBin (band) + 1); }
};

/** The ear (docs/SPACE.md section 5): a small network that says how much of the energy of every moment and band is direct sound. It never
    sees a decay time: the law of decay (RoomFinder) reads that from what is left. Trained on synthetic rooms (Research/Python/space). */
class Ear
{
public:
    /** False: this build has no weights. */
    [[nodiscard]] static bool available() noexcept;
    /** Share of the direct sound, 0 .. 1, [frame][band]. `expected`: energy the room adds at every moment according to a first fit, or
        nullptr. */
    [[nodiscard]] static std::vector<float> directShare (const Energies& e, const std::vector<float>* expected, Cancel cancel = nullptr);
};
} // namespace zygote::reverb::space
