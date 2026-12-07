#include "PluginEditor.h"
#include "UI/Widgets.h"
#include "UI/Graphs.h"

using namespace koe::ui;
namespace id = koe::id;
using Size = Knob::Size;

namespace
{
juce::String signedDb (double v) { return fmt::db (v, 1, true); }
juce::String db1 (double v) { return fmt::db (v, 1); }
juce::String gateRangeText (double v) { return v <= -79.9 ? u8 ("−∞ dB") : fmt::dbCompact (v); }

/** Meter ballistics: instant rise, ~22 dB/s fall, 1.5 s peak hold. */
struct Ballistics
{
    float level = -100.0f, peak = -100.0f;
    double peakTime = 0.0;

    void update (float db, double now)
    {
        db = std::max (-100.0f, db);
        level = db > level ? db : std::max (db, level - 0.75f);

        if (db >= peak)
        {
            peak = db;
            peakTime = now;
        }
        else if (now - peakTime > 1.5)
        {
            peak = std::max (level, peak - 1.0f);
        }
    }
};

/** Gain reduction display: instant attack, smooth release. */
float smoothReduction (float shown, float measured)
{
    return measured < shown ? measured : shown + (measured - shown) * 0.25f;
}
} // namespace

//==============================================================================
class KoeAudioProcessorEditor::Content : public juce::Component, private juce::Timer
{
public:
    explicit Content (KoeAudioProcessor& p)
        : proc (p), state (p.apvts)
    {
        setOpaque (true);

        for (auto* c : std::initializer_list<juce::Component*> {
                 &creditsButton, &rateChip, &latencyChip,
                 &source, &trim, &inputMeter,
                 &hpfOn, &hpfFreq, &hpfSlope, &hpfGraph,
                 &dnOn, &dnMix, &voice,
                 &gateOn, &gateState, &gateThresh, &gateRange, &gateAttack, &gateHold, &gateRelease,
                 &eqOn, &eqGraph, &eqLow, &eqMid1, &eqMid2, &eqHigh,
                 &compOn, &compGraph, &compThresh, &compRatio, &compMakeup, &compAttack, &compRelease, &compKnee, &compMeter,
                 &toneLow, &toneMid, &toneAir,
                 &dsOn, &dsFreq, &dsThresh, &dsRange, &dsReduction,
                 &limOn, &outGain, &limCeiling, &outMeter, &limMeter })
            addAndMakeVisible (c);

        inputMeter.setScale (true);
        compMeter.setCaption ("RG");
        compMeter.setReductionRange (18.0f);
        outMeter.setCaption ("Sortie");
        limMeter.setCaption ("Lim.");
        limMeter.setReductionRange (12.0f);

        toneLow.setCaption ("Shelf 120 Hz");
        toneMid.setCaption ("1,6 kHz + saturation");
        toneAir.setCaption ("Shelf 10 kHz");

        eqGraph.onBandsChanged = [this] { updateEqCaptions(); };
        updateEqCaptions();

        creditsButton.onClick = [this] { credits.setVisible (true); credits.toFront (false); };
        addChildComponent (credits);

        defineCards();
        refresh();
        startTimerHz (30);
    }

    ~Content() override { stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        // The soft shadows are costly and this is repainted under every meter
        // update: render the static background once per pixel scale and blit it.
        const float pixelScale = g.getInternalContext().getPhysicalPixelScaleFactor();

        if (! background.isValid() || std::abs (pixelScale - backgroundScale) > 0.001f)
        {
            backgroundScale = pixelScale;
            background = juce::Image (juce::Image::RGB, juce::roundToInt ((float) getWidth() * pixelScale),
                                      juce::roundToInt ((float) getHeight() * pixelScale), true);
            juce::Graphics bg (background);
            bg.addTransform (juce::AffineTransform::scale (pixelScale));
            paintBackground (bg);
        }

        g.drawImageTransformed (background, juce::AffineTransform::scale (1.0f / backgroundScale));
    }

