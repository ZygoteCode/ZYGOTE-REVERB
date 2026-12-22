#include "DSP/Convolution/PhysicalIr.h"

#include "DSP/Convolution/SyntheticIr.h"

#include <algorithm>
#include <cmath>
#include <atomic>
#include <thread>
#include <vector>

namespace zygote::reverb
{
namespace
{
    constexpr double kPi = 3.14159265358979323846;
}

IrData generatePlateIr (const PlateSettings& s, double fs)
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
    const double px[2] = { 0.5 - spread, 0.5 + spread }, py[2] = { 0.62, 0.38 };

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
    auto alive = [&] (int t) {
        return (int) (std::upper_bound (modes.begin(), modes.end(), 11.5 / std::max (t, 1), [] (double v, const Mode& md) { return v < md.sigma; }) - modes.begin());
    };
    auto work = [&] {
        std::vector<double> acc[2] = { std::vector<double> (kBlock), std::vector<double> (kBlock) };
        std::vector<double> sr (modes.size()), si (modes.size());
        for (int c = next++; c < chunks; c = next++)
        {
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
    const int threads = std::clamp ((int) std::thread::hardware_concurrency(), 1, 8);
    std::vector<std::thread> pool;
    try
    {
        for (int t = 1; t < threads; ++t)
            pool.emplace_back (work);
    }
    catch (...) // no more threads: the others and this one share the rest
    {
    }
    work();
    for (auto& th : pool)
        th.join();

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

const std::array<const char*, 10>& roomMaterialNames()
{
    static const std::array<const char*, 10> names { "Concrete", "Brick", "Plaster", "Wood Panels", "Glass",
                                                     "Carpet", "Heavy Curtains", "Acoustic Tiles", "Audience", "Marble" };
    return names;
}

std::array<double, 6> designedDecayTimes (const RoomDesign& r)
{
    // Absorption coefficients at 125, 250, 500, 1k, 2k, 4k Hz (typical published values).
    static constexpr double kAlpha[10][6] = {
        { 0.01, 0.01, 0.02, 0.02, 0.02, 0.03 }, // concrete (painted)
        { 0.03, 0.03, 0.03, 0.04, 0.05, 0.07 }, // brick
        { 0.14, 0.10, 0.06, 0.05, 0.04, 0.03 }, // plaster on lath
        { 0.28, 0.22, 0.17, 0.09, 0.10, 0.11 }, // wood panels
        { 0.35, 0.25, 0.18, 0.12, 0.07, 0.04 }, // glass (large panes)
        { 0.02, 0.06, 0.14, 0.37, 0.60, 0.65 }, // carpet on concrete
        { 0.07, 0.31, 0.49, 0.75, 0.70, 0.60 }, // heavy curtains
        { 0.30, 0.50, 0.70, 0.80, 0.75, 0.70 }, // acoustic tiles
        { 0.60, 0.74, 0.88, 0.96, 0.93, 0.85 }, // audience in seats
        { 0.01, 0.01, 0.01, 0.01, 0.02, 0.02 }  // marble, glazed tile
    };
    static constexpr double kAir[6] = { 0.0, 0.0, 0.0006, 0.001, 0.0024, 0.0058 }; // m (1/m), 20 C, 50 % RH
    const double w = std::clamp (r.width, 1.0, 100.0), l = std::clamp (r.length, 1.0, 200.0), hh = std::clamp (r.height, 1.0, 60.0);
    const double v = w * l * hh, wallArea = 2.0 * (w + l) * hh, floorArea = w * l, total = wallArea + 2.0 * floorArea;
    std::array<double, 6> t {};
    for (int b = 0; b < 6; ++b)
    {
        const auto mat = [] (int i) { return std::clamp (i, 0, 9); };
        const double absorbed = wallArea * kAlpha[mat (r.walls)][b] + floorArea * kAlpha[mat (r.floor)][b] + floorArea * kAlpha[mat (r.ceiling)][b];
        const double mean = std::clamp (absorbed / total, 1.0e-4, 0.99);
        t[(std::size_t) b] = std::clamp (0.161 * v / (-total * std::log (1.0 - mean) + 4.0 * kAir[b] * v), 0.1, 20.0);
    }
    return t;
}

IrData generateDesignedRoomIr (const RoomDesign& r, double fs)
{
    const auto t = designedDecayTimes (r);
    SyntheticIrSpec spec;
    spec.name = "Room Designer";
    spec.shape = SyntheticShape::Natural;
    spec.t60Low = 0.5 * (t[0] + t[1]);
    spec.t60Mid = (t[2] + t[3] + t[4]) / 3.0;
    spec.t60High = t[5];
    spec.density = 4000.0;
    spec.width = 0.92;
    spec.seed = 0x500Du;
    spec.roomLx = std::clamp (r.width, 1.0, 100.0);
    spec.roomLy = std::clamp (r.length, 1.0, 200.0);
    spec.roomLz = std::clamp (r.height, 1.0, 60.0);
    spec.sourceDistance = std::clamp (r.distance, 0.0, 1.0);
    // Reflection coefficient of the early reflections from the mid-band mean absorption (Sabine form).
    const double v = spec.roomLx * spec.roomLy * spec.roomLz, s = 2.0 * (spec.roomLx * spec.roomLy + spec.roomLx * spec.roomLz + spec.roomLy * spec.roomLz);
    const double alpha = std::clamp (0.161 * v / (s * std::max (spec.t60Mid, 0.1)), 0.01, 0.95);
    spec.reflectivity = std::sqrt (1.0 - alpha);
    return generateSyntheticIr (spec, fs);
}

} // namespace zygote::reverb
