#include "DSP/Convolution/PhysicalIr.h"

#include "DSP/Core/MathUtils.h"
#include "DSP/Core/ParallelFor.h"
#include "DSP/Core/Random.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <exception>
#include <mutex>
#include <vector>

namespace zygote::reverb
{
IrData generatePlateIr (const PlateSettings& s, double fs, const std::function<bool()>& cancelled)
{
    IrData out;
    out.sampleRate = fs;
    const double lx = 1.0 + 1.4 * std::clamp (s.size, 0.0, 1.0), ly = 0.5 * lx;
    // Steel, 0.5 mm: D / (rho h) = E h^2 / (12 (1 - nu^2) rho); the tension (membrane wave speed
    // 25 m/s) lifts the lowest modes.
    const double e = 2.0e11, nu = 0.3, rho = 7850.0, h = 0.0005;
    const double bend = e * h * h / (12.0 * (1.0 - nu * nu) * rho), membrane = 25.0 * 25.0;
    const double fMax = std::min (18000.0, 0.45 * fs), wMax = 2.0 * kPi * fMax;
    const double decay = std::clamp (s.decayS, 0.2, 20.0), damp = std::clamp (s.dampingHz, 200.0, 20000.0);
    const int length = std::max (1024, (int) std::lround (std::min (1.6 * decay + 0.2, 10.0) * fs));
    const double ex = 0.37, ey = 0.43, spread = 0.12 + 0.18 * std::clamp (s.width, 0.0, 1.0);
    // Not mirror images of each other: then every mode would be purely mid or purely side, and half of them would
    // vanish in mono.
    const double px[2] = { 0.5 - spread, 0.5 + 0.91 * spread }, py[2] = { 0.62, 0.345 };

    struct Mode
    {
        double sigma = 0.0, theta = 0.0, a[2] {}; // per sample
        double pr[8] {}, pi[8] {}, z8r = 0.0, z8i = 0.0;
    };
    std::vector<Mode> modes;
    const double k2Max = (-membrane + std::sqrt (membrane * membrane + 4.0 * bend * wMax * wMax)) / (2.0 * bend);
    const int mMax = (int) (std::sqrt (k2Max) * lx / kPi), nMax = (int) (std::sqrt (k2Max) * ly / kPi);
    for (int m = 1; m <= mMax; ++m)
        for (int q = 1; q <= nMax; ++q)
        {
            const double kx = m * kPi / lx, ky = q * kPi / ly, k2 = kx * kx + ky * ky;
            const double w = std::sqrt (bend * k2 * k2 + membrane * k2);
            if (w >= wMax)
                break;
            const double f = w / (2.0 * kPi);
            const double t60 = decay / std::sqrt (1.0 + (f / damp) * (f / damp));
            const double drive = std::sin (m * kPi * ex) * std::sin (q * kPi * ey) * f * f / (f * f + 40.0 * 40.0); // pickup high-pass 40 Hz
            Mode md;
            md.sigma = 6.907755 / (t60 * fs);
            md.theta = w / fs;
            for (int c = 0; c < 2; ++c)
                md.a[c] = drive * std::sin (m * kPi * px[c]) * std::sin (q * kPi * py[c]);
            if (std::abs (md.a[0]) + std::abs (md.a[1]) < 1.0e-6)
                continue;
            const double zr = std::exp (-md.sigma) * std::cos (md.theta), zi = std::exp (-md.sigma) * std::sin (md.theta);
            md.pr[0] = 1.0;
            for (int j = 1; j < 8; ++j)
            {
                md.pr[j] = md.pr[j - 1] * zr - md.pi[j - 1] * zi;
                md.pi[j] = md.pr[j - 1] * zi + md.pi[j - 1] * zr;
            }
            md.z8r = md.pr[7] * zr - md.pi[7] * zi;
            md.z8i = md.pr[7] * zi + md.pi[7] * zr;
            modes.push_back (md);
        }
    std::sort (modes.begin(), modes.end(), [] (const Mode& x, const Mode& y) { return x.sigma < y.sigma; });

    // Exact modal sum in the time domain (velocity at the pickups: e^{-sigma t} cos(w t) per mode).
    // Chunks of 8 blocks of 1024 samples run on several threads; inside a chunk every mode carries its
    // state from block to block, a mode stops once it is 100 dB down (modes sorted by damping).
    out.channels.assign (2, std::vector<float> ((std::size_t) length));
    constexpr int kBlock = 1024, kChunk = 8 * kBlock;
    const int chunks = (length + kChunk - 1) / kChunk;
    std::atomic<int> next { 0 };
    std::atomic<bool> stopped { false };
    auto alive = [&] (int t) {
        return (int) (std::upper_bound (modes.begin(), modes.end(), 11.5 / std::max (t, 1), [] (double v, const Mode& md) { return v < md.sigma; }) - modes.begin());
    };
    auto work = [&] {
        std::vector<double> acc[2] = { std::vector<double> (kBlock), std::vector<double> (kBlock) };
        std::vector<double> sr (modes.size()), si (modes.size());
        for (int c = next++; c < chunks; c = next++)
        {
            if (cancelled && (stopped || cancelled()))
            {
                stopped = true;
                return;
            }
            const int c0 = c * kChunk;
            const int live = c0 == 0 ? (int) modes.size() : alive (c0);
            for (int i = 0; i < live; ++i)
            {
                const double env = std::exp (-modes[(std::size_t) i].sigma * c0), ph = modes[(std::size_t) i].theta * c0;
                sr[(std::size_t) i] = env * std::cos (ph);
                si[(std::size_t) i] = env * std::sin (ph);
            }
            for (int t0 = c0; t0 < std::min (c0 + kChunk, length); t0 += kBlock)
            {
                const int n = std::min (kBlock, length - t0), here = t0 == 0 ? live : std::min (live, alive (t0));
                std::fill (acc[0].begin(), acc[0].end(), 0.0);
                std::fill (acc[1].begin(), acc[1].end(), 0.0);
                for (int i = 0; i < here; ++i)
                {
                    const auto& md = modes[(std::size_t) i];
                    double r = sr[(std::size_t) i], im = si[(std::size_t) i];
                    const double aL = md.a[0], aR = md.a[1];
                    for (int g = 0; g < n; g += 8)
                    {
                        const int count = std::min (8, n - g);
                        for (int j = 0; j < count; ++j)
                        {
                            const double v = r * md.pr[j] - im * md.pi[j];
                            acc[0][(std::size_t) (g + j)] += aL * v;
                            acc[1][(std::size_t) (g + j)] += aR * v;
                        }
                        const double nr = r * md.z8r - im * md.z8i;
                        im = r * md.z8i + im * md.z8r;
                        r = nr;
                    }
                    sr[(std::size_t) i] = r;
                    si[(std::size_t) i] = im;
                }
                for (int ch = 0; ch < 2; ++ch)
                    for (int i = 0; i < n; ++i)
                        out.channels[(std::size_t) ch][(std::size_t) (t0 + i)] = (float) acc[ch][(std::size_t) i];
            }
        }
    };
    parallelFor (8, 8, [&] (int) { work(); });
    if (stopped)
        return {};

    // A gentle fade at the end, unit energy on the louder pickup.
    const int fade = std::min (length, (int) (0.05 * fs));
    double loudest = 0.0;
    for (auto& ch : out.channels)
    {
        for (int i = 0; i < fade; ++i)
            ch[(std::size_t) (length - fade + i)] *= (float) (0.5 + 0.5 * std::cos (kPi * (i + 1) / fade));
        double energy = 0.0;
        for (float v : ch)
            energy += (double) v * v;
        loudest = std::max (loudest, energy);
    }
    if (loudest > 1.0e-30)
        for (auto& ch : out.channels)
            for (auto& v : ch)
                v = (float) (v / std::sqrt (loudest));
    return out;
}

//==================================================================================================
namespace
{
    constexpr double kSound = 343.0; // m/s, 20 C

