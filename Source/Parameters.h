#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

/** Parameter IDs. They are saved in host sessions: never rename one. */
namespace koe::id
{
// Input
inline constexpr const char* inSource = "in_source";
inline constexpr const char* inTrim = "in_trim";
// High-pass
inline constexpr const char* hpfOn = "hpf_on";
inline constexpr const char* hpfFreq = "hpf_freq";
inline constexpr const char* hpfSlope = "hpf_slope";
// Denoiser
inline constexpr const char* dnOn = "dn_on";
inline constexpr const char* dnMix = "dn_mix";
// Gate
inline constexpr const char* gateOn = "gate_on";
inline constexpr const char* gateThresh = "gate_thresh";
inline constexpr const char* gateRange = "gate_range";
inline constexpr const char* gateAttack = "gate_attack";
inline constexpr const char* gateHold = "gate_hold";
inline constexpr const char* gateRelease = "gate_release";
// EQ
inline constexpr const char* eqOn = "eq_on";
inline constexpr const char* eqLowFreq = "eq_low_freq";
inline constexpr const char* eqLowGain = "eq_low_gain";
inline constexpr const char* eqMid1Freq = "eq_mid1_freq";
inline constexpr const char* eqMid1Gain = "eq_mid1_gain";
inline constexpr const char* eqMid1Q = "eq_mid1_q";
inline constexpr const char* eqMid2Freq = "eq_mid2_freq";
inline constexpr const char* eqMid2Gain = "eq_mid2_gain";
inline constexpr const char* eqMid2Q = "eq_mid2_q";
inline constexpr const char* eqHighFreq = "eq_high_freq";
inline constexpr const char* eqHighGain = "eq_high_gain";
// Compressor
inline constexpr const char* compOn = "comp_on";
inline constexpr const char* compThresh = "comp_thresh";
inline constexpr const char* compRatio = "comp_ratio";
inline constexpr const char* compAttack = "comp_attack";
inline constexpr const char* compRelease = "comp_release";
inline constexpr const char* compKnee = "comp_knee";
inline constexpr const char* compMakeup = "comp_makeup";
// Tone
inline constexpr const char* toneLow = "tone_low";
inline constexpr const char* toneMid = "tone_mid";
inline constexpr const char* toneAir = "tone_air";
// De-esser
inline constexpr const char* dsOn = "ds_on";
inline constexpr const char* dsFreq = "ds_freq";
inline constexpr const char* dsThresh = "ds_thresh";
inline constexpr const char* dsRange = "ds_range";
// Output
inline constexpr const char* outGain = "out_gain";
inline constexpr const char* limOn = "lim_on";
inline constexpr const char* limCeiling = "lim_ceiling";
} // namespace koe::id

namespace koe
{
juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

/** Raw parameter values, looked up once so the audio thread never searches by string. */
struct ParameterRefs
{
    explicit ParameterRefs (juce::AudioProcessorValueTreeState& state);

    std::atomic<float>* inSource;
    std::atomic<float>* inTrim;

    std::atomic<float>* hpfOn;
    std::atomic<float>* hpfFreq;
    std::atomic<float>* hpfSlope;

    std::atomic<float>* dnOn;
    std::atomic<float>* dnMix;

    std::atomic<float>* gateOn;
    std::atomic<float>* gateThresh;
    std::atomic<float>* gateRange;
    std::atomic<float>* gateAttack;
    std::atomic<float>* gateHold;
    std::atomic<float>* gateRelease;

    std::atomic<float>* eqOn;
    std::atomic<float>* eqLowFreq;
    std::atomic<float>* eqLowGain;
    std::atomic<float>* eqMid1Freq;
    std::atomic<float>* eqMid1Gain;
    std::atomic<float>* eqMid1Q;
    std::atomic<float>* eqMid2Freq;
    std::atomic<float>* eqMid2Gain;
    std::atomic<float>* eqMid2Q;
    std::atomic<float>* eqHighFreq;
    std::atomic<float>* eqHighGain;

    std::atomic<float>* compOn;
    std::atomic<float>* compThresh;
    std::atomic<float>* compRatio;
    std::atomic<float>* compAttack;
    std::atomic<float>* compRelease;
    std::atomic<float>* compKnee;
    std::atomic<float>* compMakeup;

    std::atomic<float>* toneLow;
    std::atomic<float>* toneMid;
    std::atomic<float>* toneAir;

    std::atomic<float>* dsOn;
    std::atomic<float>* dsFreq;
    std::atomic<float>* dsThresh;
    std::atomic<float>* dsRange;

    std::atomic<float>* outGain;
    std::atomic<float>* limOn;
    std::atomic<float>* limCeiling;
};
} // namespace koe
