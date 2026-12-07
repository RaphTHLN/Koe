#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace koe::ui
{
//==============================================================================
namespace colours
{
inline const juce::Colour background { 0xff121316 };
inline const juce::Colour card { 0xff1b1d22 };
inline const juce::Colour cardBorder { 0xff2a2d34 };
inline const juce::Colour well { 0xff121316 };    // insets: graphs, meters, segmented controls
inline const juce::Colour raised { 0xff2a2d34 };  // selected neutral segment
inline const juce::Colour track { 0xff2e323a };
inline const juce::Colour grid { 0xff23262d };
inline const juce::Colour knobBody { 0xff262930 };
inline const juce::Colour knobEdge { 0xff353943 };
inline const juce::Colour knobEdgeHover { 0xff4a4f59 };
inline const juce::Colour inactive { 0xff4a4f59 };
inline const juce::Colour text { 0xffecedef };
inline const juce::Colour textDim { 0xff9aa0aa };
inline const juce::Colour textFaint { 0xff868c97 };
inline const juce::Colour accent { 0xfff0a04b };
inline const juce::Colour meter { 0xff6fd3a8 };

// Neumorphism: the page and the cards share one surface; depth comes from a
// dark shadow (bottom-right) and a light one (top-left).
inline const juce::Colour surface = card;
inline const juce::Colour shadowDark { 0x9a000000 };
inline const juce::Colour shadowLight { 0x17ffffff };
} // namespace colours

//==============================================================================
/** Soft-UI drawing helpers. Light comes from the top-left. */
namespace neo
{
juce::Path rounded (juce::Rectangle<float> area, float radius);

/** Outer shadows of a raised shape (draw before its fill; needs room around the shape). */
void raisedShadows (juce::Graphics& g, const juce::Path& shape, float depth);
/** Fill of a raised shape: base colour with a soft top-left to bottom-right gradient and a rim. */
void raisedFill (juce::Graphics& g, const juce::Path& shape, juce::Colour base);
inline void raised (juce::Graphics& g, const juce::Path& shape, float depth, juce::Colour base = colours::surface)
{
    raisedShadows (g, shape, depth);
    raisedFill (g, shape, base);
}

/** Recessed shape: fill, then blurred inner shadows. */
void inset (juce::Graphics& g, const juce::Path& shape, float depth, juce::Colour fill = colours::well);
/** Cheap recessed rounded rectangle (no blur), for parts redrawn at meter rate. */
void insetFast (juce::Graphics& g, juce::Rectangle<float> area, float radius, juce::Colour fill = colours::well);
} // namespace neo

//==============================================================================
/** The embedded fonts (Inter, Space Grotesk, Noto Sans JP; SIL OFL 1.1).
    Hold it through juce::SharedResourcePointer<Fonts>. Sizes are CSS-like pixel sizes. */
class Fonts
{
public:
    Fonts();

    juce::Font regular (float size) const;
    juce::Font semiBold (float size) const;
    juce::Font display (float size) const; // Space Grotesk, only "Koe"
    juce::Font kanji (float size) const;   // Noto Sans JP, only 声

    juce::Typeface::Ptr regularTypeface() const { return regularFace; }
    juce::Typeface::Ptr semiBoldTypeface() const { return semiBoldFace; }

private:
    juce::Typeface::Ptr regularFace, semiBoldFace, displayFace, kanjiFace;
};

//==============================================================================
/** Turns UTF-8 source text into a juce::String (plain const char* must be ASCII). */
inline juce::String u8 (const char* text) { return juce::String::fromUTF8 (text); }

float textWidth (const juce::Font& font, const juce::String& text);

void drawText (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area,
               const juce::Font& font, juce::Colour colour,
               juce::Justification justification = juce::Justification::centredLeft);

//==============================================================================
/** French number formatting for the UI: decimal comma, real minus sign. */
namespace fmt
{
juce::String number (double value, int decimals, bool showPlus = false);
juce::String compact (double value, bool showPlus = false); // 0 decimals when round, else 1
juce::String db (double value, int decimals, bool showPlus = false);
juce::String dbCompact (double value);
juce::String hz (double value);
juce::String ms (double value);
juce::String percent (double value);
juce::String ratio (double value);
juce::String q (double value);
} // namespace fmt

//==============================================================================
class KoeLookAndFeel : public juce::LookAndFeel_V4
{
public:
    KoeLookAndFeel();
    juce::Typeface::Ptr getTypefaceForFont (const juce::Font& font) override;

private:
    juce::SharedResourcePointer<Fonts> fonts;
};
} // namespace koe::ui
