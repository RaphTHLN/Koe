#include "Widgets.h"

namespace koe::ui
{
namespace
{
int stringWidth (const juce::Font& font, const juce::String& text)
{
    return juce::GlyphArrangement::getStringWidthInt (font, text);
}

/** Inner area of a framed meter (same geometry as kotoba::Meter). */
juce::Rectangle<float> meterInner (juce::Rectangle<float> bounds) { return bounds.reduced (3.0f); }
} // namespace

//==============================================================================
ParamKnob::ParamKnob (APVTS& state, const char* paramId, const juce::String& knobName, Size initialSize,
                      Formatter format, bool bipolar)
    : kotoba::Knob (knobName, initialSize)
{
    setBipolar (bipolar);
    slider.setMouseDragSensitivity (220);
    slider.setPopupMenuEnabled (false);
    slider.setMouseCursor (juce::MouseCursor::PointingHandCursor);

    attachment = std::make_unique<APVTS::SliderAttachment> (state, paramId, slider);
    slider.textFromValueFunction = std::move (format); // after the attachment, which installs its own

    if (auto* p = state.getParameter (paramId))
        slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
}

void ParamKnob::setCaption (const juce::String& newCaption)
{
    if (caption != newCaption)
    {
        caption = newCaption;
        repaint();
    }
}

int ParamKnob::getTotalHeight() const
{
    return getIdealHeight() + captionHeight;
}

void ParamKnob::paint (juce::Graphics& g)
{
    kotoba::Knob::paint (g);

    if (caption.isEmpty())
        return;

    // Below the knob's name (16 px) and value (15 px) lines.
    const auto top = slider.getBottom() + kotoba::space::sm + 16 + 15 + kotoba::space::xxs;
    g.setColour (kotoba::paletteFor (*this).textMuted);
    g.setFont (kotoba::fontFor (*this, kotoba::type::valueSm));
    g.drawFittedText (caption, getLocalBounds().withTrimmedTop (top).removeFromTop (captionHeight - 1),
                      juce::Justification::centred, 1, 0.9f);
}

//==============================================================================
PowerSwitch::PowerSwitch (APVTS& state, const char* paramId, const juce::String& accessibleName,
                          const juce::String& label)
    : juce::ToggleButton (label)
{
    setTitle (accessibleName);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    attachment = std::make_unique<APVTS::ButtonAttachment> (state, paramId, *this);
}

int PowerSwitch::getIdealWidth() const
{
    constexpr int switchWidth = 38; // kotoba::LookAndFeel::drawToggleButton: 36 px + 1 px each side
    if (getButtonText().isEmpty())
        return switchWidth;

    const auto font = kotoba::fontFor (*this, kotoba::type::label);
    return switchWidth + kotoba::space::sm + stringWidth (font, kotoba::applyCase (getButtonText(), kotoba::type::label)) + 2;
}

//==============================================================================
ChoiceSelector::ChoiceSelector (APVTS& state, const char* paramId, const juce::StringArray& labels)
    : kotoba::Segmented (labels)
{
    if (auto* p = state.getParameter (paramId))
    {
        setTitle (p->getName (64));
        attachment = std::make_unique<juce::ParameterAttachment> (
            *p, [this] (float v) { setSelectedIndex (juce::roundToInt (v), juce::dontSendNotification); });
        attachment->sendInitialUpdate();
    }

    onChange = [this] (int index)
    {
        if (attachment != nullptr)
            attachment->setValueAsCompleteGesture ((float) index);
    };
}

//==============================================================================
ValueBox::ValueBox (APVTS& state, const char* paramId, const juce::String& labelText, Formatter f)
    : label (labelText), format (std::move (f))
{
    // A rotary drag style gives a fixed, size-independent drag sensitivity.
    setSliderStyle (juce::Slider::RotaryVerticalDrag);
    setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    setMouseDragSensitivity (200);
    setPopupMenuEnabled (false);
    setRepaintsOnMouseActivity (true);
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    setTitle (label);

    attachment = std::make_unique<APVTS::SliderAttachment> (state, paramId, *this);

    if (auto* p = state.getParameter (paramId))
        setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
}

void ValueBox::paint (juce::Graphics& g)
{
    const auto& p = kotoba::paletteFor (*this);
    const auto b = getLocalBounds();

    g.setColour (isMouseOverOrDragging() ? p.bgHover : p.bg);
    g.fillRect (b);
    g.setColour (p.frame);
    g.drawRect (b, kotoba::size::border);

    auto inner = b.reduced (kotoba::space::sm + 2, kotoba::space::xs + 2);
    g.setColour (p.textMuted);
    g.setFont (kotoba::fontFor (*this, kotoba::type::caption));
    g.drawFittedText (kotoba::applyCase (label, kotoba::type::caption), inner.removeFromTop (inner.getHeight() / 2),
                      juce::Justification::centredLeft, 1);

    g.setColour (p.text);
    g.setFont (kotoba::fontFor (*this, kotoba::type::value));
    g.drawFittedText (format (getValue()), inner, juce::Justification::centredLeft, 1, 0.85f);
}

//==============================================================================
LevelMeter::LevelMeter() : kotoba::Meter (Orientation::vertical, 24)
{
    setRange (minDb, maxDb);
}

void LevelMeter::setCeiling (std::optional<float> db)
{
    if (ceilingDb != db)
    {
        ceilingDb = db;
        repaint();
    }
}

void LevelMeter::paint (juce::Graphics& g)
{
    kotoba::Meter::paint (g);

    if (! ceilingDb.has_value())
        return;

    // The limiter's ceiling: an ink rule across the meter.
    const auto inner = meterInner (getLocalBounds().toFloat());
    const auto proportion = juce::jlimit (0.0f, 1.0f, (*ceilingDb - minDb) / (maxDb - minDb));
    const auto y = inner.getBottom() - proportion * inner.getHeight();
    g.setColour (kotoba::paletteFor (*this).text);
    g.fillRect (juce::Rectangle<float> (0.0f, y - 1.0f, (float) getWidth(), 2.0f));
}

//==============================================================================
ReductionMeter::ReductionMeter (float rangeDb, int numSegments)
    : range (rangeDb), segments (numSegments)
{
    setInterceptsMouseClicks (false, false);
}

void ReductionMeter::setReductionDb (float db)
{
    const auto lit = [this] (float v) { return juce::roundToInt (juce::jlimit (0.0f, 1.0f, -v / range) * (float) segments); };
    if (lit (db) != lit (reduction))
        repaint();
    reduction = db;
}

void ReductionMeter::paint (juce::Graphics& g)
{
    const auto& p = kotoba::paletteFor (*this);
    const auto bounds = getLocalBounds().toFloat();

    g.setColour (p.frame);
    g.drawRect (bounds, (float) kotoba::size::border);

    const auto inner = meterInner (bounds);
    const auto gap = (float) kotoba::size::meterSegmentGap;
    const auto segLength = (inner.getHeight() - gap * (float) (segments - 1)) / (float) segments;
    const auto lit = juce::roundToInt (juce::jlimit (0.0f, 1.0f, -reduction / range) * (float) segments);

    for (int i = 0; i < segments; ++i)
    {
        g.setColour (i < lit ? p.value : p.ledOff);
        g.fillRect (juce::Rectangle<float> (inner.getX(), inner.getY() + (float) i * (segLength + gap), inner.getWidth(), segLength));
    }
}

//==============================================================================
MeterScale::MeterScale (std::vector<float> marksDb, float min, float max)
    : marks (std::move (marksDb)), minDb (min), maxDb (max)
{
    setInterceptsMouseClicks (false, false);
}

void MeterScale::paint (juce::Graphics& g)
{
    const auto& p = kotoba::paletteFor (*this);
    const auto font = kotoba::fontFor (*this, kotoba::type::valueSm);
    const auto inner = meterInner (getLocalBounds().toFloat());
    const auto h = font.getHeight();

    g.setFont (font);
    g.setColour (p.textMuted);
    for (auto db : marks)
    {
        const auto y = inner.getBottom() - juce::jlimit (0.0f, 1.0f, (db - minDb) / (maxDb - minDb)) * inner.getHeight();
        const auto top = juce::jlimit (0.0f, (float) getHeight() - h, y - h * 0.5f);
        g.drawText (fmt::number (db, 0), juce::Rectangle<float> (0.0f, top, (float) getWidth(), h),
                    juce::Justification::centredRight, false);
    }
}

//==============================================================================
Readout::Readout (const juce::String& captionText) : caption (captionText)
{
    setInterceptsMouseClicks (false, false);
}

void Readout::setValue (const juce::String& text)
{
    if (value != text)
    {
        value = text;
        repaint();
    }
}

void Readout::paint (juce::Graphics& g)
{
    const auto& p = kotoba::paletteFor (*this);
    auto area = getLocalBounds();

    if (caption.isNotEmpty())
    {
        g.setColour (p.textMuted);
        g.setFont (kotoba::fontFor (*this, kotoba::type::caption));
        g.drawFittedText (kotoba::applyCase (caption, kotoba::type::caption), area.removeFromTop (16),
                          juce::Justification::centred, 1);
        area.removeFromTop (kotoba::space::xxs);
    }

    g.setColour (p.text);
    g.setFont (kotoba::fontFor (*this, kotoba::type::valueSm));
    g.drawFittedText (value, area.removeFromTop (16), juce::Justification::centred, 1, 0.8f);
}

//==============================================================================
BarMeter::BarMeter (const juce::String& labelText, Tone barTone)
    : label (labelText), tone (barTone)
{
    setInterceptsMouseClicks (false, false);
}

void BarMeter::setValue (float proportion, const juce::String& newText)
{
    proportion = juce::jlimit (0.0f, 1.0f, proportion);
    if (std::abs (proportion - amount) > 0.003f || newText != text)
    {
        amount = proportion;
        text = newText;
        repaint();
    }
}

void BarMeter::paint (juce::Graphics& g)
{
    const auto& p = kotoba::paletteFor (*this);
    auto area = getLocalBounds();
    auto line = area.removeFromTop (16);

    g.setColour (p.text);
    g.setFont (kotoba::fontFor (*this, kotoba::type::valueSm));
    g.drawText (text, line, juce::Justification::centredRight, false);

    g.setColour (p.textMuted);
    g.setFont (kotoba::fontFor (*this, kotoba::type::caption));
    g.drawText (kotoba::applyCase (label, kotoba::type::caption), line, juce::Justification::centredLeft, true);

    const auto bar = area.removeFromBottom (12).toFloat();
    g.setColour (p.frame);
    g.drawRect (bar, (float) kotoba::size::border);

    const auto inner = meterInner (bar);
    const auto gap = (float) kotoba::size::meterSegmentGap;
    const int segments = juce::jmax (4, juce::roundToInt (inner.getWidth() / 9.0f));
    const auto segLength = (inner.getWidth() - gap * (float) (segments - 1)) / (float) segments;
    const auto lit = juce::roundToInt (amount * (float) segments);
    const auto on = tone == Tone::success ? p.success : p.value;

    for (int i = 0; i < segments; ++i)
    {
        g.setColour (i < lit ? on : p.ledOff);
        g.fillRect (juce::Rectangle<float> (inner.getX() + (float) i * (segLength + gap), inner.getY(), segLength, inner.getHeight()));
    }
}

//==============================================================================
namespace
{
constexpr int markSize = 8;
constexpr int markGap = 6;
constexpr int runGap = 6;
constexpr int groupGap = kotoba::space::md;
} // namespace

InfoLine::InfoLine (bool isLarge) : large (isLarge)
{
    setInterceptsMouseClicks (false, false);
}

void InfoLine::setRuns (std::vector<Run> newRuns)
{
    const auto same = newRuns.size() == runs.size()
                      && std::equal (runs.begin(), runs.end(), newRuns.begin(), [] (const Run& a, const Run& b)
                                     { return a.text == b.text && a.kind == b.kind && a.tone == b.tone
                                              && a.mark == b.mark && a.newGroup == b.newGroup; });
    if (! same)
    {
        runs = std::move (newRuns);
        repaint();
    }
}

juce::Font InfoLine::fontFor (const Run& run) const
{
    if (run.kind == Kind::mono)
        return kotoba::fontFor (*this, kotoba::type::valueSm);
    return kotoba::fontFor (*this, large ? kotoba::type::label : kotoba::type::caption);
}

int InfoLine::runWidth (const Run& run) const
{
    const auto& style = large ? kotoba::type::label : kotoba::type::caption;
    const auto text = run.kind == Kind::word ? kotoba::applyCase (run.text, style) : run.text;
    return (run.mark != Mark::none ? markSize + markGap : 0) + stringWidth (fontFor (run), text);
}

int InfoLine::getIdealWidth() const
{
    int w = 0;
    for (size_t i = 0; i < runs.size(); ++i)
    {
        if (i > 0)
            w += runs[i].newGroup ? 2 * groupGap + 1 : runGap;
        w += runWidth (runs[i]);
    }
    return w + 2;
}

void InfoLine::paint (juce::Graphics& g)
{
    const auto& p = kotoba::paletteFor (*this);
    const auto& style = large ? kotoba::type::label : kotoba::type::caption;
    const auto total = getIdealWidth();
    const auto h = (float) getHeight();

    float x = 0.0f;
    if (justification.testFlags (juce::Justification::right))
        x = (float) (getWidth() - total);
    else if (justification.testFlags (juce::Justification::horizontallyCentred))
        x = (float) (getWidth() - total) * 0.5f;

    for (size_t i = 0; i < runs.size(); ++i)
    {
        const auto& run = runs[i];
        if (i > 0)
        {
            if (run.newGroup)
            {
                x += (float) groupGap;
                g.setColour (p.line);
                g.fillRect (juce::Rectangle<float> (x, h * 0.5f - 8.0f, 1.0f, 16.0f));
                x += 1.0f + (float) groupGap;
            }
            else
            {
                x += (float) runGap;
            }
        }

        if (run.mark != Mark::none)
        {
            const auto square = juce::Rectangle<float> (x, h * 0.5f - markSize * 0.5f, (float) markSize, (float) markSize);
            switch (run.mark)
            {
                case Mark::success: g.setColour (p.success); g.fillRect (square); break;
                case Mark::muted:   g.setColour (p.textMuted); g.fillRect (square); break;
                case Mark::hollow:  g.setColour (p.text); g.drawRect (square, 1.5f); break;
                case Mark::none:    break;
            }
            x += (float) (markSize + markGap);
        }

        const auto font = fontFor (run);
        const auto text = run.kind == Kind::word ? kotoba::applyCase (run.text, style) : run.text;
        const auto w = (float) stringWidth (font, text);
        g.setColour (run.tone == Tone::text ? p.text : p.textMuted);
        g.setFont (font);
        g.drawText (text, juce::Rectangle<float> (x, 0.0f, w + 2.0f, h), juce::Justification::centredLeft, false);
        x += w;
    }
}

//==============================================================================
/** Text of the credits card, drawn in the card's content area. */
class CreditsPanel::Body : public juce::Component
{
public:
    explicit Body (juce::String v) : version (std::move (v)) { setInterceptsMouseClicks (false, false); }

