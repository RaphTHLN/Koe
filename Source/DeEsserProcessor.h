#pragma once
#include <juce_dsp/juce_dsp.h>

class DeEsserProcessor
{
public:
    DeEsserProcessor() = default;

    void prepare(double sampleRate, int samplesPerBlock)
    {
        fs = sampleRate;
        bpL.reset(); bpR.reset(); detector.reset();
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
            float side = 0.0f;
            // compute sidechain level
            if (numCh > 0) side += std::abs(buffer.getReadPointer(0)[n]);
            if (numCh > 1) side += std::abs(buffer.getReadPointer(1)[n]);
            side *= 0.5f;

            // filter sidechain through bandpass by processing single-sample blocks
            float scL = bpL.processSample(0, buffer.getReadPointer(0)[n]);
            float scR = bpR.processSample(1, (numCh>1)?buffer.getReadPointer(1)[n]:buffer.getReadPointer(0)[n]);

            float sc = 0.5f * (std::abs(scL) + std::abs(scR));
            float scDb = (sc <= 1e-8f) ? -120.0f : juce::Decibels::gainToDecibels(sc);

            float desiredReduction = 0.0f;
            if (scDb > thr)
                desiredReduction = (scDb - thr) * amt; // linear dB reduction

            // smoothing detector
            float coef = std::exp(-1.0f / (detectorRelease * (float)fs));
            env = desiredReduction * (1.0f - coef) + env * coef;
            float redLin = juce::Decibels::decibelsToGain(-env);

            // apply reduction to band: approximate by filtering signal and scaling band
            for (int ch = 0; ch < numCh; ++ch)
            {
                float in = buffer.getReadPointer(ch)[n];
                float band = (ch==0) ? bpL.processSample(ch, in) : bpR.processSample(ch, in);
                float out = in - band * (1.0f - redLin);
                buffer.getWritePointer(ch)[n] = out;
            }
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