    void paintBackground (juce::Graphics& g) const
    {
        g.fillAll (colours::surface);

        // Header: logo, name, tagline
        const juce::Rectangle<float> logo (24.0f, 34.0f, 44.0f, 44.0f);
        neo::raised (g, neo::rounded (logo, 12.0f), 4.0f, colours::accent);
        drawText (g, u8 ("声"), logo.translated (0.0f, -1.0f), fonts->kanji (24.0f), colours::background, juce::Justification::centred);
        drawText (g, "Koe", { 82.0f, 33.0f, 200.0f, 30.0f }, fonts->display (26.0f), colours::text);
        drawText (g, "Channel strip vocal", { 82.0f, 62.0f, 200.0f, 16.0f }, fonts->regular (12.0f), colours::textDim);

        // All shadows first, so no card's shadow falls on a neighbour.
        for (const auto& card : cards)
            neo::raisedShadows (g, neo::rounded (card.bounds.toFloat(), 18.0f), 7.0f);

        for (const auto& card : cards)
            paintCard (g, card);

        // Static labels inside cards
        drawText (g, "Source", label (cards[0], 0), fonts->regular (11.0f), colours::textDim);
        drawText (g, "Pente", slopeLabel, fonts->regular (11.0f), colours::textDim);
    }

    void resized() override
    {
        background = {}; // the static labels below move with the layout

        // Header chips (right aligned)
        layoutChips();
        credits.setBounds (getLocalBounds());

        // 01 Input
        {
            const auto c = contentArea (cards[0]);
            source.setBounds (c.getX(), c.getY() + 20, c.getWidth(), 38);
            trim.setBounds (c.getX(), c.getBottom() - 104, 84, 104);
            const auto m = inputMeter.preferredSize();
            inputMeter.setBounds (c.getRight() - m.getWidth(), c.getBottom() - m.getHeight(), m.getWidth(), m.getHeight());
        }

        // 02 High-pass
        {
            const auto& card = cards[1];
            const auto c = contentArea (card);
            hpfOn.setBounds (toggleArea (card));
            hpfFreq.setBounds (c.getX(), c.getY(), 84, 104);
            slopeLabel = juce::Rectangle<int> (c.getX() + 100, c.getY() + 8, c.getWidth() - 100, 14).toFloat();
            hpfSlope.setBounds (c.getX() + 100, c.getY() + 28, c.getWidth() - 100, 67);
            hpfGraph.setBounds (c.getX(), c.getY() + 118, c.getWidth(), 56);
        }

        // 03 Denoiser
        {
            const auto& card = cards[2];
            const auto c = contentArea (card);
            dnOn.setBounds (toggleArea (card));
            dnMix.setBounds (c.getCentreX() - 42, c.getY(), 84, 104);
            voice.setBounds (c.getX(), c.getY() + 118, c.getWidth(), HorizontalBar::height);
        }

        // 04 Gate
        {
            const auto& card = cards[3];
            const auto c = contentArea (card);
            gateOn.setBounds (toggleArea (card));
            gateState.setBounds (afterTitle (card, 0), card.bounds.getY() + 20, 70, 16);
            gateThresh.setBounds (c.getX() + 18, c.getY(), 84, 104);
            gateRange.setBounds (c.getX() + 137, c.getY(), 84, 104);

            const int w = (c.getWidth() - 12) / 3;
            gateAttack.setBounds (c.getX(), c.getY() + 118, w, 41);
            gateHold.setBounds (c.getX() + w + 6, c.getY() + 118, w, 41);
            gateRelease.setBounds (c.getRight() - w, c.getY() + 118, w, 41);
        }

        // 05 EQ
        {
            const auto& card = cards[4];
            const auto c = contentArea (card);
            eqOn.setBounds (toggleArea (card));
            eqGraph.setBounds (c.getX(), c.getY(), c.getWidth(), 104);

            const int w = (c.getWidth() - 3 * 8) / 4;
            int x = c.getX();
            for (auto* k : { &eqLow, &eqMid1, &eqMid2, &eqHigh })
            {
                k->setBounds (x, c.getY() + 118, w, Knob::preferredSize (Size::small, true).getHeight());
                x += w + 8;
            }
        }

        // 06 Compressor
        {
            const auto& card = cards[5];
            const auto c = contentArea (card);
            compOn.setBounds (toggleArea (card));
            compGraph.setBounds (c.getX(), c.getY() + (c.getHeight() - 170) / 2, 170, 170);

            const auto m = compMeter.preferredSize();
            compMeter.setBounds (c.getRight() - m.getWidth(), c.getY() + (c.getHeight() - m.getHeight()) / 2, m.getWidth(), m.getHeight());

            const int gridW = 3 * 68 + 2 * 12, gridH = 2 * 88 + 12;
            const int gx = c.getX() + 170 + (c.getWidth() - 170 - gridW - m.getWidth()) / 2;
            const int gy = c.getY() + (c.getHeight() - gridH) / 2;
            std::array<Knob*, 6> grid { &compThresh, &compRatio, &compMakeup, &compAttack, &compRelease, &compKnee };
            for (int i = 0; i < 6; ++i)
                grid[(size_t) i]->setBounds (gx + (i % 3) * 80, gy + (i / 3) * 100, 68, 88);
        }

        // 07 Tone
        {
            const auto c = contentArea (cards[6]);
            const int w = c.getWidth() / 3;
            const int h = Knob::preferredSize (Size::large, true).getHeight();
            int x = c.getX();
            for (auto* k : { &toneLow, &toneMid, &toneAir })
            {
                k->setBounds (x, c.getY() + (c.getHeight() - h) / 2, w, h);
                x += w;
            }
        }

        // 08 De-esser
        {
            const auto& card = cards[7];
            const auto c = contentArea (card);
            dsOn.setBounds (toggleArea (card));
            dsFreq.setBounds (c.getX(), c.getY(), 68, 88);
            dsThresh.setBounds (c.getCentreX() - 34, c.getY(), 68, 88);
            dsRange.setBounds (c.getRight() - 68, c.getY(), 68, 88);
            dsReduction.setBounds (c.getX(), c.getBottom() - HorizontalBar::height, c.getWidth(), HorizontalBar::height);
        }

        // 09 Output
        {
            const auto& card = cards[8];
            const auto c = contentArea (card);
            limOn.setBounds (toggleArea (card));
            outGain.setBounds (c.getX(), c.getY(), 68, 88);
            limCeiling.setBounds (c.getX(), c.getY() + 98, 68, 88);

            const auto m = outMeter.preferredSize();
            const int y = c.getY() + (c.getHeight() - m.getHeight()) / 2;
            limMeter.setBounds (c.getRight() - m.getWidth(), y, m.getWidth(), m.getHeight());
            outMeter.setBounds (limMeter.getX() - 14 - m.getWidth(), y, m.getWidth(), m.getHeight());
        }
    }

private:
    struct Card
    {
        juce::Rectangle<int> bounds;
        juce::String index, title;
        juce::String note;      // muted text right after the title
        juce::String rightNote; // muted text on the right of the header
        bool tinted = false;
        bool hasToggle = true;
    };

