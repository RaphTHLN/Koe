#include "PluginEditor.h"
#include "UI/Widgets.h"
#include "UI/Graphs.h"

using namespace koe::ui;
namespace id = koe::id;
using Size = kotoba::Knob::Size;
using Run = InfoLine::Run;

namespace
{
juce::String signedDb (double v) { return fmt::db (v, 1, true); }
juce::String db1 (double v) { return fmt::db (v, 1); }
juce::String gateRangeText (double v) { return v <= -79.9 ? u8 ("\xe2\x88\x92\xe2\x88\x9e dB") : fmt::dbCompact (v); }
juce::String levelText (float db) { return db <= -59.5f ? u8 ("\xe2\x88\x92\xe2\x88\x9e dB") : fmt::number (db, 0) + " dB"; }

/** Meter ballistics: instant rise, ~22 dB/s fall (the peak hold is kotoba::Meter's). */
struct Ballistics
{
    float level = -100.0f;

    void update (float db)
    {
        db = std::max (-100.0f, db);
        level = db > level ? db : std::max (db, level - 0.75f);
    }
};

/** Gain reduction display: instant attack, smooth release. */
float smoothReduction (float shown, float measured)
{
    return measured < shown ? measured : shown + (measured - shown) * 0.25f;
}

// Layout (px at 100 %): 4 columns of 272 px and rows of 262 / 310 / 260 px, 16 px gaps,
// 22 px margins, under the 56 px plugin header.
constexpr int margin = kotoba::space::xl, gap = kotoba::space::lg, pad = kotoba::space::lg;
constexpr int col = 272, wide = 2 * col + gap;
constexpr int colX0 = margin, colX1 = colX0 + col + gap, colX2 = colX1 + col + gap, colX3 = colX2 + col + gap;
constexpr int rowY0 = kotoba::PluginHeader::preferredHeight + margin, rowY1 = rowY0 + 262 + gap, rowY2 = rowY1 + 310 + gap;
constexpr int row0 = 262, row1 = 310, row2 = 260;

/** Splits a panel's content at a hairline: returns the part above (padded), leaves the rest (padded) in `content`. */
juce::Rectangle<int> takeSection (juce::Rectangle<int>& content, int heightAboveDivider)
{
    auto above = content.removeFromTop (heightAboveDivider);
    content.removeFromTop (1);
    return above.reduced (pad);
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

        addAndMakeVisible (header);
        header.addAndMakeVisible (status);
        header.addAndMakeVisible (creditsButton);
        status.setJustification (juce::Justification::centredRight);

        for (auto* panel : panels)
            addAndMakeVisible (panel);

        // 01 Input
        add (inputPanel, { &sourceLabel, &source, &trim, &inputScale, &inputMeter, &inputReadout });
        sourceLabel.setRuns ({ { "Source", InfoLine::Kind::word, InfoLine::Tone::muted } });

        // 02 Low cut
        add (hpfPanel, { &hpfOn, &hpfFreq, &hpfGraph, &slopeLabel, &hpfSlope });
        slopeLabel.setRuns ({ { "Slope", InfoLine::Kind::word, InfoLine::Tone::muted } });

        // 03 Denoiser
        add (dnPanel, { &dnOn, &dnNote, &dnMix, &voice });
        dnNote.setRuns ({ { "RNNoise", InfoLine::Kind::word, InfoLine::Tone::muted } });

        // 04 Gate
        add (gatePanel, { &gateOn, &gateState, &gateThresh, &gateRange, &gateAttack, &gateHold, &gateRelease });

        // 05 EQ
        add (eqPanel, { &eqOn, &eqGraph, &eqLow, &eqMid1, &eqMid2, &eqHigh });
        eqGraph.onBandsChanged = [this] { updateEqCaptions(); };
        updateEqCaptions();

        // 06 Compressor
        add (compPanel, { &compOn, &compGraph, &compThresh, &compRatio, &compMakeup, &compAttack, &compRelease,
                          &compKnee, &compMeter, &compReadout });

        // 07 Color
        add (tonePanel, { &toneNote, &toneLow, &toneMid, &toneAir });
        toneNote.setRuns ({ { "0 %", InfoLine::Kind::mono, InfoLine::Tone::muted },
                            { "= transparent", InfoLine::Kind::word, InfoLine::Tone::muted } });
        toneLow.setCaption ("Shelf 120 Hz");
        toneMid.setCaption ("1.6 kHz + saturation");
        toneAir.setCaption ("Shelf 10 kHz");

        // 08 De-esser
        add (dsPanel, { &dsOn, &dsFreq, &dsThresh, &dsRange, &dsReduction });

        // 09 Output
        add (outPanel, { &limOn, &outGain, &limCeiling, &outMeter, &outReadout, &limMeter, &limReadout });

        creditsButton.onClick = [this] { credits.setVisible (true); credits.toFront (false); };
        addChildComponent (credits);

        refresh();
        startTimerHz (30);
    }

