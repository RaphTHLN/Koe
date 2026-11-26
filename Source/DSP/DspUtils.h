#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <algorithm>
#include <cmath>

namespace koe
{
/** While a parameter glides (frequency, gain...), filter coefficients are
    recomputed once every kControlBlock samples. */
inline constexpr int kControlBlock = 32;

inline float dbToGain (float db) noexcept { return std::pow (10.0f, db * 0.05f); }

/** Floors at -180 dB so that silence never produces -inf. */
inline float gainToDb (float gain) noexcept { return 20.0f * std::log10 (std::max (gain, 1.0e-9f)); }

/** One-pole smoothing coefficient for a time constant given in milliseconds. */
inline float timeCoeff (float ms, double sampleRate) noexcept
{
    const double samples = std::max (1.0e-3, static_cast<double> (ms) * 0.001 * sampleRate);
    return static_cast<float> (std::exp (-1.0 / samples));
}

/** 10 ms crossfade between the dry and processed signal when a module is
    switched on or off, so toggling never clicks. */
class EnableFade
{
public:
    void prepare (double sampleRate, bool enabled)
    {
        on = enabled;
        value.reset (sampleRate, 0.01);
        value.setCurrentAndTargetValue (enabled ? 1.0f : 0.0f);
    }

    /** Returns true when the module wakes up from fully off: its internal
        state is stale and should be reset by the caller. */
    bool setEnabled (bool enabled) noexcept
    {
        if (enabled == on)
            return false;

        const bool wasOff = isOff();
        on = enabled;
        value.setTargetValue (enabled ? 1.0f : 0.0f);
        return enabled && wasOff;
    }

    bool isOff() const noexcept { return ! on && ! value.isSmoothing(); }
    bool isTargetOn() const noexcept { return on; }
    float next() noexcept { return value.getNextValue(); }

private:
    bool on = true;
    juce::SmoothedValue<float> value { 1.0f };
};
} // namespace koe