    void paint (juce::Graphics& g) override
    {
        using namespace kotoba;
        const auto& p = paletteFor (*this);
        auto area = getLocalBounds().reduced (space::xl, space::lg);

        // Identity, like the plugin header: K, NAME, katakana, version.
        auto identity = area.removeFromTop (36);
        logo::drawMark (g, identity.removeFromLeft (22).toFloat().withSizeKeepingCentre (22.0f, 22.0f), p.text);
        identity.removeFromLeft (space::md);

        const auto displayFont = fontFor (*this, type::display);
        const auto baseline = (float) identity.getCentreY() + displayFont.getAscent() * 0.5f - 1.0f;
        auto run = [&] (const juce::String& text, const juce::Font& font, juce::Colour colour, int gapBefore)
        {
            identity.removeFromLeft (gapBefore);
            g.setColour (colour);
            g.setFont (font);
            g.drawSingleLineText (text, identity.getX(), (int) baseline);
            identity.removeFromLeft (juce::GlyphArrangement::getStringWidthInt (font, text));
        };
        run ("KOE", displayFont, p.text, 0);
        run (u8 ("\xe3\x82\xb3\xe3\x82\xa8"), fontFor (*this, type::kana), p.text, space::md);
        run (version, fontFor (*this, type::valueSm), p.textMuted, space::lg);

        area.removeFromTop (space::xs);
        g.setColour (p.textMuted);
        g.setFont (fontFor (*this, type::body));
        g.drawText (u8 ("Vocal channel strip \xc2\xb7 Kotoba Audio"), area.removeFromTop (18), juce::Justification::centredLeft);

        area.removeFromTop (space::lg);
        g.setColour (p.line);
        g.fillRect (area.removeFromTop (1));
        area.removeFromTop (space::md);

        auto entry = [&] (const juce::String& caption, const juce::String& text)
        {
            g.setColour (p.textMuted);
            g.setFont (fontFor (*this, type::caption));
            g.drawText (applyCase (caption, type::caption), area.removeFromTop (16), juce::Justification::centredLeft);
            g.setColour (p.text);
            g.setFont (fontFor (*this, type::body));
            g.drawText (text, area.removeFromTop (18), juce::Justification::centredLeft);
            area.removeFromTop (space::sm);
        };
        entry ("Libraries", u8 ("JUCE \xc2\xb7 RNNoise (Xiph.Org)"));
        entry ("Fonts", "Unageo, JetBrains Mono, Kotoba Kana (SIL OFL 1.1)");

        g.setColour (p.textMuted);
        g.setFont (fontFor (*this, type::caption));
        g.drawText (applyCase ("Source code", type::caption), area.removeFromTop (16), juce::Justification::centredLeft);
        g.setColour (p.text);
        g.setFont (fontFor (*this, type::valueSm));
        g.drawText ("github.com/kotoba-audio/Koe", area.removeFromTop (18), juce::Justification::centredLeft);
    }

private:
    juce::String version;
};

CreditsPanel::CreditsPanel (const juce::String& version)
    : body (std::make_unique<Body> (version))
{
    setTitle ("Credits");
    card.addAndMakeVisible (*body);
    addAndMakeVisible (card);

    kotoba::setVariant (repoButton, kotoba::ButtonVariant::ink);
    repoButton.onClick = [] { juce::URL (repositoryUrl).launchInDefaultBrowser(); };
    closeButton.onClick = [this] { setVisible (false); };
    card.addAndMakeVisible (repoButton);
    card.addAndMakeVisible (closeButton);
}

CreditsPanel::~CreditsPanel() = default;

juce::Rectangle<int> CreditsPanel::cardBounds() const
{
    return getLocalBounds().withSizeKeepingCentre (440, 380);
}

void CreditsPanel::resized()
{
    card.setBounds (cardBounds());

    auto content = card.getContentArea();
    auto buttons = content.removeFromBottom (kotoba::size::controlHeight + 2 * kotoba::space::lg)
                       .reduced (kotoba::space::xl, kotoba::space::lg);
    closeButton.setBounds (buttons.removeFromRight (110));
    buttons.removeFromRight (kotoba::space::md);
    repoButton.setBounds (buttons.removeFromRight (180));
    body->setBounds (content);
}

void CreditsPanel::mouseUp (const juce::MouseEvent& e)
{
    if (! cardBounds().contains (e.getPosition()))
        setVisible (false);
}

void CreditsPanel::paint (juce::Graphics& g)
{
    g.fillAll (kotoba::paletteFor (*this).scrim);
}
} // namespace koe::ui
