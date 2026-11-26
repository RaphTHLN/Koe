#pragma once

#include "DspUtils.h"
#include <atomic>

namespace koe
{
/** Noise gate with hysteresis and hold. When closed, the signal is attenuated
    by `rangeDb` (-80 dB is effectively silence, -10 dB a gentle expander). */
class Gate
{
public:
    struct Settings
    {
        bool enabled = true;
        float thresholdDb = -45.0f;
        float rangeDb = -40.0f;
        float attackMs = 1.0f;
        float holdMs = 80.0f;
        float releaseMs = 150.0f;
    };

    void prepare (double newSampleRate, int /*maxBlock*/)
    {
        sampleRate = newSampleRate;
        fade.prepare (sampleRate, current.enabled);
        detectorRelease = timeCoeff (20.0f, sampleRate);
        updateDerived();
        reset();
    }

    void reset() noexcept
    {
        envelope = 0.0f;
        gain = rangeGain;
        isOpen = false;
        holdLeft = 0;
    }

    void setSettings (const Settings& s) noexcept
    {
        current = s;
        updateDerived();

        if (fade.setEnabled (s.enabled))
            reset();
    }

    /** Whether the gate was open at the end of the last processed block. */
    bool isGateOpen() const noexcept { return openFlag.load (std::memory_order_relaxed); }

    void process (float* x, int numSamples) noexcept
    {
        if (fade.isOff())
        {
            openFlag.store (true, std::memory_order_relaxed);
            return;
        }

        for (int i = 0; i < numSamples; ++i)
        {
            const float dry = x[i];
            const float level = std::abs (dry);

            // Peak detector: instant rise, 20 ms fall (smooths over zero crossings).
            envelope = level > envelope ? level : envelope * detectorRelease;

            if (envelope > openLevel)
            {
                isOpen = true;
                holdLeft = holdSamples;
            }
            else if (envelope < closeLevel)
            {
                if (holdLeft > 0)
                    --holdLeft;
                else
                    isOpen = false;
            }

            const float target = isOpen ? 1.0f : rangeGain;
            const float coeff = target > gain ? attackCoeff : releaseCoeff;
            gain = target + (gain - target) * coeff;

            const float wet = dry * gain;
            x[i] = dry + fade.next() * (wet - dry);
        }

        openFlag.store (isOpen, std::memory_order_relaxed);
    }

private:
    static constexpr float hysteresisDb = 4.0f;

    void updateDerived() noexcept
    {
        openLevel = dbToGain (current.thresholdDb);
        closeLevel = dbToGain (current.thresholdDb - hysteresisDb);
        rangeGain = current.rangeDb <= -79.9f ? 0.0f : dbToGain (current.rangeDb);
        attackCoeff = timeCoeff (current.attackMs, sampleRate);
        releaseCoeff = timeCoeff (current.releaseMs, sampleRate);
        holdSamples = static_cast<int> (current.holdMs * 0.001 * sampleRate);
    }

    double sampleRate = 48000.0;
    Settings current;
    EnableFade fade;

    float openLevel = 0.0f, closeLevel = 0.0f, rangeGain = 0.0f;
    float attackCoeff = 0.0f, releaseCoeff = 0.0f, detectorRelease = 0.0f;
    int holdSamples = 0;

    float envelope = 0.0f, gain = 0.0f;
    bool isOpen = false;
    int holdLeft = 0;
    std::atomic<bool> openFlag { false };
};
} // namespace koe
