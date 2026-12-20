#pragma once

#include <cstdint>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

namespace zygote::tools
{
/** Minimal RIFF/WAVE reader for the measurement tools (the plug-in uses JUCE's readers):
    PCM 16 / 24 / 32-bit and IEEE float 32 / 64-bit, any channel count, WAVE_FORMAT_EXTENSIBLE
    included. Returns false (and an empty result) for anything else. */
inline bool readWav (const std::string& path, std::vector<std::vector<float>>& channels, double& sampleRate)
{
    channels.clear();
    std::ifstream f (path, std::ios::binary);
    if (! f)
        return false;
    auto u32 = [&f] {
        std::uint32_t v = 0;
        f.read (reinterpret_cast<char*> (&v), 4);
        return v;
    };
    auto u16 = [&f] {
        std::uint16_t v = 0;
        f.read (reinterpret_cast<char*> (&v), 2);
        return v;
    };
    char id[4];
    f.read (id, 4);
    if (! f || std::memcmp (id, "RIFF", 4) != 0)
        return false;
    (void) u32();
    f.read (id, 4);
    if (! f || std::memcmp (id, "WAVE", 4) != 0)
        return false;
    std::uint16_t format = 0, numChannels = 0, bits = 0;
    std::uint32_t rate = 0;
    bool haveFormat = false;
    while (f.read (id, 4))
    {
        const std::uint32_t size = u32();
        if (std::memcmp (id, "fmt ", 4) == 0)
        {
            format = u16();
            numChannels = u16();
            rate = u32();
            (void) u32();
            (void) u16();
            bits = u16();
            std::uint32_t consumed = 16;
            if (format == 0xFFFE && size >= 26) // WAVE_FORMAT_EXTENSIBLE: sub-format in the first GUID word
            {
                (void) u16();
                (void) u16();
                (void) u32();
                format = u16();
                consumed = 26;
            }
            f.seekg ((std::streamoff) (size - consumed + (size & 1u)), std::ios::cur);
            haveFormat = true;
        }
        else if (std::memcmp (id, "data", 4) == 0 && haveFormat)
        {
            const int bytes = bits / 8;
            if (numChannels == 0 || rate == 0 || bytes == 0 || ! ((format == 1 && (bits == 16 || bits == 24 || bits == 32))
                                                                  || (format == 3 && (bits == 32 || bits == 64))))
                return false;
            const std::uint32_t frames = size / (std::uint32_t) (bytes * numChannels);
            std::vector<unsigned char> raw ((std::size_t) frames * numChannels * (std::size_t) bytes);
            f.read (reinterpret_cast<char*> (raw.data()), (std::streamsize) raw.size());
            channels.assign (numChannels, std::vector<float> (frames));
            const unsigned char* p = raw.data();
            for (std::uint32_t n = 0; n < frames; ++n)
                for (std::uint16_t c = 0; c < numChannels; ++c, p += bytes)
                {
                    double v = 0.0;
                    if (format == 3 && bits == 32)
                    {
                        float x;
                        std::memcpy (&x, p, 4);
                        v = x;
                    }
                    else if (format == 3)
                        std::memcpy (&v, p, 8);
                    else if (bits == 16)
                        v = (std::int16_t) (p[0] | (p[1] << 8)) / 32768.0;
                    else if (bits == 24)
                        v = (double) ((std::int32_t) ((std::uint32_t) p[0] << 8 | (std::uint32_t) p[1] << 16 | (std::uint32_t) p[2] << 24) >> 8)
                            / 8388608.0;
                    else
                    {
                        std::int32_t x;
                        std::memcpy (&x, p, 4);
                        v = x / 2147483648.0;
                    }
                    channels[c][n] = (float) v;
                }
            sampleRate = rate;
            return true;
        }
        else
        {
            f.seekg ((std::streamoff) (size + (size & 1u)), std::ios::cur);
        }
    }
    return false;
}

} // namespace zygote::tools