    //==========================================================================
    void defineCards()
    {
        // 4 columns of 271 px, 16 px gaps; rows of 248 / 296 / 256 px.
        constexpr int x0 = 24, x1 = 311, x2 = 598, x3 = 885, col = 271, wide = 558;
        constexpr int y0 = 108, y1 = 372, y2 = 684;

        const auto card = [] (juce::Rectangle<int> bounds, const char* index, const juce::String& title,
                              const juce::String& note = {}, const juce::String& rightNote = {},
                              bool tinted = false, bool hasToggle = true)
        {
            return Card { bounds, index, title, note, rightNote, tinted, hasToggle };
        };

        cards[0] = card ({ x0, y0, col, 248 }, "01", u8 ("Entrée"), {}, {}, false, false);
        cards[1] = card ({ x1, y0, col, 248 }, "02", u8 ("Coupe-bas"));
        cards[2] = card ({ x2, y0, col, 248 }, "03", u8 ("Débruiteur"), "RNNoise");
        cards[3] = card ({ x3, y0, col, 248 }, "04", "Gate");
        cards[4] = card ({ x0, y1, wide, 296 }, "05", u8 ("Égaliseur"));
        cards[5] = card ({ x2, y1, wide, 296 }, "06", "Compresseur");
        cards[6] = card ({ x0, y2, wide, 256 }, "07", "Couleur", {}, "0 % = transparent", true, false);
        cards[7] = card ({ x2, y2, col, 256 }, "08", "De-esser");
        cards[8] = card ({ x3, y2, col, 256 }, "09", "Sortie", {}, "Limiteur");
    }

