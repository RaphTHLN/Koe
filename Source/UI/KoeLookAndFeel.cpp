#include "KoeLookAndFeel.h"
#include "KoeAssets.h"

namespace koe::ui
{
//==============================================================================
Fonts::Fonts()
    : regularFace (juce::Typeface::createSystemTypefaceFor (KoeAssets::InterRegular_ttf, (size_t) KoeAssets::InterRegular_ttfSize)),
      semiBoldFace (juce::Typeface::createSystemTypefaceFor (KoeAssets::InterSemiBold_ttf, (size_t) KoeAssets::InterSemiBold_ttfSize)),
      displayFace (juce::Typeface::createSystemTypefaceFor (KoeAssets::SpaceGroteskSemiBoldKoe_ttf, (size_t) KoeAssets::SpaceGroteskSemiBoldKoe_ttfSize)),
      kanjiFace (juce::Typeface::createSystemTypefaceFor (KoeAssets::NotoSansJPBoldKoe_ttf, (size_t) KoeAssets::NotoSansJPBoldKoe_ttfSize))
{
}

static juce::Font fontFrom (const juce::Typeface::Ptr& face, float size)
{
    if (face == nullptr)
        return juce::Font (juce::FontOptions().withPointHeight (size));

    return juce::Font (juce::FontOptions (face).withPointHeight (size));
}

juce::Font Fonts::regular (float size) const { return fontFrom (regularFace, size); }
juce::Font Fonts::semiBold (float size) const { return fontFrom (semiBoldFace, size); }
juce::Font Fonts::display (float size) const { return fontFrom (displayFace, size); }
juce::Font Fonts::kanji (float size) const { return fontFrom (kanjiFace, size); }

//==============================================================================
float textWidth (const juce::Font& font, const juce::String& text)
{
    return juce::GlyphArrangement::getStringWidth (font, text);
}

void drawText (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area,
               const juce::Font& font, juce::Colour colour, juce::Justification justification)
{
    g.setFont (font);
    g.setColour (colour);
    g.drawText (text, area, justification, false);
}

//==============================================================================
namespace fmt
{
juce::String number (double value, int decimals, bool showPlus)
{
    const double scale = std::pow (10.0, decimals);
    const double rounded = std::round (value * scale) / scale;
    auto digits = juce::String (std::abs (rounded), decimals).replaceCharacter ('.', ',');

    if (rounded < 0.0)
        return u8 ("\xe2\x88\x92") + digits; // U+2212 minus sign
    if (showPlus)
        return "+" + digits;
    return digits;
}

juce::String compact (double value, bool showPlus)
{
    const bool round = std::abs (value - std::round (value)) < 0.05;
    return number (value, round ? 0 : 1, showPlus);
}

juce::String db (double value, int decimals, bool showPlus) { return number (value, decimals, showPlus) + " dB"; }
juce::String dbCompact (double value) { return compact (value) + " dB"; }

juce::String hz (double value)
{
    if (value >= 999.5)
        return number (value / 1000.0, 1) + " kHz";
    return number (value, 0) + " Hz";
}

juce::String ms (double value) { return (value < 10.0 ? compact (value) : number (value, 0)) + " ms"; }
juce::String percent (double value) { return number (value, 0) + " %"; }
juce::String ratio (double value) { return number (value, 1) + ":1"; }
juce::String q (double value) { return "Q " + number (value, 1); }
} // namespace fmt

//==============================================================================
namespace neo
{
juce::Path rounded (juce::Rectangle<float> area, float radius)
{
    juce::Path p;
    p.addRoundedRectangle (area, radius);
    return p;
}

static int blurFor (float depth) { return std::max (2, juce::roundToInt (depth * 2.2f)); }

void raisedShadows (juce::Graphics& g, const juce::Path& shape, float depth)
{
    const int blur = blurFor (depth);
    const int d = std::max (1, juce::roundToInt (depth));
    juce::DropShadow (colours::shadowDark, blur, { d, d }).drawForPath (g, shape);
    juce::DropShadow (colours::shadowLight, blur, { -d, -d }).drawForPath (g, shape);
}

void raisedFill (juce::Graphics& g, const juce::Path& shape, juce::Colour base)
{
    const auto b = shape.getBounds();
    g.setGradientFill (juce::ColourGradient (base.interpolatedWith (juce::Colours::white, 0.035f), b.getTopLeft(),
                                             base.interpolatedWith (juce::Colours::black, 0.10f), b.getBottomRight(), false));
    g.fillPath (shape);

    // Rim: lit on the top-left edge, fading out towards the bottom-right.
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.07f), b.getTopLeft(),
                                             juce::Colours::white.withAlpha (0.0f), b.getCentre(), false));
    g.strokePath (shape, juce::PathStrokeType (1.0f));
}

void inset (juce::Graphics& g, const juce::Path& shape, float depth, juce::Colour fill)
{
    g.setColour (fill);
    g.fillPath (shape);

    juce::Graphics::ScopedSaveState save (g);
    g.reduceClipRegion (shape);

    // The shape as a hole in a larger frame: the frame's shadow falls inside the hole.
    juce::Path frame;
    frame.addRectangle (shape.getBounds().expanded (depth * 4.0f + 4.0f));
    frame.addPath (shape);
    frame.setUsingNonZeroWinding (false);

    const int blur = blurFor (depth);
    const int d = std::max (1, juce::roundToInt (depth));
    juce::DropShadow (colours::shadowDark, blur, { d, d }).drawForPath (g, frame);
    juce::DropShadow (colours::shadowLight.withMultipliedAlpha (1.4f), blur, { -d, -d }).drawForPath (g, frame);
}

void insetFast (juce::Graphics& g, juce::Rectangle<float> area, float radius, juce::Colour fill)
{
    const auto shape = rounded (area, radius);
    g.setColour (fill);
    g.fillPath (shape);

    juce::Graphics::ScopedSaveState save (g);
    g.reduceClipRegion (shape);
    g.setColour (colours::shadowDark.withMultipliedAlpha (0.8f));
    g.strokePath (rounded (area.translated (1.0f, 1.5f).expanded (1.0f), radius + 1.0f), juce::PathStrokeType (2.0f));
    g.setColour (colours::shadowLight.withMultipliedAlpha (1.5f));
    g.strokePath (rounded (area.translated (-1.0f, -1.0f).expanded (0.5f), radius), juce::PathStrokeType (1.0f));
}
} // namespace neo

//==============================================================================
KoeLookAndFeel::KoeLookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, colours::surface);
    setColour (juce::TooltipWindow::backgroundColourId, colours::card);
    setColour (juce::TooltipWindow::textColourId, colours::text);
    setColour (juce::TooltipWindow::outlineColourId, colours::cardBorder);
}

juce::Typeface::Ptr KoeLookAndFeel::getTypefaceForFont (const juce::Font& font)
{
    auto face = font.isBold() ? fonts->semiBoldTypeface() : fonts->regularTypeface();
    return face != nullptr ? face : LookAndFeel_V4::getTypefaceForFont (font);
}
} // namespace koe::ui