    ~Content() override { stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (kotoba::paletteFor (*this).bg);
    }

    void resized() override
    {
        header.setBounds (0, 0, getWidth(), kotoba::PluginHeader::preferredHeight);
        {
            auto area = header.getContentArea();
            creditsButton.setBounds (area.removeFromRight (104).withSizeKeepingCentre (104, kotoba::size::controlHeight));
            area.removeFromRight (kotoba::space::xl);
            status.setBounds (area);
        }

        inputPanel.setBounds (colX0, rowY0, col, row0);
        hpfPanel.setBounds (colX1, rowY0, col, row0);
        dnPanel.setBounds (colX2, rowY0, col, row0);
        gatePanel.setBounds (colX3, rowY0, col, row0);
        eqPanel.setBounds (colX0, rowY1, wide, row1);
        compPanel.setBounds (colX2, rowY1, wide, row1);
        tonePanel.setBounds (colX0, rowY2, wide, row2);
        dsPanel.setBounds (colX2, rowY2, col, row2);
        outPanel.setBounds (colX3, rowY2, col, row2);

        credits.setBounds (getLocalBounds());

        layoutInput();
        layoutHighPass();
        layoutDenoiser();
        layoutGate();
        layoutEq();
        layoutCompressor();
        layoutTone();
        layoutDeEsser();
        layoutOutput();
    }

private:
    void add (kotoba::Panel& panel, std::initializer_list<juce::Component*> children)
    {
        for (auto* c : children)
            panel.addAndMakeVisible (c);
    }

    /** Module power switch at the right of a panel header. */
    static void placeSwitch (kotoba::Panel& panel, PowerSwitch& power)
    {
        const int w = power.getIdealWidth();
        power.setBounds (panel.getHeaderAccessoryArea (w).withSizeKeepingCentre (w, PowerSwitch::height));
    }

    /** Header note (InfoLine) just left of the header's switch, or at the right edge (ideal width unless given). */
    static void placeNote (kotoba::Panel& panel, InfoLine& note, const juce::Component* power, int width = -1)
    {
        const int powerWidth = power != nullptr ? power->getWidth() + kotoba::space::md : 0;
        auto area = panel.getHeaderAccessoryArea ((width > 0 ? width : note.getIdealWidth()) + powerWidth);
        area.removeFromRight (powerWidth);
        note.setBounds (area);
    }

    //==========================================================================
    void layoutInput()
    {
        auto content = inputPanel.getContentArea();
        auto top = takeSection (content, 64);
        inputPanel.setDividers ({ 64 });

        sourceLabel.setBounds (top.removeFromLeft (64));
        source.setBounds (top.withSizeKeepingCentre (top.getWidth(), kotoba::size::controlHeight));

        auto c = content.reduced (pad);
        auto meterColumn = c.removeFromRight (64);
        auto readoutArea = meterColumn.removeFromBottom (Readout::valueOnlyHeight);
        meterColumn.removeFromBottom (kotoba::space::xs);
        inputMeter.setBounds (meterColumn.removeFromRight (16));
        meterColumn.removeFromRight (kotoba::space::sm);
        inputScale.setBounds (meterColumn.withY (inputMeter.getY()).withHeight (inputMeter.getHeight()));
        inputReadout.setBounds (readoutArea);

        trim.setBounds (c.withSizeKeepingCentre (110, trim.getIdealHeight()));
    }

    void layoutHighPass()
    {
        placeSwitch (hpfPanel, hpfOn);
        auto content = hpfPanel.getContentArea();
        const int bottomHeight = 2 * pad + kotoba::size::controlHeightCompact + 2;
        auto top = takeSection (content, content.getHeight() - bottomHeight - 1);
        hpfPanel.setDividers ({ hpfPanel.getContentArea().getHeight() - bottomHeight - 1 });

        hpfFreq.setBounds (top.removeFromLeft (92).withSizeKeepingCentre (92, hpfFreq.getIdealHeight()));
        top.removeFromLeft (kotoba::space::md);
        hpfGraph.setBounds (top);

        auto bottom = content.reduced (pad);
        slopeLabel.setBounds (bottom.removeFromLeft (56));
        hpfSlope.setBounds (bottom.withSizeKeepingCentre (bottom.getWidth(), kotoba::size::controlHeightCompact + 2));
    }

