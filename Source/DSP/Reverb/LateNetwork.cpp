#include "DSP/Reverb/LateNetwork.h"

#include "DSP/Core/SlicedClear.h"

namespace zygote::reverb
{
namespace
{
    constexpr double kSwitchS = 0.060;
}

void LateNetwork::prepare (double sampleRate, double maxDelaySeconds)
{
    matrix.prepare (sampleRate, maxDelaySeconds);
    ring.prepare (sampleRate, maxDelaySeconds);
    fadeStep = 1.0 / (kSwitchS * sampleRate);
    fade = 1.0;
    idleDirty = running = false;
    idleCleared = 0;
}

void LateNetwork::prepareForDesign (double sampleRate, double maxDelaySeconds)
{
    matrix.prepareForDesign (sampleRate, maxDelaySeconds);
    ring.prepareForDesign (sampleRate, maxDelaySeconds);
    fade = 1.0;
    idleDirty = running = false;
}

void LateNetwork::reset (bool clearMemory) noexcept
{
    const bool both = idleDirty || fade < 1.0;
    if (ringOn || both)
        ring.reset (clearMemory);
    if (! ringOn || both)
        matrix.reset (clearMemory);
    fade = 1.0;
    idleDirty = running = false;
    idleCleared = 0;
}

bool LateNetwork::use (bool ringNetwork) noexcept
{
    wantRing = ringNetwork;
    if (wantRing == ringOn)
        return false;
    if (running)
    {
        if (! ready())
            return false;
        fade = 0.0;
    }
    ringOn = wantRing;
    return true;
}

void LateNetwork::process (const double* inL, const double* inR, double* outL, double* outR, int n) noexcept
{
    running = true;
    if (fade >= 1.0)
    {
        now ([&] (auto& network) { network.process (inL, inR, outL, outR, n); });
        if (idleDirty)
        {
            std::size_t budget = kClearBytesPerSample * (std::size_t) n;
            const bool clean = ringOn ? clearSlice (idleCleared, budget, [this] (auto&& f) { matrix.forEachBuffer (f); })
                                      : clearSlice (idleCleared, budget, [this] (auto&& f) { ring.forEachBuffer (f); });
            if (clean)
            {
                if (ringOn)
                    matrix.reset (false);
                else
                    ring.reset (false);
                idleDirty = false;
            }
        }
        return;
    }
    constexpr int kPiece = 64;
    for (int done = 0; done < n;)
    {
        const int m = std::min (n - done, kPiece);
        double old[2][kPiece], fresh[2][kPiece], g[kPiece];
        for (int i = 0; i < m; ++i)
        {
            fade = std::min (1.0, fade + fadeStep);
            g[i] = softStep (fade);
            const double in = softStep (std::min (1.0, 3.0 * fade)); // a silent network must not meet a sound at full level
            fresh[0][i] = in * inL[done + i];
            fresh[1][i] = in * inR[done + i];
        }
        // (the network that is left goes first: the arrays of input and output may be the same)
        if (ringOn)
            matrix.process (inL + done, inR + done, old[0], old[1], m);
        else
            ring.process (inL + done, inR + done, old[0], old[1], m);
        now ([&] (auto& network) { network.process (fresh[0], fresh[1], outL + done, outR + done, m); });
        for (int i = 0; i < m; ++i)
        {
            outL[done + i] = old[0][i] + g[i] * (outL[done + i] - old[0][i]);
            outR[done + i] = old[1][i] + g[i] * (outR[done + i] - old[1][i]);
        }
        done += m;
    }
    if (fade >= 1.0)
    {
        idleDirty = true;
        idleCleared = 0;
    }
}

} // namespace zygote::reverb
