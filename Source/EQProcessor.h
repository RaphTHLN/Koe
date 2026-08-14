#pragma once
#include <juce_dsp/juce_dsp.h>

class EQProcessor
{
public:
    EQProcessor() = default;

    void prepare(double sampleRate, int samplesPerBlock)
    {
        fs = sampleRate;
        updateAll();
    }

    void reset()
    {
        low.reset(); mid1.reset(); mid2.reset(); high.reset();
    }

    void setEnabled(bool e) noexcept { enabled.store(e); }

    // setters
    void setLowParams(float freq, float gainDb)
    {
        lowFreq.store(freq); lowGain.store(gainDb);
    }
    void setMid1Params(float freq, float q, float gainDb)
    {
        mid1Freq.store(freq); mid1Q.store(q); mid1Gain.store(gainDb);
    }
    void setMid2Params(float freq, float q, float gainDb)
    {
        mid2Freq.store(freq); mid2Q.store(q); mid2Gain.store(gainDb);
    }
    void setHighParams(float freq, float gainDb)
    {
        highFreq.store(freq); highGain.store(gainDb);
    }

    void updateAll()
    {
        // low shelf
        low.coefficients = juce::dsp::IIR::Coefficients<float>::makeLowShelf(fs, lowFreq.load(), 0.7071f, juce::Decibels::decibelsToGain(lowGain.load()));
        // mid1 peaking
        mid1.coefficients = juce::dsp::IIR::Coefficients<float>::makePeakFilter(fs, mid1Freq.load(), mid1Q.load(), juce::Decibels::decibelsToGain(mid1Gain.load()));
        // mid2
        mid2.coefficients = juce::dsp::IIR::Coefficients<float>::makePeakFilter(fs, mid2Freq.load(), mid2Q.load(), juce::Decibels::decibelsToGain(mid2Gain.load()));
        // high shelf
        high.coefficients = juce::dsp::IIR::Coefficients<float>::makeHighShelf(fs, highFreq.load(), 0.7071f, juce::Decibels::decibelsToGain(highGain.load()));
    }

    void process(juce::AudioBuffer<float>& buffer)
    {
        if (!enabled.load()) return;

        updateAll();

        const int numCh = buffer.getNumChannels();
        const int numSamps = buffer.getNumSamples();

        for (int ch = 0; ch < numCh; ++ch)
        {
            auto* data = buffer.getWritePointer(ch);
            juce::dsp::AudioBlock<float> block (data, 1, (size_t)numSamps);
            juce::dsp::ProcessContextReplacing<float> ctx(block);

            low.process(ctx);
            mid1.process(ctx);
            mid2.process(ctx);
            high.process(ctx);
        }
    }

private:
    double fs = 44100.0;
    std::atomic<bool> enabled { true };

    std::atomic<float> lowFreq { 120.0f }, lowGain { 0.0f };
    std::atomic<float> mid1Freq { 800.0f }, mid1Q { 1.0f }, mid1Gain { 0.0f };
    std::atomic<float> mid2Freq { 2000.0f }, mid2Q { 1.0f }, mid2Gain { 0.0f };
    std::atomic<float> highFreq { 8000.0f }, highGain { 0.0f };

    juce::dsp::IIR::Filter<float> low, mid1, mid2, high;
};
