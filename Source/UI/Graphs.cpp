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

/** Display background and frame; clips further drawing to the inside. Returns the inside. */
juce::Rectangle<float> fillDisplay (juce::Graphics& g, const juce::Component& c, const kotoba::Palette& p)
{
    const auto inner = kotoba::display::paintBackground (g, c.getLocalBounds().toFloat(), p);
    g.reduceClipRegion (inner.toNearestInt());
    return inner;
}

/** Proportion (0..1, top to bottom) of a y position inside an area, for kotoba::display::GridLine. */
float proportionY (juce::Rectangle<float> area, float y) { return (y - area.getY()) / area.getHeight(); }

juce::String signedLabel (int db)
{
    if (db > 0)
        return "+" + juce::String (db);
    return fmt::number (db, 0);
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
    const auto& p = kotoba::paletteFor (*this);
    const auto area = fillDisplay (g, *this, p);

    const float w = area.getWidth(), h = area.getHeight();
    const auto x = [&] (double f) { return area.getX() + kotoba::display::frequencyToProportion ((float) f) * w; };
    const auto y = [&] (double db) { return area.getY() + (float) (12.0 + std::min (36.0, -db) / 36.0 * (h - 16.0)); };

    // Narrow display: legends on 100 and 1k only (10k would be cut at the right edge).
    auto freqLines = kotoba::display::frequencyGrid();
    for (auto& line : freqLines)
        if (line.label == "10k")
            line.label = {};

    std::vector<kotoba::display::GridLine> dbLines;
    for (int db : { 0, -12, -24 })
        dbLines.push_back ({ proportionY (area, y (db)), {}, db == 0 });
    kotoba::display::paintGrid (g, area, freqLines, dbLines, p, kotoba::fontFor (*this, kotoba::type::valueSm));

    const double fc = watcher.value (freq);
    const int order = watcher.value (slope) > 0.5f ? 8 : 4; // |H|^2 = x^n / (1 + x^n)
    const bool enabled = watcher.value (on) > 0.5f;

    // Cutoff
    g.setColour (p.line);
    g.drawDashedLine ({ x (fc), area.getY(), x (fc), area.getBottom() }, dashes, 2, 1.0f);

    juce::Path curve;
    for (int i = 0; i <= 120; ++i)
    {
        const double f = 20.0 * std::pow (10.0, 3.0 * i / 120.0);
        const double xn = std::pow (f / fc, order);
        const double db = enabled ? 10.0 * std::log10 (xn / (1.0 + xn)) : 0.0;
        const juce::Point<float> pt (x (f), y (db));
        i == 0 ? curve.startNewSubPath (pt) : curve.lineTo (pt);
    }

    kotoba::display::paintCurve (g, curve, p, area.getBottom(), ! enabled);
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
    setTitle ("Equalizer curve");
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
    const float y = juce::jlimit (9.0f, (float) getHeight() - 9.0f, yForDb (responseDb (f)));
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
    const auto& p = kotoba::paletteFor (*this);
    const auto area = fillDisplay (g, *this, p);
    const auto labelFont = kotoba::fontFor (*this, kotoba::type::valueSm);
    const bool enabled = watcher.value (on) > 0.5f;

    // Grid: decades, and +12 .. -12 dB every 6 dB
    std::vector<kotoba::display::GridLine> dbLines;
    for (int db : { 12, 6, 0, -6, -12 })
        dbLines.push_back ({ proportionY (area, yForDb ((float) db)), std::abs (db) == 6 || db == 0 ? signedLabel (db) : juce::String(),
                             db == 0 });
    kotoba::display::paintGrid (g, area, kotoba::display::frequencyGrid(), dbLines, p, labelFont);

    // Response
    juce::Path curve;
    const float w = (float) getWidth();
    const int steps = 160;
    for (int i = 0; i <= steps; ++i)
    {
        const float x = w * (float) i / (float) steps;
        const juce::Point<float> pt (x, yForDb (responseDb (freqForX (x))));
        i == 0 ? curve.startNewSubPath (pt) : curve.lineTo (pt);
    }
    kotoba::display::paintCurve (g, curve, p, yForDb (0.0f), ! enabled);

    // Handles: L (low shelf), 1, 2 (mids), H (high shelf)
    static constexpr const char* labels[] { "L", "1", "2", "H" };
    for (int i = 0; i < (int) bands.size(); ++i)
        kotoba::display::paintHandle (g, nodePosition (i), p, i == hovered || i == dragging, labels[i], labelFont);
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
    const auto& p = kotoba::paletteFor (*this);
    const auto area = fillDisplay (g, *this, p);

    constexpr float pad = 6.0f;
    const float size = std::min (area.getWidth(), area.getHeight()) - 2.0f * pad;
    const float x0 = area.getX() + pad, y0 = area.getY() + pad;
    const auto px = [&] (float db) { return x0 + (db + 60.0f) / 60.0f * size; };
    const auto py = [&] (float db) { return y0 + size - (db + 60.0f) / 60.0f * size; };

    // Grid every 12 dB
    std::vector<kotoba::display::GridLine> verticals, horizontals;
    for (int db : { -48, -36, -24, -12 })
    {
        verticals.push_back ({ (px ((float) db) - area.getX()) / area.getWidth(), {} });
        horizontals.push_back ({ proportionY (area, py ((float) db)), {} });
    }
    kotoba::display::paintGrid (g, area, verticals, horizontals, p, kotoba::fontFor (*this, kotoba::type::valueSm));

    const float thr = watcher.value (threshold), r = watcher.value (ratio), k = watcher.value (knee);
    const bool enabled = watcher.value (on) > 0.5f;
    const auto gain = [&] (float in) { return enabled ? Compressor::gainComputer (in - thr, r, k) : 0.0f; };

    // 1:1 reference and threshold
    g.setColour (p.line);
    g.drawDashedLine ({ px (-60.0f), py (-60.0f), px (0.0f), py (0.0f) }, dashes, 2, 1.0f);
    const float dashesShort[] { 3.0f, 3.0f };
    g.drawDashedLine ({ px (thr), y0, px (thr), y0 + size }, dashesShort, 2, 1.0f);

    juce::Path curve;
    for (float in = -60.0f; in <= 0.001f; in += 0.5f)
    {
        const juce::Point<float> pt (px (in), py (in + gain (in)));
        in <= -60.0f ? curve.startNewSubPath (pt) : curve.lineTo (pt);
    }
    kotoba::display::paintCurve (g, curve, p, std::nanf (""), ! enabled);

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
        kotoba::display::paintHandle (g, { px (in), py (in + gain (in)) }, p, true);
    }
}
} // namespace koe::ui
