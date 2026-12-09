// WISE FX — colours, fonts and drawing helpers (matches the FINAL 0412 web design)
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "BinaryData.h"

namespace look
{
using juce::Colour;
inline const Colour bg     { 0xff060709 };
inline const Colour p1     { 0xff101317 };
inline const Colour p2     { 0xff0a0c0f };
inline const Colour ln     = Colour (0x12ffffff);   // rgba(255,255,255,.07)
inline const Colour ln2    = Colour (0x21ffffff);   // .13
inline const Colour ink    { 0xffe9eef2 };
inline const Colour dim    { 0xff8f99a3 };
inline const Colour fa     { 0xff59626c };
inline const Colour ac     { 0xff6ff3ff };
inline const Colour ink05  { 0xff05080a };

struct Fonts
{
    juce::Typeface::Ptr mono, med, bold;
    Fonts()
    {
        mono = juce::Typeface::createSystemTypefaceFor (BinaryData::MajorMonoDisplayRegular_ttf, BinaryData::MajorMonoDisplayRegular_ttfSize);
        med  = juce::Typeface::createSystemTypefaceFor (BinaryData::OxaniumMedium_ttf, BinaryData::OxaniumMedium_ttfSize);
        bold = juce::Typeface::createSystemTypefaceFor (BinaryData::OxaniumBold_ttf, BinaryData::OxaniumBold_ttfSize);
    }
    static Fonts& get() { static Fonts f; return f; }
};
#if JUCE_MAJOR_VERSION >= 8
inline juce::Font makeFont (juce::Typeface::Ptr t, float h) { return juce::Font (juce::FontOptions (t).withPointHeight (h)); }
inline float strW (const juce::Font& f, const juce::String& s) { return juce::GlyphArrangement::getStringWidth (f, s); }
#else   // JUCE 7 (used for the MinGW Windows build)
inline juce::Font makeFont (juce::Typeface::Ptr t, float h) { return juce::Font (t).withPointHeight (h); }
inline float strW (const juce::Font& f, const juce::String& s) { return f.getStringWidthFloat (s); }
#endif
inline juce::Font mono (float h) { return makeFont (Fonts::get().mono, h); }
inline juce::Font text (float h) { return makeFont (Fonts::get().med, h); }
inline juce::Font bold (float h) { return makeFont (Fonts::get().bold, h); }
// CSS px = em size of the font (set as point height, so JUCE 7 and 8 render the same size as the browser)
inline float px (float cssPx) { return cssPx; }

inline juce::String lower (const juce::String& s) { return s.toLowerCase(); }

// rounded panel with the little corner brackets of the web design
inline void panel (juce::Graphics& g, juce::Rectangle<float> r, float radius = 16.f)
{
    juce::ColourGradient gr (p1, r.getX(), r.getY(), p2, r.getX(), r.getBottom(), false);
    g.setGradientFill (gr);
    g.fillRoundedRectangle (r, radius);
    g.setColour (ln);
    g.drawRoundedRectangle (r.reduced (.5f), radius, 1.f);
    // corner brackets
    g.setColour (ac.withAlpha (.55f));
    const float L = 8.f, o = 6.f;
    auto br = [&] (float x, float y, float dx, float dy) {
        g.fillRect (juce::Rectangle<float> (dx > 0 ? x : x - L, y, L, 1.2f));
        g.fillRect (juce::Rectangle<float> (x, dy > 0 ? y : y - L, 1.2f, L));
    };
    br (r.getX() + o, r.getY() + o, 1, 1);
    br (r.getRight() - o - 1.2f, r.getY() + o, -1, 1);
    br (r.getX() + o, r.getBottom() - o - 1.2f, 1, -1);
    br (r.getRight() - o - 1.2f, r.getBottom() - o - 1.2f, -1, -1);
}

// glowing stroke helper (approximation of canvas shadowBlur)
inline void glowPath (juce::Graphics& g, const juce::Path& p, Colour c, float w, float glow = 8.f)
{
    // two passes (soft halo + core), beveled joints: cheap enough to run every frame in software rendering
    g.setColour (c.withAlpha (.16f));
    g.strokePath (p, juce::PathStrokeType (w + glow * .7f, juce::PathStrokeType::beveled, juce::PathStrokeType::rounded));
    g.setColour (c);
    g.strokePath (p, juce::PathStrokeType (w, juce::PathStrokeType::beveled, juce::PathStrokeType::rounded));
}

// a segmented control: returns rects for each item
inline std::vector<juce::Rectangle<float>> segRects (juce::Rectangle<float> r, const juce::StringArray& items, float fontH, float padX = 12.f)
{
    std::vector<juce::Rectangle<float>> out; float total = 0; std::vector<float> ws;
    for (auto& s : items) { float w = strW (bold (fontH), s) + padX * 2; ws.push_back (w); total += w; }
    float x = r.getX() + 3, scale = juce::jmin (1.f, (r.getWidth() - 6) / juce::jmax (1.f, total));
    for (auto w : ws) { out.push_back ({ x, r.getY() + 3, w * scale, r.getHeight() - 6 }); x += w * scale; }
    return out;
}
inline void seg (juce::Graphics& g, juce::Rectangle<float> r, const juce::StringArray& items, int on, float fontH = 13.f)
{
    g.setColour (juce::Colour (0x66000000)); g.fillRoundedRectangle (r, 9.f);
    g.setColour (ln2); g.drawRoundedRectangle (r.reduced (.5f), 9.f, 1.f);
    auto rs = segRects (r, items, px (fontH));
    for (int i = 0; i < items.size(); ++i)
    {
        if (i == on) { g.setColour (ac.withAlpha (.16f)); g.fillRoundedRectangle (rs[(size_t) i], 7.f); }
        g.setColour (i == on ? ac : juce::Colour (0xffc8d0d6));
        g.setFont (bold (px (fontH)));
        g.drawText (items[i], rs[(size_t) i], juce::Justification::centred);
    }
}
inline void pill (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& t, bool on, float fontH = 13.f, bool glowOn = true)
{
    if (on && glowOn) { g.setColour (ac.withAlpha (.18f)); g.fillRoundedRectangle (r.expanded (2), 11.f); }
    g.setColour (on ? ac.withAlpha (.1f) : juce::Colour (0x40000000)); g.fillRoundedRectangle (r, 9.f);
    g.setColour (on ? ac : ln2); g.drawRoundedRectangle (r.reduced (.5f), 9.f, on ? 1.4f : 1.f);
    g.setColour (on ? ac : juce::Colour (0xffc8d0d6)); g.setFont (bold (px (fontH)));
    g.drawText (t, r, juce::Justification::centred);
}
} // namespace look
