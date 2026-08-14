#pragma once
#include <juce_dsp/juce_dsp.h>

class OutputLimiter
{
public:
    OutputLimiter() = default;

    void prepare(double sampleRate, int samplesPerBlock)
    {
        fs = sampleRate;
        gainSmooth.reset(sampleRate, 0.01);
        gainSmooth.setCurrentAndTargetValue(1.0f);
        ceiling = juce::Decibels::decibelsToGain(-0.3f);
    }

    void reset() { gainSmooth.setCurrentAndTargetValue(1.0f); }

    void setOutputGainDb(float db) { outGain.store(db); }

    void process(juce::AudioBuffer<float>& buffer)
    {
        const int numCh = buffer.getNumChannels();
        const int numSamps = buffer.getNumSamples();

        // apply output gain first
        const float outG = juce::Decibels::decibelsToGain(outGain.load());
        buffer.applyGain(outG);

        for (int n = 0; n < numSamps; ++n)
        {
            float peak = 0.0f;
            for (int ch = 0; ch < numCh; ++ch)
                peak = std::max(peak, std::abs(buffer.getReadPointer(ch)[n]));

            if (peak > ceiling)
            {
                float desired = ceiling / (peak + 1e-12f);
                gainSmooth.setTargetValue(desired);
            }
            else
            {
                gainSmooth.setTargetValue(1.0f);
            }

            float g = gainSmooth.getNextValue();
            for (int ch = 0; ch < numCh; ++ch)
                buffer.getWritePointer(ch)[n] *= g;
        }
    }

private:
    double fs = 44100.0;
    juce::SmoothedValue<float> gainSmooth { 1.0f };
    float ceiling = 0.97f;
    std::atomic<float> outGain { 0.0f };
};
