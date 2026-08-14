#pragma once
#include <juce_dsp/juce_dsp.h>

class CompressorProcessor
{
public:
    CompressorProcessor() = default;

    void prepare(double sampleRate, int samplesPerBlock)
    {
        fs = sampleRate;

        juce::dsp::ProcessSpec spec;
        spec.sampleRate = sampleRate;
        spec.maximumBlockSize = (juce::uint32) samplesPerBlock;
        spec.numChannels = 2;

        comp.prepare(spec);
        comp.reset();

        comp.setAttack(10.0f);
        comp.setRelease(100.0f);
        comp.setRatio(3.0f);
        comp.setThreshold(-18.0f);
    }

    void reset() { comp.reset(); }

    void setEnabled(bool e) noexcept { enabled.store(e); }
    void setThreshold(float db) { comp.setThreshold(db); }
    void setRatio(float r) { comp.setRatio(juce::jmax(1.0f, r)); }
    void setAttackMs(float a) { comp.setAttack(juce::jmax(0.1f, a)); }
    void setReleaseMs(float r) { comp.setRelease(juce::jmax(1.0f, r)); }
    void setMakeupDb(float db) { makeup.store(db); }
    void setKneeDb(float k) { knee.store(k); }

    void process(juce::AudioBuffer<float>& buffer)
    {
        if (!enabled.load()) return;

        juce::dsp::AudioBlock<float> block (buffer);
        juce::dsp::ProcessContextReplacing<float> ctx (block);
        comp.process(ctx);

        // apply makeup gain
        const float gainLin = juce::Decibels::decibelsToGain(makeup.load());
        buffer.applyGain(gainLin);
    }

private:
    double fs = 44100.0;
    std::atomic<bool> enabled { true };
    juce::dsp::Compressor<float> comp;
    std::atomic<float> makeup { 0.0f };
    std::atomic<float> knee { 3.0f };
};