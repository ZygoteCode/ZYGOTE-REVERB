#include "DSP/Reverb/LateNetwork.h"

#include "DSP/Core/SlicedClear.h"

namespace zygote::reverb
{
namespace
{
    constexpr double kSwitchS = 0.060, kQuietS = 0.5;
    constexpr double kInaudible = 1.0e-7;
    constexpr int kPiece = 64;
}

void LateNetwork::prepare (double sampleRate, double maxDelaySeconds, bool withWeave)
{
    matrix.prepare (sampleRate, maxDelaySeconds);
    ring.prepare (sampleRate, maxDelaySeconds);
    if (withWeave)
        weave.prepare (sampleRate);
    fadeLength = std::max (1, (int) std::lround (kSwitchS * sampleRate));
    quietNeeded = std::max (1, (int) std::lround (kQuietS * sampleRate));
    change = Change::None;
    wanted = on;
    running = cut = false;
}

void LateNetwork::prepareForDesign (double sampleRate, double maxDelaySeconds)
{
    matrix.prepareForDesign (sampleRate, maxDelaySeconds);
    ring.prepareForDesign (sampleRate, maxDelaySeconds);
    weave.prepareForDesign (sampleRate);
    change = Change::None;
    wanted = on;
    running = cut = false;
}

void LateNetwork::reset (bool clearMemory) noexcept
{
    for (const Kind k : { Kind::Matrix, Kind::Ring, Kind::Weave })
        if (sounds (k))
            with (k, [&] (auto& n) { n.reset (clearMemory); });
    if (change == Change::Preparing) // (nothing in it: only worked out to the end)
        with (on, [] (auto& n) { n.reset (false); });
    change = Change::None;
    running = cut = false;
}

bool LateNetwork::use (Kind kind, bool inSlices) noexcept
{
    wanted = kind;
    if (wanted == on)
        return false;
    if (! running)
    {
        on = wanted;
        return true;
    }
    if (change == Change::Preparing) // nothing of the one in preparation has been heard
    {
        on = wanted;
        if (on == old)
            change = Change::None;
        else
            begin (inSlices);
        return true;
    }
    if (change == Change::RingOut && wanted == old && ! cut)
    {
        std::swap (on, old); // it is still sounding: the two change places
        feedDone = fadeLength - feedDone;
        quiet = 0;
        return true;
    }
    if (change != Change::None)
    {
        if (change == Change::RingOut && ! cut)
        {
            cut = true;
            cutLeft = fadeLength;
        }
        return false;
    }
    old = on;
    on = wanted;
    begin (inSlices);
    return true;
}

void LateNetwork::begin (bool inSlices) noexcept
{
    if (inSlices && on == Kind::Ring)
    {
        ring.prepareInSlices();
        change = Change::Preparing;
        gridAt = 0;
    }
    else
        startSound();
}

void LateNetwork::startSound() noexcept
{
    const bool both = old != Kind::Matrix && on != Kind::Matrix;
    change = both ? Change::RingOut : Change::Crossfade;
    fadeLeft = fadeLength;
    feedDone = quiet = gridAt = 0;
    loudest = 0.0;
    cut = false;
}

void LateNetwork::process (const double* inL, const double* inR, double* outL, double* outR, int n) noexcept
{
    running = true;
    for (int done = 0; done < n;)
    {
        if (change == Change::Preparing && gridAt == 0 && ring.prepareSome (kPiece))
            startSound();
        int m = n - done;
        const double *l = inL + done, *r = inR + done;
        double *a = outL + done, *b = outR + done;
        switch (change)
        {
            case Change::Crossfade:
                m = std::min ({ m, kPiece, fadeLeft });
                crossfade (l, r, a, b, m);
                break;
            case Change::Preparing:
                m = std::min (m, kPiece - gridAt);
                with (old, [&] (auto& network) { network.process (l, r, a, b, m); });
                gridAt = (gridAt + m) % kPiece;
                break;
            case Change::RingOut:
                m = std::min (m, kPiece - gridAt);
                if (cut)
                    m = std::min (m, std::max (1, cutLeft));
                ringOut (l, r, a, b, m);
                break;
            case Change::None:
            case Change::Clearing:
                with (on, [&] (auto& network) { network.process (l, r, a, b, m); });
                if (change == Change::Clearing)
                    clear (m);
                break;
        }
        done += m;
    }
}

void LateNetwork::crossfade (const double* inL, const double* inR, double* outL, double* outR, int n) noexcept
{
    double before[2][kPiece], fresh[2][kPiece], g[kPiece];
    for (int i = 0; i < n; ++i)
    {
        const double fade = 1.0 - (double) --fadeLeft / fadeLength;
        g[i] = softStep (fade);
        const double in = softStep (std::min (1.0, 3.0 * fade)); // a silent network must not meet a sound at full level
        fresh[0][i] = in * inL[i];
        fresh[1][i] = in * inR[i];
    }
    // (the network that is left goes first: the arrays of input and output may be the same)
    with (old, [&] (auto& network) { network.process (inL, inR, before[0], before[1], n); });
    with (on, [&] (auto& network) { network.process (fresh[0], fresh[1], outL, outR, n); });
    for (int i = 0; i < n; ++i)
    {
        outL[i] = before[0][i] + g[i] * (outL[i] - before[0][i]);
        outR[i] = before[1][i] + g[i] * (outR[i] - before[1][i]);
    }
    if (fadeLeft == 0)
    {
        change = Change::Clearing;
        cleared = 0;
    }
}

void LateNetwork::ringOut (const double* inL, const double* inR, double* outL, double* outR, int n) noexcept
{
    double before[2][kPiece], fresh[2][kPiece];
    for (int i = 0; i < n; ++i)
    {
        feedDone = std::min (feedDone + 1, fadeLength);
        const double in = softStep ((double) feedDone / fadeLength);
        fresh[0][i] = in * inL[i];
        fresh[1][i] = in * inR[i];
        before[0][i] = inL[i] - fresh[0][i];
        before[1][i] = inR[i] - fresh[1][i];
    }
    with (old, [&] (auto& network) { network.process (before[0], before[1], before[0], before[1], n); });
    with (on, [&] (auto& network) { network.process (fresh[0], fresh[1], outL, outR, n); });
    for (int i = 0; i < n; ++i)
    {
        double g = 1.0;
        if (cut)
        {
            cutLeft = std::max (0, cutLeft - 1);
            g = softStep ((double) cutLeft / fadeLength);
        }
        loudest = std::max ({ loudest, std::abs (before[0][i]), std::abs (before[1][i]) });
        outL[i] += g * before[0][i];
        outR[i] += g * before[1][i];
    }
    gridAt += n;
    if (gridAt == kPiece) // (at fixed samples, whatever the host's blocks)
    {
        quiet = loudest > kInaudible || feedDone < fadeLength ? 0 : quiet + kPiece;
        gridAt = 0;
        loudest = 0.0;
    }
    if (quiet >= quietNeeded || (cut && cutLeft == 0))
    {
        change = Change::Clearing;
        cleared = 0;
        cut = false;
    }
}

void LateNetwork::clear (int n) noexcept
{
    std::size_t budget = kClearBytesPerSample * (std::size_t) n;
    with (old, [&] (auto& network) {
        if (clearSlice (cleared, budget, [&network] (auto&& f) { network.forEachBuffer (f); }))
        {
            network.reset (false);
            change = Change::None;
        }
    });
}

} // namespace zygote::reverb
