#include "Format.h"

namespace koe::ui::fmt
{
juce::String number (double value, int decimals, bool showPlus)
{
    const double scale = std::pow (10.0, decimals);
    const double rounded = std::round (value * scale) / scale;
    const auto digits = juce::String (std::abs (rounded), decimals);

    if (rounded < 0.0)
        return u8 ("\xe2\x88\x92") + digits; // U+2212 minus sign
    if (showPlus)
        return "+" + digits;
    return digits;
}

juce::String compact (double value, bool showPlus)
{
    const bool round = std::abs (value - std::round (value)) < 0.05;
    return number (value, round ? 0 : 1, showPlus);
}

juce::String db (double value, int decimals, bool showPlus) { return number (value, decimals, showPlus) + " dB"; }
juce::String dbCompact (double value) { return compact (value) + " dB"; }

juce::String hz (double value)
{
    if (value >= 999.5)
        return number (value / 1000.0, 1) + " kHz";
    return number (value, 0) + " Hz";
}

juce::String ms (double value) { return (value < 10.0 ? compact (value) : number (value, 0)) + " ms"; }
juce::String percent (double value) { return number (value, 0) + " %"; }
juce::String ratio (double value) { return number (value, 1) + ":1"; }
juce::String q (double value) { return "Q " + number (value, 1); }
} // namespace koe::ui::fmt
