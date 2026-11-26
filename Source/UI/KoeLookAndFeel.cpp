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
KoeLookAndFeel::KoeLookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, colours::background);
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
