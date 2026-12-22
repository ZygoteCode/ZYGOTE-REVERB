#include "GUI/IrDisplay.h"

#include "GUI/Theme.h"

#include <cmath>

namespace zygote::ui
{
namespace
{
    constexpr float kFloorDb = -90.0f;

    juce::String seconds (double s)
    {
        if (s <= 0.0)
            return "-";
        return s < 1.0 ? juce::String (s * 1000.0, 0) + " ms" : juce::String (s, 2) + " s";
    }

    juce::String channelText (int channels)
    {
        switch (channels)
        {
            case 1:  return "mono";
            case 2:  return "stereo";
            case 4:  return "true stereo";
            default: return juce::String (channels) + " ch";
        }
    }
} // namespace

void IrDisplay::setInfo (const IrInfo& i)
{
    info = i;
    repaint();
}

void IrDisplay::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat().reduced (4.0f, 4.0f);
    g.setColour (colours::background.withAlpha (0.6f));
    g.fillRoundedRectangle (area, 4.0f);
    auto plot = area.reduced (8.0f, 6.0f).withTrimmedLeft (30.0f).withTrimmedBottom (42.0f).withTrimmedTop (34.0f);
    const auto analysisArea = juce::Rectangle<float> (area.getX() + 10.0f, plot.getBottom() + 15.0f, area.getWidth() - 20.0f, 26.0f);

    // Level grid (dB relative to the envelope peak).
    g.setFont (font (9.5f));
    auto yFor = [&plot] (float db) { return plot.getY() + plot.getHeight() * juce::jlimit (0.0f, 1.0f, db / kFloorDb); };
    for (float db : { 0.0f, -30.0f, -60.0f, -90.0f })
    {
        g.setColour (colours::panelEdge.withAlpha (0.5f));
        g.drawHorizontalLine ((int) yFor (db), plot.getX(), plot.getRight());
        g.setColour (colours::textMuted);
        g.drawText (juce::String ((int) db), (int) plot.getX() - 30, (int) yFor (db) - 6, 26, 12, juce::Justification::right);
    }

    // Header lines.
    auto header = area.reduced (10.0f, 4.0f).removeFromTop (30.0f);
    g.setFont (font (11.0f, true));
    g.setColour (info.error ? colours::warning : colours::textPrimary);
    juce::String title = info.sourceName.isNotEmpty() ? info.sourceName : juce::String ("No impulse response");
    if (info.hasIr)
        title << "   " << seconds (info.lengthS) << ", " << channelText (info.channels) << ", "
              << juce::String (info.sampleRate / 1000.0, 1) << " kHz";
    if (info.busy)
        title << "   (working...)";
    g.drawText (title, header.removeFromTop (15.0f).toNearestInt(), juce::Justification::centredLeft);
    g.setFont (font (10.0f));
    g.setColour (info.error ? colours::warning : colours::textSecondary);
    g.drawText (info.message, header.toNearestInt(), juce::Justification::centredLeft);

    if (! info.hasIr || info.envelopeDb.empty())
        return;

    // Time axis: the IR, and the matched tail in hybrid mode.
    float peak = -150.0f;
    for (float v : info.envelopeDb)
        peak = std::max (peak, v);
    std::size_t bins = info.envelopeDb.size();
    if (info.mode == reverb::ConvolutionMode::Hybrid)
        bins = std::max (bins, info.tailEnvelopeDb.size());
    const double totalS = std::max (0.01, (double) bins * 0.001);
    auto xFor = [&plot, totalS] (double t) { return plot.getX() + plot.getWidth() * (float) juce::jlimit (0.0, 1.0, t / totalS); };
    g.setColour (colours::textMuted);
    const double step = totalS > 6.0 ? 2.0 : totalS > 3.0 ? 1.0 : totalS > 1.2 ? 0.5 : totalS > 0.5 ? 0.1 : 0.05;
    for (double t = 0.0; t <= totalS + 1.0e-9; t += step)
    {
        const float x = xFor (t);
        g.setColour (colours::panelEdge.withAlpha (0.35f));
        g.drawVerticalLine ((int) x, plot.getY(), plot.getBottom());
        g.setColour (colours::textMuted);
        g.drawText (t < 1.0 ? juce::String ((int) std::lround (t * 1000.0)) + " ms" : juce::String (t, 1) + " s", (int) x - 24,
                    (int) plot.getBottom() + 1, 48, 12, juce::Justification::centred);
    }

