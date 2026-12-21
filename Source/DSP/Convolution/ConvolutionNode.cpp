#include "DSP/Convolution/ConvolutionNode.h"

#include "DSP/Core/Fft.h"
#include "DSP/Core/MathUtils.h"
#include "DSP/Reverb/ReverbSetup.h"

#include <algorithm>
#include <cmath>

namespace zygote::reverb
{
namespace
{
    constexpr double kSplitMinS = 0.040, kSplitMaxS = 0.500, kFadeMaxS = 0.030;
    constexpr double kBandCentres[3] = { 125.0, 1000.0, 8000.0 };
    constexpr double kButterQ = 0.70710678118654752440;
    constexpr double kShelfLowHz = 250.0, kShelfHighHz = 4000.0;
    constexpr int kMaxFftOrder = 21; // RealFft limit

    struct StereoSignal
    {
        std::vector<float> l, r;
    };

    /** Outputs of the kernel for the same impulse on both inputs (mono excitation). */
    StereoSignal monoExcitation (const std::vector<std::vector<float>>& ch, TrueStereoOrder order)
    {
        StereoSignal y;
        if (ch.empty())
            return y;
        if (ch.size() >= 4)
        {
            const bool lrFirst = order == TrueStereoOrder::LL_LR_RL_RR;
            const auto& aL = ch[0];
            const auto& bL = lrFirst ? ch[2] : ch[1];
            const auto& aR = lrFirst ? ch[1] : ch[2];
            const auto& bR = ch[3];
            const std::size_t n = std::max ({ aL.size(), bL.size(), aR.size(), bR.size() });
            y.l.assign (n, 0.0f);
            y.r.assign (n, 0.0f);
            for (std::size_t i = 0; i < n; ++i)
            {
                y.l[i] = (i < aL.size() ? aL[i] : 0.0f) + (i < bL.size() ? bL[i] : 0.0f);
                y.r[i] = (i < aR.size() ? aR[i] : 0.0f) + (i < bR.size() ? bR[i] : 0.0f);
            }
        }
        else if (ch.size() >= 2)
        {
            y.l = ch[0];
            y.r = ch[1];
        }
        else
        {
            y.l = ch[0];
            y.r = ch[0];
        }
        return y;
    }

    double energy (const std::vector<float>& x) noexcept
    {
        double e = 0.0;
        for (float v : x)
            e += (double) v * v;
        return e;
    }

    std::vector<float> envelopeDb (const std::vector<float>& l, const std::vector<float>& r, double fs, int offset, int bins)
    {
        const int bin = std::max (1, (int) std::lround (0.001 * fs));
        std::vector<float> env ((std::size_t) bins, -150.0f);
        const std::size_t n = std::max (l.size(), r.size());
        for (std::size_t i = 0; i < n; ++i)
        {
            const int b = (offset + (int) i) / bin;
            if (b >= bins)
                break;
            const double v = std::max (i < l.size() ? std::abs (l[i]) : 0.0f, i < r.size() ? std::abs (r[i]) : 0.0f);
            env[(std::size_t) b] = std::max (env[(std::size_t) b], (float) amplitudeToDb (v));
        }
        return env;
    }

    void shelve (const std::vector<float>& in, std::vector<float>& out, double lowDb, double highDb, double fs)
    {
        Biquad lo, hi;
        lo.setCoefficients (designBiquad (FilterType::LowShelf, kShelfLowHz, kButterQ, lowDb, fs));
        hi.setCoefficients (designBiquad (FilterType::HighShelf, kShelfHighHz, kButterQ, highDb, fs));
        out.resize (in.size());
        for (std::size_t i = 0; i < in.size(); ++i)
            out[i] = (float) hi.process (lo.process (in[i]));
    }

    void bandEnergies (const std::vector<float>& l, const std::vector<float>& r, double fs, double (&e)[3])
    {
        for (int b = 0; b < 3; ++b)
            e[b] = energy (octaveBand (l, kBandCentres[b], fs)) + energy (octaveBand (r, kBandCentres[b], fs));
    }

