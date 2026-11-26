#include "Graphs.h"
#include "../Parameters.h"
#include "../DSP/Biquad.h"
#include "../DSP/Compressor.h"

namespace koe::ui
{
namespace
{
constexpr double displaySampleRate = 48000.0;
const float dashes[] { 3.0f, 4.0f };

double magnitudeDb (const BiquadCoeffs& k, double freq)
{
    const double w = juce::MathConstants<double>::twoPi * freq / displaySampleRate;
    const double c1 = std::cos (w), s1 = std::sin (w), c2 = std::cos (2.0 * w), s2 = std::sin (2.0 * w);
    const double nr = k.b0 + k.b1 * c1 + k.b2 * c2, ni = -(k.b1 * s1 + k.b2 * s2);
    const double dr = 1.0 + k.a1 * c1 + k.a2 * c2, di = -(k.a1 * s1 + k.a2 * s2);
    return 10.0 * std::log10 ((nr * nr + ni * ni) / (dr * dr + di * di));
}

/** Rounded well, then clips further drawing to it. */
void fillWell (juce::Graphics& g, juce::Rectangle<float> b, float radius)
{
    juce::Path shape;
    shape.addRoundedRectangle (b, radius);
    g.setColour (colours::well);
    g.fillPath (shape);
    g.reduceClipRegion (shape);
}
} // namespace

//==============================================================================
ParameterWatcher::ParameterWatcher (APVTS& s, std::function<void()> callback)
    : state (s), onChange (std::move (callback))
{
}

int ParameterWatcher::watch (const char* paramId)
{
    auto* p = state.getParameter (paramId);
    jassert (p != nullptr);

    const int slot = (int) values.size();
    values.push_back (p->convertFrom0to1 (p->getValue()));
    params.push_back (p);
    attachments.push_back (std::make_unique<juce::ParameterAttachment> (*p, [this, slot] (float v)
    {
        values[(size_t) slot] = v;
        if (onChange)
            onChange();
    }));
    return slot;
}

//==============================================================================
HighPassGraph::HighPassGraph (APVTS& state)
    : watcher (state, [this] { repaint(); }),
      on (watcher.watch (id::hpfOn)),
      freq (watcher.watch (id::hpfFreq)),
      slope (watcher.watch (id::hpfSlope))
{
    setInterceptsMouseClicks (false, false);
}

void HighPassGraph::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    fillWell (g, b, 8.0f);

    const float w = b.getWidth(), h = b.getHeight();
    const auto x = [w] (double f) { return (float) (std::log10 (f / 20.0) / 3.0 * w); };
    const auto y = [h] (double db) { return (float) (6.0 + std::min (36.0, -db) / 36.0 * (h - 12.0)); };

    const double fc = watcher.value (freq);
    const int order = watcher.value (slope) > 0.5f ? 8 : 4; // |H|^2 = x^n / (1 + x^n)
    const bool enabled = watcher.value (on) > 0.5f;

    g.setColour (colours::track);
    g.drawDashedLine ({ x (fc), 0.0f, x (fc), h }, dashes, 2, 1.0f);

    juce::Path curve;
    for (int i = 0; i <= 120; ++i)
    {
        const double f = 20.0 * std::pow (10.0, 3.0 * i / 120.0);
        const double xn = std::pow (f / fc, order);
        const double db = enabled ? 10.0 * std::log10 (xn / (1.0 + xn)) : 0.0;
        const juce::Point<float> p (x (f), y (db));
        i == 0 ? curve.startNewSubPath (p) : curve.lineTo (p);
    }

    auto area = curve;
    area.lineTo (w, h);
    area.lineTo (0.0f, h);
    area.closeSubPath();

    const auto colour = enabled ? colours::accent : colours::inactive;
    g.setColour (colour.withAlpha (0.14f));
    g.fillPath (area);
    g.setColour (colour);
    g.strokePath (curve, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved));
}

//==============================================================================
EqGraph::EqGraph (APVTS& state)
    : watcher (state, [this]
      {
          repaint();
          if (onBandsChanged)
              onBandsChanged();
      }),
      on (watcher.watch (id::eqOn))
{
    bands[0] = { (int) FilterType::lowShelf, watcher.watch (id::eqLowFreq), watcher.watch (id::eqLowGain), -1 };
    bands[1] = { (int) FilterType::peak, watcher.watch (id::eqMid1Freq), watcher.watch (id::eqMid1Gain), watcher.watch (id::eqMid1Q) };
    bands[2] = { (int) FilterType::peak, watcher.watch (id::eqMid2Freq), watcher.watch (id::eqMid2Gain), watcher.watch (id::eqMid2Q) };
    bands[3] = { (int) FilterType::highShelf, watcher.watch (id::eqHighFreq), watcher.watch (id::eqHighGain), -1 };
    setTitle (u8 ("Courbe de l'\xc3\xa9galiseur"));
}

