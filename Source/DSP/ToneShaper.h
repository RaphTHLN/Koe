#pragma once

#include "Biquad.h"

namespace koe
{
/** "Tone booster": three macro knobs (0..1) that colour the voice.
    - Low End:   low shelf boost, with a small cut at 300 Hz against mud.
    - Mid Drive: presence bell plus parallel soft saturation of the 1-4 kHz band.
                 The band is limited, so the harmonics stay below Nyquist: no oversampling needed.
    - Air:       high shelf boost.
    All the curves are the constants below: tune them by ear. */
class ToneShaper
{
public:
    struct Settings
    {
        float low = 0.0f, mid = 0.0f, air = 0.0f; // 0..1
    };

    void prepare (double sampleRate, int /*maxBlock*/)
    {
        lowShelf.prepare (sampleRate, FilterType::lowShelf, lowShelfHz, 0.7071f, current.low * lowShelfMaxDb);
        mudCut.prepare (sampleRate, FilterType::peak, mudHz, 1.0f, current.low * mudMaxDb);
        presence.prepare (sampleRate, FilterType::peak, presenceHz, 0.8f, current.mid * presenceMaxDb);
        airShelf.prepare (sampleRate, FilterType::highShelf, airHz, 0.7071f, current.air * airMaxDb);

        satHighPass.setCoeffs (designBiquad (FilterType::highPass, sampleRate, satBandLowHz, 0.7071, 0.0));
        satLowPass.setCoeffs (designBiquad (FilterType::lowPass, sampleRate, satBandHighHz, 0.7071, 0.0));

        satMix.reset (sampleRate, 0.05);
        drive.reset (sampleRate, 0.05);
        satMix.setCurrentAndTargetValue (current.mid * satMaxMix);
        drive.setCurrentAndTargetValue (1.0f + current.mid * satMaxExtraDrive);

        reset();
    }

    void reset() noexcept
    {
        lowShelf.reset();
        mudCut.reset();
        presence.reset();
        airShelf.reset();
        satHighPass.reset();
        satLowPass.reset();
    }

    void setSettings (const Settings& s) noexcept
    {
        current = s;
        lowShelf.setTarget (lowShelfHz, 0.7071f, s.low * lowShelfMaxDb);
        mudCut.setTarget (mudHz, 1.0f, s.low * mudMaxDb);
        presence.setTarget (presenceHz, 0.8f, s.mid * presenceMaxDb);
        airShelf.setTarget (airHz, 0.7071f, s.air * airMaxDb);
        satMix.setTargetValue (s.mid * satMaxMix);
        drive.setTargetValue (1.0f + s.mid * satMaxExtraDrive);
    }

    void process (float* x, int numSamples) noexcept
    {
        for (int start = 0; start < numSamples; start += kControlBlock)
        {
            const int len = std::min (kControlBlock, numSamples - start);

            lowShelf.advance (len);
            mudCut.advance (len);
            presence.advance (len);
            airShelf.advance (len);

            const bool saturate = satMix.isSmoothing() || satMix.getTargetValue() > 0.0f;

            for (int i = start; i < start + len; ++i)
            {
                const float in = x[i];
                float y = airShelf.process (presence.process (mudCut.process (lowShelf.process (in))));

                // Band filters always run so that their state stays continuous.
                const float band = satLowPass.process (satHighPass.process (in));

                if (saturate)
                {
                    const float d = drive.getNextValue();
                    y += satMix.getNextValue() * std::tanh (d * band) / d;
                }

                x[i] = y;
            }
        }
    }

private:
    // --- Voicing (tune by ear) ---
    static constexpr float lowShelfHz = 120.0f, lowShelfMaxDb = 6.0f;
    static constexpr float mudHz = 300.0f, mudMaxDb = -2.0f;
    static constexpr float presenceHz = 1600.0f, presenceMaxDb = 4.0f;
    static constexpr float airHz = 10000.0f, airMaxDb = 6.0f;
    static constexpr double satBandLowHz = 1000.0, satBandHighHz = 4000.0;
    static constexpr float satMaxMix = 0.3f, satMaxExtraDrive = 5.0f;

    Settings current;
    SmoothedBiquad lowShelf, mudCut, presence, airShelf;
    Biquad satHighPass, satLowPass;
    juce::SmoothedValue<float> satMix { 0.0f }, drive { 1.0f };
};
} // namespace koe
