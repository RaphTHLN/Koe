#pragma once

#include "Biquad.h"
#include <array>

namespace koe
{
/** 4 band EQ: low shelf, two peaks, high shelf. */
class Equalizer
{
public:
    struct Settings
    {
        bool enabled = true;
        float lowFreq = 100.0f, lowGain = 0.0f;
        float mid1Freq = 400.0f, mid1Gain = 0.0f, mid1Q = 1.0f;
        float mid2Freq = 2500.0f, mid2Gain = 0.0f, mid2Q = 1.0f;
        float highFreq = 8000.0f, highGain = 0.0f;
    };

    void prepare (double sampleRate, int /*maxBlock*/)
    {
        const auto& s = current;
        bands[0].prepare (sampleRate, FilterType::lowShelf, s.lowFreq, shelfQ, s.lowGain);
        bands[1].prepare (sampleRate, FilterType::peak, s.mid1Freq, s.mid1Q, s.mid1Gain);
        bands[2].prepare (sampleRate, FilterType::peak, s.mid2Freq, s.mid2Q, s.mid2Gain);
        bands[3].prepare (sampleRate, FilterType::highShelf, s.highFreq, shelfQ, s.highGain);
        fade.prepare (sampleRate, s.enabled);
    }

    void reset() noexcept
    {
        for (auto& b : bands)
            b.reset();
    }

    void setSettings (const Settings& s) noexcept
    {
        current = s;
        bands[0].setTarget (s.lowFreq, shelfQ, s.lowGain);
        bands[1].setTarget (s.mid1Freq, s.mid1Q, s.mid1Gain);
        bands[2].setTarget (s.mid2Freq, s.mid2Q, s.mid2Gain);
        bands[3].setTarget (s.highFreq, shelfQ, s.highGain);

        if (fade.setEnabled (s.enabled))
            reset();
    }

    void process (float* x, int numSamples) noexcept
    {
        if (fade.isOff())
            return;

        for (int start = 0; start < numSamples; start += kControlBlock)
        {
            const int len = std::min (kControlBlock, numSamples - start);

            for (auto& b : bands)
                b.advance (len);

            for (int i = start; i < start + len; ++i)
            {
                const float dry = x[i];
                float wet = dry;

                for (auto& b : bands)
                    wet = b.process (wet);

                x[i] = dry + fade.next() * (wet - dry);
            }
        }
    }

private:
    static constexpr float shelfQ = 0.7071f;

    Settings current;
    EnableFade fade;
    std::array<SmoothedBiquad, 4> bands;
};
} // namespace koe