float EqGraph::xForFreq (float f) const { return std::log10 (f / 20.0f) / 3.0f * (float) getWidth(); }
float EqGraph::freqForX (float x) const { return 20.0f * std::pow (10.0f, 3.0f * x / (float) getWidth()); }

float EqGraph::yForDb (float db) const
{
    const float mid = (float) getHeight() * 0.5f;
    return mid - db / 12.0f * (mid - 6.0f);
}

float EqGraph::dbForY (float y) const
{
    const float mid = (float) getHeight() * 0.5f;
    return (mid - y) / (mid - 6.0f) * 12.0f;
}

float EqGraph::responseDb (float freq) const
{
    double total = 0.0;
    for (const auto& band : bands)
    {
        const auto k = designBiquad ((FilterType) band.type, displaySampleRate, watcher.value (band.freq),
                                     band.q >= 0 ? watcher.value (band.q) : 0.7071, watcher.value (band.gain));
        total += magnitudeDb (k, freq);
    }
    return (float) total;
}

juce::Point<float> EqGraph::nodePosition (int band) const
{
    const float f = watcher.value (bands[(size_t) band].freq);
    const float y = juce::jlimit (5.0f, (float) getHeight() - 5.0f, yForDb (responseDb (f)));
    return { xForFreq (f), y };
}

int EqGraph::bandAt (juce::Point<float> p) const
{
    int best = -1;
    float bestDistance = 12.0f;
    for (int i = 0; i < (int) bands.size(); ++i)
    {
        const float d = nodePosition (i).getDistanceFrom (p);
        if (d < bestDistance)
        {
            bestDistance = d;
            best = i;
        }
    }
    return best;
}

void EqGraph::setHovered (int band)
{
    if (hovered != band)
    {
        hovered = band;
        setMouseCursor (band >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }
}

void EqGraph::mouseMove (const juce::MouseEvent& e) { setHovered (bandAt (e.position)); }
void EqGraph::mouseExit (const juce::MouseEvent&) { if (dragging < 0) setHovered (-1); }

void EqGraph::mouseDown (const juce::MouseEvent& e)
{
    dragging = bandAt (e.position);
    if (dragging < 0)
        return;

    watcher.attachment (bands[(size_t) dragging].freq).beginGesture();
    watcher.attachment (bands[(size_t) dragging].gain).beginGesture();
}

void EqGraph::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging < 0)
        return;

    const auto& band = bands[(size_t) dragging];
    const auto& freqRange = watcher.parameter (band.freq).getNormalisableRange();
    const auto& gainRange = watcher.parameter (band.gain).getNormalisableRange();

    const float f = freqRange.snapToLegalValue (juce::jlimit (freqRange.start, freqRange.end, freqForX (e.position.x)));
    const float db = gainRange.snapToLegalValue (juce::jlimit (gainRange.start, gainRange.end, dbForY (e.position.y)));

    watcher.attachment (band.freq).setValueAsPartOfGesture (f);
    watcher.attachment (band.gain).setValueAsPartOfGesture (db);
}

void EqGraph::mouseUp (const juce::MouseEvent& e)
{
    if (dragging >= 0)
    {
        watcher.attachment (bands[(size_t) dragging].freq).endGesture();
        watcher.attachment (bands[(size_t) dragging].gain).endGesture();
    }
    dragging = -1;
    setHovered (bandAt (e.position));
}

void EqGraph::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int band = bandAt (e.position);
    if (band >= 0)
        watcher.attachment (bands[(size_t) band].gain).setValueAsCompleteGesture (0.0f);
}

void EqGraph::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    const int band = bandAt (e.position);
    if (band < 0 || bands[(size_t) band].q < 0)
    {
        Component::mouseWheelMove (e, wheel);
        return;
    }

    const int slot = bands[(size_t) band].q;
    const auto& range = watcher.parameter (slot).getNormalisableRange();
    const float q = watcher.value (slot) * std::exp (wheel.deltaY * (wheel.isReversed ? -1.5f : 1.5f));
    watcher.attachment (slot).setValueAsCompleteGesture (juce::jlimit (range.start, range.end, q));
}