    struct Material
    {
        const char* name;
        double absorption[6]; // energy, at 125, 250, 500, 1k, 2k, 4k Hz (typical published values)
        double scattering;    // share of the reflected energy that leaves the mirror direction (mid band)
    };

    constexpr std::array<Material, 10> kMaterials { {
        { "Concrete", { 0.01, 0.01, 0.02, 0.02, 0.02, 0.03 }, 0.10 },       // painted
        { "Brick", { 0.03, 0.03, 0.03, 0.04, 0.05, 0.07 }, 0.20 },
        { "Plaster", { 0.14, 0.10, 0.06, 0.05, 0.04, 0.03 }, 0.12 },        // on lath
        { "Wood Panels", { 0.28, 0.22, 0.17, 0.09, 0.10, 0.11 }, 0.25 },
        { "Glass", { 0.35, 0.25, 0.18, 0.12, 0.07, 0.04 }, 0.08 },          // large panes
        { "Carpet", { 0.02, 0.06, 0.14, 0.37, 0.60, 0.65 }, 0.15 },         // on concrete
        { "Heavy Curtains", { 0.07, 0.31, 0.49, 0.75, 0.70, 0.60 }, 0.35 },
        { "Acoustic Tiles", { 0.30, 0.50, 0.70, 0.80, 0.75, 0.70 }, 0.20 },
        { "Audience", { 0.60, 0.74, 0.88, 0.96, 0.93, 0.85 }, 0.70 },       // in seats
        { "Marble", { 0.01, 0.01, 0.01, 0.01, 0.02, 0.02 }, 0.10 },         // or glazed tile
    } };