    void layoutDenoiser()
    {
        placeSwitch (dnPanel, dnOn);
        placeNote (dnPanel, dnNote, &dnOn);

        auto content = dnPanel.getContentArea();
        const int top = content.getHeight() - (2 * pad + BarMeter::height + 8);
        auto knobArea = takeSection (content, top);
        dnPanel.setDividers ({ top });

        dnMix.setBounds (knobArea.withSizeKeepingCentre (120, dnMix.getIdealHeight()));
        voice.setBounds (content.reduced (pad).withSizeKeepingCentre (content.getWidth() - 2 * pad, BarMeter::height));
    }

    void layoutGate()
    {
        placeSwitch (gatePanel, gateOn);
        placeNote (gatePanel, gateState, &gateOn, 84); // fixed width: the text changes with the gate state

        auto content = gatePanel.getContentArea();
        const int top = content.getHeight() - (2 * pad + ValueBox::height);
        auto knobs = takeSection (content, top);
        gatePanel.setDividers ({ top });

        const int h = gateThresh.getIdealHeight();
        gateThresh.setBounds (knobs.removeFromLeft (knobs.getWidth() / 2).withSizeKeepingCentre (110, h));
        gateRange.setBounds (knobs.withSizeKeepingCentre (110, h));

        auto boxes = content.reduced (pad);
        const int w = (boxes.getWidth() - 2 * kotoba::space::sm) / 3;
        for (auto* box : { &gateAttack, &gateHold, &gateRelease })
        {
            box->setBounds (boxes.removeFromLeft (w).withSizeKeepingCentre (w, ValueBox::height));
            boxes.removeFromLeft (kotoba::space::sm);
        }
    }

    void layoutEq()
    {
        placeSwitch (eqPanel, eqOn);

        auto content = eqPanel.getContentArea();
        const int knobsHeight = eqLow.getTotalHeight() + 2 * pad - 4;
        const int top = content.getHeight() - knobsHeight - 1;
        eqGraph.setBounds (takeSection (content, top));
        eqPanel.setDividers ({ top });

        auto knobs = content.reduced (pad, 0);
        const int w = knobs.getWidth() / 4;
        for (auto* k : { &eqLow, &eqMid1, &eqMid2, &eqHigh })
            k->setBounds (knobs.removeFromLeft (w).withSizeKeepingCentre (w, k->getTotalHeight()));
    }

    void layoutCompressor()
    {
        placeSwitch (compPanel, compOn);

        auto c = compPanel.getContentArea().reduced (pad);

        const int graphSize = 186;
        compGraph.setBounds (c.removeFromLeft (graphSize).withSizeKeepingCentre (graphSize, graphSize));

        auto meter = c.removeFromRight (64);
        compReadout.setBounds (meter.removeFromBottom (Readout::height));
        meter.removeFromBottom (kotoba::space::sm);
        compMeter.setBounds (meter.withSizeKeepingCentre (16, meter.getHeight()));

        c.reduce (kotoba::space::md, 0);
        const int knobH = compThresh.getIdealHeight();
        const int gridH = 2 * knobH + kotoba::space::xl;
        auto grid = c.withSizeKeepingCentre (c.getWidth(), gridH);
        auto rowA = grid.removeFromTop (knobH);
        auto rowB = grid.removeFromBottom (knobH);
        const int w = c.getWidth() / 3;
        for (auto* k : { &compThresh, &compRatio, &compMakeup })
            k->setBounds (rowA.removeFromLeft (w));
        for (auto* k : { &compAttack, &compRelease, &compKnee })
            k->setBounds (rowB.removeFromLeft (w));
    }

    void layoutTone()
    {
        placeNote (tonePanel, toneNote, nullptr);

        auto c = tonePanel.getContentArea().reduced (pad);
        const int w = c.getWidth() / 3;
        for (auto* k : { &toneLow, &toneMid, &toneAir })
            k->setBounds (c.removeFromLeft (w).withSizeKeepingCentre (w, k->getTotalHeight()));
    }

