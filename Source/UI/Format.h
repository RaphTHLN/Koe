#pragma once

#include <juce_core/juce_core.h>

namespace koe::ui
{
/** Turns UTF-8 source text into a juce::String (plain const char* must be ASCII). */
inline juce::String u8 (const char* text) { return juce::String::fromUTF8 (text); }

/** Number formatting for the UI (shown in JetBrains Mono): decimal point, real minus sign,
    always a unit ("2.0 kHz", "−3.5 dB"). */
namespace fmt
{
juce::String number (double value, int decimals, bool showPlus = false);
juce::String compact (double value, bool showPlus = false); // 0 decimals when round, else 1
juce::String db (double value, int decimals, bool showPlus = false);
juce::String dbCompact (double value);
juce::String hz (double value);
juce::String ms (double value);
juce::String percent (double value);
juce::String ratio (double value);
juce::String q (double value);
} // namespace fmt
} // namespace koe::ui
