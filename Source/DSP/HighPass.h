#pragma once

#include "DspUtils.h"

namespace koe
{
/** Topology-preserving state variable high-pass (Zavalishin / Simper).
    Stays clean while its cutoff is being moved. */
class SvfHighPass
{
public:
    void setCoefficients (double sampleRate, double freq, double q) noexcept
    {
        freq = std::clamp (freq, 5.0, 0.49 * sampleRate);
        const double g = std::tan (juce::MathConstants<double>::pi * freq / sampleRate);
        k = 1.0 / q;
        a1 = 1.0 / (1.0 + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }

    void reset() noexcept { ic1 = ic2 = 0.0; }

    float process (float input) noexcept
    {
        const double x = input;
        const double v3 = x - ic2;
        const double v1 = a1 * ic1 + a2 * v3;
        const double v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0 * v1 - ic1;
        ic2 = 2.0 * v2 - ic2;
        return static_cast<float> (x - k * v1 - v2);
    }

private:
    double k = 1.4142, a1 = 1.0, a2 = 0.0, a3 = 0.0;
    double ic1 = 0.0, ic2 = 0.0;
};

/** Low cut: 12 dB/oct (one Butterworth stage) or 24 dB/oct (two cascaded stages). */
class HighPass
{
public:
    struct Settings
    {
        bool enabled = true;
        float freqHz = 80.0f;
        bool steep = false; // 24 dB/oct
    };

    void prepare (double newSampleRate, int /*maxBlock*/)
    {
        sampleRate = newSampleRate;
        freq.reset (sampleRate, 0.05);
        freq.setCurrentAndTargetValue (current.freqHz);
        fade.prepare (sampleRate, current.enabled);
        updateCoefficients();
        reset();
    }

    void reset() noexcept
    {
        stage1.reset();
        stage2.reset();
    }

    void setSettings (const Settings& s) noexcept
    {
        if (fade.setEnabled (s.enabled))
            reset();

        freq.setTargetValue (s.freqHz);

        if (s.steep != current.steep)
        {
            current.steep = s.steep;
            stage2.reset();
            updateCoefficients();
        }

        current = s;
    }

    void process (float* x, int numSamples) noexcept
    {
        if (fade.isOff())
            return;

        for (int start = 0; start < numSamples; start += kControlBlock)
        {
            const int len = std::min (kControlBlock, numSamples - start);

            if (freq.isSmoothing())
            {
                freq.skip (len);
                updateCoefficients();
            }

            for (int i = start; i < start + len; ++i)
            {
                const float dry = x[i];
                float wet = stage1.process (dry);

                if (current.steep)
                    wet = stage2.process (wet);

                x[i] = dry + fade.next() * (wet - dry);
            }
        }
    }

private:
    void updateCoefficients() noexcept
    {
        const double f = freq.getCurrentValue();

        if (current.steep)
        {
            // 4th order Butterworth = two 2nd order stages with these Qs.
            stage1.setCoefficients (sampleRate, f, 0.5412);
            stage2.setCoefficients (sampleRate, f, 1.3066);
        }
        else
        {
            stage1.setCoefficients (sampleRate, f, 0.7071);
        }
    }

    double sampleRate = 48000.0;
    Settings current;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> freq { 80.0f };
    EnableFade fade;
    SvfHighPass stage1, stage2;
};
} // namespace koe