    static juce::Rectangle<int> contentArea (const Card& card)
    {
        auto r = card.bounds.reduced (16);
        r.removeFromTop (24 + 14);
        return r;
    }

    static juce::Rectangle<int> toggleArea (const Card& card)
    {
        return { card.bounds.getRight() - 16 - PowerToggle::width, card.bounds.getY() + 16, PowerToggle::width, PowerToggle::height };
    }

    static juce::Rectangle<float> label (const Card& card, int offsetY)
    {
        const auto c = contentArea (card);
        return juce::Rectangle<int> (c.getX(), c.getY() + offsetY, c.getWidth(), 14).toFloat();
    }

    /** x position right after the card's title (+ 8 px). */
    int afterTitle (const Card& card, int extra) const
    {
        const float indexW = textWidth (fonts->regular (11.0f), card.index);
        const float titleW = textWidth (fonts->semiBold (14.0f), card.title);
        return card.bounds.getX() + 16 + (int) std::ceil (indexW + 8.0f + titleW + 8.0f) + extra;
    }

    void paintCard (juce::Graphics& g, const Card& card) const
    {
        const auto b = card.bounds.toFloat();
        neo::raisedFill (g, neo::rounded (b, 18.0f),
                         card.tinted ? colours::surface.interpolatedWith (colours::accent, 0.07f) : colours::surface);

        if (card.tinted)
        {
            g.setColour (colours::accent.withAlpha (0.25f));
            g.drawRoundedRectangle (b.reduced (0.5f), 18.0f, 1.0f);
        }

        const float headY = b.getY() + 16.0f;
        float x = b.getX() + 16.0f;

        const auto indexFont = fonts->regular (11.0f);
        drawText (g, card.index, { x, headY + 2.0f, 30.0f, 24.0f }, indexFont, colours::textFaint);
        x += textWidth (indexFont, card.index) + 8.0f;

        const auto titleFont = fonts->semiBold (14.0f);
        drawText (g, card.title, { x, headY, 300.0f, 24.0f }, titleFont, colours::text);
        x += textWidth (titleFont, card.title) + 8.0f;

        if (card.note.isNotEmpty())
            drawText (g, card.note, { x, headY + 1.5f, 120.0f, 24.0f }, fonts->regular (11.0f), colours::textDim);

        if (card.rightNote.isNotEmpty())
        {
            const float right = b.getRight() - 16.0f - (card.hasToggle ? (float) PowerToggle::width + 8.0f : 0.0f);
            drawText (g, card.rightNote, { right - 200.0f, headY, 200.0f, 24.0f }, fonts->regular (11.0f), colours::textDim,
                      juce::Justification::centredRight);
        }
    }

