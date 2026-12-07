#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "KoeLookAndFeel.h"

namespace koe::ui
{
using APVTS = juce::AudioProcessorValueTreeState;
using Formatter = std::function<juce::String (double)>;

//==============================================================================
/** Rotary knob: arc, value and label, all inside its bounds (the whole area is draggable).
    Double-click resets to the parameter's default. */
class Knob : public juce::Slider
{
public:
    enum class Size { small, medium, large };

    Knob (APVTS& state, const char* paramId, const juce::String& label, Size size,
          Formatter format, bool bipolar = false);

    /** Optional third line under the label (e.g. "350 Hz · Q 1,2"). */
    void setCaption (const juce::String& newCaption);
    /** Inactive = its module is switched off: drawn dimmed. */
    void setActive (bool shouldBeActive);

    /** Minimum size for this knob; layouts may make it wider. */
    static juce::Rectangle<int> preferredSize (Size size, bool withCaption);

    juce::String getTextFromValue (double value) override { return format (value); }
    void paint (juce::Graphics& g) override;

private:
    struct Spec { float dial, stroke, pointer, valueSize, labelSize; };
    static Spec specFor (Size size);

    juce::String label, caption;
    Size size;
    Formatter format;
    bool bipolar;
    bool active = true;
    juce::SharedResourcePointer<Fonts> fonts;
    std::unique_ptr<APVTS::SliderAttachment> attachment;
};

//==============================================================================
/** On/off pill switch. */
class PowerToggle : public juce::ToggleButton
{
public:
    PowerToggle (APVTS& state, const char* paramId, const juce::String& accessibleName);
    void paintButton (juce::Graphics& g, bool highlighted, bool down) override;

    static constexpr int width = 44, height = 24;

private:
    std::unique_ptr<APVTS::ButtonAttachment> attachment;
};

//==============================================================================
/** Segmented control bound to a choice parameter. */
class SegmentedControl : public juce::Component
{
public:
    enum class Style { accent, neutral };

    SegmentedControl (APVTS& state, const char* paramId, const juce::StringArray& labels,
                      bool vertical, Style style);
    ~SegmentedControl() override;

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    class Segment;
    void select (int index);

    bool vertical;
    Style style;
    juce::OwnedArray<Segment> segments;
    std::unique_ptr<juce::ParameterAttachment> attachment;
};

//==============================================================================
/** Small value box (label above value), drag up/down to change. */
class ValueBox : public juce::Slider
{
public:
    ValueBox (APVTS& state, const char* paramId, const juce::String& label, Formatter format);

    juce::String getTextFromValue (double value) override { return format (value); }
    void setActive (bool shouldBeActive);
    void paint (juce::Graphics& g) override;

private:
    juce::String label;
    Formatter format;
    bool active = true;
    juce::SharedResourcePointer<Fonts> fonts;
    std::unique_ptr<APVTS::SliderAttachment> attachment;
};

//==============================================================================
/** Vertical meter. Level mode fills from the bottom over -60..0 dB with a peak
    tick; reduction mode fills from the top over 0..-range dB. Optional scale on
    the left, caption and value text below the bar. */
class VerticalMeter : public juce::Component
{
public:
    enum class Mode { level, reduction };

    VerticalMeter (Mode mode, float barWidth, float barHeight, juce::Colour fill);

    void setScale (bool show) { showScale = show; }
    void setCaption (const juce::String& text) { caption = text; }
    void setReductionRange (float rangeDb) { reductionRange = rangeDb; }
    void setCeiling (std::optional<float> db) { ceilingDb = db; }

    /** Returns true if something visible changed (and repaints). */
    bool setValues (float valueDb, float peakDb = -100.0f);

    juce::Rectangle<int> preferredSize() const;
    void paint (juce::Graphics& g) override;

private:
    float proportion (float db) const;

    Mode mode;
    float barWidth, barHeight;
    juce::Colour fill;
    bool showScale = false;
    juce::String caption;
    float reductionRange = 18.0f;
    std::optional<float> ceilingDb;
    float value = -100.0f, peak = -100.0f;
    juce::String shownText;
    juce::SharedResourcePointer<Fonts> fonts;
};

//==============================================================================
/** Label + value on one line, horizontal bar below. */
class HorizontalBar : public juce::Component
{
public:
    HorizontalBar (const juce::String& label, juce::Colour fill);

    /** proportion 0..1; returns true if something visible changed (and repaints). */
    bool setValue (float proportion, const juce::String& text);
    void paint (juce::Graphics& g) override;

    static constexpr int height = 30;

private:
    juce::String label, text;
    juce::Colour fill;
    float amount = 0.0f;
    juce::SharedResourcePointer<Fonts> fonts;
};

//==============================================================================
/** Rounded status pill: optional coloured dot + text. */
class StatusChip : public juce::Component
{
public:
    void setContent (const juce::String& text, std::optional<juce::Colour> dot, juce::Colour textColour);
    int getIdealWidth() const;
    void paint (juce::Graphics& g) override;

private:
    juce::String text;
    std::optional<juce::Colour> dot;
    juce::Colour textColour = colours::text;
    juce::SharedResourcePointer<Fonts> fonts;
};

//==============================================================================
/** "● Ouvert" / "● Fermé" next to the gate's title. */
class GateIndicator : public juce::Component
{
public:
    enum class State { open, closed, off };
    void setState (State newState);
    void paint (juce::Graphics& g) override;

private:
    State state = State::off;
    juce::SharedResourcePointer<Fonts> fonts;
};
} // namespace koe::ui

namespace koe::ui
{
//==============================================================================
/** Raised pill button with a text label (header). */
class PillButton : public juce::Button
{
public:
    explicit PillButton (const juce::String& buttonText);
    int getIdealWidth() const;
    void paintButton (juce::Graphics& g, bool highlighted, bool down) override;

private:
    juce::SharedResourcePointer<Fonts> fonts;
};

//==============================================================================
/** Credits overlay: covers its parent, dims it, and shows a small card with the
    project's link. A click outside the card or on "Fermer" hides it. */
class CreditsPanel : public juce::Component
{
public:
    CreditsPanel();

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent& e) override;

    static constexpr const char* repositoryUrl = "https://github.com/kotoba-audio/Koe";

private:
    juce::Rectangle<float> cardBounds() const;

    PillButton repoButton { "github.com/kotoba-audio/Koe" };
    PillButton closeButton { "Fermer" };
    juce::SharedResourcePointer<Fonts> fonts;
};
} // namespace koe::ui
