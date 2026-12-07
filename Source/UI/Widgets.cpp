#include "Widgets.h"

namespace koe::ui
{
namespace
{
constexpr float pi = juce::MathConstants<float>::pi;
constexpr float arcStart = pi * 1.25f; // 7:30
constexpr float arcSweep = pi * 1.5f;  // to 4:30

void fillRounded (juce::Graphics& g, juce::Rectangle<float> r, float radius, juce::Colour c)
{
    g.setColour (c);
    g.fillRoundedRectangle (r, radius);
}
} // namespace

//==============================================================================
Knob::Spec Knob::specFor (Size s)
{
    switch (s)
    {
        case Size::small: return { 44.0f, 9.0f, 6.0f, 12.0f, 11.0f };
        case Size::large: return { 104.0f, 6.0f, 3.5f, 16.0f, 13.0f };
        case Size::medium: break;
    }
    return { 60.0f, 8.0f, 5.0f, 13.0f, 12.0f };
}

juce::Rectangle<int> Knob::preferredSize (Size s, bool withCaption)
{
    switch (s)
    {
        case Size::small: return { 68, 88 + (withCaption ? 18 : 0) };
        case Size::large: return { 132, 160 + (withCaption ? 20 : 0) };
        case Size::medium: break;
    }
    return { 84, 104 + (withCaption ? 18 : 0) };
}

Knob::Knob (APVTS& state, const char* paramId, const juce::String& labelText, Size s, Formatter f, bool isBipolar)
    : label (labelText), size (s), format (std::move (f)), bipolar (isBipolar)
{
    setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    setMouseDragSensitivity (220);
    setPopupMenuEnabled (false);
    setRepaintsOnMouseActivity (true);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setTitle (label);

    attachment = std::make_unique<APVTS::SliderAttachment> (state, paramId, *this);

    if (auto* p = state.getParameter (paramId))
        setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
}

void Knob::setCaption (const juce::String& newCaption)
{
    if (caption != newCaption)
    {
        caption = newCaption;
        repaint();
    }
}

void Knob::setActive (bool shouldBeActive)
{
    if (active != shouldBeActive)
    {
        active = shouldBeActive;
        repaint();
    }
}

void Knob::paint (juce::Graphics& g)
{
    const auto spec = specFor (size);
    const float width = (float) getWidth();
    const float scale = spec.dial / 100.0f; // geometry below is in the mockup's 0..100 units
    const juce::Point<float> centre (width * 0.5f, spec.dial * 0.5f);
    const float radius = 42.0f * scale;
    const juce::PathStrokeType arcStroke (spec.stroke * scale, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    const float amount = (float) juce::jlimit (0.0, 1.0, valueToProportionOfLength (getValue()));

    // Track: a groove cut into the surface (dark, lit on its lower edge)
    juce::Path track;
    track.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, arcStart, arcStart + arcSweep, true);
    g.setColour (colours::shadowLight.withMultipliedAlpha (1.6f));
    g.strokePath (track, arcStroke, juce::AffineTransform::translation (0.0f, 1.0f));
    g.setColour (colours::well);
    g.strokePath (track, arcStroke);

    // Value arc (from the centre for bipolar parameters)
    const float from = bipolar ? std::min (amount, 0.5f) : 0.0f;
    const float to = bipolar ? std::max (amount, 0.5f) : amount;
    g.setColour (active ? colours::accent : colours::inactive);

    if (to - from > 0.004f)
    {
        juce::Path arc;
        arc.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, arcStart + from * arcSweep, arcStart + to * arcSweep, true);
        g.strokePath (arc, arcStroke);
    }
    else
    {
        const float dot = spec.stroke * scale;
        g.fillEllipse (juce::Rectangle<float> (dot, dot).withCentre (centre.getPointOnCircumference (radius, arcStart + from * arcSweep)));
    }

    // Body: a raised dome
    const float bodyDiameter = 62.0f * scale;
    const auto body = juce::Rectangle<float> (bodyDiameter, bodyDiameter).withCentre (centre);
    juce::Path dome;
    dome.addEllipse (body);
    neo::raised (g, dome, 1.0f + 5.0f * scale, colours::knobBody);

