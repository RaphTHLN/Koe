#pragma once

#include "DspUtils.h"

namespace koe
{
/** Builds the mono signal the whole chain works on: picks the left channel,
    the right channel or their sum, then applies the input trim. */
class InputStage
{
public:
    enum Source { left = 0, right = 1, sum = 2 };

    struct Settings
    {
        int source = left;
        float trimDb = 0.0f;
    };

    void prepare (double sampleRate)
    {
        weightL.reset (sampleRate, 0.02);
        weightR.reset (sampleRate, 0.02);
        trim.reset (sampleRate, 0.05);

        const auto [l, r] = weightsFor (current.source);
        weightL.setCurrentAndTargetValue (l);
        weightR.setCurrentAndTargetValue (r);
        trim.setCurrentAndTargetValue (dbToGain (current.trimDb));
    }

    void setSettings (const Settings& s) noexcept
    {
        current = s;
        const auto [l, r] = weightsFor (s.source);
        weightL.setTargetValue (l);
        weightR.setTargetValue (r);
        trim.setTargetValue (dbToGain (s.trimDb));
    }

    void process (const juce::AudioBuffer<float>& buffer, int numInputChannels,
                  int startSample, int numSamples, float* mono) noexcept
    {
        if (numInputChannels <= 0)
        {
            std::fill (mono, mono + numSamples, 0.0f);
            return;
        }

        const float* l = buffer.getReadPointer (0, startSample);

        if (numInputChannels == 1)
        {
            for (int i = 0; i < numSamples; ++i)
                mono[i] = l[i] * trim.getNextValue();
            return;
        }

        const float* r = buffer.getReadPointer (1, startSample);

        for (int i = 0; i < numSamples; ++i)
            mono[i] = (weightL.getNextValue() * l[i] + weightR.getNextValue() * r[i]) * trim.getNextValue();
    }

private:
    static std::pair<float, float> weightsFor (int source) noexcept
    {
        switch (source)
        {
            case right: return { 0.0f, 1.0f };
            case sum:   return { 0.5f, 0.5f };
            default:    return { 1.0f, 0.0f };
        }
    }

    Settings current;
    juce::SmoothedValue<float> weightL { 1.0f }, weightR { 0.0f };
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> trim { 1.0f };
};
} // namespace koe
