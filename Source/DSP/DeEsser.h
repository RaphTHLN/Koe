#pragma once

#include "Biquad.h"
#include <atomic>

namespace koe
{
/** Dynamic high-shelf de-esser. A band-pass at `freqHz` measures the
    sibilance; above the threshold, a high shelf at the same frequency is
    turned down (4:1, at most `rangeDb`). The shelf is redesigned every
    16 samples from the reduction measured on that block, so the attenuation
    is exact, which a subtractive "x - HPF(x)" split cannot achieve near its
    cutoff because of the filter's phase shift. */
class DeEsser
{
public:
    struct Settings
    {
        bool enabled = true;
        float freqHz = 6000.0f;
        float thresholdDb = -30.0f;
        float rangeDb = -6.0f; // maximum reduction, <= 0
    };

    void prepare (double newSampleRate, int /*maxBlock*/)
    {
        sampleRate = newSampleRate;
        detector.prepare (sampleRate, FilterType::bandPass, current.freqHz, 1.0f, 0.0f);
        freq.reset (sampleRate, 0.05);
        freq.setCurrentAndTargetValue (current.freqHz);
        attackCoeff = timeCoeff (1.0f, sampleRate);
        releaseCoeff = timeCoeff (60.0f, sampleRate);
        fade.prepare (sampleRate, current.enabled);
        reset();
    }

    void reset() noexcept
    {
        detector.reset();
        shelf.reset();
        shelf.setCoeffs (designShelf (0.0f));
        shelfActive = false;
        envelope = 0.0f;
    }

    void setSettings (const Settings& s) noexcept
    {
        current = s;
        detector.setTarget (s.freqHz, 1.0f, 0.0f);
        freq.setTargetValue (s.freqHz);

        if (fade.setEnabled (s.enabled))
            reset();
    }

    float getGainReductionDb() const noexcept { return gainReduction.load (std::memory_order_relaxed); }

    void process (float* x, int numSamples) noexcept
    {
        if (fade.isOff())
        {
            gainReduction.store (0.0f, std::memory_order_relaxed);
            return;
        }

        float mostReduction = 0.0f;

        for (int start = 0; start < numSamples; start += controlBlock)
        {
            const int len = std::min (controlBlock, numSamples - start);
            detector.advance (len);

            const bool freqMoving = freq.isSmoothing();
            if (freqMoving)
                freq.skip (len);

            // 1. Measure this block's sibilance.
            float blockReduction = 0.0f;
            for (int i = start; i < start + len; ++i)
            {
                const float level = std::abs (detector.process (x[i]));
                const float coeff = level > envelope ? attackCoeff : releaseCoeff;
                envelope = level + (envelope - level) * coeff;

                const float over = gainToDb (envelope) - current.thresholdDb;
                if (over > 0.0f)
                    blockReduction = std::min (blockReduction, std::max (current.rangeDb, -over * (1.0f - 1.0f / ratio)));
            }

            // 2. Shape the shelf (one last time at 0 dB when the reduction stops).
            if (blockReduction < 0.0f || shelfActive || freqMoving)
            {
                shelf.setCoeffs (designShelf (blockReduction));
                shelfActive = blockReduction < 0.0f;
            }

            mostReduction = std::min (mostReduction, blockReduction);

            // 3. Apply it.
            for (int i = start; i < start + len; ++i)
            {
                const float dry = x[i];
                const float wet = shelf.process (dry);
                x[i] = dry + fade.next() * (wet - dry);
            }
        }

        gainReduction.store (mostReduction, std::memory_order_relaxed);
    }

private:
    static constexpr float ratio = 4.0f;
    static constexpr int controlBlock = 16;

    BiquadCoeffs designShelf (float gainDb) const noexcept
    {
        return designBiquad (FilterType::highShelf, sampleRate, freq.getCurrentValue(), 0.7071, gainDb);
    }

    double sampleRate = 48000.0;
    Settings current;
    EnableFade fade;
    SmoothedBiquad detector;
    Biquad shelf;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> freq { 6000.0f };
    bool shelfActive = false;
    float attackCoeff = 0.0f, releaseCoeff = 0.0f, envelope = 0.0f;
    std::atomic<float> gainReduction { 0.0f };
};
} // namespace koe