    void layoutChips()
    {
        const int y = 24 + (64 - 32) / 2;
        const int creditsW = creditsButton.getIdealWidth() + 8;
        creditsButton.setBounds (1160 - creditsW, y - 4, creditsW, 40); // 4 px of shadow room around the pill

        int right = creditsButton.getX() + 4 - 8; // pill edge, then the usual 8 px gap

        if (latencyChip.isVisible())
        {
            const int latencyW = latencyChip.getIdealWidth();
            latencyChip.setBounds (right - latencyW, y, latencyW, 32);
            right = latencyChip.getX() - 8;
        }

        const int rateW = rateChip.getIdealWidth();
        rateChip.setBounds (right - rateW, y, rateW, 32);
    }

    void updateEqCaptions()
    {
        const auto mid = [this] (int band)
        {
            return fmt::hz (eqGraph.getFrequency (band)) + u8 (" · ") + fmt::q (eqGraph.getQ (band));
        };
        eqLow.setCaption (fmt::hz (eqGraph.getFrequency (0)));
        eqMid1.setCaption (mid (1));
        eqMid2.setCaption (mid (2));
        eqHigh.setCaption (fmt::hz (eqGraph.getFrequency (3)));
    }

    bool isOn (const char* paramId) const { return state.getRawParameterValue (paramId)->load() > 0.5f; }

    //==========================================================================
    void timerCallback() override { refresh(); }

    void refresh()
    {
        const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;

        // Dim the controls of modules that are switched off.
        const bool hpf = isOn (id::hpfOn), dn = isOn (id::dnOn), gate = isOn (id::gateOn), eq = isOn (id::eqOn);
        const bool comp = isOn (id::compOn), ds = isOn (id::dsOn), lim = isOn (id::limOn);

        hpfFreq.setActive (hpf);
        dnMix.setActive (dn);
        for (auto* k : { &gateThresh, &gateRange })
            k->setActive (gate);
        for (auto* v : { &gateAttack, &gateHold, &gateRelease })
            v->setActive (gate);
        for (auto* k : { &eqLow, &eqMid1, &eqMid2, &eqHigh })
            k->setActive (eq);
        for (auto* k : { &compThresh, &compRatio, &compMakeup, &compAttack, &compRelease, &compKnee })
            k->setActive (comp);
        for (auto* k : { &dsFreq, &dsThresh, &dsRange })
            k->setActive (ds);
        limCeiling.setActive (lim);

        // Level meters
        input.update (koe::gainToDb (proc.takeInputPeak()), now);
        output.update (koe::gainToDb (proc.takeOutputPeak()), now);
        inputMeter.setValues (input.level, input.peak);
        outMeter.setCeiling (lim ? std::optional<float> (state.getRawParameterValue (id::limCeiling)->load()) : std::nullopt);
        outMeter.setValues (output.level, output.peak);

        // Gain reduction
        compShown = comp ? smoothReduction (compShown, proc.getCompressorReductionDb()) : 0.0f;
        dsShown = ds ? smoothReduction (dsShown, proc.getDeEsserReductionDb()) : 0.0f;
        limShown = lim ? smoothReduction (limShown, proc.getLimiterReductionDb()) : 0.0f;
        compMeter.setValues (compShown);
        compGraph.setGainReduction (compShown);
        limMeter.setValues (limShown);

        const float dsRangeDb = state.getRawParameterValue (id::dsRange)->load();
        dsReduction.setValue (dsRangeDb < -0.01f ? dsShown / dsRangeDb : 0.0f, fmt::db (dsShown, 1));

        // Denoiser voice probability
        const bool denoising = dn && proc.isDenoiserAvailable();
        voiceShown = denoising ? voiceShown + (proc.getVoiceProbability() - voiceShown) * 0.3f : 0.0f;
        voice.setValue (voiceShown, denoising ? fmt::percent (voiceShown * 100.0f) : u8 ("—"));

        // Gate state
        gateState.setState (! gate ? GateIndicator::State::off
                                   : (proc.isGateOpen() ? GateIndicator::State::open : GateIndicator::State::closed));

        updateChips (dn);
    }