    /** Energy absorbed by a metre of air per octave 63 Hz .. 16 kHz (ISO 9613-1, 20 C, 50 % humidity). */
    constexpr std::array<double, kRoomOctaves> kAir { 0.00003, 0.0001, 0.0003, 0.0006, 0.0011, 0.0023, 0.0068, 0.024, 0.081 };

    /** Surfaces: walls, floor, ceiling. */
    const Material& material (const RoomDesign& r, int surface)
    {
        return kMaterials[(std::size_t) std::clamp (surface == 0 ? r.walls : (surface == 1 ? r.floor : r.ceiling), 0, (int) kMaterials.size() - 1)];
    }

    /** The tables start at 125 Hz and end at 4 kHz: the octaves beyond take the nearest value. */
    double absorptionOf (const Material& m, int octave) { return m.absorption[std::clamp (octave - 1, 0, 5)]; }

    struct RoomBox
    {
        explicit RoomBox (const RoomDesign& r)
            : size { std::clamp (r.width, 1.0, 100.0), std::clamp (r.length, 1.0, 200.0), std::clamp (r.height, 1.0, 60.0) }
        {
            const double side = size[2] * (size[0] + size[1]) * 2.0, plan = size[0] * size[1];
            volume = plan * size[2];
            surface = side + 2.0 * plan;
            share = { side / surface, plan / surface, plan / surface };
        }

