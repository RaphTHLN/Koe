#pragma once
#include <juce_dsp/juce_dsp.h>

class DeEsserProcessor
{
public:
    DeEsserProcessor() = default;

    void prepare(double sampleRate, int samplesPerBlock)
    {
        fs = sampleRate;
        bpL.reset(); bpR.reset();
        detectorRelease = 0.05f;
    }

    void reset() { env = 0.0f; }

    void setEnabled(bool e) noexcept { enabled.store(e); }
    void setFreq(float f) { freq.store(f); }
    void setThresholdDb(float db) { thresholdDb.store(db); }
    void setAmount(float a) { amount.store(a); }

    void process(juce::AudioBuffer<float>& buffer)
    {
        if (!enabled.load()) return;

        const int numCh = buffer.getNumChannels();
        const int numSamps = buffer.getNumSamples();
        const float thr = thresholdDb.load();
        const float amt = amount.load();

        // design bandpass (simple peaking narrow) for detection and reduction
        float q = 6.0f;
        auto coeffs = juce::dsp::IIR::Coefficients<float>::makeBandPass(fs, freq.load(), q);
        *bpL.coefficients = *coeffs;
        *bpR.coefficients = *coeffs;

        for (int n = 0; n < numSamps; ++n)
        {
            // process bandpass per channel to get band content
            float inL = (numCh > 0) ? buffer.getReadPointer(0)[n] : 0.0f;
            float inR = (numCh > 1) ? buffer.getReadPointer(1)[n] : inL;

            float bandL = bpL.processSample(inL);
            float bandR = bpR.processSample(inR);

            float sc = 0.5f * (std::abs(bandL) + std::abs(bandR));
            float scDb = (sc <= 1e-8f) ? -120.0f : juce::Decibels::gainToDecibels(sc);

            float desiredReduction = 0.0f;
            if (scDb > thr)
                desiredReduction = (scDb - thr) * amt; // dB reduction

            // smoothing detector
            float coef = std::exp(-1.0f / (detectorRelease * (float)fs));
            env = desiredReduction * (1.0f - coef) + env * coef;
            float redLin = juce::Decibels::decibelsToGain(-env);

            // apply reduction to band: subtract scaled band from input
            if (numCh > 0)
                buffer.getWritePointer(0)[n] = inL - bandL * (1.0f - redLin);
            if (numCh > 1)
                buffer.getWritePointer(1)[n] = inR - bandR * (1.0f - redLin);
        }
    }

private:
    double fs = 44100.0;
    std::atomic<bool> enabled { true };
    std::atomic<float> freq { 6000.0f };
    std::atomic<float> thresholdDb { -18.0f };
    std::atomic<float> amount { 0.5f };

    juce::dsp::IIR::Filter<float> bpL, bpR;
    float env = 0.0f;
    float detectorRelease = 0.05f;
};