    void updateChips (bool denoiserOn)
    {
        const double sr = proc.getSampleRate();
        juce::String rateText, latencyText;
        std::optional<juce::Colour> dot;

        if (sr <= 0.0)
        {
            rateText = "Audio inactif";
        }
        else
        {
            const double khz = sr / 1000.0;
            const auto rate = fmt::number (khz, std::abs (khz - std::round (khz)) < 0.01 ? 0 : 1) + " kHz";

            if (! proc.isDenoiserAvailable())
            {
                rateText = rate + u8 (" · débruiteur : 48 kHz requis");
                dot = colours::accent;
            }
            else
            {
                rateText = rate + (denoiserOn ? u8 (" · débruiteur actif") : u8 (" · débruiteur coupé"));
                dot = denoiserOn ? colours::meter : colours::textFaint;
            }

            latencyText = "Latence " + fmt::number (proc.getLatencySamples() * 1000.0 / sr, 0) + " ms";
        }

        if (rateText != shownRate || latencyText != shownLatency || dot != shownDot)
        {
            shownRate = rateText;
            shownLatency = latencyText;
            shownDot = dot;
            rateChip.setContent (rateText, dot, colours::text);
            latencyChip.setContent (latencyText, std::nullopt, colours::textDim);
            latencyChip.setVisible (latencyText.isNotEmpty());
            layoutChips();
        }
    }

    //==========================================================================
    KoeAudioProcessor& proc;
    juce::AudioProcessorValueTreeState& state;
    juce::SharedResourcePointer<Fonts> fonts;
    std::array<Card, 9> cards;
    juce::Rectangle<float> slopeLabel;
    juce::Image background;
    float backgroundScale = 0.0f;

    // Header
    StatusChip rateChip, latencyChip;
    PillButton creditsButton { u8 ("Crédits") };
    CreditsPanel credits;

    // 01 Input
    SegmentedControl source { state, id::inSource, { "L", "R", "L+R" }, false, SegmentedControl::Style::accent };
    Knob trim { state, id::inTrim, "Trim", Size::medium, signedDb, true };
    VerticalMeter inputMeter { VerticalMeter::Mode::level, 10.0f, 84.0f, colours::meter };

    // 02 High-pass
    PowerToggle hpfOn { state, id::hpfOn, u8 ("Coupe-bas") };
    Knob hpfFreq { state, id::hpfFreq, u8 ("Fréquence"), Size::medium, fmt::hz };
    SegmentedControl hpfSlope { state, id::hpfSlope, { "12 dB/oct", "24 dB/oct" }, true, SegmentedControl::Style::neutral };
    HighPassGraph hpfGraph { state };

    // 03 Denoiser
    PowerToggle dnOn { state, id::dnOn, u8 ("Débruiteur") };
    Knob dnMix { state, id::dnMix, "Mix", Size::medium, fmt::percent };
    HorizontalBar voice { u8 ("Voix détectée"), colours::meter };

    // 04 Gate
    PowerToggle gateOn { state, id::gateOn, "Gate" };
    GateIndicator gateState;
    Knob gateThresh { state, id::gateThresh, "Seuil", Size::medium, fmt::dbCompact };
    Knob gateRange { state, id::gateRange, "Plage", Size::medium, gateRangeText };
    ValueBox gateAttack { state, id::gateAttack, "Attaque", fmt::ms };
    ValueBox gateHold { state, id::gateHold, "Maintien", fmt::ms };
    ValueBox gateRelease { state, id::gateRelease, u8 ("Relâche"), fmt::ms };

    // 05 EQ
    PowerToggle eqOn { state, id::eqOn, u8 ("Égaliseur") };
    EqGraph eqGraph { state };
    Knob eqLow { state, id::eqLowGain, "Grave", Size::small, signedDb, true };
    Knob eqMid1 { state, id::eqMid1Gain, u8 ("Médium 1"), Size::small, signedDb, true };
    Knob eqMid2 { state, id::eqMid2Gain, u8 ("Médium 2"), Size::small, signedDb, true };
    Knob eqHigh { state, id::eqHighGain, "Aigu", Size::small, signedDb, true };

