#include "Parameters.h"

namespace koe
{
namespace
{
using Range = juce::NormalisableRange<float>;
using Group = juce::AudioProcessorParameterGroup;

Range linear (float min, float max, float step = 0.0f)
{
    return { min, max, step };
}

Range skewed (float min, float max, float centre)
{
    Range r (min, max);
    r.setSkewForCentre (centre);
    return r;
}

std::unique_ptr<juce::AudioParameterFloat> number (const char* id, const char* name, Range range,
                                                   float defaultValue, const char* unit, int decimals)
{
    auto attributes = juce::AudioParameterFloatAttributes()
                          .withLabel (unit)
                          .withStringFromValueFunction ([decimals] (float v, int) { return juce::String (v, decimals); });

    return std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name, range, defaultValue, attributes);
}

std::unique_ptr<juce::AudioParameterBool> toggle (const char* id, const char* name, bool defaultValue)
{
    return std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, defaultValue);
}

std::unique_ptr<juce::AudioParameterChoice> choice (const char* id, const char* name,
                                                    const juce::StringArray& choices, int defaultIndex)
{
    return std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, name, choices, defaultIndex);
}

std::atomic<float>* lookup (juce::AudioProcessorValueTreeState& state, const char* id)
{
    auto* p = state.getRawParameterValue (id);
    jassert (p != nullptr); // unknown parameter ID
    return p;
}
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<Group> ("input", "Input", "|",
        choice (id::inSource, "Input Source", { "Left (L)", "Right (R)", "Sum (L+R)" }, 0),
        number (id::inTrim, "Input Trim", linear (-24.0f, 24.0f), 0.0f, "dB", 1)));

    layout.add (std::make_unique<Group> ("hpf", "High-Pass", "|",
        toggle (id::hpfOn, "HPF On", true),
        number (id::hpfFreq, "HPF Frequency", skewed (20.0f, 300.0f, 80.0f), 80.0f, "Hz", 0),
        choice (id::hpfSlope, "HPF Slope", { "12 dB/oct", "24 dB/oct" }, 0)));

    layout.add (std::make_unique<Group> ("denoise", "Denoiser", "|",
        toggle (id::dnOn, "Denoiser On", true),
        number (id::dnMix, "Denoiser Mix", linear (0.0f, 100.0f), 100.0f, "%", 0)));

    layout.add (std::make_unique<Group> ("gate", "Gate", "|",
        toggle (id::gateOn, "Gate On", true),
        number (id::gateThresh, "Gate Threshold", linear (-80.0f, 0.0f), -45.0f, "dB", 1),
        number (id::gateRange, "Gate Range", linear (-80.0f, 0.0f), -40.0f, "dB", 1),
        number (id::gateAttack, "Gate Attack", skewed (0.1f, 50.0f, 5.0f), 1.0f, "ms", 1),
        number (id::gateHold, "Gate Hold", linear (0.0f, 500.0f), 80.0f, "ms", 0),
        number (id::gateRelease, "Gate Release", skewed (10.0f, 1000.0f, 150.0f), 150.0f, "ms", 0)));

    layout.add (std::make_unique<Group> ("eq", "EQ", "|",
        toggle (id::eqOn, "EQ On", true),
        number (id::eqLowFreq, "EQ Low Shelf Freq", skewed (20.0f, 500.0f, 100.0f), 100.0f, "Hz", 0),
        number (id::eqLowGain, "EQ Low Shelf Gain", linear (-18.0f, 18.0f), 0.0f, "dB", 1),
        number (id::eqMid1Freq, "EQ Mid 1 Freq", skewed (100.0f, 2000.0f, 450.0f), 400.0f, "Hz", 0),
        number (id::eqMid1Gain, "EQ Mid 1 Gain", linear (-18.0f, 18.0f), 0.0f, "dB", 1),
        number (id::eqMid1Q, "EQ Mid 1 Q", skewed (0.3f, 10.0f, 1.5f), 1.0f, "", 2),
        number (id::eqMid2Freq, "EQ Mid 2 Freq", skewed (500.0f, 8000.0f, 2000.0f), 2500.0f, "Hz", 0),
        number (id::eqMid2Gain, "EQ Mid 2 Gain", linear (-18.0f, 18.0f), 0.0f, "dB", 1),
        number (id::eqMid2Q, "EQ Mid 2 Q", skewed (0.3f, 10.0f, 1.5f), 1.0f, "", 2),
        number (id::eqHighFreq, "EQ High Shelf Freq", skewed (2000.0f, 20000.0f, 8000.0f), 8000.0f, "Hz", 0),
        number (id::eqHighGain, "EQ High Shelf Gain", linear (-18.0f, 18.0f), 0.0f, "dB", 1)));

    layout.add (std::make_unique<Group> ("comp", "Compressor", "|",
        toggle (id::compOn, "Comp On", true),
        number (id::compThresh, "Comp Threshold", linear (-60.0f, 0.0f), -20.0f, "dB", 1),
        number (id::compRatio, "Comp Ratio", skewed (1.0f, 20.0f, 4.0f), 3.0f, ":1", 1),
        number (id::compAttack, "Comp Attack", skewed (0.1f, 100.0f, 10.0f), 5.0f, "ms", 1),
        number (id::compRelease, "Comp Release", skewed (10.0f, 1000.0f, 150.0f), 120.0f, "ms", 0),
        number (id::compKnee, "Comp Knee", linear (0.0f, 12.0f), 6.0f, "dB", 1),
        number (id::compMakeup, "Comp Makeup", linear (-24.0f, 24.0f), 0.0f, "dB", 1)));

    layout.add (std::make_unique<Group> ("tone", "Tone", "|",
        number (id::toneLow, "Tone Low End", linear (0.0f, 100.0f), 0.0f, "%", 0),
        number (id::toneMid, "Tone Mid Drive", linear (0.0f, 100.0f), 0.0f, "%", 0),
        number (id::toneAir, "Tone Air", linear (0.0f, 100.0f), 0.0f, "%", 0)));

    layout.add (std::make_unique<Group> ("deesser", "De-esser", "|",
        toggle (id::dsOn, "De-esser On", true),
        number (id::dsFreq, "De-esser Freq", skewed (3000.0f, 10000.0f, 6000.0f), 6000.0f, "Hz", 0),
        number (id::dsThresh, "De-esser Threshold", linear (-50.0f, 0.0f), -30.0f, "dB", 1),
        number (id::dsRange, "De-esser Range", linear (-18.0f, 0.0f), -6.0f, "dB", 1)));

    layout.add (std::make_unique<Group> ("output", "Output", "|",
        number (id::outGain, "Output Gain", linear (-24.0f, 24.0f), 0.0f, "dB", 1),
        toggle (id::limOn, "Limiter On", true),
        number (id::limCeiling, "Limiter Ceiling", linear (-12.0f, 0.0f), -1.0f, "dB", 1)));

    return layout;
}

