#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <kotoba_ui/kotoba_ui.h>
#include "Format.h"

/** Koe's controls, built on the Kotoba Audio design system (kotoba_ui).
    Every colour comes from kotoba::paletteFor(), every font from kotoba::fontFor(). */
namespace koe::ui
{
using APVTS = juce::AudioProcessorValueTreeState;
using Formatter = std::function<juce::String (double)>;

//==============================================================================
/** kotoba::Knob attached to a parameter, with Koe's value formatting and an
    optional third line (e.g. "400 Hz · Q 1.0"). Double-click resets to the default. */
class ParamKnob : public kotoba::Knob
{
public:
    ParamKnob (APVTS& state, const char* paramId, const juce::String& name, Size size,
               Formatter format, bool bipolar = false);

    void setCaption (const juce::String& newCaption);
    /** Knob + name + value (+ caption line). */
    int getTotalHeight() const;

    void paint (juce::Graphics& g) override;

    static constexpr int captionHeight = 16;

private:
    juce::String caption;
    std::unique_ptr<APVTS::SliderAttachment> attachment;
};

//==============================================================================
/** Square on/off switch of a module (green when on), drawn by kotoba::LookAndFeel. */
class PowerSwitch : public juce::ToggleButton
{
public:
    PowerSwitch (APVTS& state, const char* paramId, const juce::String& accessibleName,
                 const juce::String& label = {});

    /** Width of the switch alone, or of switch + label. */
    int getIdealWidth() const;
    static constexpr int height = 22;

private:
    std::unique_ptr<APVTS::ButtonAttachment> attachment;
};

//==============================================================================
/** kotoba::Segmented bound to a choice parameter. */
class ChoiceSelector : public kotoba::Segmented
{
public:
    ChoiceSelector (APVTS& state, const char* paramId, const juce::StringArray& labels);

private:
    std::unique_ptr<juce::ParameterAttachment> attachment;
};

//==============================================================================
/** Framed value field (label above, value in mono), drag up/down to change. */
class ValueBox : public juce::Slider
{
public:
    ValueBox (APVTS& state, const char* paramId, const juce::String& label, Formatter format);

    juce::String getTextFromValue (double value) override { return format (value); }
    void paint (juce::Graphics& g) override;

    static constexpr int height = 48;

private:
    juce::String label;
    Formatter format;
    std::unique_ptr<APVTS::SliderAttachment> attachment;
};

//==============================================================================
/** kotoba::Meter (level, green / red segments) with an optional ceiling mark. */
class LevelMeter : public kotoba::Meter
{
public:
    LevelMeter();
    void setCeiling (std::optional<float> db);
    void paint (juce::Graphics& g) override;

    static constexpr float minDb = -60.0f, maxDb = 0.0f;

private:
    std::optional<float> ceilingDb;
};

/** Gain reduction meter: ink segments growing down from the top, 0 .. -range dB. */
class ReductionMeter : public juce::Component
{
public:
    explicit ReductionMeter (float rangeDb, int numSegments = 24);
    void setReductionDb (float db);
    void paint (juce::Graphics& g) override;

private:
    float range, reduction = 0.0f;
    int segments;
};

/** dB legend next to a vertical meter (mono, muted). */
class MeterScale : public juce::Component
{
public:
    MeterScale (std::vector<float> marksDb, float minDb, float maxDb);
    void paint (juce::Graphics& g) override;

private:
    std::vector<float> marks;
    float minDb, maxDb;
};

/** Caption (uppercase) above a mono value, centred: under meters. */
class Readout : public juce::Component
{
public:
    explicit Readout (const juce::String& caption = {});
    void setValue (const juce::String& text);
    void paint (juce::Graphics& g) override;

    static constexpr int height = 34;
    static constexpr int valueOnlyHeight = 16;

private:
    juce::String caption, value;
};

//==============================================================================
/** Label and value on one line, segmented horizontal bar below. */
class BarMeter : public juce::Component
{
public:
    enum class Tone { success, value };

    BarMeter (const juce::String& label, Tone tone);
    void setValue (float proportion, const juce::String& text);
    void paint (juce::Graphics& g) override;

    static constexpr int height = 34;

private:
    juce::String label, text;
    Tone tone;
    float amount = 0.0f;
};

//==============================================================================
/** One line of status text: words in Unageo (uppercase), numbers in JetBrains Mono,
    optional square marks (green = active). Groups are separated by hairlines. */
class InfoLine : public juce::Component
{
public:
    enum class Kind { word, mono };
    enum class Tone { text, muted };
    enum class Mark { none, success, muted, hollow };

    struct Run
    {
        juce::String text;
        Kind kind = Kind::word;
        Tone tone = Tone::text;
        Mark mark = Mark::none;
        bool newGroup = false; ///< hairline before this run
    };

    explicit InfoLine (bool large = false);

    void setRuns (std::vector<Run> newRuns);
    void setJustification (juce::Justification j) { justification = j; repaint(); }
    int getIdealWidth() const;
    void paint (juce::Graphics& g) override;

private:
    juce::Font fontFor (const Run& run) const;
    int runWidth (const Run& run) const;

    bool large;
    std::vector<Run> runs;
    juce::Justification justification = juce::Justification::centredLeft;
};

//==============================================================================
/** Credits overlay: covers its parent with the scrim and shows a framed card with
    the project's link. A click outside the card or on "Close" hides it. */
class CreditsPanel : public juce::Component
{
public:
    explicit CreditsPanel (const juce::String& version);
    ~CreditsPanel() override;

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent& e) override;

    static constexpr const char* repositoryUrl = "https://github.com/kotoba-audio/Koe";

private:
    class Body;
    juce::Rectangle<int> cardBounds() const;

    kotoba::Panel card { "Credits" };
    std::unique_ptr<Body> body;
    juce::TextButton repoButton { "View on GitHub" };
    juce::TextButton closeButton { "Close" };
};
} // namespace koe::ui
