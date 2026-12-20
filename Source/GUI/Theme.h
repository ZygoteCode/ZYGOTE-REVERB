#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace zygote::ui
{
/** Visual identity shared with the ZYGOTE family (ZYGOTE COMP): dark graphite, restrained metal,
    one accent colour per effect node so that curves, routes and panels can be told apart.
    Text colours keep at least ~7:1 contrast against the panels (WCAG AAA for body text). */
namespace colours
{
    inline const juce::Colour background   { 0xff15171b };
    inline const juce::Colour panel        { 0xff1d2026 };
    inline const juce::Colour panelRaised  { 0xff252930 };
    inline const juce::Colour panelEdge    { 0xff32373f };
    inline const juce::Colour metalLight   { 0xffc9ced6 };
    inline const juce::Colour metalDark    { 0xff4a5059 };
    inline const juce::Colour textPrimary  { 0xffe8eaee };
    inline const juce::Colour textSecondary{ 0xffa3aab5 };
    inline const juce::Colour textMuted    { 0xff6f7782 };
    inline const juce::Colour accent       { 0xff62c6e4 }; // main accent (late tail)
    // Effect nodes (ZUEIM)
    inline const juce::Colour early        { 0xfff0aa3c };
    inline const juce::Colour late         { 0xff62c6e4 };
    inline const juce::Colour delay        { 0xff5fd394 };
    inline const juce::Colour pingPong     { 0xff8fb8ff };
    inline const juce::Colour chorus       { 0xffad86f5 };
    inline const juce::Colour flanger      { 0xfff27fb2 };
    inline const juce::Colour diffusion    { 0xfff2d65e };
    inline const juce::Colour convolution  { 0xffa8dc6a }; // lime: the free hue between diffusion and delay
    inline const juce::Colour input        { 0xffc9ced6 };
    inline const juce::Colour output       { 0xffe8eaee };
    // Analysis curves
    inline const juce::Colour decayCurve   { 0xff62c6e4 };
    inline const juce::Colour eqCurve      { 0xfff0aa3c };
    inline const juce::Colour warning      { 0xffe8615a };
    inline const juce::Colour ok           { 0xff5fd394 };
    inline const juce::Colour meterLow     { 0xff4fbf8a };
    inline const juce::Colour meterMid     { 0xffe2c24f };
    inline const juce::Colour meterHigh    { 0xffe8615a };
} // namespace colours

/** Accent colour of effect node n (order of zygote::reverb::Node). */
inline juce::Colour nodeColour (int n)
{
    static const juce::Colour c[] = { colours::early,  colours::late,    colours::delay,     colours::pingPong,
                                      colours::chorus, colours::flanger, colours::diffusion, colours::convolution };
    constexpr int count = (int) (sizeof (c) / sizeof (c[0]));
    return (n >= 0 && n < count) ? c[n] : (n == count ? colours::input : colours::output);
}

inline juce::Font font (float height, bool bold = false)
{
    return juce::Font (juce::FontOptions ("Segoe UI", height, bold ? juce::Font::bold : juce::Font::plain));
}

inline juce::Font displayFont (float height)
{
    return juce::Font (juce::FontOptions ("Segoe UI Semibold", height, juce::Font::plain)).withExtraKerningFactor (0.06f);
}

/** Draws a recessed panel with a soft top highlight. */
inline void drawPanel (juce::Graphics& g, juce::Rectangle<float> r, float corner = 8.0f)
{
    g.setColour (colours::panel);
    g.fillRoundedRectangle (r, corner);
    juce::ColourGradient sheen (juce::Colours::white.withAlpha (0.035f), r.getX(), r.getY(),
                                juce::Colours::transparentWhite, r.getX(), r.getY() + r.getHeight() * 0.35f, false);
    g.setGradientFill (sheen);
    g.fillRoundedRectangle (r, corner);
    g.setColour (colours::panelEdge);
    g.drawRoundedRectangle (r.reduced (0.5f), corner, 1.0f);
}

inline float gainToDb (float g) { return g > 1.0e-6f ? 20.0f * std::log10 (g) : -120.0f; }

} // namespace zygote::ui
