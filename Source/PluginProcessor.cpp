#include "PluginProcessor.h"
#include "PluginEditor.h"

KoeAudioProcessor::KoeAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", koe::createParameterLayout()),
      params (apvts)
{
}

bool KoeAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto isMonoOrStereo = [] (const juce::AudioChannelSet& set)
    {
        return set == juce::AudioChannelSet::mono() || set == juce::AudioChannelSet::stereo();
    };

    return isMonoOrStereo (layouts.getMainInputChannelSet())
        && isMonoOrStereo (layouts.getMainOutputChannelSet());
}

void KoeAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    mono.assign ((size_t) std::max (1, samplesPerBlock), 0.0f);

    // Settings first, so that every module starts at its current values
    // instead of gliding from the defaults.
    updateSettings();

    input.prepare (sampleRate);
    highPass.prepare (sampleRate, samplesPerBlock);
    denoiser.prepare (sampleRate, samplesPerBlock);
    gate.prepare (sampleRate, samplesPerBlock);
    equalizer.prepare (sampleRate, samplesPerBlock);
    compressor.prepare (sampleRate, samplesPerBlock);
    tone.prepare (sampleRate, samplesPerBlock);
    deesser.prepare (sampleRate, samplesPerBlock);
    limiter.prepare (sampleRate, samplesPerBlock);

    setLatencySamples (denoiser.getLatencySamples() + limiter.getLatencySamples());
}

void KoeAudioProcessor::updateSettings() noexcept
{
    const auto& p = params;
    const auto value = [] (const std::atomic<float>* v) { return v->load (std::memory_order_relaxed); };
    const auto on = [&] (const std::atomic<float>* v) { return value (v) > 0.5f; };

    input.setSettings ({ .source = juce::roundToInt (value (p.inSource)),
                         .trimDb = value (p.inTrim) });

    highPass.setSettings ({ .enabled = on (p.hpfOn),
                            .freqHz = value (p.hpfFreq),
                            .steep = value (p.hpfSlope) > 0.5f });

    denoiser.setSettings ({ .enabled = on (p.dnOn),
                            .mix = value (p.dnMix) * 0.01f });

    gate.setSettings ({ .enabled = on (p.gateOn),
                        .thresholdDb = value (p.gateThresh),
                        .rangeDb = value (p.gateRange),
                        .attackMs = value (p.gateAttack),
                        .holdMs = value (p.gateHold),
                        .releaseMs = value (p.gateRelease) });

    equalizer.setSettings ({ .enabled = on (p.eqOn),
                             .lowFreq = value (p.eqLowFreq),
                             .lowGain = value (p.eqLowGain),
                             .mid1Freq = value (p.eqMid1Freq),
                             .mid1Gain = value (p.eqMid1Gain),
                             .mid1Q = value (p.eqMid1Q),
                             .mid2Freq = value (p.eqMid2Freq),
                             .mid2Gain = value (p.eqMid2Gain),
                             .mid2Q = value (p.eqMid2Q),
                             .highFreq = value (p.eqHighFreq),
                             .highGain = value (p.eqHighGain) });

    compressor.setSettings ({ .enabled = on (p.compOn),
                              .thresholdDb = value (p.compThresh),
                              .ratio = value (p.compRatio),
                              .attackMs = value (p.compAttack),
                              .releaseMs = value (p.compRelease),
                              .kneeDb = value (p.compKnee),
                              .makeupDb = value (p.compMakeup) });

    tone.setSettings ({ .low = value (p.toneLow) * 0.01f,
                        .mid = value (p.toneMid) * 0.01f,
                        .air = value (p.toneAir) * 0.01f });

    deesser.setSettings ({ .enabled = on (p.dsOn),
                           .freqHz = value (p.dsFreq),
                           .thresholdDb = value (p.dsThresh),
                           .rangeDb = value (p.dsRange) });

    limiter.setSettings ({ .outputGainDb = value (p.outGain),
                           .enabled = on (p.limOn),
                           .ceilingDb = value (p.limCeiling) });
}

void KoeAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numIn = std::min (getTotalNumInputChannels(), buffer.getNumChannels());
    const int numOut = std::min (getTotalNumOutputChannels(), buffer.getNumChannels());
    const int maxChunk = (int) mono.size();

    if (maxChunk == 0) // not prepared
    {
        buffer.clear();
        return;
    }

    updateSettings();

    // Hosts may send bigger blocks than announced: work in chunks of the prepared size.
    for (int start = 0; start < numSamples; start += maxChunk)
    {
        const int n = std::min (maxChunk, numSamples - start);
        float* x = mono.data();

        input.process (buffer, numIn, start, n, x);
        storePeak (inputPeak, x, n);
        highPass.process (x, n);
        denoiser.process (x, n);
        gate.process (x, n);
        equalizer.process (x, n);
        compressor.process (x, n);
        tone.process (x, n);
        deesser.process (x, n);
        limiter.process (x, n);
        storePeak (outputPeak, x, n);

        for (int ch = 0; ch < numOut; ++ch)
            buffer.copyFrom (ch, start, x, n);
    }
}

void KoeAudioProcessor::storePeak (std::atomic<float>& target, const float* x, int n) noexcept
{
    float peak = 0.0f;
    for (int i = 0; i < n; ++i)
        peak = std::max (peak, std::abs (x[i]));

    // Keep the maximum until the UI reads (and resets) it.
    float current = target.load (std::memory_order_relaxed);
    while (peak > current && ! target.compare_exchange_weak (current, peak, std::memory_order_relaxed))
    {
    }
}

juce::AudioProcessorEditor* KoeAudioProcessor::createEditor()
{
    return new KoeAudioProcessorEditor (*this);
}

void KoeAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    const auto state = apvts.copyState();
    if (const auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void KoeAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    const auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new KoeAudioProcessor();
}
