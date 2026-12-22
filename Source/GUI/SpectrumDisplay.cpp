#include "GUI/SpectrumDisplay.h"

#include <cmath>

namespace zygote::ui
{
namespace
{
    constexpr float kMinDb = -96.0f, kMaxDb = 6.0f, kLowHz = 20.0f, kHighHz = 20000.0f;
    float pointHz (int i, int points) { return kLowHz * std::pow (kHighHz / kLowHz, (float) i / (float) (points - 1)); }
} // namespace

SpectrumDisplay::SpectrumDisplay()
{
    fft.prepare (kOrder);
    window.resize ((std::size_t) kSize);
    double sum = 0.0;
    for (int i = 0; i < kSize; ++i)
    {
        window[(std::size_t) i] = (float) (0.5 - 0.5 * std::cos (2.0 * juce::MathConstants<double>::pi * i / kSize));
        sum += window[(std::size_t) i];
    }
    // A full-scale sine then reads 0 dB in its bin.
    for (auto& w : window)
        w = (float) (w * 2.0 / sum);
    frame.resize ((std::size_t) kSize);
    bins.resize ((std::size_t) (kSize / 2 + 1));
    for (auto& l : level)
        l.fill (kMinDb);
    peak.fill (kMinDb);
    setOpaque (false);
}

void SpectrumDisplay::update (const reverb::SpectrumTap& tap, double sampleRate, float dt)
{
    fs = sampleRate > 0.0 ? sampleRate : 48000.0;
    const float keep = std::exp (-dt / 0.12f);
    for (int s = 0; s < reverb::SpectrumTap::kSignals; ++s)
    {
        tap.latest (s, frame.data(), kSize);
        for (int i = 0; i < kSize; ++i)
            frame[(std::size_t) i] *= window[(std::size_t) i];
        fft.forward (frame.data(), bins.data());
        auto& out = level[(std::size_t) s];
        for (int p = 0; p < kPoints; ++p)
        {
            // 1/6 octave around the point: mean power of the bins inside it (at least the nearest one).
            const float f = pointHz (p, kPoints), lo = f * 0.9439f, hi = f * 1.0595f;
            const int b0 = juce::jlimit (1, kSize / 2, (int) std::floor (lo * kSize / fs)), b1 = juce::jlimit (b0, kSize / 2, (int) std::ceil (hi * kSize / fs));
            double power = 0.0;
            for (int b = b0; b <= b1; ++b)
                power += std::norm (bins[(std::size_t) b]);
            power /= (b1 - b0 + 1);
            const float db = (float) juce::jlimit ((double) kMinDb, (double) kMaxDb, 10.0 * std::log10 (power + 1.0e-20));
            out[(std::size_t) p] = primed ? keep * out[(std::size_t) p] + (1.0f - keep) * db : db;
            if (s == reverb::SpectrumTap::Output)
                peak[(std::size_t) p] = std::max (db, peak[(std::size_t) p] - 12.0f * dt);
        }
    }
    primed = true;
    repaint();
}

void SpectrumDisplay::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat().reduced (4.0f, 2.0f);
    area.removeFromLeft (28.0f);
    area.removeFromBottom (14.0f);
    g.setColour (colours::panel);
    g.fillRect (area);
    auto xOf = [&] (float hz) { return area.getX() + area.getWidth() * std::log (hz / kLowHz) / std::log (kHighHz / kLowHz); };
    auto yOf = [&] (float db) { return area.getY() + area.getHeight() * (kMaxDb - db) / (kMaxDb - kMinDb); };
    g.setFont (font (9.5f));
    for (float hz : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
    {
        g.setColour (colours::panelEdge);
        g.drawVerticalLine (juce::roundToInt (xOf (hz)), area.getY(), area.getBottom());
        g.setColour (colours::textMuted);
        g.drawText (hz >= 1000.0f ? juce::String ((int) (hz / 1000.0f)) + "k" : juce::String ((int) hz), juce::Rectangle<float> (xOf (hz) - 20.0f, area.getBottom(), 40.0f, 14.0f),
                    juce::Justification::centred);
    }
    for (float db = 0.0f; db >= kMinDb; db -= 12.0f)
    {
        g.setColour (colours::panelEdge);
        g.drawHorizontalLine (juce::roundToInt (yOf (db)), area.getX(), area.getRight());
        g.setColour (colours::textMuted);
        g.drawText (juce::String ((int) db), juce::Rectangle<float> (area.getX() - 28.0f, yOf (db) - 7.0f, 26.0f, 14.0f), juce::Justification::centredRight);
    }
    auto curve = [&] (const std::array<float, kPoints>& v, bool fill) {
        juce::Path path;
        for (int p = 0; p < kPoints; ++p)
        {
            const float x = xOf (pointHz (p, kPoints)), y = yOf (v[(std::size_t) p]);
            if (p == 0)
                path.startNewSubPath (x, y);
            else
                path.lineTo (x, y);
        }
        if (fill)
        {
            juce::Path area2 = path;
            area2.lineTo (area.getRight(), area.getBottom());
            area2.lineTo (area.getX(), area.getBottom());
            area2.closeSubPath();
            return std::make_pair (path, area2);
        }
        return std::make_pair (path, juce::Path());
    };
    const auto input = curve (level[(std::size_t) reverb::SpectrumTap::Input], false);
    const auto wet = curve (level[(std::size_t) reverb::SpectrumTap::Wet], true);
    const auto output = curve (level[(std::size_t) reverb::SpectrumTap::Output], false);
    const auto held = curve (peak, false);
    g.setColour (colours::accent.withAlpha (0.18f));
    g.fillPath (wet.second);
    g.setColour (colours::textMuted);
    g.strokePath (input.first, juce::PathStrokeType (1.2f));
    g.setColour (colours::accent);
    g.strokePath (wet.first, juce::PathStrokeType (1.6f));
    g.setColour (colours::textPrimary.withAlpha (0.9f));
    g.strokePath (output.first, juce::PathStrokeType (1.4f));
    g.setColour (colours::textPrimary.withAlpha (0.35f));
    g.strokePath (held.first, juce::PathStrokeType (1.0f));
    g.setFont (font (10.0f, true));
    auto legend = area.reduced (8.0f).removeFromTop (14.0f);
    g.setColour (colours::textMuted);
    g.drawText ("INPUT", legend.removeFromLeft (52.0f), juce::Justification::centredLeft);
    g.setColour (colours::accent);
    g.drawText ("WET", legend.removeFromLeft (40.0f), juce::Justification::centredLeft);
    g.setColour (colours::textPrimary);
    g.drawText ("OUTPUT (peak hold)", legend.removeFromLeft (140.0f), juce::Justification::centredLeft);
}

} // namespace zygote::ui
