#pragma once

#include <cstdint>
#include <fstream>
#include <string>
#include <vector>

namespace zygote::tools
{
/** Minimal RIFF/WAVE writer: 32-bit IEEE float, interleaved channels. */
inline bool writeWavFloat (const std::string& path, const std::vector<std::vector<float>>& channels, int sampleRate)
{
    if (channels.empty())
        return false;
    const auto frames = (std::uint32_t) channels[0].size();
    const auto numChannels = (std::uint16_t) channels.size();
    std::ofstream f (path, std::ios::binary);
    if (! f)
        return false;
    auto u32 = [&f] (std::uint32_t v) { f.write (reinterpret_cast<const char*> (&v), 4); };
    auto u16 = [&f] (std::uint16_t v) { f.write (reinterpret_cast<const char*> (&v), 2); };
    const std::uint32_t dataBytes = frames * numChannels * 4u;
    f.write ("RIFF", 4);
    u32 (36u + dataBytes);
    f.write ("WAVEfmt ", 8);
    u32 (16u);
    u16 (3u); // WAVE_FORMAT_IEEE_FLOAT
    u16 (numChannels);
    u32 ((std::uint32_t) sampleRate);
    u32 ((std::uint32_t) sampleRate * numChannels * 4u);
    u16 ((std::uint16_t) (numChannels * 4u));
    u16 (32u);
    f.write ("data", 4);
    u32 (dataBytes);
    for (std::uint32_t i = 0; i < frames; ++i)
        for (std::uint16_t c = 0; c < numChannels; ++c)
            f.write (reinterpret_cast<const char*> (&channels[c][i]), 4);
    if (! f)
        return false;
    return true;
}

} // namespace zygote::tools
