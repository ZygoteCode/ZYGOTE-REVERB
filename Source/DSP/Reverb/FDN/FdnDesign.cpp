// Feedback delay network: attenuation filters (decay times, decay EQ) and what they realise.
#include "DSP/Reverb/FDN/FeedbackDelayNetwork.h"

#include "DSP/Reverb/FDN/FractionalInterpolator.h"

namespace zygote::reverb
{
namespace
{
    constexpr double kShelfQ = 0.70710678118654752440;
    constexpr double kLoopLimit = 0.9995;
    constexpr double kGlideFromDb = 2.0; // change of a line's loss per pass from which the way goes through designs

    /** A point on the way from one decay to another: the rates of decay and their factors move on straight
        lines, frequencies and Q in proportion. (Every rate stays between its two ends.) */
    DecaySpec between (const DecaySpec& a, const DecaySpec& b, double s) noexcept
    {
        auto time = [s] (double x, double y) {
            const double p = 1.0 / std::max (x, 1.0e-3), q = 1.0 / std::max (y, 1.0e-3);
            return x == y ? x : 1.0 / (p + s * (q - p));
        };
        auto place = [s] (double x, double y) { return x == y ? x : x * std::pow (y / x, s); };
        auto band = [&] (const DecaySpec::Band& x, const DecaySpec::Band& y) {
            auto z = y.on ? y : x; // (a band that is off leaves the decay alone wherever it lies)
            if (x.on && y.on)
            {
                z.freqHz = place (x.freqHz, y.freqHz);
                z.q = place (x.q, y.q);
            }
            z.scale = time (x.on ? x.scale : 1.0, y.on ? y.scale : 1.0);
            return z;
        };
        DecaySpec d;
        d.t60Low = time (a.t60Low, b.t60Low);
        d.t60Mid = time (a.t60Mid, b.t60Mid);
        d.t60High = time (a.t60High, b.t60High);
        d.lowCrossoverHz = place (a.lowCrossoverHz, b.lowCrossoverHz);
        d.highCrossoverHz = place (a.highCrossoverHz, b.highCrossoverHz);
        for (std::size_t k = 0; k < d.graphicScale.size(); ++k)
            d.graphicScale[k] = time (a.graphicScale[k], b.graphicScale[k]);
        for (std::size_t k = 0; k < d.bands.size(); ++k)
            d.bands[k] = band (a.bands[k], b.bands[k]);
        d.adaptive = band (a.adaptive, b.adaptive);
        return d;
    }

    struct SquaredResponse // of a biquad: (n0 p0 + n1 p1 + n2 p2) / (d0 p0 + d1 p1 + d2 p2)
    {
        double n0, n1, n2, d0, d1, d2;
        explicit SquaredResponse (const BiquadCoefficients& c) noexcept
        {
            auto sq = [] (double x) { return x * x; };
            n0 = sq (c.b0 + c.b1 + c.b2);
            n1 = sq (c.b0 - c.b1 + c.b2);
            n2 = -4.0 * c.b0 * c.b2;
            d0 = sq (1.0 + c.a1 + c.a2);
            d1 = sq (1.0 - c.a1 + c.a2);
            d2 = -4.0 * c.a2;
        }
        [[nodiscard]] double at (double p0, double p1, double p2) const noexcept
        {
            return (n0 * p0 + n1 * p1 + n2 * p2) / (d0 * p0 + d1 * p1 + d2 * p2);
        }
    };

