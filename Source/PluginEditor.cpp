#include "PluginProcessor.h"
#include "PluginEditor.h"

MyFirstGainAudioProcessorEditor::MyFirstGainAudioProcessorEditor(MyFirstGainAudioProcessor& p)
    : AudioProcessorEditor(&p), audioProcessor(p)
{
    setLookAndFeel(&lookAndFeel);

    // HPF
    addAndMakeVisible(hpfToggle);
    addAndMakeVisible(hpfFreqSlider);
    hpfFreqSlider.setSliderStyle(juce::Slider::Rotary);
    hpfFreqSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 60, 20);
    hpfToggle_Att = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(audioProcessor.apvts, "hpf_enabled", hpfToggle);
    hpfFreq_Att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.apvts, "hpf_freq", hpfFreqSlider);

    // Gate
    addAndMakeVisible(gateToggle);
    addAndMakeVisible(gateThreshSlider);
    gateThreshSlider.setSliderStyle(juce::Slider::Rotary);
    gateThreshSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 60, 20);
    gateToggle_Att = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(audioProcessor.apvts, "gate_enabled", gateToggle);
    gateThresh_Att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.apvts, "gate_threshold", gateThreshSlider);

    // Compressor
    addAndMakeVisible(compToggle);
    addAndMakeVisible(compThreshSlider);
    compThreshSlider.setSliderStyle(juce::Slider::Rotary);
    compThreshSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 60, 20);
    compToggle_Att = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(audioProcessor.apvts, "comp_enabled", compToggle);
    compThresh_Att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.apvts, "comp_threshold", compThreshSlider);

    // De-esser
    addAndMakeVisible(deToggle);
    addAndMakeVisible(deAmountSlider);
    deAmountSlider.setSliderStyle(juce::Slider::Rotary);
    deAmountSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 60, 20);
    deToggle_Att = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(audioProcessor.apvts, "deesser_enabled", deToggle);
    deAmount_Att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.apvts, "deesser_amount", deAmountSlider);

    // Output
    addAndMakeVisible(outGainSlider);
    outGainSlider.setSliderStyle(juce::Slider::Rotary);
    outGainSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 60, 20);
    outGain_Att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.apvts, "out_gain", outGainSlider);

    setSize(800, 360);
}

MyFirstGainAudioProcessorEditor::~MyFirstGainAudioProcessorEditor()
{
    setLookAndFeel(nullptr);
}

void MyFirstGainAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xffececec));

    g.setColour(juce::Colours::black);
    g.setFont(18.0f);
    g.drawText("Koe — Vocal Channel Strip", getLocalBounds().withHeight(32), juce::Justification::centredTop);
}

void MyFirstGainAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced(12);
    auto row = area.removeFromTop(64);

    auto cardW = area.getWidth() / 5;
    // HPF
    auto hpfArea = area.removeFromLeft(cardW).reduced(8);
    hpfToggle.setBounds(hpfArea.removeFromTop(28));
    hpfFreqSlider.setBounds(hpfArea.removeFromTop(hpfArea.getHeight() - 8));

    // Gate
    auto gateArea = area.removeFromLeft(cardW).reduced(8);
    gateToggle.setBounds(gateArea.removeFromTop(28));
    gateThreshSlider.setBounds(gateArea.removeFromTop(gateArea.getHeight() - 8));

    // EQ placeholder (skip detailed controls for brevity)
    auto eqArea = area.removeFromLeft(cardW).reduced(8);
    // show only label
    // Compressor
    auto compArea = area.removeFromLeft(cardW).reduced(8);
    compToggle.setBounds(compArea.removeFromTop(28));
    compThreshSlider.setBounds(compArea.removeFromTop(compArea.getHeight() - 8));

    // De-esser + Output
    auto deArea = area.removeFromLeft(cardW).reduced(8);
    deToggle.setBounds(deArea.removeFromTop(28));
    deAmountSlider.setBounds(deArea.removeFromTop(deArea.getHeight() - 8));

    outGainSlider.setBounds(getLocalBounds().removeFromRight(140).reduced(12));
}