        std::array<double, 3> size, share {}; // metres; share of the surface: walls, floor, ceiling
        double volume = 0.0, surface = 0.0;
    };
} // namespace

const std::array<const char*, 10>& roomMaterialNames()
{
    static const std::array<const char*, 10> names = [] {
        std::array<const char*, 10> n {};
        for (std::size_t i = 0; i < n.size(); ++i)
            n[i] = kMaterials[i].name;
        return n;
    }();
    return names;
}

std::array<double, kRoomOctaves> designedDecayTimes (const RoomDesign& r)
{
    const RoomBox box (r);
    std::array<double, kRoomOctaves> t {};
    for (int b = 0; b < kRoomOctaves; ++b)
    {
        double mean = 0.0;
        for (int k = 0; k < 3; ++k)
            mean += box.share[(std::size_t) k] * absorptionOf (material (r, k), b);
        mean = std::clamp (mean, 1.0e-4, 0.99);
        t[(std::size_t) b] = std::clamp (0.161 * box.volume / (-box.surface * std::log (1.0 - mean) + 4.0 * kAir[(std::size_t) b] * box.volume), 0.1, 20.0);
    }
    return t;
}

IrData generateDesignedRoomIr (const RoomDesign& r, double fs, const std::function<bool()>& cancelled)
{
    const RoomBox box (r);
    const auto t60 = designedDecayTimes (r);
    const double longest = *std::max_element (t60.begin(), t60.end());
    const int length = std::max (1024, (int) std::lround (std::min (1.5 * longest, 10.0) * fs));

    // The listener in the front half, the source in front of it, neither on an axis of symmetry
    // (there many reflections would arrive together); two omni pickups 50 cm apart.
    const double spacing = 0.5;
    const auto [w, l, h] = box.size;
    const std::array<double, 3> mic { 0.47 * w, 0.35 * l, std::min (1.6, 0.6 * h) };
    const std::array<double, 3> src { 0.55 * w, std::min (mic[1] + std::max (0.5, std::clamp (r.distance, 0.0, 1.0) * (l - mic[1] - 0.3)), l - 0.3),
                                      std::min (1.9, 0.7 * h) };
    const double direct = std::hypot (src[0] - mic[0], src[1] - mic[1], src[2] - mic[2]);

    // Every hit scatters a share of the sound: what still travels in mirror directions after the
    // time t is (1 - s)^(c t / mean free path) of the energy. Followed until 40 dB down, or
    // to the radius that holds a quarter of a million mirror images, where it fades out.
    double scattering = 0.0;
    for (int k = 0; k < 3; ++k)
        scattering += box.share[(std::size_t) k] * std::max (0.10, material (r, k).scattering);
    const double freePath = 4.0 * box.volume / box.surface, perMetre = -std::log (1.0 - scattering) / freePath;
    // In a long, narrow room the sound that travels along it meets few walls: the first-order images always
    // count in full.
    double nearest = 1.0e9, farthest = 0.0;
    for (std::size_t axis = 0; axis < 3; ++axis)
        for (double wall : { 0.0, box.size[axis] })
        {
            std::array<double, 3> d { src[0] - mic[0], src[1] - mic[1], src[2] - mic[2] };
            d[axis] = 2.0 * wall - src[axis] - mic[axis];
            const double path = std::hypot (d[0], d[1], d[2]);
            nearest = std::min (nearest, path);
            farthest = std::max (farthest, path);
        }
    const double radius = std::min ({ std::max (9.2 / perMetre, farthest / 0.75), std::cbrt (250000.0 * box.volume * 3.0 / (4.0 * kPi)),
                                      kSound * length / fs + direct });
    auto edgeFade = [&] (double metres) { return smoothStep (clamp01 ((radius - metres) / (0.25 * radius))); };
    auto specularShare = [&] (double metres) { return std::exp (-perMetre * metres) * edgeFade (metres); };

    // 1. The mirror images: arrival at each pickup and amplitude per octave (1 / (4 pi r), the
    //    reflection factors of the surfaces hit, air). Images of higher order are moved by
    //    a few centimetres: a perfectly regular lattice would sweep and flutter.
    struct Arrival
    {
        int at[2];
        std::array<float, kRoomOctaves> gain;
    };
    std::vector<Arrival> arrivals;
    double keep[3][kRoomOctaves], mirrored[3]; // logarithms, amplitude per hit
    for (int k = 0; k < 3; ++k)
    {
        const auto& m = material (r, k);
        mirrored[k] = 0.5 * std::log (1.0 - std::max (0.10, m.scattering));
        for (int b = 0; b < kRoomOctaves; ++b)
            keep[k][b] = 0.5 * std::log (1.0 - std::clamp (absorptionOf (m, b), 0.0, 0.99));
    }
    Random rng (0x500Dull);
    const int reach[3] = { (int) std::ceil (radius / (2.0 * w)), (int) std::ceil (radius / (2.0 * l)), (int) std::ceil (radius / (2.0 * h)) };
    for (int nx = -reach[0]; nx <= reach[0]; ++nx)
    {
        if (cancelled && cancelled())
            return {};
        for (int ny = -reach[1]; ny <= reach[1]; ++ny)
            for (int nz = -reach[2]; nz <= reach[2]; ++nz)
                for (int q = 0; q < 8; ++q)
                {
                    const int qx = q & 1, qy = (q >> 1) & 1, qz = q >> 2;
                    const int hits[3] = { std::abs (nx - qx) + std::abs (nx) + std::abs (ny - qy) + std::abs (ny), std::abs (nz - qz), std::abs (nz) };
                    const int order = hits[0] + hits[1] + hits[2];
                    if (order == 0)
                        continue; // the direct sound is the dry signal
                    double p[3] = { (1 - 2 * qx) * src[0] + 2.0 * nx * w - mic[0], (1 - 2 * qy) * src[1] + 2.0 * ny * l - mic[1],
                                    (1 - 2 * qz) * src[2] + 2.0 * nz * h - mic[2] };
                    if (p[0] * p[0] + p[1] * p[1] + p[2] * p[2] > radius * radius)
                        continue;
                    if (order > 1)
                        for (double& v : p)
                            v += std::min (0.08, 0.02 * order) * rng.nextBipolar();
                    const double across = p[1] * p[1] + p[2] * p[2], centre = std::sqrt (p[0] * p[0] + across);
                    const double base = std::sqrt (edgeFade (centre)) / (4.0 * kPi * std::max (centre, 0.3));
                    Arrival a;
                    for (int c = 0; c < 2; ++c)
                    {
                        const double dx = p[0] + (c == 0 ? 0.5 : -0.5) * spacing;
                        a.at[c] = std::max (0, (int) std::lround ((std::sqrt (dx * dx + across) - direct) / kSound * fs));
                    }
                    for (int b = 0; b < kRoomOctaves; ++b)
                    {
                        double logGain = -0.5 * kAir[(std::size_t) b] * centre;
                        for (int k = 0; k < 3; ++k)
                            logGain += hits[k] * (keep[k][b] + mirrored[k]);
                        a.gain[(std::size_t) b] = (float) (base * std::exp (logGain));
                    }
                    arrivals.push_back (a);
                }
    }

    // 2. The scattered sound: arrivals from random directions with random signs. Statistical room
    //    acoustics gives its energy per second, c / (4 pi V) 10^(-6 t / T60) times the share that is no
    //    longer specular, and the density of paths, 4 pi c^3 t^2 / V per second (ten times as many here, as each
    //    hit scatters into many), up to three per sample. No path over a wall is shorter than the first mirror
    //    image (Fermat), so nothing arrives before it. The path difference between the pickups is uniform
    //    in +-spacing: exactly the coherence of a diffuse field, sin(kd) / kd.
    // 3. Octaves: with x_b the signal as octave b hears it and L_b the low-pass at its upper edge, the sum of the bands
    //    is x_top + sum of L_b (x_b - x_(b+1)): equal octaves add up to the signal itself, uncoloured.
    int first = (int) std::lround ((nearest - direct) / kSound * fs);
    for (const auto& a : arrivals)
        first = std::min ({ first, a.at[0], a.at[1] });
    IrData out;
    out.sampleRate = fs;
    out.channels.assign (2, std::vector<float> ((std::size_t) length, 0.0f));
    std::vector<double> sum[2] { std::vector<double> ((std::size_t) length), std::vector<double> ((std::size_t) length) };
    std::mutex adding;
    std::condition_variable added;
    int turn = 0; // the bands are added in order: the same samples on every run
    std::atomic<bool> stopped { false };
    auto stop = [&] { return cancelled && (stopped || (cancelled() && (stopped = true))); };
    auto render = [&] (int b, std::vector<float> (&x)[2]) {
        const bool top = b == kRoomOctaves - 1;
        for (auto& c : x)
            c.assign ((std::size_t) length, 0.0f);
        for (const auto& a : arrivals)
        {
            const float g = a.gain[(std::size_t) b] - (top ? 0.0f : a.gain[(std::size_t) b + 1]);
            for (int c = 0; c < 2; ++c)
                if (a.at[c] < length)
                    x[c][(std::size_t) a.at[c]] += g;
        }
        Random paths (0xD1FFull); // the same paths in every octave
        const double energy = kSound / (4.0 * kPi * box.volume * fs), growth = 40.0 * kPi * kSound * kSound * kSound / (box.volume * fs);
        const double maxOffset = 0.5 * spacing / kSound * fs;
        const double fall[2] = { std::pow (10.0, -3.0 / (t60[(std::size_t) b] * fs)), top ? 0.0 : std::pow (10.0, -3.0 / (t60[(std::size_t) b + 1] * fs)) };
        double level[2] = { std::pow (fall[0], direct / kSound * fs), top ? 0.0 : std::pow (fall[1], direct / kSound * fs) };
        double diffuse = 0.0;
        for (int i = 0; i < length; ++i)
        {
            if ((i & 0x3FFF) == 0 && stop())
                break;
            const double t = i / fs + direct / kSound;
            if ((i & 31) == 0 || i == first)
                diffuse = i < first ? 0.0 : std::sqrt (energy * std::max (0.0, 1.0 - specularShare (kSound * t)));
            const double density = std::min (3.0, growth * t * t);
            const int count = (int) density + (paths.nextUniform() < density - std::floor (density) ? 1 : 0);
            const double g = diffuse * (level[0] - level[1]) / std::sqrt (density);
            for (int k = 0; k < count; ++k)
            {
                const auto u = paths.nextUInt();
                const float v = (float) ((u & 1u) != 0u ? g : -g);
                const double offset = maxOffset * ((double) (u >> 1) * (2.0 / 2147483648.0) - 1.0);
                const int left = i + (int) std::lround (offset), right = i - (int) std::lround (offset);
                if (left >= 0 && left < length)
                    x[0][(std::size_t) left] += v;
                if (right >= 0 && right < length)
                    x[1][(std::size_t) right] += v;
            }
            level[0] *= fall[0];
            level[1] *= fall[1];
        }
        if (const double edge = 63.0 * std::pow (2.0, b + 0.5); ! top && edge < 0.45 * fs && ! stop())
            for (auto& c : x)
                zeroPhaseButterworth4 (c, false, edge, fs);
    };
    parallelFor (kRoomOctaves, 4, [&] (int b) {
        std::vector<float> x[2];
        std::exception_ptr failure;
        try
        {
            render (b, x);
        }
        catch (...)
        {
            failure = std::current_exception(); // (its turn below still comes, the other bands wait for it)
        }
        std::unique_lock lock (adding);
        added.wait (lock, [&] { return turn == b; });
        if (failure == nullptr)
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < length; ++i)
                    sum[c][(std::size_t) i] += x[c][(std::size_t) i];
        ++turn;
        added.notify_all();
        lock.unlock();
        if (failure != nullptr)
            std::rethrow_exception (failure);
    });
    if (stopped)
        return {};

