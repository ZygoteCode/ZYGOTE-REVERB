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
        // Full: replace the weakest tap if the new one is stronger (specular and scattered energy;
        // without scattering the plain |gain| of v0.4).
        auto strength = [] (const ReflectionTap& x) { return x.diffuse == 0.0 ? std::abs (x.gain) : std::sqrt (x.gain * x.gain + x.diffuse * x.diffuse); };
        int weakest = 0;
        for (int i = 1; i < count; ++i)
            if (strength (taps[(std::size_t) i]) < strength (taps[(std::size_t) weakest]))
                weakest = i;
        if (strength (t) > strength (taps[(std::size_t) weakest]))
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

    // v0.5 receivers and walls (skipped entirely at the v0.4 defaults).
    const double a = std::clamp (room.micPattern, 0.0, 1.0), s = std::clamp (room.scattering, 0.0, 1.0);
    const bool directional = a < 1.0, scattering = s > 0.0;
    double axis[2][2] = { { 0.0, 1.0 }, { 0.0, 1.0 } }; // horizontal pickup axes (x, y)
    if (directional)
    {
        double fx = room.sx - room.rx, fy = room.sy - room.ry;
        const double norm = std::sqrt (fx * fx + fy * fy);
        if (norm > 1.0e-6)
        {
            fx /= norm;
            fy /= norm;
        }
        else
        {
            fx = 0.0;
            fy = 1.0;
        }
        for (int c = 0; c < 2; ++c)
        {
            const double phi = (c == 0 ? 1.0 : -1.0) * room.micAngleRad; // left receiver turned to the left
            axis[c][0] = fx * std::cos (phi) - fy * std::sin (phi);
            axis[c][1] = fx * std::sin (phi) + fy * std::cos (phi);
        }
    }
    const double diffuseEfficiency = std::sqrt (a * a + (1.0 - a) * (1.0 - a) / 3.0);
    double energyOmni = 0.0, energyHeard = 0.0;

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
                                ReflectionTap tap { t, beta * ref / d, order };
                                if (directional || scattering)
                                {
                                    const double omni = tap.gain;
                                    const double pickup = directional ? a + (1.0 - a) * (axis[c][0] * dx + axis[c][1] * dy) / d : 1.0;
                                    const double specular = scattering ? std::pow (1.0 - s, order) : 1.0;
                                    tap.gain = omni * pickup * std::sqrt (specular);
                                    tap.diffuse = omni * diffuseEfficiency * std::sqrt (1.0 - specular);
                                    energyOmni += omni * omni;
                                    energyHeard += tap.gain * tap.gain + tap.diffuse * tap.diffuse;
                                }
                                if (c == 0)
                                    insertTap (out.left, out.numLeft, tap);
                                else
                                    insertTap (out.right, out.numRight, tap);
                            }
                        }

    if (directional && energyHeard > 0.0)
    {
        const double k = std::min (4.0, std::sqrt (energyOmni / energyHeard)); // the early level of the omni receivers
        for (int i = 0; i < out.numLeft; ++i)
        {
            out.left[(std::size_t) i].gain *= k;
            out.left[(std::size_t) i].diffuse *= k;
        }
        for (int i = 0; i < out.numRight; ++i)
        {
            out.right[(std::size_t) i].gain *= k;
            out.right[(std::size_t) i].diffuse *= k;
        }
    }

    if (room.balance && out.numLeft > 0 && out.numRight > 0)
    {
        double el = 0.0, er = 0.0;
        for (int i = 0; i < out.numLeft; ++i)
            el += out.left[(std::size_t) i].gain * out.left[(std::size_t) i].gain + out.left[(std::size_t) i].diffuse * out.left[(std::size_t) i].diffuse;
        for (int i = 0; i < out.numRight; ++i)
            er += out.right[(std::size_t) i].gain * out.right[(std::size_t) i].gain + out.right[(std::size_t) i].diffuse * out.right[(std::size_t) i].diffuse;
        const double mean = 0.5 * (el + er);
        if (el > 0.0 && er > 0.0)
        {
            const double kl = std::sqrt (mean / el), kr = std::sqrt (mean / er);
            for (int i = 0; i < out.numLeft; ++i)
            {
                out.left[(std::size_t) i].gain *= kl;
                out.left[(std::size_t) i].diffuse *= kl;
            }
            for (int i = 0; i < out.numRight; ++i)
            {
                out.right[(std::size_t) i].gain *= kr;
                out.right[(std::size_t) i].diffuse *= kr;
            }
        }
    }

    auto byDelay = [] (const ReflectionTap& a, const ReflectionTap& b) { return a.delaySeconds < b.delaySeconds; };
    std::sort (out.left.begin(), out.left.begin() + out.numLeft, byDelay);
    std::sort (out.right.begin(), out.right.begin() + out.numRight, byDelay);
    return out;
}

} // namespace zygote::reverb