    // 06 Compressor
    PowerToggle compOn { state, id::compOn, "Compresseur" };
    CompressorGraph compGraph { state };
    Knob compThresh { state, id::compThresh, "Seuil", Size::small, fmt::dbCompact };
    Knob compRatio { state, id::compRatio, "Ratio", Size::small, fmt::ratio };
    Knob compMakeup { state, id::compMakeup, "Gain", Size::small, signedDb, true };
    Knob compAttack { state, id::compAttack, "Attaque", Size::small, fmt::ms };
    Knob compRelease { state, id::compRelease, u8 ("Relâche"), Size::small, fmt::ms };
    Knob compKnee { state, id::compKnee, "Genou", Size::small, fmt::dbCompact };
    VerticalMeter compMeter { VerticalMeter::Mode::reduction, 10.0f, 168.0f, colours::accent };

    // 07 Tone
    Knob toneLow { state, id::toneLow, "Low End", Size::large, fmt::percent };
    Knob toneMid { state, id::toneMid, "Mid Drive", Size::large, fmt::percent };
    Knob toneAir { state, id::toneAir, "Air", Size::large, fmt::percent };

    // 08 De-esser
    PowerToggle dsOn { state, id::dsOn, "De-esser" };
    Knob dsFreq { state, id::dsFreq, u8 ("Fréquence"), Size::small, fmt::hz };
    Knob dsThresh { state, id::dsThresh, "Seuil", Size::small, fmt::dbCompact };
    Knob dsRange { state, id::dsRange, "Plage", Size::small, fmt::dbCompact };
    HorizontalBar dsReduction { u8 ("Réduction"), colours::accent };

    // 09 Output
    PowerToggle limOn { state, id::limOn, "Limiteur" };
    Knob outGain { state, id::outGain, "Gain", Size::small, signedDb, true };
    Knob limCeiling { state, id::limCeiling, "Plafond", Size::small, db1 };
    VerticalMeter outMeter { VerticalMeter::Mode::level, 12.0f, 144.0f, colours::meter };
    VerticalMeter limMeter { VerticalMeter::Mode::reduction, 12.0f, 144.0f, colours::accent };

    // Display state
    Ballistics input, output;
    float compShown = 0.0f, dsShown = 0.0f, limShown = 0.0f, voiceShown = 0.0f;
    juce::String shownRate { "?" }, shownLatency { "?" };
    std::optional<juce::Colour> shownDot;
};

//==============================================================================
KoeAudioProcessorEditor::KoeAudioProcessorEditor (KoeAudioProcessor& p)
    : AudioProcessorEditor (&p), koeProcessor (p)
{
    setLookAndFeel (&lookAndFeel);

    content = std::make_unique<Content> (p);
    content->setBounds (0, 0, baseWidth, baseHeight);
    addAndMakeVisible (*content);

    setResizable (true, true);
    setResizeLimits (baseWidth / 2, baseHeight / 2, baseWidth * 3 / 2, baseHeight * 3 / 2);
    if (auto* sizeConstrainer = getConstrainer())
        sizeConstrainer->setFixedAspectRatio ((double) baseWidth / (double) baseHeight);

    const double scale = (double) p.apvts.state.getProperty ("uiScale", 0.8);
    setSize (juce::roundToInt (baseWidth * scale), juce::roundToInt (baseHeight * scale));
}

KoeAudioProcessorEditor::~KoeAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void KoeAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (colours::surface);
}

void KoeAudioProcessorEditor::resized()
{
    const float scale = (float) getWidth() / (float) baseWidth;
    content->setTransform (juce::AffineTransform::scale (scale));
    koeProcessor.apvts.state.setProperty ("uiScale", scale, nullptr);
}
