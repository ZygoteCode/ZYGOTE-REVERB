#pragma once

#include <array>

namespace zygote::reverb
{
/** Geometry of a rectangular ("shoebox") room for the image-source model (Allen & Berkley 1979).
    Positions in metres from one corner. Two omni receivers spaced along x around the listener give
    each reflection its own arrival time and level per channel, i.e. physically consistent stereo
    instead of arbitrary panning. */
struct RoomGeometry
{
    double lx = 8.0, ly = 6.0, lz = 3.0;      // room dimensions
    double sx = 3.0, sy = 2.0, sz = 1.6;      // source
    double rx = 4.5, ry = 4.0, rz = 1.6;      // listener centre
    double micSpacing = 0.30;                 // receiver spacing along x
    double reflectivity = 0.85;               // pressure reflection coefficient beta = sqrt(1 - alpha)
    int maxOrder = 3;                         // total number of wall hits
    double maxTimeSeconds = 0.100;            // window after the direct sound
    double speedOfSound = 343.0;
    bool balance = false;                     // equal energy in both channels (off-centre sources)
    // v0.5 (defaults: the omni receivers and specular walls of v0.4, bit for bit):
    double micPattern = 1.0;                  // first-order pickup a + (1 - a) cos(theta): 1 omni, 0.5 cardioid, 0 figure-8
    double micAngleRad = 0.0;                 // each receiver turned this far from the source direction (left one to the left)
    double scattering = 0.0;                  // share s of the energy each wall hit scatters (not specular)
};

struct ReflectionTap
{
    double delaySeconds = 0.0; // relative to the direct sound at the listener centre
    double gain = 0.0;         // relative to the direct sound (1/r law, beta^order, pickup of the receiver)
    int order = 0;
    double diffuse = 0.0;      // v0.5: amplitude of the scattered share, 1 - (1 - s)^order of the energy
};

/** Up to kMaxTaps reflections per channel, sorted by delay. Pure function of the geometry: no
    allocation, deterministic; cheap enough (<= 1000 image candidates) for control-rate updates. */
struct ReflectionPattern
{
    static constexpr int kMaxTaps = 96;
    std::array<ReflectionTap, kMaxTaps> left {}, right {};
    int numLeft = 0, numRight = 0;
};

/** Images (n, u) per axis: position (1 - 2u) s + 2 n L, wall hits |2n - u|. The direct sound
    (all n = u = 0) is excluded: it belongs to the dry path. When more candidates fall in the window
    than fit, the strongest are kept.

    v0.5: directional receivers weigh each image by their pickup in its direction of arrival; the
    walls scatter a share of every hit, which leaves the specular path ((1 - s)^order of the energy)
    and is picked up as diffuse sound (random-incidence efficiency a^2 + (1 - a)^2 / 3). With a
    directional pattern the whole pattern is scaled to the energy the omni receivers collect, so the
    pattern changes which reflections are heard and their stereo image, not the early level. */
ReflectionPattern computeImageSources (const RoomGeometry& room) noexcept;

} // namespace zygote::reverb