void EqGraph::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    fillWell (g, b, 10.0f);

    const float w = b.getWidth(), h = b.getHeight();
    const bool enabled = watcher.value (on) > 0.5f;
    const auto colour = enabled ? colours::accent : colours::inactive;

    // Grid
    g.setColour (colours::grid);
    const auto labelFont = juce::SharedResourcePointer<Fonts>()->regular (10.0f);
    for (auto [f, text] : { std::pair { 100.0f, "100" }, std::pair { 1000.0f, "1k" }, std::pair { 10000.0f, "10k" } })
    {
        const float x = xForFreq (f);
        g.setColour (colours::grid);
        g.fillRect (x, 0.0f, 1.0f, h);
        drawText (g, text, { x + 4.0f, h - 16.0f, 40.0f, 12.0f }, labelFont, colours::textFaint);
    }

    g.setColour (colours::grid);
    g.drawDashedLine ({ 0.0f, yForDb (6.0f), w, yForDb (6.0f) }, dashes, 2, 1.0f);
    g.drawDashedLine ({ 0.0f, yForDb (-6.0f), w, yForDb (-6.0f) }, dashes, 2, 1.0f);
    g.setColour (colours::track);
    g.fillRect (0.0f, yForDb (0.0f), w, 1.0f);

    // Response
    juce::Path curve;
    const int steps = 160;
    for (int i = 0; i <= steps; ++i)
    {
        const float x = w * (float) i / (float) steps;
        const juce::Point<float> p (x, yForDb (responseDb (freqForX (x))));
        i == 0 ? curve.startNewSubPath (p) : curve.lineTo (p);
    }

    auto area = curve;
    area.lineTo (w, yForDb (0.0f));
    area.lineTo (0.0f, yForDb (0.0f));
    area.closeSubPath();

    g.setColour (colour.withAlpha (0.14f));
    g.fillPath (area);
    g.setColour (colour);
    g.strokePath (curve, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved));

    // Nodes
    for (int i = 0; i < (int) bands.size(); ++i)
    {
        const auto p = nodePosition (i);

        if (i == hovered || i == dragging)
        {
            g.setColour (colour.withAlpha (0.3f));
            g.fillEllipse (juce::Rectangle<float> (20.0f, 20.0f).withCentre (p));
        }

        g.setColour (colour);
        g.fillEllipse (juce::Rectangle<float> (10.0f, 10.0f).withCentre (p));
        g.setColour (colours::well);
        g.drawEllipse (juce::Rectangle<float> (12.0f, 12.0f).withCentre (p), 2.0f);
    }
}

//==============================================================================
CompressorGraph::CompressorGraph (APVTS& state)
    : watcher (state, [this] { repaint(); }),
      on (watcher.watch (id::compOn)),
      threshold (watcher.watch (id::compThresh)),
      ratio (watcher.watch (id::compRatio)),
      knee (watcher.watch (id::compKnee))
{
    setInterceptsMouseClicks (false, false);
}

void CompressorGraph::setGainReduction (float db)
{
    if (std::abs (db - reduction) > 0.05f)
    {
        reduction = db;
        repaint();
    }
}

void CompressorGraph::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    fillWell (g, b, 10.0f);

    constexpr float pad = 5.0f;
    const float size = std::min (b.getWidth(), b.getHeight()) - 2.0f * pad;
    const auto px = [&] (float db) { return pad + (db + 60.0f) / 60.0f * size; };
    const auto py = [&] (float db) { return pad + size - (db + 60.0f) / 60.0f * size; };

    const float thr = watcher.value (threshold), r = watcher.value (ratio), k = watcher.value (knee);
    const bool enabled = watcher.value (on) > 0.5f;
    const auto gain = [&] (float in) { return enabled ? Compressor::gainComputer (in - thr, r, k) : 0.0f; };

    g.setColour (colours::track);
    g.drawDashedLine ({ px (-60.0f), py (-60.0f), px (0.0f), py (0.0f) }, dashes, 2, 1.0f);
    const float dashesShort[] { 3.0f, 3.0f };
    g.drawDashedLine ({ px (thr), pad, px (thr), pad + size }, dashesShort, 2, 1.0f);

    juce::Path curve;
    for (float in = -60.0f; in <= 0.001f; in += 0.5f)
    {
        const juce::Point<float> p (px (in), py (in + gain (in)));
        in <= -60.0f ? curve.startNewSubPath (p) : curve.lineTo (p);
    }

    g.setColour (enabled ? colours::accent : colours::inactive);
    g.strokePath (curve, juce::PathStrokeType (2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Operating point: the input level whose static gain equals the measured reduction.
    if (enabled && reduction < -0.05f)
    {
        float lo = thr - 0.5f * k, hi = 30.0f;
        for (int i = 0; i < 30; ++i)
        {
            const float mid = 0.5f * (lo + hi);
            (gain (mid) > reduction ? lo : hi) = mid;
        }

        const float in = std::min (0.0f, 0.5f * (lo + hi));
        const auto p = juce::Point<float> (px (in), py (in + gain (in)));
        g.setColour (colours::text);
        g.fillEllipse (juce::Rectangle<float> (10.0f, 10.0f).withCentre (p));
        g.setColour (colours::well);
        g.drawEllipse (juce::Rectangle<float> (12.0f, 12.0f).withCentre (p), 2.0f);
    }
}
} // namespace koe::ui
