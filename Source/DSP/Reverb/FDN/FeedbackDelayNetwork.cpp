#include "DSP/Reverb/FDN/FeedbackDelayNetwork.h"

namespace zygote::reverb
{
namespace
{
    constexpr double kShelfQ = 0.70710678118654752440;
    constexpr double kFreezeGain = 1.0 - 1.0e-6;
    constexpr double kFreezeFadeS = 0.050;
} // namespace

void FeedbackDelayNetwork::prepare (double sampleRate, double maxDelaySeconds)
{
    cachedLoopGain = -1.0;
    fs = sampleRate;
    maxDelaySamples = (int) std::ceil (maxDelaySeconds * fs) + 8;
    for (auto& l : lines)
    {
        l.delay.prepare (maxDelaySamples);
        l.lfo.prepare (fs);
        l.lfo.setShape (LfoShape::SmoothRandom);
    }
    freezeStep = 1.0 / (kFreezeFadeS * fs);
    {
        double q[DecaySpec::kGraphicBands];
        GraphicEq::bandQs (DecaySpec::kGraphicCentres, DecaySpec::kGraphicBands, fs, q);
        decayDesigner.prepare (DecaySpec::kGraphicCentres, q, DecaySpec::kGraphicBands, fs);
    }
    gridTan.clear();
    for (double f = 20.0; f < 0.5 * fs; f *= 1.05)
        gridTan.push_back (std::tan (kPi * f / fs));
    setSeed (0x2E7E4Bu);
    updateGainVectors();
    reset();
}

void FeedbackDelayNetwork::reset() noexcept
{
    for (auto& l : lines)
    {
        l.delay.reset();
        l.lowShelf.reset();
        l.highShelf.reset();
        for (auto& st : l.eqState)
            st.reset();
    }
    freezeMix = freezeTarget;
}

void FeedbackDelayNetwork::setSeed (std::uint64_t seed) noexcept
{
    Random r (seed);
    for (auto& l : lines)
    {
        l.lfo.setSeed (r.nextUInt() | ((std::uint64_t) r.nextUInt() << 32));
        l.lfo.reset (r.nextUniform());
    }
}

void FeedbackDelayNetwork::setNumLines (int n) noexcept
{
    cachedLoopGain = -1.0;
    int p = 4;
    while (p < n && p < kMaxLines)
        p <<= 1;
    numLines = p;
    updateGainVectors();
}

void FeedbackDelayNetwork::updateGainVectors() noexcept
{
    // Input: left feeds the even rows of a Hadamard pattern, right the odd ones; output: two
    // orthogonal Hadamard rows. Scaled so that a unit impulse injects unit energy per channel.
    const int n = numLines;
    const double inScale = std::sqrt ((double) n / (n / 2));
    for (int i = 0; i < kMaxLines; ++i)
    {
        auto& l = lines[(std::size_t) i];
        if (i >= n)
        {
            l.inGainL = l.inGainR = l.outGainL = l.outGainR = 0.0;
            continue;
        }
        l.inGainL = (i % 2 == 0) ? inScale * hadamardEntry (1, i, n) : 0.0;
        l.inGainR = (i % 2 == 1) ? inScale * hadamardEntry (2, i, n) : 0.0;
        l.outGainL = hadamardEntry (n / 2 + 1, i, n);
        l.outGainR = hadamardEntry (n / 2 + 2, i, n);
    }
}

void FeedbackDelayNetwork::setDelayLengths (const double* samples, int count) noexcept
{
    cachedLoopGain = -1.0;
    for (int i = 0; i < std::min (count, kMaxLines); ++i)
        lines[(std::size_t) i].length = std::clamp (samples[i], 4.0, (double) (maxDelaySamples - 4) - modDepth);
}

void FeedbackDelayNetwork::setModulation (double depthSamples, double rateHz) noexcept
{
    modDepth = std::clamp (depthSamples, 0.0, 200.0);
    Random spread (0x6D0Du);
    for (auto& l : lines)
        l.lfo.setRate (rateHz * (0.8 + 0.4 * spread.nextUniform())); // decorrelated rates
}

void FeedbackDelayNetwork::setDecay (const DecaySpec& spec) noexcept
{
    cachedLoopGain = -1.0;
    const double tMid = std::max (spec.t60Mid, 0.01);
    const double tLow = std::max (spec.t60Low, 0.01);
    const double tHigh = std::max (spec.t60High, 0.01);
    for (int i = 0; i < numLines; ++i)
    {
        auto& l = lines[(std::size_t) i];
        const double m = l.length;
        l.gain = decayGainForT60 (m, tMid, fs);
        const double lowDb = -60.0 * m / fs * (1.0 / tLow - 1.0 / tMid);
        const double highDb = -60.0 * m / fs * (1.0 / tHigh - 1.0 / tMid);
        l.lowShelf.setCoefficients (designBiquad (FilterType::LowShelf, spec.lowCrossoverHz, kShelfQ, lowDb, fs));
        l.highShelf.setCoefficients (designBiquad (FilterType::HighShelf, spec.highCrossoverHz, kShelfQ, highDb, fs));
        l.eqCount = 0;
    }
    if (spec.hasDecayEq() && decayDesigner.size() == DecaySpec::kGraphicBands)
        designDecayEq (spec);

    // Contractivity guard: a decay EQ boost (longer decay) must never reach unit loop gain.
    const double loop = maxLoopGain();
    if (loop >= 0.9995)
    {
        const double k = 0.9995 / loop;
        for (int i = 0; i < numLines; ++i)
            lines[(std::size_t) i].gain *= k;
        cachedLoopGain = 0.9995;
    }
}

void FeedbackDelayNetwork::designDecayEq (const DecaySpec& spec) noexcept
{
    constexpr int G = DecaySpec::kGraphicBands;
    // T60 multipliers, interpolated in log-frequency between the octave centres (for the bands).
    auto graphicScaleAt = [&spec] (double f) {
        const double lf = std::log2 (std::clamp (f, DecaySpec::kGraphicCentres[0], DecaySpec::kGraphicCentres[G - 1]) / DecaySpec::kGraphicCentres[0]);
        const int k = std::min (G - 2, (int) lf);
        const double t = lf - k;
        return std::exp ((1.0 - t) * std::log (spec.graphicScale[(std::size_t) k]) + t * std::log (spec.graphicScale[(std::size_t) k + 1]));
    };
    for (int i = 0; i < numLines; ++i)
    {
        auto& l = lines[(std::size_t) i];
        auto baseDb = [&l, this] (double f) {
            const double w = kTwoPi * f / fs;
            return amplitudeToDb (l.gain * std::abs (l.lowShelf.coefficients().response (w)) * std::abs (l.highShelf.coefficients().response (w)));
        };
        double target[G], gains[G];
        bool graphic = false;
        for (int k = 0; k < G; ++k)
        {
            const double scale = std::clamp (spec.graphicScale[(std::size_t) k], 0.05, 20.0);
            target[k] = baseDb (DecaySpec::kGraphicCentres[k]) * (1.0 / scale - 1.0);
            graphic = graphic || scale != 1.0;
        }
        int count = 0;
        if (graphic)
        {
            decayDesigner.solve (target, gains, 1);
            for (int k = 0; k < G; ++k)
                l.eq[(std::size_t) count++] = svfBell (decayDesigner.centre (k), decayDesigner.quality (k), gains[k], fs);
        }
        for (const auto& b : spec.bands)
        {
            if (! b.on || b.scale == 1.0)
                continue;
            const double f = std::clamp (b.freqHz, 20.0, 0.45 * fs);
            const double withGraphic = baseDb (f) / std::clamp (graphicScaleAt (f), 0.05, 20.0);
            const double gain = withGraphic * (1.0 / std::clamp (b.scale, 0.05, 20.0) - 1.0);
            l.eq[(std::size_t) count++] = svfBell (f, std::clamp (b.q, 0.2, 20.0), gain, fs);
        }
        l.eqCount = count;
    }
}

void FeedbackDelayNetwork::process (double inL, double inR, double& outL, double& outR) noexcept
{
    if (freezeMix < freezeTarget)
        freezeMix = std::min (freezeTarget, freezeMix + freezeStep);
    else if (freezeMix > freezeTarget)
        freezeMix = std::max (freezeTarget, freezeMix - freezeStep);
    const double inputGain = 1.0 - freezeMix;

    const int n = numLines;
    double yl = 0.0, yr = 0.0;
    for (int i = 0; i < n; ++i)
    {
        auto& l = lines[(std::size_t) i];
        double mod = 0.0;
        if (modDepth > 0.0)
        {
            const bool hold = holdModulation && freezeMix >= 1.0;
            mod = hold ? heldModulation[(std::size_t) i] : (heldModulation[(std::size_t) i] = l.lfo.next());
        }
        const double m = (modDepth > 0.0) ? std::clamp (l.length + modDepth * mod, 2.0, (double) maxDelaySamples - 4.0) : l.length;
        const double d = l.delay.readHermite (m);
        double y = l.gain * l.highShelf.process (l.lowShelf.process (d));
        for (int k = 0; k < l.eqCount; ++k)
            y = l.eqState[(std::size_t) k].process (l.eq[(std::size_t) k], y);
        if (freezeMix > 0.0)
            y += freezeMix * (kFreezeGain * d - y);
        work[(std::size_t) i] = y;
        yl += l.outGainL * y;
        yr += l.outGainR * y;
    }

    applyFeedbackMatrix (matrix, work.data(), n);

    for (int i = 0; i < n; ++i)
    {
        auto& l = lines[(std::size_t) i];
        l.delay.push (work[(std::size_t) i] + inputGain * (l.inGainL * inL + l.inGainR * inR));
    }
    outL = yl;
    outR = yr;
}

double FeedbackDelayNetwork::lineLoopGainDb (int line, double freqHz) const noexcept
{
    const auto& l = lines[(std::size_t) std::clamp (line, 0, kMaxLines - 1)];
    const double w = kTwoPi * freqHz / fs;
    double g = l.gain * std::abs (l.lowShelf.coefficients().response (w)) * std::abs (l.highShelf.coefficients().response (w));
    for (int k = 0; k < l.eqCount; ++k)
        g *= std::abs (l.eq[(std::size_t) k].response (w));
    return amplitudeToDb (g);
}

double FeedbackDelayNetwork::maxLoopGain() const noexcept
{
    if (cachedLoopGain >= 0.0)
        return cachedLoopGain;
    double worst = 0.0;
    for (int i = 0; i < numLines; ++i)
    {
        const auto& l = lines[(std::size_t) i];
        for (const double t : gridTan)
        {
            const double w = 2.0 * std::atan (t);
            double g = l.gain * std::abs (l.lowShelf.coefficients().response (w)) * std::abs (l.highShelf.coefficients().response (w));
            for (int k = 0; k < l.eqCount; ++k)
                g *= std::abs (l.eq[(std::size_t) k].responseAtTan (t));
            worst = std::max (worst, g);
        }
    }
    cachedLoopGain = worst;
    return worst;
}

} // namespace zygote::reverb
