#include "Denoiser.h"

#include <rnnoise.h>

namespace koe
{
Denoiser::Denoiser()
{
    jassert (rnnoise_get_frame_size() == frameSize);
}

Denoiser::~Denoiser()
{
    if (state != nullptr)
        rnnoise_destroy (state);
}

void Denoiser::prepare (double sampleRate, int /*maxBlock*/)
{
    const bool is48k = std::abs (sampleRate - 48000.0) < 1.0;

    // Allocates: only ever done here, never on the audio thread.
    if (is48k && state == nullptr)
        state = rnnoise_create (nullptr); // nullptr = built-in model

    available.store (is48k && state != nullptr);

    fade.prepare (sampleRate, current.enabled);
    mix.reset (sampleRate, 0.05);
    mix.setCurrentAndTargetValue (current.mix);
    reset();
}

void Denoiser::reset() noexcept
{
    inFrame.fill (0.0f);
    dryIn.fill (0.0f);
    dryOut.fill (0.0f);
    wetOut.fill (0.0f);
    position = 0;
    voiceProbability.store (0.0f);
    // RNNoise's own recurrent state is not reset: it re-adapts within a few frames.
}

void Denoiser::setSettings (const Settings& s) noexcept
{
    current = s;
    fade.setEnabled (s.enabled);
    mix.setTargetValue (s.mix);
}

void Denoiser::process (float* x, int numSamples) noexcept
{
    for (int i = 0; i < numSamples; ++i)
    {
        const float input = x[i];
        inFrame[(size_t) position] = input * 32768.0f;
        dryIn[(size_t) position] = input;

        // Output comes from the frame processed one frame earlier: dry and
        // wet are delayed by the same amount, so mixing them is phase-aligned.
        const float dry = dryOut[(size_t) position];
        const float wet = wetOut[(size_t) position];
        const float amount = fade.next() * mix.getNextValue();
        x[i] = dry + amount * (wet - dry);

        if (++position == frameSize)
        {
            processFrame();
            position = 0;
        }
    }
}

void Denoiser::processFrame() noexcept
{
    dryOut = dryIn;

    if (isAvailable() && ! fade.isOff())
    {
        voiceProbability.store (rnnoise_process_frame (state, wetOut.data(), inFrame.data()),
                                std::memory_order_relaxed);

        for (auto& s : wetOut)
            s *= 1.0f / 32768.0f;
    }
    else
    {
        wetOut = dryIn;
        voiceProbability.store (0.0f, std::memory_order_relaxed);
    }
}
} // namespace koe
