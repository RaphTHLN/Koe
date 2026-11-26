#pragma once

#include "DspUtils.h"
#include <atomic>
#include <cstdint>
#include <vector>

namespace koe
{
/** Minimum of the last `window` values pushed, in amortised O(1)
    (monotonic deque over a preallocated ring buffer). */
class SlidingMin
{
public:
    void prepare (int windowSize)
    {
        window = std::max (1, windowSize);
        capacity = window + 1;
        values.assign ((size_t) capacity, 0.0f);
        stamps.assign ((size_t) capacity, 0);
        reset();
    }

    void reset() noexcept
    {
        head = 0;
        size = 0;
        counter = 0;
    }

    float push (float v) noexcept
    {
        while (size > 0 && values[(size_t) ((head + size - 1) % capacity)] >= v)
            --size;

        const auto slot = (size_t) ((head + size) % capacity);
        values[slot] = v;
        stamps[slot] = counter;
        ++size;

        while (stamps[(size_t) head] <= counter - window)
        {
            head = (head + 1) % capacity;
            --size;
        }

        ++counter;
        return values[(size_t) head];
    }

private:
    std::vector<float> values;
    std::vector<int64_t> stamps;
    int window = 1, capacity = 2, head = 0, size = 0;
    int64_t counter = 0;
};

/** Output gain followed by a lookahead brickwall limiter (Signalsmith style):
    per-sample gain needed to stay under the ceiling -> minimum over the
    lookahead window -> release -> moving average over the same window.
    The average reaches each peak's gain exactly when the delayed peak comes
    out, so nothing exceeds the ceiling. The latency is constant (lookahead). */
class Limiter
{
public:
    struct Settings
    {
        float outputGainDb = 0.0f;
        bool enabled = true;
        float ceilingDb = -1.0f;
    };

    void prepare (double sampleRate, int /*maxBlock*/)
    {
        lookahead = std::max (1, (int) std::round (lookaheadMs * 0.001 * sampleRate));
        window = lookahead + 1;

        delayLine.assign ((size_t) lookahead, 0.0f);
        average.assign ((size_t) window, 1.0f);
        minimum.prepare (window);
        releaseCoeff = timeCoeff (releaseMs, sampleRate);

        outputGain.reset (sampleRate, 0.05);
        outputGain.setCurrentAndTargetValue (dbToGain (current.outputGainDb));
        ceiling.reset (sampleRate, 0.05);
        ceiling.setCurrentAndTargetValue (dbToGain (current.ceilingDb));
        fade.prepare (sampleRate, current.enabled);

        reset();
    }

    void reset() noexcept
    {
        std::fill (delayLine.begin(), delayLine.end(), 0.0f);
        std::fill (average.begin(), average.end(), 1.0f);
        averageSum = (double) window;
        minimum.reset();
        releasedGain = 1.0f;
        delayPos = 0;
        averagePos = 0;
    }

    void setSettings (const Settings& s) noexcept
    {
        current = s;
        outputGain.setTargetValue (dbToGain (s.outputGainDb));
        ceiling.setTargetValue (dbToGain (s.ceilingDb));
        fade.setEnabled (s.enabled); // the limiter keeps running when off: no reset needed
    }

    int getLatencySamples() const noexcept { return lookahead; }

    float getGainReductionDb() const noexcept { return gainReduction.load (std::memory_order_relaxed); }

    void process (float* x, int numSamples) noexcept
    {
        if (delayLine.empty())
            return;

        const bool clip = fade.isTargetOn();
        float lowestGain = 1.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            const float in = x[i] * outputGain.getNextValue();
            const float ceil = ceiling.getNextValue();

            const float level = std::abs (in);
            const float needed = level > ceil ? ceil / level : 1.0f;

            const float held = minimum.push (needed);
            releasedGain = held < releasedGain ? held : held + (releasedGain - held) * releaseCoeff;

            averageSum += releasedGain - average[(size_t) averagePos];
            average[(size_t) averagePos] = releasedGain;
            averagePos = (averagePos + 1) % window;
            const float g = std::min (1.0f, (float) (averageSum / window));
            lowestGain = std::min (lowestGain, g);

            const float delayed = delayLine[(size_t) delayPos];
            delayLine[(size_t) delayPos] = in;
            delayPos = (delayPos + 1) % lookahead;

            float y = delayed * (1.0f + fade.next() * (g - 1.0f));

            if (clip) // safety net against rounding
                y = std::clamp (y, -ceil, ceil);

            x[i] = y;
        }

        gainReduction.store (gainToDb (lowestGain), std::memory_order_relaxed);
    }

private:
    static constexpr double lookaheadMs = 2.0;
    static constexpr float releaseMs = 80.0f;

    Settings current;
    EnableFade fade;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> outputGain { 1.0f }, ceiling { 1.0f };

    int lookahead = 1, window = 2;
    std::vector<float> delayLine, average;
    SlidingMin minimum;
    double averageSum = 0.0;
    float releasedGain = 1.0f, releaseCoeff = 0.0f;
    int delayPos = 0, averagePos = 0;
    std::atomic<float> gainReduction { 0.0f };
};
} // namespace koe
