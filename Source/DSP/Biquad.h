#pragma once

#include "DspUtils.h"

namespace koe
{
struct BiquadCoeffs
{
    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
};

enum class FilterType { lowShelf, highShelf, peak, highPass, lowPass, bandPass };

/** RBJ "Audio EQ Cookbook" designs. bandPass has a 0 dB peak gain. */
inline BiquadCoeffs designBiquad (FilterType type, double sampleRate, double freq, double q, double gainDb) noexcept
{
    freq = std::clamp (freq, 10.0, 0.49 * sampleRate);
    q = std::max (q, 0.05);

    const double w0 = 2.0 * juce::MathConstants<double>::pi * freq / sampleRate;
    const double cosw = std::cos (w0);
    const double alpha = std::sin (w0) / (2.0 * q);
    const double A = std::pow (10.0, gainDb / 40.0);
    const double sqrtA2alpha = 2.0 * std::sqrt (A) * alpha;

    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a0 = 1.0, a1 = 0.0, a2 = 0.0;

    switch (type)
    {
        case FilterType::lowShelf:
            b0 = A * ((A + 1.0) - (A - 1.0) * cosw + sqrtA2alpha);
            b1 = 2.0 * A * ((A - 1.0) - (A + 1.0) * cosw);
            b2 = A * ((A + 1.0) - (A - 1.0) * cosw - sqrtA2alpha);
            a0 = (A + 1.0) + (A - 1.0) * cosw + sqrtA2alpha;
            a1 = -2.0 * ((A - 1.0) + (A + 1.0) * cosw);
            a2 = (A + 1.0) + (A - 1.0) * cosw - sqrtA2alpha;
            break;

        case FilterType::highShelf:
            b0 = A * ((A + 1.0) + (A - 1.0) * cosw + sqrtA2alpha);
            b1 = -2.0 * A * ((A - 1.0) + (A + 1.0) * cosw);
            b2 = A * ((A + 1.0) + (A - 1.0) * cosw - sqrtA2alpha);
            a0 = (A + 1.0) - (A - 1.0) * cosw + sqrtA2alpha;
            a1 = 2.0 * ((A - 1.0) - (A + 1.0) * cosw);
            a2 = (A + 1.0) - (A - 1.0) * cosw - sqrtA2alpha;
            break;

        case FilterType::peak:
            b0 = 1.0 + alpha * A;
            b1 = -2.0 * cosw;
            b2 = 1.0 - alpha * A;
            a0 = 1.0 + alpha / A;
            a1 = -2.0 * cosw;
            a2 = 1.0 - alpha / A;
            break;

        case FilterType::highPass:
            b0 = (1.0 + cosw) * 0.5;
            b1 = -(1.0 + cosw);
            b2 = (1.0 + cosw) * 0.5;
            a0 = 1.0 + alpha;
            a1 = -2.0 * cosw;
            a2 = 1.0 - alpha;
            break;

        case FilterType::lowPass:
            b0 = (1.0 - cosw) * 0.5;
            b1 = 1.0 - cosw;
            b2 = (1.0 - cosw) * 0.5;
            a0 = 1.0 + alpha;
            a1 = -2.0 * cosw;
            a2 = 1.0 - alpha;
            break;

        case FilterType::bandPass:
            b0 = alpha;
            b1 = 0.0;
            b2 = -alpha;
            a0 = 1.0 + alpha;
            a1 = -2.0 * cosw;
            a2 = 1.0 - alpha;
            break;
    }

    const double inv = 1.0 / a0;
    return { b0 * inv, b1 * inv, b2 * inv, a1 * inv, a2 * inv };
}

/** Transposed direct form II biquad with double precision state. */
class Biquad
{
public:
    void setCoeffs (const BiquadCoeffs& c) noexcept { k = c; }
    void reset() noexcept { z1 = z2 = 0.0; }

    float process (float input) noexcept
    {
        const double x = input;
        const double y = k.b0 * x + z1;
        z1 = k.b1 * x - k.a1 * y + z2;
        z2 = k.b2 * x - k.a2 * y;
        return static_cast<float> (y);
    }

private:
    BiquadCoeffs k;
    double z1 = 0.0, z2 = 0.0;
};

/** Biquad whose frequency, Q and gain glide over 50 ms. Call advance() once
    per control block, before processing the samples of that block. */
class SmoothedBiquad
{
public:
    void prepare (double newSampleRate, FilterType newType, float freq, float q, float gainDb)
    {
        sampleRate = newSampleRate;
        type = newType;

        freqHz.reset (sampleRate, 0.05);
        quality.reset (sampleRate, 0.05);
        gain.reset (sampleRate, 0.05);

        freqHz.setCurrentAndTargetValue (freq);
        quality.setCurrentAndTargetValue (q);
        gain.setCurrentAndTargetValue (gainDb);

        recalc();
        filter.reset();
    }

    void setTarget (float freq, float q, float gainDb) noexcept
    {
        freqHz.setTargetValue (freq);
        quality.setTargetValue (q);
        gain.setTargetValue (gainDb);
    }

    void advance (int numSamples) noexcept
    {
        if (freqHz.isSmoothing() || quality.isSmoothing() || gain.isSmoothing())
        {
            freqHz.skip (numSamples);
            quality.skip (numSamples);
            gain.skip (numSamples);
            recalc();
        }
    }

    float process (float x) noexcept { return filter.process (x); }
    void reset() noexcept { filter.reset(); }

private:
    void recalc() noexcept
    {
        filter.setCoeffs (designBiquad (type, sampleRate, freqHz.getCurrentValue(),
                                        quality.getCurrentValue(), gain.getCurrentValue()));
    }

    double sampleRate = 48000.0;
    FilterType type = FilterType::peak;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> freqHz { 1000.0f }, quality { 0.7071f };
    juce::SmoothedValue<float> gain { 0.0f };
    Biquad filter;
};
} // namespace koe
