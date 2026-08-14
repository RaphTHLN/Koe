#pragma once
#include "PluginProcessor.h"
#include "VoxframeLookAndFeel.h"

class MyFirstGainAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit MyFirstGainAudioProcessorEditor(MyFirstGainAudioProcessor&);
    ~MyFirstGainAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;
private:
    MyFirstGainAudioProcessor& audioProcessor;
    VoxframeLookAndFeel lookAndFeel;

    // HPF
    juce::ToggleButton hpfToggle { "HPF" };
    juce::Slider hpfFreqSlider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> hpfToggle_Att;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> hpfFreq_Att;

    // Gate (threshold)
    juce::ToggleButton gateToggle { "Gate" };
    juce::Slider gateThreshSlider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> gateToggle_Att;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> gateThresh_Att;

    // Compressor (threshold)
    juce::ToggleButton compToggle { "Comp" };
    juce::Slider compThreshSlider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> compToggle_Att;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> compThresh_Att;

    // De-esser (amount)
    juce::ToggleButton deToggle { "DeEsser" };
    juce::Slider deAmountSlider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> deToggle_Att;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> deAmount_Att;

    // Output gain
    juce::Slider outGainSlider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> outGain_Att;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MyFirstGainAudioProcessorEditor)
};