    auto envelopePath = [&] (const std::vector<float>& env, std::size_t from, std::size_t to) {
        juce::Path p;
        bool started = false;
        const std::size_t stride = std::max<std::size_t> (1, (to - from) / (std::size_t) std::max (1.0f, plot.getWidth()));
        for (std::size_t i = from; i < to && i < env.size(); i += stride)
        {
            float v = env[i];
            for (std::size_t k = 1; k < stride && i + k < env.size(); ++k)
                v = std::max (v, env[i + k]);
            const float x = xFor ((double) i * 0.001), y = yFor (v - peak);
            started ? p.lineTo (x, y) : p.startNewSubPath (x, y);
            started = true;
        }
        return p;
    };
    auto fillUnder = [&] (const juce::Path& p, juce::Colour c) {
        if (p.isEmpty())
            return;
        juce::Path f (p);
        const auto b = p.getBounds();
        f.lineTo (b.getRight(), plot.getBottom());
        f.lineTo (b.getX(), plot.getBottom());
        f.closeSubPath();
        g.setColour (c);
        g.fillPath (f);
    };

    const auto convColour = colours::convolution;
    if (info.mode == reverb::ConvolutionMode::Hybrid && info.tail.splitS > 0.0)
    {
        const auto split = (std::size_t) std::lround (info.tail.splitS * 1000.0);
        const auto early = envelopePath (info.envelopeDb, 0, std::min (split, info.envelopeDb.size()));
        const auto rest = envelopePath (info.envelopeDb, std::min (split, info.envelopeDb.size()), info.envelopeDb.size());
        fillUnder (early, convColour.withAlpha (0.18f));
        g.setColour (convColour);
        g.strokePath (early, juce::PathStrokeType (1.6f));
        g.setColour (convColour.withAlpha (0.28f));
        g.strokePath (rest, juce::PathStrokeType (1.0f)); // not convolved: shown for comparison
        if (! info.tailEnvelopeDb.empty())
        {
            const auto tail = envelopePath (info.tailEnvelopeDb, 0, info.tailEnvelopeDb.size());
            g.setColour (colours::late);
            g.strokePath (tail, juce::PathStrokeType (1.4f));
        }
        const float xs = xFor (info.tail.splitS), xf = xFor (info.tail.splitS - info.tail.fadeS);
        g.setColour (colours::textSecondary.withAlpha (0.10f));
        g.fillRect (juce::Rectangle<float> (xf, plot.getY(), std::max (1.0f, xs - xf), plot.getHeight()));
        g.setColour (colours::textSecondary);
        g.drawVerticalLine ((int) xs, plot.getY(), plot.getBottom());
        g.setFont (font (9.5f, true));
        g.drawText ("SPLIT " + juce::String ((int) std::lround (info.tail.splitS * 1000.0)) + " ms", (int) xs + 4, (int) plot.getY() + 2,
                    100, 12, juce::Justification::left);
    }
    else
    {
        const auto all = envelopePath (info.envelopeDb, 0, info.envelopeDb.size());
        fillUnder (all, convColour.withAlpha (0.18f));
        g.setColour (convColour);
        g.strokePath (all, juce::PathStrokeType (1.6f));
    }

    // Analysis (units always shown; values the analysis could not measure are dashes).
    const auto& a = info.analysis;
    juce::String line1, line2;
    // v0.5: decay times with the noise floor cut off (Lundeby; equal to the plain ones without a floor).
    line1 << "T30 " << seconds (a.t30Compensated) << "   EDT " << seconds (a.edtCompensated) << "   octave T30: 125 Hz "
          << seconds (a.t30LowCompensated) << ", 1 kHz " << seconds (a.t30MidCompensated) << ", 8 kHz " << seconds (a.t30HighCompensated);
    if (a.noiseFloorDb > -299.0)
        line1 << "   noise floor " << juce::String (a.noiseFloorDb, 0) << " dB from " << seconds (a.noiseFloorS);
    line2 << "Mixing time " << (a.mixingReached ? seconds (a.mixingTimeS) : juce::String ("> 400 ms (echo density < 0.9: sparse IR)"));
    if (info.channels >= 2)
        line2 << "   L/R correlation " << juce::String (a.correlation, 2);
    line2 << "   gain bound " << juce::String (20.0 * std::log10 (std::max (info.kernelGainBound, 1.0e-9)), 1) << " dB";
    if (info.mode == reverb::ConvolutionMode::Hybrid)
        line2 << "   tail match " << juce::String (info.tail.matchErrorDb[0], 1) << " / " << juce::String (info.tail.matchErrorDb[1], 1)
              << " / " << juce::String (info.tail.matchErrorDb[2], 1) << " dB";
    g.setFont (font (9.5f));
    g.setColour (colours::textSecondary);
    auto text = analysisArea;
    const auto first = text.removeFromTop (13.0f), second = text.removeFromTop (13.0f);
    g.drawText (line1, first.toNearestInt(), juce::Justification::left);
    g.drawText (line2, second.toNearestInt(), juce::Justification::left);
}

} // namespace zygote::ui
