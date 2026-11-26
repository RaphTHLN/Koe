#pragma once

#include "DspUtils.h"
#include <array>
#include <atomic>

struct DenoiseState; // RNNoise opaque state (rnnoise.h)

namespace koe
{
/** RNNoise voice denoiser. RNNoise works on 10 ms frames (480 samples at
    48 kHz), so this module always delays the signal by exactly one frame,
    whether it is enabled or not: the plugin latency never changes.
    At any other sample rate than 48 kHz it stays bypassed (delay only). */
class Denoiser
{
public:
    static constexpr int frameSize = 480;

    struct Settings
    {
        bool enabled = true;
        float mix = 1.0f; // 0..1
    };

    Denoiser();
    ~Denoiser();

    void prepare (double sampleRate, int maxBlock);
    void reset() noexcept;
    void setSettings (const Settings& s) noexcept;
    void process (float* x, int numSamples) noexcept;

    int getLatencySamples() const noexcept { return frameSize; }

    /** False when the sample rate is not 48 kHz (RNNoise needs 48 kHz). */
    bool isAvailable() const noexcept { return available.load (std::memory_order_relaxed); }

    /** Voice activity probability (0..1) of the last frame, from RNNoise. */
    float getVoiceProbability() const noexcept { return voiceProbability.load (std::memory_order_relaxed); }

private:
    void processFrame() noexcept;

    DenoiseState* state = nullptr;

    std::array<float, frameSize> inFrame {}; // scaled to the 16-bit range RNNoise expects
    std::array<float, frameSize> dryIn {}, dryOut {}, wetOut {};
    int position = 0;

    Settings current;
    EnableFade fade;
    juce::SmoothedValue<float> mix { 1.0f };

    std::atomic<bool> available { false };
    std::atomic<float> voiceProbability { 0.0f };

    JUCE_DECLARE_NON_COPYABLE (Denoiser)
};
} // namespace koe