    if (isMouseOverOrDragging())
    {
        g.setColour (colours::knobEdgeHover);
        g.drawEllipse (body, std::max (1.0f, 1.5f * scale));
    }

    // Pointer
    const float angle = arcStart + amount * arcSweep;
    juce::Path pointer;
    pointer.startNewSubPath (centre.getPointOnCircumference (11.0f * scale, angle));
    pointer.lineTo (centre.getPointOnCircumference (25.0f * scale, angle));
    g.setColour (active ? colours::text : colours::textDim);
    g.strokePath (pointer, juce::PathStrokeType (spec.pointer * scale, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Texts
    float y = spec.dial + 4.0f;
    const float valueHeight = spec.valueSize * 1.25f;
    drawText (g, format (getValue()), { 0.0f, y, width, valueHeight }, fonts->semiBold (spec.valueSize),
              active ? colours::text : colours::textDim, juce::Justification::centred);

    y += valueHeight + 4.0f;
    const float labelHeight = spec.labelSize * 1.25f;
    drawText (g, label, { 0.0f, y, width, labelHeight }, fonts->regular (spec.labelSize), colours::textDim, juce::Justification::centred);

    if (caption.isNotEmpty())
    {
        y += labelHeight + 6.0f;
        drawText (g, caption, { 0.0f, y, width, 14.0f }, fonts->regular (11.0f), colours::textDim, juce::Justification::centred);
    }
}

//==============================================================================
PowerToggle::PowerToggle (APVTS& state, const char* paramId, const juce::String& accessibleName)
{
    setTitle (accessibleName);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    attachment = std::make_unique<APVTS::ButtonAttachment> (state, paramId, *this);
}

void PowerToggle::paintButton (juce::Graphics& g, bool highlighted, bool)
{
    const auto b = getLocalBounds().toFloat().withSizeKeepingCentre ((float) width, (float) height);
    const bool on = getToggleState();

    auto pill = on ? colours::accent : colours::well;
    if (highlighted)
        pill = pill.brighter (0.08f);

    neo::inset (g, neo::rounded (b, b.getHeight() * 0.5f), 1.5f, pill);

    const float knobX = on ? b.getRight() - 12.0f : b.getX() + 12.0f;
    const auto thumb = juce::Rectangle<float> (18.0f, 18.0f).withCentre ({ knobX, b.getCentreY() });
    juce::Path thumbShape;
    thumbShape.addEllipse (thumb);
    neo::raised (g, thumbShape, 1.5f, on ? colours::knobBody : colours::knobBody.darker (0.15f));

    g.setColour (on ? colours::accent : colours::textFaint);
    g.fillEllipse (juce::Rectangle<float> (4.0f, 4.0f).withCentre (thumb.getCentre()));
}

//==============================================================================
class SegmentedControl::Segment : public juce::Button
{
public:
    Segment (const juce::String& segmentText, SegmentedControl& ownerControl)
        : juce::Button (segmentText), owner (ownerControl)
    {
        setTitle (segmentText);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void paintButton (juce::Graphics& g, bool highlighted, bool) override
    {
        const auto b = getLocalBounds().toFloat();
        const bool selected = getToggleState();
        const bool accentStyle = owner.style == Style::accent;

        const auto textColour = selected ? (accentStyle ? colours::background : colours::text)
                                         : (highlighted ? colours::text : colours::textDim);

        drawText (g, getButtonText(), b, fonts->semiBold (owner.vertical ? 12.0f : 13.0f), textColour, juce::Justification::centred);
    }

private:
    SegmentedControl& owner;
    juce::SharedResourcePointer<Fonts> fonts;
};

SegmentedControl::SegmentedControl (APVTS& state, const char* paramId, const juce::StringArray& labels,
                                    bool isVertical, Style controlStyle)
    : vertical (isVertical), style (controlStyle)
{
    for (int i = 0; i < labels.size(); ++i)
    {
        auto* segment = segments.add (new Segment (labels[i], *this));
        segment->onClick = [this, i]
        {
            if (attachment != nullptr)
                attachment->setValueAsCompleteGesture ((float) i);
        };
        addAndMakeVisible (segment);
    }

    if (auto* p = state.getParameter (paramId))
    {
        setTitle (p->getName (64));
        attachment = std::make_unique<juce::ParameterAttachment> (*p, [this] (float v) { select (juce::roundToInt (v)); });
        attachment->sendInitialUpdate();
    }
}

SegmentedControl::~SegmentedControl() = default;

void SegmentedControl::select (int index)
{
    for (int i = 0; i < segments.size(); ++i)
        segments[i]->setToggleState (i == index, juce::dontSendNotification);
    repaint();
}

void SegmentedControl::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    neo::inset (g, neo::rounded (b, 10.0f), 2.5f);

    for (auto* segment : segments)
        if (segment->getToggleState())
            neo::raised (g, neo::rounded (segment->getBounds().toFloat(), 7.0f), 2.0f,
                         style == Style::accent ? colours::accent : colours::raised);
}

void SegmentedControl::resized()
{
    constexpr int gap = 3;
    auto inner = getLocalBounds().reduced (4);
    const int n = segments.size();
    if (n == 0)
        return;

    const int total = vertical ? inner.getHeight() : inner.getWidth();
    const int each = (total - gap * (n - 1)) / n;

    for (auto* segment : segments)
    {
        segment->setBounds (vertical ? inner.removeFromTop (each) : inner.removeFromLeft (each));
        vertical ? inner.removeFromTop (gap) : inner.removeFromLeft (gap);
    }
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

void ValueBox::setActive (bool shouldBeActive)
{
    if (active != shouldBeActive)
    {
        active = shouldBeActive;
        repaint();
    }
}

void ValueBox::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    neo::inset (g, neo::rounded (b, 8.0f), 2.0f);

    if (isMouseOverOrDragging())
    {
        g.setColour (colours::cardBorder);
        g.drawRoundedRectangle (b.reduced (0.5f), 8.0f, 1.0f);
    }

    const float w = b.getWidth() - 16.0f;
    drawText (g, label, { 8.0f, 6.0f, w, 12.5f }, fonts->regular (10.0f), colours::textDim);
    drawText (g, format (getValue()), { 8.0f, 20.5f, w, 15.0f }, fonts->semiBold (12.0f),
              active ? colours::text : colours::textDim);
}

//==============================================================================
VerticalMeter::VerticalMeter (Mode m, float width, float height, juce::Colour fillColour)
    : mode (m), barWidth (width), barHeight (height), fill (fillColour)
{
    setInterceptsMouseClicks (false, false);
}

juce::Rectangle<int> VerticalMeter::preferredSize() const
{
    const int textLines = caption.isNotEmpty() ? 2 : 1;
    return { (showScale ? 28 : 0) + 36, (int) std::ceil (barHeight) + textLines * 20 };
}

float VerticalMeter::proportion (float db) const
{
    if (mode == Mode::level)
        return juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
    return juce::jlimit (0.0f, 1.0f, -db / reductionRange);
}

bool VerticalMeter::setValues (float valueDb, float peakDb)
{
    juce::String text;
    if (mode == Mode::level)
        text = valueDb <= -59.5f ? u8 ("\xe2\x88\x92\xe2\x88\x9e") : fmt::number (valueDb, 0);
    else
        text = fmt::number (std::min (0.0f, valueDb), 1);

    const bool changed = std::abs (proportion (valueDb) - proportion (value)) > 0.002f
                      || std::abs (proportion (peakDb) - proportion (peak)) > 0.002f
                      || text != shownText;

    value = valueDb;
    peak = peakDb;

    if (changed)
    {
        shownText = text;
        repaint();
    }
    return changed;
}

void VerticalMeter::paint (juce::Graphics& g)
{
    float x = 0.0f;

    if (showScale && mode == Mode::level)
    {
        const auto font = fonts->regular (10.0f);
        for (float db : { 0.0f, -24.0f, -60.0f })
        {
            const float y = barHeight * (1.0f - proportion (db));
            const float top = juce::jlimit (0.0f, barHeight - 12.0f, y - 6.0f);
            drawText (g, fmt::number (db, 0), { 0.0f, top, 22.0f, 12.0f }, font, colours::textFaint, juce::Justification::centredRight);
        }
        x = 28.0f;
    }

    const float columnWidth = (float) getWidth() - x;
    const juce::Rectangle<float> bar (x + (columnWidth - barWidth) * 0.5f, 0.0f, barWidth, barHeight);

    neo::insetFast (g, bar, barWidth * 0.5f);
    {
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (neo::rounded (bar, barWidth * 0.5f));

        const float p = proportion (value) * barHeight;
        g.setColour (fill);

        if (mode == Mode::level)
        {
            g.fillRect (bar.withTop (bar.getBottom() - p));

            if (peak > -59.5f)
            {
                g.setColour (colours::text);
                g.fillRect (bar.withHeight (2.0f).withY (bar.getBottom() - proportion (peak) * barHeight));
            }

            if (ceilingDb.has_value())
            {
                g.setColour (colours::accent);
                g.fillRect (bar.withHeight (1.0f).withY (bar.getBottom() - proportion (*ceilingDb) * barHeight));
            }
        }
        else
        {
            g.fillRect (bar.withHeight (p));
        }
    }

    float y = barHeight + 6.0f;
    const juce::Rectangle<float> textColumn (x - 8.0f, 0.0f, columnWidth + 16.0f, 14.0f);

    if (caption.isNotEmpty())
    {
        drawText (g, caption, textColumn.withY (y), fonts->regular (11.0f), colours::textDim, juce::Justification::centred);
        y += 20.0f;
    }

    drawText (g, shownText, textColumn.withY (y), fonts->semiBold (11.0f),
              mode == Mode::level && caption.isEmpty() ? colours::textDim : colours::text, juce::Justification::centred);
}

//==============================================================================
HorizontalBar::HorizontalBar (const juce::String& labelText, juce::Colour fillColour)
    : label (labelText), fill (fillColour)
{
    setInterceptsMouseClicks (false, false);
}

bool HorizontalBar::setValue (float proportion, const juce::String& newText)
{
    proportion = juce::jlimit (0.0f, 1.0f, proportion);
    const bool changed = std::abs (proportion - amount) > 0.003f || newText != text;

    if (changed)
    {
        amount = proportion;
        text = newText;
        repaint();
    }
    return changed;
}

void HorizontalBar::paint (juce::Graphics& g)
{
    const float w = (float) getWidth();
    drawText (g, label, { 0.0f, 0.0f, w, 14.0f }, fonts->regular (11.0f), colours::textDim);
    drawText (g, text, { 0.0f, 0.0f, w, 14.0f }, fonts->semiBold (11.0f), colours::text, juce::Justification::centredRight);

    const juce::Rectangle<float> track (0.0f, 22.0f, w, 8.0f);
    neo::insetFast (g, track, 4.0f);

    if (amount > 0.0f)
        fillRounded (g, track.withWidth (std::max (8.0f, w * amount)), 4.0f, fill);
}

//==============================================================================
void StatusChip::setContent (const juce::String& newText, std::optional<juce::Colour> newDot, juce::Colour newTextColour)
{
    text = newText;
    dot = newDot;
    textColour = newTextColour;
    repaint();
}

int StatusChip::getIdealWidth() const
{
    return 28 + (dot.has_value() ? 16 : 0) + (int) std::ceil (textWidth (fonts->regular (12.0f), text));
}

void StatusChip::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    neo::inset (g, neo::rounded (b, b.getHeight() * 0.5f), 2.0f, colours::surface.darker (0.12f));

    float x = 14.0f;
    if (dot.has_value())
    {
        g.setColour (*dot);
        g.fillEllipse (x, b.getCentreY() - 4.0f, 8.0f, 8.0f);
        x += 16.0f;
    }

    drawText (g, text, { x, 0.0f, b.getWidth() - x - 10.0f, b.getHeight() }, fonts->regular (12.0f), textColour);
}

//==============================================================================
void GateIndicator::setState (State newState)
{
    if (state != newState)
    {
        state = newState;
        repaint();
    }
}

void GateIndicator::paint (juce::Graphics& g)
{
    const auto colour = state == State::open ? colours::meter : (state == State::closed ? colours::textDim : colours::textFaint);
    const auto text = state == State::open ? u8 ("Ouvert") : (state == State::closed ? u8 ("Ferm\xc3\xa9") : u8 ("Coup\xc3\xa9"));

    const float cy = (float) getHeight() * 0.5f;
    g.setColour (colour);
    g.fillEllipse (0.0f, cy - 3.0f, 6.0f, 6.0f);
    drawText (g, text, { 11.0f, 0.0f, (float) getWidth() - 11.0f, (float) getHeight() }, fonts->regular (11.0f), colour);
}
} // namespace koe::ui

