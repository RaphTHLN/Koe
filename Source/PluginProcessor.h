#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <vector>

#include "Parameters.h"
#include "DSP/InputStage.h"
#include "DSP/HighPass.h"
#include "DSP/Denoiser.h"
#include "DSP/Gate.h"
#include "DSP/Equalizer.h"
#include "DSP/Compressor.h"
#include "DSP/ToneShaper.h"
#include "DSP/DeEsser.h"
#include "DSP/Limiter.h"

/** Koe, vocal channel strip.
    The whole chain runs in mono:
    Input -> HPF -> Denoiser -> Gate -> EQ -> Compressor -> Tone -> De-esser -> Output/Limiter,
    and the result is copied to every output channel. */
class KoeAudioProcessor final : public juce::AudioProcessor
{
public:
    KoeAudioProcessor();
    ~KoeAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Koe"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;

    // Status and metering for the UI (read from the message thread).
    bool isDenoiserAvailable() const noexcept { return denoiser.isAvailable(); }
    float getVoiceProbability() const noexcept { return denoiser.getVoiceProbability(); }
    bool isGateOpen() const noexcept { return gate.isGateOpen(); }
    float getCompressorReductionDb() const noexcept { return compressor.getGainReductionDb(); }
    float getDeEsserReductionDb() const noexcept { return deesser.getGainReductionDb(); }
    float getLimiterReductionDb() const noexcept { return limiter.getGainReductionDb(); }

    /** Highest absolute sample since the previous call (linear), after the input stage. */
    float takeInputPeak() noexcept { return inputPeak.exchange (0.0f, std::memory_order_relaxed); }
    /** Highest absolute sample since the previous call (linear), at the output. */
    float takeOutputPeak() noexcept { return outputPeak.exchange (0.0f, std::memory_order_relaxed); }

private:
    void updateSettings() noexcept;
    static void storePeak (std::atomic<float>& target, const float* x, int n) noexcept;

    std::atomic<float> inputPeak { 0.0f }, outputPeak { 0.0f };

    koe::ParameterRefs params; // must be declared after apvts

    koe::InputStage input;
    koe::HighPass highPass;
    koe::Denoiser denoiser;
    koe::Gate gate;
    koe::Equalizer equalizer;
    koe::Compressor compressor;
    koe::ToneShaper tone;
    koe::DeEsser deesser;
    koe::Limiter limiter;

    std::vector<float> mono;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KoeAudioProcessor)
};
