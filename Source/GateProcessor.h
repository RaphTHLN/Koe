#pragma once
#include <juce_dsp/juce_dsp.h>

class GateProcessor
{
public:
    GateProcessor() = default;

    void prepare(double sampleRate, int samplesPerBlock)
    {
        fs = sampleRate;
        env.reset(sampleRate, 0.01); // envelope smoothing
        detectorRelease.store(0.05f);
    }

    void reset()
    {
        envelope = 0.0f;
    }

    void setEnabled(bool e) noexcept { enabled.store(e); }
    void setThresholdDb(float db) { thresholdDb.store(db); }
    void setRatio(float r) { ratio.store(r); }
    void setAttackMs(float a) { attackMs.store(a); }
    void setReleaseMs(float r) { releaseMs.store(r); }
    void setExpanderMode(bool ex) { expander.store(ex); }

    void process(juce::AudioBuffer<float>& buffer)
    {
        if (!enabled.load()) return;

        const int numCh = buffer.getNumChannels();
        const int numSamps = buffer.getNumSamples();

        const float thr = thresholdDb.load();
        const float r = ratio.load();
        const bool isExp = expander.load();

        const float atk = std::max(0.1f, attackMs.load());
        const float rel = std::max(1.0f, releaseMs.load());

        const float atkCoef = std::exp(-1.0f / (0.001f * atk * (float)fs));
        const float relCoef = std::exp(-1.0f / (0.001f * rel * (float)fs));

        for (int n = 0; n < numSamps; ++n)
        {
            // simple peak detector across channels
            float inputLevel = 0.0f;
            for (int ch = 0; ch < numCh; ++ch)
                inputLevel = std::max(inputLevel, std::abs(buffer.getReadPointer(ch)[n]));

            float inputDb = (inputLevel <= 1e-8f) ? -120.0f : juce::Decibels::gainToDecibels(inputLevel);

            float desiredGainDb = 0.0f;
            if (isExp)
            {
                // expander: reduce gain below threshold smoothly
                if (inputDb < thr)
                    desiredGainDb = (inputDb - thr) * (r - 1.0f);
                else desiredGainDb = 0.0f;
            }
            else
            {
                // gate: hard cut
                if (inputDb < thr)
                    desiredGainDb = -96.0f;
                else desiredGainDb = 0.0f;
            }

            // envelope smoothing
            if (desiredGainDb < envelopeDb)
                envelopeDb = desiredGainDb * (1.0f - atkCoef) + envelopeDb * atkCoef;
            else
                envelopeDb = desiredGainDb * (1.0f - relCoef) + envelopeDb * relCoef;

            float gainLinear = juce::Decibels::decibelsToGain(envelopeDb);

            for (int ch = 0; ch < numCh; ++ch)
            {
                float* data = buffer.getWritePointer(ch);
                data[n] *= gainLinear;
            }
        }
    }

private:
    double fs = 44100.0;
    std::atomic<bool> enabled { true };
    std::atomic<float> thresholdDb { -50.0f };
    std::atomic<float> ratio { 4.0f };
    std::atomic<float> attackMs { 5.0f };
    std::atomic<float> releaseMs { 100.0f };
    std::atomic<bool> expander { false };

    juce::SmoothedValue<float> env { 0.0f };
    float envelope = 0.0f;
    float envelopeDb = 0.0f;
    std::atomic<float> detectorRelease { 0.05f };
};