    void layoutDeEsser()
    {
        placeSwitch (dsPanel, dsOn);

        auto content = dsPanel.getContentArea();
        const int top = content.getHeight() - (2 * pad + BarMeter::height + 8);
        auto knobs = takeSection (content, top).expanded (kotoba::space::md, 0);
        dsPanel.setDividers ({ top });

        const int w = knobs.getWidth() / 3;
        for (auto* k : { &dsFreq, &dsThresh, &dsRange })
            k->setBounds (knobs.removeFromLeft (w).withSizeKeepingCentre (w, k->getIdealHeight()));

        dsReduction.setBounds (content.reduced (pad).withSizeKeepingCentre (content.getWidth() - 2 * pad, BarMeter::height));
    }

    void layoutOutput()
    {
        placeSwitch (outPanel, limOn);

        auto c = outPanel.getContentArea().reduced (pad);

        auto meters = c.removeFromRight (128);
        for (auto [meter, readout] : { std::pair<juce::Component*, Readout*> { &limMeter, &limReadout },
                                       std::pair<juce::Component*, Readout*> { &outMeter, &outReadout } })
        {
            auto column = meters.removeFromRight (64);
            readout->setBounds (column.removeFromBottom (Readout::height));
            column.removeFromBottom (kotoba::space::sm);
            meter->setBounds (column.withSizeKeepingCentre (16, column.getHeight()));
        }

        const int knobH = outGain.getIdealHeight();
        auto knobs = c.withSizeKeepingCentre (c.getWidth(), 2 * knobH + kotoba::space::lg);
        outGain.setBounds (knobs.removeFromTop (knobH));
        limCeiling.setBounds (knobs.removeFromBottom (knobH));
    }

