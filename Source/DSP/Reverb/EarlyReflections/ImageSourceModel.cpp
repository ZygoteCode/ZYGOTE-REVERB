#include "DSP/Reverb/EarlyReflections/ImageSourceModel.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace zygote::reverb
{
namespace
{
    void insertTap (std::array<ReflectionTap, ReflectionPattern::kMaxTaps>& taps, int& count, const ReflectionTap& t) noexcept
    {
        if (count < ReflectionPattern::kMaxTaps)
        {
            taps[(std::size_t) count++] = t;
            return;
        }
        // Full: replace the weakest tap if the new one is stronger.
        int weakest = 0;
        for (int i = 1; i < count; ++i)
            if (std::abs (taps[(std::size_t) i].gain) < std::abs (taps[(std::size_t) weakest].gain))
                weakest = i;
        if (std::abs (t.gain) > std::abs (taps[(std::size_t) weakest].gain))
            taps[(std::size_t) weakest] = t;
    }
} // namespace

ReflectionPattern computeImageSources (const RoomGeometry& room) noexcept
{
    ReflectionPattern out;
    const double half = 0.5 * room.micSpacing;
    const double mics[2][3] = { { room.rx - half, room.ry, room.rz }, { room.rx + half, room.ry, room.rz } };
    const double dDirect = std::sqrt ((room.sx - room.rx) * (room.sx - room.rx) + (room.sy - room.ry) * (room.sy - room.ry)
                                      + (room.sz - room.rz) * (room.sz - room.rz));
    const double ref = std::max (dDirect, 0.1);
    const int kMax = (room.maxOrder + 1) / 2 + 1;

    for (int nx = -kMax; nx <= kMax; ++nx)
        for (int ny = -kMax; ny <= kMax; ++ny)
            for (int nz = -kMax; nz <= kMax; ++nz)
                for (int u = 0; u < 2; ++u)
                    for (int v = 0; v < 2; ++v)
                        for (int w = 0; w < 2; ++w)
                        {
                            const int order = std::abs (2 * nx - u) + std::abs (2 * ny - v) + std::abs (2 * nz - w);
                            if (order == 0 || order > room.maxOrder)
                                continue;
                            const double ix = (1 - 2 * u) * room.sx + 2.0 * nx * room.lx;
                            const double iy = (1 - 2 * v) * room.sy + 2.0 * ny * room.ly;
                            const double iz = (1 - 2 * w) * room.sz + 2.0 * nz * room.lz;
                            const double beta = std::pow (room.reflectivity, order);
                            for (int c = 0; c < 2; ++c)
                            {
                                const double dx = ix - mics[c][0], dy = iy - mics[c][1], dz = iz - mics[c][2];
                                const double d = std::sqrt (dx * dx + dy * dy + dz * dz);
                                const double t = (d - dDirect) / room.speedOfSound;
                                if (t <= 0.0 || t > room.maxTimeSeconds)
                                    continue;
                                const ReflectionTap tap { t, beta * ref / d, order };
                                if (c == 0)
                                    insertTap (out.left, out.numLeft, tap);
                                else
                                    insertTap (out.right, out.numRight, tap);
                            }
                        }

    if (room.balance && out.numLeft > 0 && out.numRight > 0)
    {
        double el = 0.0, er = 0.0;
        for (int i = 0; i < out.numLeft; ++i)
            el += out.left[(std::size_t) i].gain * out.left[(std::size_t) i].gain;
        for (int i = 0; i < out.numRight; ++i)
            er += out.right[(std::size_t) i].gain * out.right[(std::size_t) i].gain;
        const double mean = 0.5 * (el + er);
        for (int i = 0; i < out.numLeft; ++i)
            out.left[(std::size_t) i].gain *= std::sqrt (mean / el);
        for (int i = 0; i < out.numRight; ++i)
            out.right[(std::size_t) i].gain *= std::sqrt (mean / er);
    }

    auto byDelay = [] (const ReflectionTap& a, const ReflectionTap& b) { return a.delaySeconds < b.delaySeconds; };
    std::sort (out.left.begin(), out.left.begin() + out.numLeft, byDelay);
    std::sort (out.right.begin(), out.right.begin() + out.numRight, byDelay);
    return out;
}

} // namespace zygote::reverb
