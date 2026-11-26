#pragma once

#include "DspUtils.h"
#include <atomic>

namespace koe
{
/** Feed-forward compressor: per-sample level in dB, quadratic soft knee,
    attack/release smoothing of the gain in the dB domain. */
class Compressor
{
public:
    struct Settings
    {
        bool enabled = true;
        float thresholdDb = -20.0f;
        float ratio = 3.0f;
        float attackMs = 5.0f;
        float releaseMs = 120.0f;
        float kneeDb = 6.0f;
        float makeupDb = 0.0f;
    };

    void prepare (double newSampleRate, int /*maxBlock*/)
    {
        sampleRate = newSampleRate;
        fade.prepare (sampleRate, current.enabled);
        makeup.reset (sampleRate, 0.05);
        makeup.setCurrentAndTargetValue (current.makeupDb);
        updateTimes();
        reset();
    }

    void reset() noexcept { gainDb = 0.0f; }

    void setSettings (const Settings& s) noexcept
    {
        current = s;
        makeup.setTargetValue (s.makeupDb);
        updateTimes();

        if (fade.setEnabled (s.enabled))
            reset();
    }

    /** Most gain reduction (<= 0 dB) applied during the last processed block. */
    float getGainReductionDb() const noexcept { return gainReduction.load (std::memory_order_relaxed); }

    /** Static curve: gain change (dB, <= 0) for a level `overDb` above the
        threshold, with a quadratic knee. Shared with the UI's transfer graph. */
    static float gainComputer (float overDb, float ratio, float kneeDb) noexcept
    {
        const float slope = 1.0f / std::max (1.0f, ratio) - 1.0f; // <= 0

        if (kneeDb > 0.0f && 2.0f * std::abs (overDb) <= kneeDb)
        {
            const float t = overDb + 0.5f * kneeDb;
            return slope * t * t / (2.0f * kneeDb);
        }

        return overDb > 0.0f ? slope * overDb : 0.0f;
    }

    void process (float* x, int numSamples) noexcept
    {
        if (fade.isOff())
        {
            gainReduction.store (0.0f, std::memory_order_relaxed);
            return;
        }

        const float ratio = current.ratio;
        const float knee = current.kneeDb;
        const float threshold = current.thresholdDb;
        float mostReduction = 0.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            const float dry = x[i];
            const float targetDb = gainComputer (gainToDb (std::abs (dry)) - threshold, ratio, knee);

            const float coeff = targetDb < gainDb ? attackCoeff : releaseCoeff;
            gainDb = targetDb + (gainDb - targetDb) * coeff;
            mostReduction = std::min (mostReduction, gainDb);

            const float wet = dry * dbToGain (gainDb + makeup.getNextValue());
            x[i] = dry + fade.next() * (wet - dry);
        }

        gainReduction.store (mostReduction, std::memory_order_relaxed);
    }

private:
    void updateTimes() noexcept
    {
        attackCoeff = timeCoeff (current.attackMs, sampleRate);
        releaseCoeff = timeCoeff (current.releaseMs, sampleRate);
    }

    double sampleRate = 48000.0;
    Settings current;
    EnableFade fade;
    juce::SmoothedValue<float> makeup { 0.0f };

    float attackCoeff = 0.0f, releaseCoeff = 0.0f;
    float gainDb = 0.0f;
    std::atomic<float> gainReduction { 0.0f };
};
} // namespace koe
