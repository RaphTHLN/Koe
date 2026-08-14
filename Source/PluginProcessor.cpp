#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "HPFProcessor.h"
#include <cmath>
#include <algorithm>

MyFirstGainAudioProcessor::MyFirstGainAudioProcessor()
    : AudioProcessor(BusesProperties()
                          .withInput("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PARAMETERS", createParameterLayout())
{
}

MyFirstGainAudioProcessor::~MyFirstGainAudioProcessor() {}

juce::AudioProcessorValueTreeState::ParameterLayout MyFirstGainAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    // HPF module
    params.push_back(std::make_unique<juce::AudioParameterBool>("hpf_enabled", "HPF Enabled", true));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("hpf_freq", "HPF Frequency",
        juce::NormalisableRange<float>(20.0f, 500.0f, 0.1f), 80.0f));

    // Gate module
    params.push_back(std::make_unique<juce::AudioParameterBool>("gate_enabled", "Gate Enabled", true));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("gate_threshold", "Gate Threshold (dB)",
        juce::NormalisableRange<float>(-80.0f, 0.0f, 0.1f), -50.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("gate_ratio", "Gate Ratio",
        juce::NormalisableRange<float>(1.0f, 20.0f, 0.1f), 4.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("gate_attack", "Gate Attack (ms)",
        juce::NormalisableRange<float>(0.1f, 100.0f, 0.1f), 5.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("gate_release", "Gate Release (ms)",
        juce::NormalisableRange<float>(10.0f, 500.0f, 1.0f), 100.0f));
    params.push_back(std::make_unique<juce::AudioParameterBool>("gate_mode_expander", "Gate Mode Expander", false));

    // EQ - 4 bands
    params.push_back(std::make_unique<juce::AudioParameterBool>("eq_enabled", "EQ Enabled", true));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("eq_low_gain", "Low Shelf Gain (dB)",
        juce::NormalisableRange<float>(-18.0f, 18.0f, 0.1f), 0.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("eq_low_freq", "Low Shelf Freq (Hz)",
        juce::NormalisableRange<float>(20.0f, 500.0f, 1.0f), 120.0f));

    // Mid1
    params.push_back(std::make_unique<juce::AudioParameterFloat>("eq_mid1_gain", "Mid1 Gain (dB)",
        juce::NormalisableRange<float>(-18.0f, 18.0f, 0.1f), 0.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("eq_mid1_freq", "Mid1 Freq (Hz)",
        juce::NormalisableRange<float>(200.0f, 2000.0f, 1.0f), 800.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("eq_mid1_q", "Mid1 Q",
        juce::NormalisableRange<float>(0.3f, 10.0f, 0.01f), 1.0f));

    // Mid2
    params.push_back(std::make_unique<juce::AudioParameterFloat>("eq_mid2_gain", "Mid2 Gain (dB)",
        juce::NormalisableRange<float>(-18.0f, 18.0f, 0.1f), 0.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("eq_mid2_freq", "Mid2 Freq (Hz)",
        juce::NormalisableRange<float>(500.0f, 5000.0f, 1.0f), 2000.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("eq_mid2_q", "Mid2 Q",
        juce::NormalisableRange<float>(0.3f, 10.0f, 0.01f), 1.0f));

    // High shelf
    params.push_back(std::make_unique<juce::AudioParameterFloat>("eq_high_gain", "High Shelf Gain (dB)",
        juce::NormalisableRange<float>(-18.0f, 18.0f, 0.1f), 0.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("eq_high_freq", "High Shelf Freq (Hz)",
        juce::NormalisableRange<float>(2000.0f, 20000.0f, 1.0f), 8000.0f));

    // Compressor
    params.push_back(std::make_unique<juce::AudioParameterBool>("comp_enabled", "Compressor Enabled", true));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("comp_threshold", "Compressor Threshold (dB)",
        juce::NormalisableRange<float>(-60.0f, 0.0f, 0.1f), -18.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("comp_ratio", "Compressor Ratio",
        juce::NormalisableRange<float>(1.0f, 20.0f, 0.1f), 3.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("comp_attack", "Compressor Attack (ms)",
        juce::NormalisableRange<float>(0.1f, 100.0f, 0.1f), 10.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("comp_release", "Compressor Release (ms)",
        juce::NormalisableRange<float>(10.0f, 1000.0f, 1.0f), 100.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("comp_makeup", "Compressor Makeup (dB)",
        juce::NormalisableRange<float>(-12.0f, 12.0f, 0.1f), 0.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("comp_knee", "Compressor Knee (dB)",
        juce::NormalisableRange<float>(0.0f, 12.0f, 0.1f), 3.0f));

    // De-esser
    params.push_back(std::make_unique<juce::AudioParameterBool>("deesser_enabled", "DeEsser Enabled", true));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("deesser_freq", "DeEsser Freq (Hz)",
        juce::NormalisableRange<float>(3000.0f, 9000.0f, 1.0f), 6000.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("deesser_threshold", "DeEsser Threshold (dB)",
        juce::NormalisableRange<float>(-40.0f, 0.0f, 0.1f), -18.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("deesser_amount", "DeEsser Amount",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.5f));

    // Output stage
    params.push_back(std::make_unique<juce::AudioParameterFloat>("out_gain", "Output Gain (dB)",
        juce::NormalisableRange<float>(-24.0f, 24.0f, 0.1f), 0.0f));

    return { params.begin(), params.end() };
}

void MyFirstGainAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    hpf.prepare(sampleRate, samplesPerBlock);
    gate.prepare(sampleRate, samplesPerBlock);
    eq.prepare(sampleRate, samplesPerBlock);
    comp.prepare(sampleRate, samplesPerBlock);
    deesser.prepare(sampleRate, samplesPerBlock);
    limiter.prepare(sampleRate, samplesPerBlock);
}

void MyFirstGainAudioProcessor::releaseResources() {}

bool MyFirstGainAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    // On accepte mono ou stereo, en entrée comme en sortie, mais input et output
    // doivent matcher (pas de conversion mono->stereo implicite ici)
    const auto& mainOut = layouts.getMainOutputChannelSet();
    const auto& mainIn  = layouts.getMainInputChannelSet();

    if (mainOut != juce::AudioChannelSet::mono() && mainOut != juce::AudioChannelSet::stereo())
        return false;

    if (mainIn != mainOut)
        return false;

    return true;
}

void MyFirstGainAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    // HPF
    bool hpfEnabled = apvts.getRawParameterValue("hpf_enabled")->load() > 0.5f;
    float hpfFreq = apvts.getRawParameterValue("hpf_freq")->load();
    hpf.setEnabled(hpfEnabled);
    hpf.setCutoffHz(hpfFreq);
    hpf.process(buffer);

    // Gate
    gate.setEnabled(apvts.getRawParameterValue("gate_enabled")->load() > 0.5f);
    gate.setThresholdDb(apvts.getRawParameterValue("gate_threshold")->load());
    gate.setRatio(apvts.getRawParameterValue("gate_ratio")->load());
    gate.setAttackMs(apvts.getRawParameterValue("gate_attack")->load());
    gate.setReleaseMs(apvts.getRawParameterValue("gate_release")->load());
    gate.setExpanderMode(apvts.getRawParameterValue("gate_mode_expander")->load() > 0.5f);
    gate.process(buffer);

    // EQ
    eq.setEnabled(apvts.getRawParameterValue("eq_enabled")->load() > 0.5f);
    eq.setLowParams(apvts.getRawParameterValue("eq_low_freq")->load(), apvts.getRawParameterValue("eq_low_gain")->load());
    eq.setMid1Params(apvts.getRawParameterValue("eq_mid1_freq")->load(), apvts.getRawParameterValue("eq_mid1_q")->load(), apvts.getRawParameterValue("eq_mid1_gain")->load());
    eq.setMid2Params(apvts.getRawParameterValue("eq_mid2_freq")->load(), apvts.getRawParameterValue("eq_mid2_q")->load(), apvts.getRawParameterValue("eq_mid2_gain")->load());
    eq.setHighParams(apvts.getRawParameterValue("eq_high_freq")->load(), apvts.getRawParameterValue("eq_high_gain")->load());
    eq.process(buffer);

    // Compressor
    comp.setEnabled(apvts.getRawParameterValue("comp_enabled")->load() > 0.5f);
    comp.setThreshold(apvts.getRawParameterValue("comp_threshold")->load());
    comp.setRatio(apvts.getRawParameterValue("comp_ratio")->load());
    comp.setAttackMs(apvts.getRawParameterValue("comp_attack")->load());
    comp.setReleaseMs(apvts.getRawParameterValue("comp_release")->load());
    comp.setMakeupDb(apvts.getRawParameterValue("comp_makeup")->load());
    comp.setKneeDb(apvts.getRawParameterValue("comp_knee")->load());
    comp.process(buffer);

    // De-esser
    deesser.setEnabled(apvts.getRawParameterValue("deesser_enabled")->load() > 0.5f);
    deesser.setFreq(apvts.getRawParameterValue("deesser_freq")->load());
    deesser.setThresholdDb(apvts.getRawParameterValue("deesser_threshold")->load());
    deesser.setAmount(apvts.getRawParameterValue("deesser_amount")->load());
    deesser.process(buffer);

    // Output stage / Limiter
    limiter.setOutputGainDb(apvts.getRawParameterValue("out_gain")->load());
    limiter.process(buffer);
}

juce::AudioProcessorEditor* MyFirstGainAudioProcessor::createEditor()
{
    return new MyFirstGainAudioProcessorEditor(*this);
}

void MyFirstGainAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void MyFirstGainAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName(apvts.state.getType()))
        apvts.replaceState(juce::ValueTree::fromXml(*xmlState));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MyFirstGainAudioProcessor();
}