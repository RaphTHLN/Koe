#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <kotoba_ui/kotoba_ui.h>
#include "Format.h"

namespace koe::ui
{
using APVTS = juce::AudioProcessorValueTreeState;

/** Listens to a few parameters and keeps their current values (message thread). */
class ParameterWatcher
{
public:
    ParameterWatcher (APVTS& state, std::function<void()> onChange);
    /** Registers a parameter; returns its slot. */
    int watch (const char* paramId);
    float value (int slot) const { return values[(size_t) slot]; }
    juce::RangedAudioParameter& parameter (int slot) const { return *params[(size_t) slot]; }
    juce::ParameterAttachment& attachment (int slot) const { return *attachments[(size_t) slot]; }

private:
    APVTS& state;
    std::function<void()> onChange;
    std::vector<float> values;
    std::vector<juce::RangedAudioParameter*> params;
    std::vector<std::unique_ptr<juce::ParameterAttachment>> attachments;
};

//==============================================================================
/** High-pass response (20 Hz .. 20 kHz, 0 .. -36 dB), drawn with kotoba::display. */
class HighPassGraph : public juce::Component
{
public:
    explicit HighPassGraph (APVTS& state);
    void paint (juce::Graphics& g) override;

private:
    ParameterWatcher watcher;
    int on, freq, slope;
};

//==============================================================================
/** EQ response with draggable band handles (L, 1, 2, H): drag = frequency and gain,
    mouse wheel = Q (mid bands), double-click = gain back to 0 dB. */
class EqGraph : public juce::Component
{
public:
    explicit EqGraph (APVTS& state);

    /** Called when a frequency or Q changes (to refresh the band captions). */
    std::function<void()> onBandsChanged;
    float getFrequency (int band) const { return watcher.value (bands[(size_t) band].freq); }
    float getQ (int band) const { return bands[(size_t) band].q >= 0 ? watcher.value (bands[(size_t) band].q) : 0.7071f; }

    void paint (juce::Graphics& g) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent& e) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;

private:
    struct Band
    {
        int type; // koe::FilterType as int
        int freq, gain, q; // watcher slots (q = -1 for shelves)
    };

    float xForFreq (float f) const;
    float freqForX (float x) const;
    float yForDb (float db) const;
    float dbForY (float y) const;
    float responseDb (float freq) const;
    juce::Point<float> nodePosition (int band) const;
    int bandAt (juce::Point<float> p) const;
    void setHovered (int band);

    ParameterWatcher watcher;
    int on;
    std::array<Band, 4> bands;
    int hovered = -1, dragging = -1;
};

//==============================================================================
/** Compressor transfer curve (-60..0 dB) with the current operating point. */
class CompressorGraph : public juce::Component
{
public:
    explicit CompressorGraph (APVTS& state);
    void setGainReduction (float db);
    void paint (juce::Graphics& g) override;

private:
    ParameterWatcher watcher;
    int on, threshold, ratio, knee;
    float reduction = 0.0f;
};
} // namespace koe::ui
