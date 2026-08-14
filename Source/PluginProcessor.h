#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <vector>
#include <array>
#include <atomic>
#include <cstdint>

#include "HPFProcessor.h"
#include "GateProcessor.h"
#include "EQProcessor.h"
#include "CompressorProcessor.h"
#include "DeEsserProcessor.h"
#include "OutputLimiter.h"

class MyFirstGainAudioProcessor : public juce::AudioProcessor
{
public:
    MyFirstGainAudioProcessor();
    ~MyFirstGainAudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Koe"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;

private:
    juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    // Module instances (one class per DSP module)
    HPFProcessor hpf;
    GateProcessor gate;
    EQProcessor eq;
    CompressorProcessor comp;
    DeEsserProcessor deesser;
    OutputLimiter limiter;

    double currentSampleRate = 44100.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MyFirstGainAudioProcessor)
};