#pragma once

#include <cstdint>

namespace zygote::reverb::space
{
// The weights of the ear (EarWeights.cpp, written by Research/Python/space/export_ear.py): 16-bit floating point, four per word.
extern const int kEarWidth, kEarInner, kEarBlocks, kEarKernel, kEarPace;
extern const bool kEarListensTwice; // trained to use what a first fit expects the room to add
extern const int kEarDilation[];
extern const std::uint64_t kEarData[];
} // namespace zygote::reverb::space