namespace koe::ui
{
//==============================================================================
PillButton::PillButton (const juce::String& buttonText)
    : juce::Button (buttonText)
{
    setTitle (buttonText);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

int PillButton::getIdealWidth() const
{
    return 32 + (int) std::ceil (textWidth (fonts->semiBold (12.0f), getButtonText()));
}

void PillButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    // Drawn 4 px inside the bounds so the raised shadow has room.
    const auto b = getLocalBounds().toFloat().reduced (4.0f);
    const auto shape = neo::rounded (b, b.getHeight() * 0.5f);

    if (down)
        neo::inset (g, shape, 1.5f, colours::surface);
    else
        neo::raised (g, shape, 2.5f);

    drawText (g, getButtonText(), b, fonts->semiBold (12.0f),
              highlighted || down ? colours::accent : colours::text, juce::Justification::centred);
}

//==============================================================================
CreditsPanel::CreditsPanel()
{
    setTitle (u8 ("Cr\xc3\xa9" "dits"));
    repoButton.onClick = [] { juce::URL (repositoryUrl).launchInDefaultBrowser(); };
    closeButton.onClick = [this] { setVisible (false); };
    addAndMakeVisible (repoButton);
    addAndMakeVisible (closeButton);
}

juce::Rectangle<float> CreditsPanel::cardBounds() const
{
    return getLocalBounds().toFloat().withSizeKeepingCentre (380.0f, 316.0f);
}

void CreditsPanel::resized()
{
    const auto card = cardBounds().toNearestInt();
    const int repoW = repoButton.getIdealWidth() + 8;
    repoButton.setBounds (card.getCentreX() - repoW / 2, card.getY() + 196, repoW, 40);
    const int closeW = closeButton.getIdealWidth() + 8;
    closeButton.setBounds (card.getCentreX() - closeW / 2, card.getBottom() - 60, closeW, 40);
}

void CreditsPanel::mouseUp (const juce::MouseEvent& e)
{
    if (! cardBounds().contains (e.position))
        setVisible (false);
}

void CreditsPanel::paint (juce::Graphics& g)
{
    g.fillAll (colours::background.withAlpha (0.72f));

    const auto card = cardBounds();
    neo::raised (g, neo::rounded (card, 18.0f), 8.0f);

    // Logo + name
    const auto logo = juce::Rectangle<float> (44.0f, 44.0f).withCentre ({ card.getCentreX(), card.getY() + 52.0f });
    neo::raised (g, neo::rounded (logo, 12.0f), 3.0f, colours::accent);
    drawText (g, u8 ("\xe5\xa3\xb0"), logo.translated (0.0f, -1.0f), fonts->kanji (24.0f), colours::background, juce::Justification::centred);

    const float w = card.getWidth();
    drawText (g, "Koe", { card.getX(), card.getY() + 84.0f, w, 30.0f }, fonts->display (24.0f), colours::text, juce::Justification::centred);
    drawText (g, u8 ("Channel strip vocal \xc2\xb7 Kotoba Audio"), { card.getX(), card.getY() + 114.0f, w, 16.0f }, fonts->regular (12.0f),
              colours::textDim, juce::Justification::centred);

    const auto line = [&] (const juce::String& text, float y)
    {
        drawText (g, text, { card.getX() + 16.0f, card.getY() + y, w - 32.0f, 14.0f }, fonts->regular (11.0f),
                  colours::textFaint, juce::Justification::centred);
    };
    line (u8 ("Biblioth\xc3\xa8ques : JUCE \xc2\xb7 RNNoise (Xiph.Org)"), 146.0f);
    line ("Polices : Inter, Space Grotesk, Noto Sans JP (SIL OFL)", 164.0f);
}
} // namespace koe::ui