ParameterRefs::ParameterRefs (juce::AudioProcessorValueTreeState& s)
    : inSource (lookup (s, id::inSource)),
      inTrim (lookup (s, id::inTrim)),
      hpfOn (lookup (s, id::hpfOn)),
      hpfFreq (lookup (s, id::hpfFreq)),
      hpfSlope (lookup (s, id::hpfSlope)),
      dnOn (lookup (s, id::dnOn)),
      dnMix (lookup (s, id::dnMix)),
      gateOn (lookup (s, id::gateOn)),
      gateThresh (lookup (s, id::gateThresh)),
      gateRange (lookup (s, id::gateRange)),
      gateAttack (lookup (s, id::gateAttack)),
      gateHold (lookup (s, id::gateHold)),
      gateRelease (lookup (s, id::gateRelease)),
      eqOn (lookup (s, id::eqOn)),
      eqLowFreq (lookup (s, id::eqLowFreq)),
      eqLowGain (lookup (s, id::eqLowGain)),
      eqMid1Freq (lookup (s, id::eqMid1Freq)),
      eqMid1Gain (lookup (s, id::eqMid1Gain)),
      eqMid1Q (lookup (s, id::eqMid1Q)),
      eqMid2Freq (lookup (s, id::eqMid2Freq)),
      eqMid2Gain (lookup (s, id::eqMid2Gain)),
      eqMid2Q (lookup (s, id::eqMid2Q)),
      eqHighFreq (lookup (s, id::eqHighFreq)),
      eqHighGain (lookup (s, id::eqHighGain)),
      compOn (lookup (s, id::compOn)),
      compThresh (lookup (s, id::compThresh)),
      compRatio (lookup (s, id::compRatio)),
      compAttack (lookup (s, id::compAttack)),
      compRelease (lookup (s, id::compRelease)),
      compKnee (lookup (s, id::compKnee)),
      compMakeup (lookup (s, id::compMakeup)),
      toneLow (lookup (s, id::toneLow)),
      toneMid (lookup (s, id::toneMid)),
      toneAir (lookup (s, id::toneAir)),
      dsOn (lookup (s, id::dsOn)),
      dsFreq (lookup (s, id::dsFreq)),
      dsThresh (lookup (s, id::dsThresh)),
      dsRange (lookup (s, id::dsRange)),
      outGain (lookup (s, id::outGain)),
      limOn (lookup (s, id::limOn)),
      limCeiling (lookup (s, id::limCeiling))
{
}
} // namespace koe
