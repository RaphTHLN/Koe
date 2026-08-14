#pragma once
#include <juce_dsp/juce_dsp.h>

class HPFProcessor
{
public:
    HPFProcessor() = default;

    void prepare(double sampleRate, int samplesPerBlock)
    {
        fs = sampleRate;
        smoothing.reset(sampleRate, 0.02); // 20 ms smoothing default
        reset();
    }

    void reset()
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            x1[ch] = x2[ch] = y1[ch] = y2[ch] = 0.0f;
        }
    }

    void setEnabled(bool e) noexcept { enabled.store(e); }
    void setCutoffHz(float hz) { smoothing.setTargetValue(hz); }

    void process(juce::AudioBuffer<float>& buffer)
    {
        if (!enabled.load()) return;

        const int numCh = buffer.getNumChannels();
        const int numSamples = buffer.getNumSamples();

        for (int n = 0; n < numSamples; ++n)
        {
            float cutoff = smoothing.getNextValue();
            updateCoefficients(cutoff);

            for (int ch = 0; ch < numCh && ch < 2; ++ch)
            {
                float* data = buffer.getWritePointer(ch);
                float in = data[n];
                float out = b0 * in + b1 * x1[ch] + b2 * x2[ch] - a1 * y1[ch] - a2 * y2[ch];

                x2[ch] = x1[ch]; x1[ch] = in;
                y2[ch] = y1[ch]; y1[ch] = out;

                data[n] = out;
            }
        }
    }

private:
    void updateCoefficients(float fc)
    {
        if (fc <= 0.0f) fc = 20.0f;
        const float Q = 0.7071f; // 12 dB/oct (2nd order) butterworth-ish
        const float omega = 2.0f * juce::MathConstants<float>::pi * fc / (float)fs;
        const float cosw = std::cos(omega);
        const float sinw = std::sin(omega);
        const float alpha = sinw / (2.0f * Q);

        float A0 = 1.0f + alpha;
        float B0 =  (1.0f + cosw) * 0.5f;
        float B1 = -(1.0f + cosw);
        float B2 =  (1.0f + cosw) * 0.5f;
        float A1 = -2.0f * cosw;
        float A2 = 1.0f - alpha;

        b0 = B0 / A0;
        b1 = B1 / A0;
        b2 = B2 / A0;
        a1 = A1 / A0;
        a2 = A2 / A0;
    }

    double fs = 44100.0;
    std::atomic<bool> enabled { true };
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothing { 100.0f };

    // coefficients
    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;

    // per-channel state (stereo max)
    float x1[2]{0.0f,0.0f}, x2[2]{0.0f,0.0f};
    float y1[2]{0.0f,0.0f}, y2[2]{0.0f,0.0f};
};