    /** Hybrid tail matching (docs/CONVOLUTION_ENGINE.md section 7). */
    void matchTail (PreparedConvolution& p, const StereoSignal& y, const std::vector<double>& window, double fs,
                    const HybridTailMatch& timing)
    {
        auto& m = p.tail;
        m = timing;
        auto pick = [&p] (double band) {
            const double t = band > 0.0 ? band : (p.analysis.t30 > 0.0 ? p.analysis.t30 : 1.0);
            return std::clamp (t, 0.1, 30.0);
        };
        m.decay.t60Low = pick (p.analysis.t30Low);
        m.decay.t60Mid = pick (p.analysis.t30Mid);
        m.decay.t60High = pick (p.analysis.t30High);
        m.decay.lowCrossoverHz = kShelfLowHz;
        m.decay.highCrossoverHz = kShelfHighHz;

        // Target: the energy the early window leaves out, sum_n (1 - w^2) y_b^2, per octave band.
        double target[3] {};
        for (int b = 0; b < 3; ++b)
        {
            const auto lb = octaveBand (y.l, kBandCentres[b], fs), rb = octaveBand (y.r, kBandCentres[b], fs);
            for (std::size_t i = 0; i < lb.size(); ++i)
            {
                const double w = i < window.size() ? window[i] : 0.0;
                target[b] += (1.0 - w * w) * ((double) lb[i] * lb[i] + (double) rb[i] * rb[i]);
            }
        }
        if (target[1] < 1.0e-20)
        {
            m.gain = 0.0;
            return;
        }

        // Render the tail as the node runs it (same structure, decay from the analysis).
        FeedbackDelayNetwork fdn;
        AllpassDiffuser dif[2];
        fdn.prepare (fs, 0.1);
        for (auto& d : dif)
            d.prepare (fs, 0.03);
        HybridTailStructure::configure (fdn, dif, fs);
        fdn.setDecay (m.decay);
        fdn.reset();
        const double longest = std::max ({ m.decay.t60Low, m.decay.t60Mid, m.decay.t60High });
        const int n = std::min (ConvolutionPlan::maxIrSamples (fs), (int) std::ceil ((1.2 * longest + 0.1) * fs));
        StereoSignal r;
        r.l.resize ((std::size_t) n);
        r.r.resize ((std::size_t) n);
        for (int i = 0; i < n; ++i)
        {
            const double x = (i == 0) ? 1.0 : 0.0;
            double oL = 0.0, oR = 0.0;
            fdn.process (dif[0].process (x), dif[1].process (x), oL, oR);
            r.l[(std::size_t) i] = (float) oL;
            r.r[(std::size_t) i] = (float) oR;
        }

        // Broadband gain + 250 Hz / 4 kHz shelves, refined on the shaped render.
        double g = 1.0, lowDb = 0.0, highDb = 0.0, e[3] {};
        StereoSignal s;
        for (int iteration = 0; iteration < 5; ++iteration)
        {
            shelve (r.l, s.l, lowDb, highDb, fs);
            shelve (r.r, s.r, lowDb, highDb, fs);
            bandEnergies (s.l, s.r, fs, e);
            double ratio[3];
            for (int b = 0; b < 3; ++b)
                ratio[b] = target[b] / std::max (g * g * e[b], 1.0e-30);
            g *= std::sqrt (ratio[1]);
            lowDb = std::clamp (lowDb + 10.0 * std::log10 (std::max (ratio[0], 1.0e-12) / ratio[1]), -24.0, 24.0);
            highDb = std::clamp (highDb + 10.0 * std::log10 (std::max (ratio[2], 1.0e-12) / ratio[1]), -24.0, 24.0);
        }
        shelve (r.l, s.l, lowDb, highDb, fs);
        shelve (r.r, s.r, lowDb, highDb, fs);
        bandEnergies (s.l, s.r, fs, e);
        for (int b = 0; b < 3; ++b)
            m.matchErrorDb[b] = 10.0 * std::log10 (std::max (target[b], 1.0e-30) / std::max (g * g * e[b], 1.0e-30));
        m.gain = g;
        m.lowShelfDb = lowDb;
        m.highShelfDb = highDb;

        for (auto& v : s.l)
            v = (float) (v * g);
        for (auto& v : s.r)
            v = (float) (v * g);
        const int delay = (int) std::lround (m.delayS * fs);
        p.tailEnvelopeDb = envelopeDb (s.l, s.r, fs, delay, (int) p.envelopeDb.size());
    }
} // namespace

// ----------------------------------------------------------------------------------------------

double estimateKernelGainBound (const std::vector<std::vector<float>>& channels, TrueStereoOrder /*order*/, int maxLength)
{
    if (channels.empty())
        return 0.0;
    const bool trueStereo = channels.size() >= 4;
    const int used = trueStereo ? 4 : std::min (2, (int) channels.size());
    int n = 0;
    for (int c = 0; c < used; ++c)
        n = std::max (n, (int) channels[(std::size_t) c].size());
    n = std::min (n, maxLength);
    if (n <= 0)
        return 0.0;

    // Grid of >= 4x the segment length; IRs longer than a quarter of the largest FFT are split in
    // segments and bounded per frequency with the triangle inequality |H| <= sum_s |H_s|.
    const int m = std::min (1 << kMaxFftOrder, std::max (64, nextPowerOfTwo (4 * n)));
    const int segment = m / 4;
    const int segments = (n + segment - 1) / segment;
    RealFft<float> fft;
    fft.prepare ((int) std::lround (std::log2 ((double) m)));
    std::vector<float> frame ((std::size_t) m);
    std::vector<std::complex<float>> spectrum ((std::size_t) (m / 2 + 1));
    std::vector<std::vector<float>> amplitude ((std::size_t) used, std::vector<float> ((std::size_t) (m / 2 + 1), 0.0f));
    for (int c = 0; c < used; ++c)
    {
        const auto& h = channels[(std::size_t) c];
        for (int sgm = 0; sgm < segments; ++sgm)
        {
            std::fill (frame.begin(), frame.end(), 0.0f);
            const int begin = sgm * segment;
            for (int i = 0; i < segment && begin + i < n && begin + i < (int) h.size(); ++i)
                frame[(std::size_t) i] = h[(std::size_t) (begin + i)];
            fft.forward (frame.data(), spectrum.data());
            auto& a = amplitude[(std::size_t) c];
            for (std::size_t k = 0; k < spectrum.size(); ++k)
                a[k] += std::abs (spectrum[k]);
        }
    }
    double peak = 0.0;
    for (std::size_t k = 0; k < (std::size_t) (m / 2 + 1); ++k)
    {
        double v = 0.0;
        if (trueStereo)
        {
            for (int c = 0; c < 4; ++c)
                v += (double) amplitude[(std::size_t) c][k] * amplitude[(std::size_t) c][k];
            v = std::sqrt (v); // Frobenius norm >= largest singular value
        }
        else
        {
            for (int c = 0; c < used; ++c)
                v = std::max (v, (double) amplitude[(std::size_t) c][k]);
        }
        peak = std::max (peak, v);
    }
    return peak * dbToAmplitude (1.0);
}

void HybridTailStructure::configure (FeedbackDelayNetwork& fdn, AllpassDiffuser (&diffusers)[2], double fs) noexcept
{
    setup::configureFdnLines (fdn, kLines, kMinDelayMs, kMaxDelayMs, kSeed, fs);
    fdn.setMatrixType (FeedbackMatrixType::Hadamard);
    fdn.setModulation (kModDepthMs * 1.0e-3 * fs, kModRateHz);
    fdn.setDecay (DecaySpec {});
    for (int c = 0; c < 2; ++c)
        setup::configureDiffuser (diffusers[c], c, kDiffuserStages, kDiffuserSizeMs, kDiffuserCoefficient, fs);
}

std::unique_ptr<PreparedConvolution> prepareConvolution (const IrData& ir, const ConvolutionBuildSpec& spec, double fs)
{
    if (ir.channels.empty() || ir.length() == 0 || ! (fs > 0.0))
        return nullptr;
    auto options = spec.processing;
    options.targetRate = fs;
    IrData processed = processImpulseResponse (ir, options);
    const int maxLength = ConvolutionPlan::maxIrSamples (fs);
    if (processed.length() > maxLength)
    {
        // Longer than 10 s: cut with a 20 ms fade.
        const int fade = std::min (maxLength, (int) std::lround (0.020 * fs));
        for (auto& c : processed.channels)
        {
            c.resize ((std::size_t) maxLength);
            for (int i = 0; i < fade; ++i)
                c[(std::size_t) (maxLength - fade + i)] *= (float) (0.5 + 0.5 * std::cos (kPi * (i + 1) / (double) fade));
        }
    }
    if (processed.length() == 0)
        return nullptr;

    auto p = std::make_unique<PreparedConvolution>();
    p->mode = spec.mode;
    p->sampleRate = fs;
    p->irLengthS = processed.length() / fs;
    p->analysis = analyseImpulseResponse (processed);
    const auto y = monoExcitation (processed.channels, spec.order);
    const int bins = (int) std::ceil (processed.length() / std::max (1.0, std::round (0.001 * fs))) + 1;
    p->envelopeDb = envelopeDb (y.l, y.r, fs, 0, bins);

    if (spec.mode == ConvolutionMode::Convolution)
    {
        p->kernel = buildConvolutionKernel (processed.channels, spec.order, fs);
        p->kernelGainBound = estimateKernelGainBound (processed.channels, spec.order, maxLength);
        return p;
    }

    // Hybrid: early part of the IR with a raised-cosine fade ending at the split time.
    HybridTailMatch timing;
    timing.splitS = std::clamp (spec.splitS, kSplitMinS, kSplitMaxS);
    timing.fadeS = std::min (0.5 * timing.splitS, kFadeMaxS);
    timing.delayS = std::max (0.0, timing.splitS - timing.fadeS - HybridTailStructure::kMinDelayMs * 1.0e-3);
    const int splitN = std::min (processed.length(), (int) std::lround (timing.splitS * fs));
    const int fadeN = std::max (1, (int) std::lround (timing.fadeS * fs));
    const int fadeStart = std::max (0, splitN - fadeN);
    std::vector<double> window ((std::size_t) splitN, 1.0);
    for (int i = fadeStart; i < splitN; ++i)
        window[(std::size_t) i] = 0.5 + 0.5 * std::cos (kPi * (i - fadeStart + 0.5) / fadeN);
    std::vector<std::vector<float>> early (processed.channels.size());
    for (std::size_t c = 0; c < early.size(); ++c)
    {
        early[c].resize ((std::size_t) splitN);
        for (int i = 0; i < splitN; ++i)
            early[c][(std::size_t) i] = (float) (processed.channels[c][(std::size_t) i] * window[(std::size_t) i]);
    }
    p->kernel = buildConvolutionKernel (early, spec.order, fs);
    p->kernelGainBound = estimateKernelGainBound (early, spec.order, maxLength);
    matchTail (*p, y, window, fs, timing);
    return p;
}

// ----------------------------------------------------------------------------------------------

void ConvolutionNode::prepare (double sampleRate)
{
    fs = sampleRate;
    engine.prepare (fs);
    for (int c = 0; c < 2; ++c)
    {
        preDelay[c].prepare ((int) std::ceil (kMaxPreDelayS * fs) + 4);
        tailDelay[c].prepare ((int) std::ceil (kSplitMaxS * fs) + 4);
        tailDiffuser[c].prepare (fs, 0.03);
    }
    tail.prepare (fs, 0.1);
    HybridTailStructure::configure (tail, tailDiffuser, fs);
    preDelaySamples.setTimeConstant (0.050, fs);
    tailDelaySamples.setTimeConstant (0.050, fs);
    for (OnePoleSmoother* s : { &level, &widthSmoothed, &tailGain })
        s->setTimeConstant (0.020, fs);
    // Node data is built for one sample rate: a new rate needs a rebuild by the owner.
    prepared = nullptr;
    preparedAtomic.store (nullptr);
    tailActive = false;
    tailGainTarget = 0.0;
    tailGain.snap (0.0);

    lowCutOn = settings.lowCutHz > 20.5;
    highCutOn = settings.highCutHz < 19999.0;
    for (int c = 0; c < 2; ++c)
    {
        lowCut[c].setCoefficients (designCut (CutType::LowCut, std::max (settings.lowCutHz, 10.0), fs, settings.matching));
        highCut[c].setCoefficients (designCut (CutType::HighCut, std::min (settings.highCutHz, 0.45 * fs), fs, settings.matching));
    }
    level.setTarget (dbToAmplitude (settings.levelDb));
    widthSmoothed.setTarget (std::clamp (settings.width, 0.0, 2.0));
    preDelaySamples.setTarget (std::clamp (settings.preDelayS, 0.0, kMaxPreDelayS) * fs);
    reset();
}

void ConvolutionNode::reset() noexcept
{
    engine.reset();
    for (int c = 0; c < 2; ++c)
    {
        preDelay[c].reset();
        tailDelay[c].reset();
        tailDiffuser[c].reset();
        tailLowShelf[c].reset();
        tailHighShelf[c].reset();
        lowCut[c].reset();
        highCut[c].reset();
    }
    tail.reset();
    for (OnePoleSmoother* s : { &preDelaySamples, &tailDelaySamples, &level, &widthSmoothed, &tailGain })
        s->snapToTarget();
    tailActive = tailGainTarget > 0.0;
}

void ConvolutionNode::setSettings (const ConvolutionSettings& s) noexcept
{
    if (s.lowCutHz != settings.lowCutHz || s.matching != settings.matching)
    {
        lowCutOn = s.lowCutHz > 20.5;
        for (auto& f : lowCut)
            f.setCoefficients (designCut (CutType::LowCut, std::max (s.lowCutHz, 10.0), fs, s.matching));
    }
    if (s.highCutHz != settings.highCutHz || s.matching != settings.matching)
    {
        highCutOn = s.highCutHz < 19999.0;
        for (auto& f : highCut)
            f.setCoefficients (designCut (CutType::HighCut, std::min (s.highCutHz, 0.45 * fs), fs, s.matching));
    }
    const bool tailChanged = s.tailDecayScale != settings.tailDecayScale || s.tailLevelDb != settings.tailLevelDb;
    settings = s;
    level.setTarget (dbToAmplitude (s.levelDb));
    widthSmoothed.setTarget (std::clamp (s.width, 0.0, 2.0));
    preDelaySamples.setTarget (std::clamp (s.preDelayS, 0.0, kMaxPreDelayS) * fs);
    if (tailChanged)
        applyTail();
}

void ConvolutionNode::applyTail() noexcept
{
    if (prepared != nullptr && prepared->mode == ConvolutionMode::Hybrid && prepared->tail.gain > 0.0)
    {
        const auto& m = prepared->tail;
        DecaySpec d = m.decay;
        const double k = std::clamp (settings.tailDecayScale, 0.1, 10.0);
        d.t60Low = std::clamp (d.t60Low * k, 0.1, 60.0);
        d.t60Mid = std::clamp (d.t60Mid * k, 0.1, 60.0);
        d.t60High = std::clamp (d.t60High * k, 0.1, 60.0);
        tail.setDecay (d);
        for (int c = 0; c < 2; ++c)
        {
            tailLowShelf[c].setCoefficients (designBiquad (FilterType::LowShelf, kShelfLowHz, kButterQ, m.lowShelfDb, fs));
            tailHighShelf[c].setCoefficients (designBiquad (FilterType::HighShelf, kShelfHighHz, kButterQ, m.highShelfDb, fs));
        }
        tailShelfMax = std::max ({ 1.0, dbToAmplitude (m.lowShelfDb), dbToAmplitude (m.highShelfDb) });
        tailGainTarget = m.gain * dbToAmplitude (settings.tailLevelDb);
        tailDelaySamples.setTarget (m.delayS * fs);
        if (! tailActive)
        {
            tailDelaySamples.snapToTarget();
            tailGain.snap (0.0);
            tailActive = true;
        }
    }
    else
    {
        tailGainTarget = 0.0;
    }
    tailGain.setTarget (tailGainTarget);
}

void ConvolutionNode::setPrepared (const PreparedConvolution* p) noexcept
{
    if (p == prepared)
        return;
    if (p != nullptr && std::abs (p->sampleRate - fs) > 0.5)
        return; // built for another sample rate: ignored (the owner rebuilds for this one)
    prepared = p;
    preparedAtomic.store (p);
    engine.setKernel (p != nullptr ? p->kernel.get() : nullptr);
    applyTail();
}

bool ConvolutionNode::isInUse (const PreparedConvolution* p) const noexcept
{
    return p != nullptr && (preparedAtomic.load() == p || engine.isInUse (p->kernel.get()));
}

double ConvolutionNode::gainBound() const noexcept
{
    double g = (prepared != nullptr) ? prepared->kernelGainBound : 0.0;
    if (tailActive || tailGainTarget > 0.0)
        g += std::max (tailGainTarget, tailGain.value()) * tailShelfMax / std::max (1.0 - tail.maxLoopGain(), 1.0e-6);
    // Butterworth cuts have |H| <= 1; the M/S width matrix has singular values 1 and w.
    return g * dbToAmplitude (settings.levelDb) * std::max (1.0, std::clamp (settings.width, 0.0, 2.0));
}

void ConvolutionNode::process (const double* inL, const double* inR, double* outL, double* outR, int n) noexcept
{
    double u[2][kMaxBlock], y[2][kMaxBlock];
    for (int i = 0; i < n; ++i)
    {
        preDelay[0].push (inL[i]);
        preDelay[1].push (inR[i]);
        const double d = preDelaySamples.next();
        u[0][i] = preDelay[0].readLinear (d);
        u[1][i] = preDelay[1].readLinear (d);
    }
    engine.process (u[0], u[1], y[0], y[1], n);

    if (tailActive)
    {
        for (int i = 0; i < n; ++i)
        {
            tailDelay[0].push (u[0][i]);
            tailDelay[1].push (u[1][i]);
            const double d = tailDelaySamples.next();
            u[0][i] = tailDelay[0].readLinear (d);
            u[1][i] = tailDelay[1].readLinear (d);
        }
        for (int c = 0; c < 2; ++c)
            tailDiffuser[c].process (u[c], n);
        tail.process (u[0], u[1], u[0], u[1], n);
        bool fadedOut = false;
        for (int i = 0; i < n; ++i)
        {
            const double g = tailGain.next();
            for (int c = 0; c < 2; ++c)
                y[c][i] += g * tailHighShelf[c].process (tailLowShelf[c].process (u[c][i]));
            fadedOut = tailGainTarget == 0.0 && g < 1.0e-7;
        }
        if (fadedOut)
        {
            // Faded out: stop and clear, so a later hybrid IR starts from silence.
            tailActive = false;
            tail.reset();
            for (int c = 0; c < 2; ++c)
            {
                tailDelay[c].reset();
                tailDiffuser[c].reset();
                tailLowShelf[c].reset();
                tailHighShelf[c].reset();
            }
        }
    }

    for (int i = 0; i < n; ++i)
    {
        double yL = y[0][i], yR = y[1][i];
        if (lowCutOn)
        {
            yL = lowCut[0].process (yL);
            yR = lowCut[1].process (yR);
        }
        if (highCutOn)
        {
            yL = highCut[0].process (yL);
            yR = highCut[1].process (yR);
        }
        const double w = widthSmoothed.next();
        const double mid = 0.5 * (yL + yR), side = 0.5 * (yL - yR) * w;
        const double g = level.next();
        outL[i] = g * (mid + side);
        outR[i] = g * (mid - side);
    }
}

} // namespace zygote::reverb