    // Pickup high-pass at 30 Hz (causal), a fade at the end (longer when the tail is cut by the
    // 10 s limit), unit energy on the louder channel.
    const double k = std::tan (kPi * 30.0 / fs), norm = 1.0 / (1.0 + std::sqrt (2.0) * k + k * k);
    const double a1 = 2.0 * (k * k - 1.0) * norm, a2 = (1.0 - std::sqrt (2.0) * k + k * k) * norm;
    const int fade = std::min (length, (int) (std::max (0.05, 0.1 * (1.5 * longest - length / fs)) * fs));
    double loudest = 0.0;
    for (int c = 0; c < 2; ++c)
    {
        double z1 = 0.0, z2 = 0.0, total = 0.0;
        for (int i = 0; i < length; ++i)
        {
            const double x = sum[c][(std::size_t) i], y = norm * x + z1;
            z1 = -2.0 * norm * x - a1 * y + z2;
            z2 = norm * x - a2 * y;
            const double g = i < length - fade ? 1.0 : 0.5 + 0.5 * std::cos (kPi * (i + 1 - (length - fade)) / fade);
            sum[c][(std::size_t) i] = g * y;
            total += g * y * g * y;
        }
        loudest = std::max (loudest, total);
    }
    if (loudest > 1.0e-30)
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < length; ++i)
                out.channels[(std::size_t) c][(std::size_t) i] = (float) (sum[c][(std::size_t) i] / std::sqrt (loudest));
    return out;
}

} // namespace zygote::reverb