    //==========================================================================
    void updateEqCaptions()
    {
        const auto mid = [this] (int band)
        {
            return fmt::hz (eqGraph.getFrequency (band)) + u8 (" \xc2\xb7 ") + fmt::q (eqGraph.getQ (band));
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
        // Modules that are switched off are dimmed (their controls stay usable).
        const bool hpf = isOn (id::hpfOn), dn = isOn (id::dnOn), gate = isOn (id::gateOn), eq = isOn (id::eqOn);
        const bool comp = isOn (id::compOn), ds = isOn (id::dsOn), lim = isOn (id::limOn);

        hpfPanel.setDimmed (! hpf);
        dnPanel.setDimmed (! dn);
        gatePanel.setDimmed (! gate);
        eqPanel.setDimmed (! eq);
        compPanel.setDimmed (! comp);
        dsPanel.setDimmed (! ds);
        limCeiling.setAlpha (lim ? 1.0f : 0.45f);

        // Level meters
        input.update (koe::gainToDb (proc.takeInputPeak()));
        output.update (koe::gainToDb (proc.takeOutputPeak()));
        inputMeter.setLevelDb (input.level);
        inputReadout.setValue (levelText (input.level));
        outMeter.setCeiling (lim ? std::optional<float> (state.getRawParameterValue (id::limCeiling)->load()) : std::nullopt);
        outMeter.setLevelDb (output.level);
        outReadout.setValue (levelText (output.level));

        // Gain reduction
        compShown = comp ? smoothReduction (compShown, proc.getCompressorReductionDb()) : 0.0f;
        dsShown = ds ? smoothReduction (dsShown, proc.getDeEsserReductionDb()) : 0.0f;
        limShown = lim ? smoothReduction (limShown, proc.getLimiterReductionDb()) : 0.0f;
        compMeter.setReductionDb (compShown);
        compReadout.setValue (fmt::db (std::min (0.0f, compShown), 1));
        compGraph.setGainReduction (compShown);
        limMeter.setReductionDb (limShown);
        limReadout.setValue (fmt::db (std::min (0.0f, limShown), 1));

        const float dsRangeDb = state.getRawParameterValue (id::dsRange)->load();
        dsReduction.setValue (dsRangeDb < -0.01f ? dsShown / dsRangeDb : 0.0f, fmt::db (std::min (0.0f, dsShown), 1));

        // Denoiser voice probability
        const bool denoising = dn && proc.isDenoiserAvailable();
        voiceShown = denoising ? voiceShown + (proc.getVoiceProbability() - voiceShown) * 0.3f : 0.0f;
        voice.setValue (voiceShown, denoising ? fmt::percent (voiceShown * 100.0f) : u8 ("\xe2\x80\x94"));

        // Gate state
        if (! gate)
            gateState.setRuns ({ { "Off", InfoLine::Kind::word, InfoLine::Tone::muted } });
        else if (proc.isGateOpen())
            gateState.setRuns ({ { "Open", InfoLine::Kind::word, InfoLine::Tone::text, InfoLine::Mark::success } });
        else
            gateState.setRuns ({ { "Closed", InfoLine::Kind::word, InfoLine::Tone::text, InfoLine::Mark::muted } });

        updateStatus (dn);
    }

    /** Audio status in the header: sample rate, denoiser state, latency. */
    void updateStatus (bool denoiserOn)
    {
        const double sr = proc.getSampleRate();

        if (sr <= 0.0)
        {
            status.setRuns ({ { "Audio inactive", InfoLine::Kind::word, InfoLine::Tone::muted } });
            return;
        }

        const double khz = sr / 1000.0;
        std::vector<Run> runs;
        runs.push_back ({ fmt::number (khz, std::abs (khz - std::round (khz)) < 0.01 ? 0 : 1) + " kHz", InfoLine::Kind::mono });

        if (! proc.isDenoiserAvailable())
        {
            runs.push_back ({ "Denoiser needs", InfoLine::Kind::word, InfoLine::Tone::text, InfoLine::Mark::hollow, true });
            runs.push_back ({ "48 kHz", InfoLine::Kind::mono });
        }
        else if (denoiserOn)
        {
            runs.push_back ({ "Denoiser on", InfoLine::Kind::word, InfoLine::Tone::text, InfoLine::Mark::success, true });
        }
        else
        {
            runs.push_back ({ "Denoiser off", InfoLine::Kind::word, InfoLine::Tone::muted, InfoLine::Mark::muted, true });
        }

        runs.push_back ({ "Latency", InfoLine::Kind::word, InfoLine::Tone::muted, InfoLine::Mark::none, true });
        runs.push_back ({ fmt::number (proc.getLatencySamples() * 1000.0 / sr, 0) + " ms", InfoLine::Kind::mono });
        status.setRuns (std::move (runs));
    }

    //==========================================================================
    KoeAudioProcessor& proc;
    juce::AudioProcessorValueTreeState& state;

    // Header
    kotoba::PluginHeader header { "Koe", u8 ("\xe3\x82\xb3\xe3\x82\xa8"), "v" JucePlugin_VersionString };
    InfoLine status { true };
    juce::TextButton creditsButton { "Credits" };
    CreditsPanel credits { "v" JucePlugin_VersionString };

    // Modules, numbered in signal order
    kotoba::Panel inputPanel { "Input", "01" }, hpfPanel { "Low cut", "02" }, dnPanel { "Denoiser", "03" },
        gatePanel { "Gate", "04" }, eqPanel { "Equalizer", "05" }, compPanel { "Compressor", "06" },
        tonePanel { "Color", "07" }, dsPanel { "De-esser", "08" }, outPanel { "Output", "09" };
    std::array<kotoba::Panel*, 9> panels { &inputPanel, &hpfPanel, &dnPanel, &gatePanel, &eqPanel,
                                           &compPanel, &tonePanel, &dsPanel, &outPanel };

    // 01 Input
    InfoLine sourceLabel;
    ChoiceSelector source { state, id::inSource, { "L", "R", "L+R" } };
    ParamKnob trim { state, id::inTrim, "Trim", Size::medium, signedDb, true };
    MeterScale inputScale { { 0.0f, -24.0f, -60.0f }, LevelMeter::minDb, LevelMeter::maxDb };
    LevelMeter inputMeter;
    Readout inputReadout;

    // 02 Low cut
    PowerSwitch hpfOn { state, id::hpfOn, "Low cut" };
    ParamKnob hpfFreq { state, id::hpfFreq, "Frequency", Size::medium, fmt::hz };
    HighPassGraph hpfGraph { state };
    InfoLine slopeLabel;
    ChoiceSelector hpfSlope { state, id::hpfSlope, { "12 dB/oct", "24 dB/oct" } };

    // 03 Denoiser
    PowerSwitch dnOn { state, id::dnOn, "Denoiser" };
    InfoLine dnNote;
    ParamKnob dnMix { state, id::dnMix, "Mix", Size::large, fmt::percent };
    BarMeter voice { "Voice detected", BarMeter::Tone::success };

    // 04 Gate
    PowerSwitch gateOn { state, id::gateOn, "Gate" };
    InfoLine gateState;
    ParamKnob gateThresh { state, id::gateThresh, "Threshold", Size::medium, fmt::dbCompact };
    ParamKnob gateRange { state, id::gateRange, "Range", Size::medium, gateRangeText };
    ValueBox gateAttack { state, id::gateAttack, "Attack", fmt::ms };
    ValueBox gateHold { state, id::gateHold, "Hold", fmt::ms };
    ValueBox gateRelease { state, id::gateRelease, "Release", fmt::ms };

    // 05 EQ
    PowerSwitch eqOn { state, id::eqOn, "Equalizer" };
    EqGraph eqGraph { state };
    ParamKnob eqLow { state, id::eqLowGain, "Low", Size::small, signedDb, true };
    ParamKnob eqMid1 { state, id::eqMid1Gain, "Mid 1", Size::small, signedDb, true };
    ParamKnob eqMid2 { state, id::eqMid2Gain, "Mid 2", Size::small, signedDb, true };
    ParamKnob eqHigh { state, id::eqHighGain, "High", Size::small, signedDb, true };

    // 06 Compressor
    PowerSwitch compOn { state, id::compOn, "Compressor" };
    CompressorGraph compGraph { state };
    ParamKnob compThresh { state, id::compThresh, "Threshold", Size::small, fmt::dbCompact };
    ParamKnob compRatio { state, id::compRatio, "Ratio", Size::small, fmt::ratio };
    ParamKnob compMakeup { state, id::compMakeup, "Gain", Size::small, signedDb, true };
    ParamKnob compAttack { state, id::compAttack, "Attack", Size::small, fmt::ms };
    ParamKnob compRelease { state, id::compRelease, "Release", Size::small, fmt::ms };
    ParamKnob compKnee { state, id::compKnee, "Knee", Size::small, fmt::dbCompact };
    ReductionMeter compMeter { 18.0f };
    Readout compReadout { "GR" };

    // 07 Color
    InfoLine toneNote;
    ParamKnob toneLow { state, id::toneLow, "Low End", Size::large, fmt::percent };
    ParamKnob toneMid { state, id::toneMid, "Mid Drive", Size::large, fmt::percent };
    ParamKnob toneAir { state, id::toneAir, "Air", Size::large, fmt::percent };

    // 08 De-esser
    PowerSwitch dsOn { state, id::dsOn, "De-esser" };
    ParamKnob dsFreq { state, id::dsFreq, "Frequency", Size::small, fmt::hz };
    ParamKnob dsThresh { state, id::dsThresh, "Threshold", Size::small, fmt::dbCompact };
    ParamKnob dsRange { state, id::dsRange, "Range", Size::small, fmt::dbCompact };
    BarMeter dsReduction { "Reduction", BarMeter::Tone::value };

    // 09 Output
    PowerSwitch limOn { state, id::limOn, "Limiter", "Limiter" };
    ParamKnob outGain { state, id::outGain, "Gain", Size::small, signedDb, true };
    ParamKnob limCeiling { state, id::limCeiling, "Ceiling", Size::small, db1 };
    LevelMeter outMeter;
    Readout outReadout { "Output" };
    ReductionMeter limMeter { 12.0f };
    Readout limReadout { "Limiter" };

    // Display state
    Ballistics input, output;
    float compShown = 0.0f, dsShown = 0.0f, limShown = 0.0f, voiceShown = 0.0f;
};

//==============================================================================
KoeAudioProcessorEditor::KoeAudioProcessorEditor (KoeAudioProcessor& p)
    : AudioProcessorEditor (&p), koeProcessor (p)
{
    // Read the saved scale first: setResizeLimits() below resizes the (still empty) editor
    // to its minimum, and resized() would overwrite "uiScale" with 0.5.
    const double scale = (double) p.apvts.state.getProperty ("uiScale", 0.8);

    setLookAndFeel (&lookAndFeel);

    content = std::make_unique<Content> (p);
    content->setBounds (0, 0, baseWidth, baseHeight);
    addAndMakeVisible (*content);

    setResizable (true, true);
    setResizeLimits (baseWidth / 2, baseHeight / 2, baseWidth * 3 / 2, baseHeight * 3 / 2);
    if (auto* sizeConstrainer = getConstrainer())
        sizeConstrainer->setFixedAspectRatio ((double) baseWidth / (double) baseHeight);

    setSize (juce::roundToInt (baseWidth * scale), juce::roundToInt (baseHeight * scale));
}

KoeAudioProcessorEditor::~KoeAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void KoeAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (lookAndFeel.palette().bg);
}

void KoeAudioProcessorEditor::resized()
{
    const float scale = (float) getWidth() / (float) baseWidth;
    content->setTransform (juce::AffineTransform::scale (scale));
    koeProcessor.apvts.state.setProperty ("uiScale", scale, nullptr);
}