    double toDb (double power) noexcept { return 10.0 * std::log10 (std::max (power, 1.0e-30)); }
} // namespace

double FeedbackDelayNetwork::effectiveLength (int line) const noexcept
{
    const auto& l = lines[(std::size_t) line];
    double m = l.length;
    const auto& mixer = mixers[(std::size_t) activeMixer];
    if (mixer.longest > 0)
    {
        // Mean scattering delay of the line's group.
        const auto g = (std::size_t) std::min (l.slope, mixer.groups - 1);
        double sum = 0.0;
        for (int k = 0; k < mixer.size[g]; ++k)
            sum += mixer.delay[(std::size_t) (mixer.first[g] + k)];
        m += sum / mixer.size[g];
    }
    if (line % 4 == 1 && shimmer.amount > 0.0)
        m += shimmerShare (line) * voices[(std::size_t) (line / 4)].meanDelay();
    return m;
}

double FeedbackDelayNetwork::shimmerShare (int line) const noexcept
{
    return clamp01 (shimmer.amount * (numLines / 4) - (double) (line / 4));
}

void FeedbackDelayNetwork::setDecay (const DecaySpec& spec) noexcept
{
    decay = spec;
    // Scattering lines: the part of the delay that differs from the mean kept in the line lengths.
    auto& mixer = mixers[(std::size_t) activeMixer];
    std::array<double, FdnStructure::kMaxSlopes> spreading { 1.0, 1.0, 1.0 };
    for (int g = 0; g < mixer.groups && mixer.longest > 0; ++g)
    {
        const auto gi = (std::size_t) g;
        double mean = 0.0;
        for (int k = 0; k < mixer.size[gi]; ++k)
            mean += (double) mixer.delay[(std::size_t) (mixer.first[gi] + k)] / mixer.size[gi];
        // The gains even out the decay of paths through short and long scattering delays. v0.5
        // (longer delays): at the longest T60 of the spec, so a decay that a band or the decay EQ
        // stretches is never cut short by a compensation tuned for a faster one (the guard below
        // would have to lower the loop gain); with the mixing, every path still decays on average
        // as the lines are designed.
        double longest = spec.t60Mid;
        if (structure.scatteredInput)
        {
            double scale = 1.0;
            for (double s : spec.graphicScale)
                scale = std::max (scale, s);
            for (const auto& b : spec.bands)
                if (b.on)
                    scale = std::max (scale, b.scale);
            longest = std::max ({ spec.t60Low, spec.t60Mid, spec.t60High }) * scale;
        }
        const double t60 = std::max (longest * slopeRatio (g), 0.01);
        mixer.peakGain[gi] = 1.0;
        double power = 0.0;
        for (int k = 0; k < mixer.size[gi]; ++k)
        {
            const auto i = (std::size_t) (mixer.first[gi] + k);
            mixer.wantedGain[i] = std::pow (10.0, -3.0 * (mixer.delay[i] - mean) / (fs * t60));
            mixer.peakGain[gi] = std::max (mixer.peakGain[gi], mixer.wantedGain[i]);
            power += mixer.wantedGain[i] * mixer.wantedGain[i];
        }
        // The input that enters before the scattering passes these gains too: at the decay of a very
        // short slope their mean square is well above 1, and the slope would start too loud.
        spreading[gi] = structure.scatteredInput ? std::sqrt (mixer.size[gi] / power) : 1.0;
    }
    if (std::abs (spreading[0] / spreadLevel[0] - 1.0) + std::abs (spreading[1] / spreadLevel[1] - 1.0) + std::abs (spreading[2] / spreadLevel[2] - 1.0) > 1.0e-9)
    {
        spreadLevel = spreading;
        updateGainVectors();
    }
    if (running && ! mixer.fresh)
        mixer.gliding = true;
    else
        mixer.gain = mixer.wantedGain;
    updateTaps();
    const double change = running ? lossChangeDb() : 0.0;
    if (change > kGlideFromDb)
    {
        // beginBlock() moves along and designs one line after the other for the point reached. A glide
        // that is already running keeps its pace.
        if (glideLeft < 1.0)
            advanceDesign();
        for (int i = 0; i < numLines; ++i)
            if (isSilent (lines[(std::size_t) i]))
                designPass[(std::size_t) i] = passLength (i);
        glide = fadeRestart (glide);
        glideStep = kBlock * lengthFadeStep / std::min (1.0 + change / 3.0, 10.0);
        designFadeStep = 0.0;
        designRemaining = numLines;
    }
    else
    {
        glide = glideLeft = 1.0;
        settleDesign();
        designFadeStep = lengthFadeStep / (1.0 + change / 3.0);
        bool stages = spec.hasDecayEq();
        for (int i = 0; i < numLines; ++i)
            stages = stages || lines[(std::size_t) i].stages > 0;
        if (running && stages)
            designRemaining = numLines; // one line at a time in beginBlock(), continuing from the cursor
        else
            designAll();
    }
    if (freezeMode == FreezeMode::NearInfinite)
        updateHoldGains();
}

double FeedbackDelayNetwork::lossChangeDb() const noexcept
{
    // Largest change of a line's loss per pass between the design in use and the wanted one, at the octave
    // centres and at the parametric bands.
    constexpr int kPoints = DecaySpec::kGraphicBands + 6;
    double before[kPoints], after[kPoints];
    int points = 0;
    auto look = [&] (double f) {
        before[points] = 60.0 / (fs * std::max (designSpec.time (f), 0.01));
        after[points++] = 60.0 / (fs * std::max (decay.time (f), 0.01));
    };
    for (const double f : DecaySpec::kGraphicCentres)
        look (std::min (f, 0.45 * fs));
    for (const auto* spec : { &designSpec, &decay })
        for (const auto& b : { spec->bands[0], spec->bands[1], spec->adaptive })
            if (b.on)
                look (std::clamp (b.freqHz, 20.0, 0.45 * fs));
    double change = 0.0;
    for (int i = 0; i < numLines; ++i)
    {
        if (isSilent (lines[(std::size_t) i]))
            continue;
        const double from = designPass[(std::size_t) i], to = passLength (i);
        for (int k = 0; k < points; ++k)
            change = std::max (change, std::abs (to * after[k] - from * before[k]));
    }
    return change;
}

void FeedbackDelayNetwork::advanceDesign() noexcept
{
    if (glide >= 1.0)
    {
        settleDesign();
    }
    else
    {
        designSpec = between (designSpec, decay, 1.0 - glideLeft);
        for (int i = 0; i < numLines; ++i)
        {
            const double goal = passLength (i);
            auto& now = designPass[(std::size_t) i];
            now = goal - glideLeft * (goal - now);
        }
    }
    glideLeft = 1.0;
}

void FeedbackDelayNetwork::settleDesign() noexcept
{
    designSpec = decay;
    for (int i = 0; i < numLines; ++i)
        designPass[(std::size_t) i] = passLength (i);
}

double FeedbackDelayNetwork::slopeRatio (int slope) const noexcept
{
    return structure.slopes > 1 ? std::clamp (structure.slopeTime[(std::size_t) slope], 0.02, 50.0) : 1.0;
}

void FeedbackDelayNetwork::designAll() noexcept
{
    for (int i = 0; i < numLines; ++i)
        designLine (i);
    designRemaining = 0;
    updateStageCount();
}

void FeedbackDelayNetwork::updateStageCount() noexcept
{
    int n = 0;
    for (int i = 0; i < activeLines; ++i)
        n = std::max (n, lines[(std::size_t) i].stagesRunning);
    block.stages = n;
}

void FeedbackDelayNetwork::setStage (int stage, int line, const SvfCoefficients& c) noexcept
{
    auto& s = designed.stage[stage];
    s.a1[line] = c.a1;
    s.a2[line] = c.a2;
    s.a3[line] = c.a3;
    s.m0[line] = c.m0;
    s.m1[line] = c.m1;
    s.m2[line] = c.m2;
}

template <typename BaseDb>
void FeedbackDelayNetwork::solveOctaves (const double* logScale, double* gains, const BaseDb& baseDb) const noexcept
{
    // What counts is the error of T60, i.e. the error of the loss relative to the loss that
    // remains: each point is weighted by 1 / loss^2. The points between the octave centres ask for
    // the mean loss of their neighbours and weigh less, unless the decay there would overshoot the
    // longer neighbour by more than 10 %: then they weigh more and the system is solved again.
    constexpr int M = 2 * DecaySpec::kGraphicBands - 1;
    double base[M], target[M], weight[M], wanted[M];
    const bool compensate = structure.polyphase && modDepth > 0.0;
    for (int j = 0; j < M; j += 2)
    {
        base[j] = std::min (baseDb (designPoint[(std::size_t) j]), -1.0e-6);
        wanted[j] = base[j] * std::exp (-logScale[j / 2]);
    }
    for (int j = 1; j < M; j += 2)
    {
        base[j] = std::min (baseDb (designPoint[(std::size_t) j]), -1.0e-6);
        wanted[j] = 0.5 * base[j] * (std::exp (-logScale[j / 2]) + std::exp (-logScale[j / 2 + 1]));
    }
    for (int j = 0; j < M; ++j)
    {
        if (compensate) // the modulated reads already lose this much
            wanted[j] -= std::max (interpolator::averageLossDb (true, designFrequency[(std::size_t) j]), 0.9 * wanted[j]);
        target[j] = wanted[j] - base[j];
        weight[j] = (j % 2 == 0 ? 1.0 : 0.25) / (wanted[j] * wanted[j]);
    }
    for (int attempt = 0; attempt < 4; ++attempt)
    {
        decayDesigner.solveWeighted (target, weight, gains, 4);
        double residual[M];
        decayDesigner.residual (target, gains, residual);
        bool again = false;
        for (int j = 1; j < M; j += 2)
            if (wanted[j] - residual[j] > 0.9 * std::max (wanted[j - 1], wanted[j + 1])) // losses are negative
            {
                weight[j] *= 3.0;
                again = true;
            }
        if (! again)
            return;
    }
}

void FeedbackDelayNetwork::designLine (int i) noexcept
{
    auto& l = lines[(std::size_t) i];
    const auto& spec = designSpec;
    const double ratio = slopeRatio (l.slope), m = glide >= 1.0 ? effectiveLength (i) : designPass[(std::size_t) i] * ratio;
    const double tMid = std::max (spec.t60Mid * ratio, 0.01);
    const double tLow = std::max (spec.t60Low * ratio, 0.01);
    const double tHigh = std::max (spec.t60High * ratio, 0.01);
    double gain = decayGainForT60 (m, tMid, fs);
    const double lowDb = -60.0 * m / fs * (1.0 / tLow - 1.0 / tMid);
    const double highDb = -60.0 * m / fs * (1.0 / tHigh - 1.0 / tMid);
    const auto low = designBiquad (FilterType::LowShelf, spec.lowCrossoverHz, kShelfQ, lowDb, fs);
    const auto high = designBiquad (FilterType::HighShelf, spec.highCrossoverHz, kShelfQ, highDb, fs);
    if (i % 4 == 1 && shimmer.amount > 0.0)
        gain *= dbToAmplitude (-shimmerShare (i) * voices[(std::size_t) (i / 4)].meanLossDb());

    const SquaredResponse lowPower (low), highPower (high);
    const std::size_t points = grid.size();
    double* power = gridPower.data();
    for (std::size_t p = 0; p < points; ++p)
        power[p] = lowPower.at (grid[p].p0, grid[p].p1, grid[p].p2) * highPower.at (grid[p].p0, grid[p].p1, grid[p].p2);

    int count = 0;
    struct Bell
    {
        double warped, q, power; // power: squared linear gain at the centre
    } bells[FdnBlock::kMaxStages];
    if (spec.hasDecayEq())
    {
        constexpr int G = DecaySpec::kGraphicBands;
        const double gainPower = gain * gain;
        auto bell = [&] (double warped, double q, double db) {
            const double A = std::exp (0.5 * db * kDbToNeper), k = 1.0 / (q * A);
            SvfCoefficients c;
            c.g = warped;
            c.k = k;
            c.a1 = 1.0 / (1.0 + warped * (warped + k));
            c.a2 = warped * c.a1;
            c.a3 = warped * c.a2;
            c.m0 = 1.0;
            c.m1 = k * (A * A - 1.0);
            c.m2 = 0.0;
            bells[count] = { warped, q, A * A };
            setStage (count++, i, c);
            const double a2 = A * A, inverse = 1.0 / a2, iw = 1.0 / warped, iq = 1.0 / q;
            for (std::size_t p = 0; p < points; ++p)
            {
                const double x = gridTan[p] * iw, u = 1.0 - x * x, v = x * iq;
                power[p] *= (u * u + v * v * a2) / (u * u + v * v * inverse);
            }
        };
        double logScale[G];
        bool graphic = false;
        for (int k = 0; k < G; ++k)
        {
            const double s = std::clamp (spec.graphicScale[(std::size_t) k], 0.05, 20.0);
            logScale[k] = std::log (s);
            graphic = graphic || s != 1.0;
        }
        if (graphic)
        {
            double gains[G];
            solveOctaves (logScale, gains, [&] (const GridPoint& g) { return toDb (gainPower * lowPower.at (g.p0, g.p1, g.p2) * highPower.at (g.p0, g.p1, g.p2)); });
            for (int k = 0; k < G; ++k)
                bell (decayDesigner.warped (k), decayDesigner.quality (k), gains[k]);
        }
        for (const auto& b : { spec.bands[0], spec.bands[1], spec.adaptive })
        {
            if (! b.on || b.scale == 1.0)
                continue;
            const double f = std::clamp (b.freqHz, 20.0, 0.45 * fs);
            const double t = std::tan (kPi * f / fs), p1 = t * t / (1.0 + t * t), p0 = 1.0 - p1, p2 = 4.0 * p0 * p1;
            const double base = toDb (gainPower * lowPower.at (p0, p1, p2) * highPower.at (p0, p1, p2));
            const double place = std::log2 (std::clamp (f, DecaySpec::kGraphicCentres[0], DecaySpec::kGraphicCentres[G - 1]) / DecaySpec::kGraphicCentres[0]);
            const int k = std::min (G - 2, (int) place);
            const double r = place - k;
            const double withGraphic = base * std::exp (-((1.0 - r) * logScale[k] + r * logScale[k + 1]));
            bell (t, std::clamp (b.q, 0.2, 20.0), withGraphic * (1.0 / std::clamp (b.scale, 0.05, 20.0) - 1.0));
        }
    }
    double worst = 0.0;
    std::size_t peak = 0;
    for (std::size_t p = 0; p < points; ++p)
        if (power[p] > worst)
        {
            worst = power[p];
            peak = p;
        }
    if (count > 0)
    {
        // The parametric bands can be much narrower than the grid: climb from its best point and from
        // their centres to the true maximum.
        auto powerAt = [&] (double t) {
            const double p1 = t * t / (1.0 + t * t), p0 = 1.0 - p1, p2 = 4.0 * p0 * p1;
            double value = lowPower.at (p0, p1, p2) * highPower.at (p0, p1, p2);
            for (int e = 0; e < count; ++e)
            {
                const double x = t / bells[e].warped, u = 1.0 - x * x, w = x / bells[e].q;
                value *= (u * u + w * w * bells[e].power) / (u * u + w * w / bells[e].power);
            }
            return value;
        };
        auto climb = [&] (double t, double ratio) {
            double value = powerAt (t);
            for (int step = 0; step < 40 && ratio > 1.0001; ++step)
            {
                const double below = powerAt (t / ratio), above = powerAt (t * ratio);
                if (below <= value && above <= value)
                {
                    ratio = std::pow (ratio, 0.3);
                    continue;
                }
                t = above > below ? t * ratio : t / ratio;
                value = std::max (below, above);
            }
            worst = std::max (worst, value);
        };
        climb (gridTan[peak], 1.02);
        for (int e = 0; e < count; ++e)
            if (bells[e].power > 1.0 && bells[e].q > 2.0)
                climb (bells[e].warped, 1.0 + 0.3 / (bells[e].q * std::sqrt (bells[e].power)));
    }
    worst = std::sqrt (worst) * mixers[(std::size_t) activeMixer].peakGain[(std::size_t) l.slope];
    // Contractivity guard: a very long decay (or a decay EQ boost) must never reach unit loop gain.
    if (gain * worst > kLoopLimit)
        gain = kLoopLimit / worst;

    designed.gain[i] = gain;
    auto store = [i] (FdnBlock::Shelf& s, const BiquadCoefficients& c) {
        s.b0[i] = c.b0;
        s.b1[i] = c.b1;
        s.b2[i] = c.b2;
        s.a1[i] = c.a1;
        s.a2[i] = c.a2;
    };
    store (designed.low, low);
    store (designed.high, high);
    for (int e = count; e < l.stagesRunning; ++e) // stages no longer used fade to a plain wire
    {
        designed.stage[e].m0[i] = 1.0;
        designed.stage[e].m1[i] = designed.stage[e].m2[i] = 0.0;
    }
    l.stages = count;
    l.stagesRunning = std::max (l.stagesRunning, count);
    l.maxGain = gain * worst;
    if (running && ! isSilent (l))
    {
        l.fadeStep = designFadeStep;
        l.filterFade = fadeRestart (l.filterFade);
        filtersFading = true;
    }
    else
    {
        snapFilters (i);
    }
}

void FeedbackDelayNetwork::clearStage (int stage, int line) noexcept
{
    setStage (stage, line, SvfCoefficients {});
    auto& s = block.stage[stage];
    const auto& w = designed.stage[stage];
    s.a1[line] = w.a1[line];
    s.a2[line] = w.a2[line];
    s.a3[line] = w.a3[line];
    s.m0[line] = w.m0[line];
    s.m1[line] = w.m1[line];
    s.m2[line] = w.m2[line];
    s.ic1[line] = s.ic2[line] = 0.0;
}

namespace
{
    /** f(running coefficients, wanted ones) for every coefficient array of the filters. */
    template <typename Filters, typename F>
    void forEachCoefficient (FdnBlock& b, const Filters& w, int stages, F&& f) noexcept
    {
        f (b.gain, w.gain);
        for (auto [s, t] : { std::pair { &b.low, &w.low }, std::pair { &b.high, &w.high } })
        {
            f (s->b0, t->b0);
            f (s->b1, t->b1);
            f (s->b2, t->b2);
            f (s->a1, t->a1);
            f (s->a2, t->a2);
        }
        for (int e = 0; e < stages; ++e)
        {
            auto& s = b.stage[e];
            const auto& t = w.stage[e];
            f (s.a1, t.a1);
            f (s.a2, t.a2);
            f (s.a3, t.a3);
            f (s.m0, t.m0);
            f (s.m1, t.m1);
            f (s.m2, t.m2);
        }
    }
} // namespace

void FeedbackDelayNetwork::snapFilters (int line) noexcept
{
    auto& l = lines[(std::size_t) line];
    forEachCoefficient (block, designed, l.stagesRunning, [line] (double* now, const double* target) { now[line] = target[line]; });
    for (int e = l.stages; e < l.stagesRunning; ++e)
        clearStage (e, line);
    l.stagesRunning = l.stages;
    l.filterFade = 1.0;
}

void FeedbackDelayNetwork::fadeFilters() noexcept
{
    // Every coefficient moves on a straight line from its old to its new value. Both ends are
    // stable, and so is everything between them: the (a1, a2) of a stable biquad form a convex set,
    // and the state matrix of an SVF stage is linear in its coefficients and never expands.
    alignas (32) double keep[kMaxLines]; // part of the distance that remains after this block
    bool more = false, ended = false;
    for (int i = 0; i < activeLines; ++i)
    {
        auto& t = lines[(std::size_t) i].filterFade;
        const double step = lines[(std::size_t) i].fadeStep > 0.0 ? lines[(std::size_t) i].fadeStep : lengthFadeStep;
        const double after = std::min (1.0, t + kBlock * step);
        keep[i] = 1.0 - fadeShare (t, after);
        ended = ended || (t < 1.0 && after >= 1.0);
        more = more || after < 1.0;
        t = after;
    }
    const int n = activeLines;
    forEachCoefficient (block, designed, block.stages, [&keep, n] (double* now, const double* target) {
        for (int i = 0; i < n; ++i)
            now[i] = target[i] - keep[i] * (target[i] - now[i]);
    });
    if (ended)
    {
        for (int i = 0; i < n; ++i)
            if (auto& l = lines[(std::size_t) i]; l.filterFade >= 1.0 && l.stagesRunning > l.stages)
                snapFilters (i);
        updateStageCount();
    }
    filtersFading = more;
}

double FeedbackDelayNetwork::maxLoopGain() const noexcept
{
    double worst = 0.0;
    for (int i = 0; i < numLines; ++i)
        worst = std::max (worst, lines[(std::size_t) i].maxGain);
    return worst;
}

double FeedbackDelayNetwork::outputNorm() const noexcept
{
    // Each channel is a sum over lines and taps: |out| <= sqrt(sum c_i^2) * K |x| with K taps of
    // weight 1 / sqrt K already in c_i, and the two channels use orthogonal rows.
    const int k = std::clamp (structure.outputTaps, 1, FdnStructure::kMaxTaps);
    if (k == 1 && structure.slopes == 1 && structure.outputScale == 1.0)
        return 1.0;
    double worst = 0.0;
    for (const auto& gains : outTarget)
    {
        double sum = 0.0;
        for (int i = 0; i < numLines; ++i)
            sum += gains[(std::size_t) i] * gains[(std::size_t) i];
        worst = std::max (worst, sum);
    }
    return std::sqrt (worst) * k;
}

double FeedbackDelayNetwork::lineLoopGainDb (int line, double freqHz) const noexcept
{
    const int i = std::clamp (line, 0, kMaxLines - 1);
    const double t = std::tan (kPi * std::min (freqHz, 0.4999 * fs) / fs), p1 = t * t / (1.0 + t * t), p0 = 1.0 - p1, p2 = 4.0 * p0 * p1;
    auto shelfAt = [&] (const FdnBlock::Shelf& s) {
        return SquaredResponse ({ s.b0[i], s.b1[i], s.b2[i], s.a1[i], s.a2[i] }).at (p0, p1, p2);
    };
    double power = designed.gain[i] * designed.gain[i] * shelfAt (designed.low) * shelfAt (designed.high);
    for (int e = 0; e < lines[(std::size_t) i].stages; ++e)
    {
        const auto& s = designed.stage[e];
        SvfCoefficients c;
        c.g = s.a2[i] / s.a1[i];
        c.k = (1.0 / s.a1[i] - 1.0) / c.g - c.g;
        c.m0 = s.m0[i];
        c.m1 = s.m1[i];
        c.m2 = s.m2[i];
        power *= std::norm (c.responseAtTan (t));
    }
    return toDb (power);
}

double FeedbackDelayNetwork::reverberationTime (double freqHz, int slope) const noexcept
{
    // Every path visits the lines of its group equally often on average, so the group decays at
    // the ratio of the summed losses to the summed lengths.
    double loss = 0.0, length = 0.0;
    const double read = modDepth > 0.0 ? interpolator::averageLossDb (structure.polyphase, freqHz / fs) : 0.0;
    for (int i = 0; i < numLines; ++i)
        if (lines[(std::size_t) i].slope == slope)
        {
            loss += lineLoopGainDb (i, freqHz) + read;
            length += effectiveLength (i);
        }
    return loss < -1.0e-9 ? std::min (-60.0 * length / (fs * loss), 1000.0) : 1000.0;
}

} // namespace zygote::reverb
