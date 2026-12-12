#pragma once

#include "PluginProcessor.h"
#include <kotoba_ui/kotoba_ui.h>

/** Koe's window, in the Kotoba Audio design system (light theme by default).
    The layout is designed at 1180 x 964 and scaled as a whole, so the window can
    be resized while keeping its proportions. */
class KoeAudioProcessorEditor final : public juce::AudioProcessorEditor
{
public:
    explicit KoeAudioProcessorEditor (KoeAudioProcessor&);
    ~KoeAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int baseWidth = 1180;
    static constexpr int baseHeight = 964;

private:
    class Content;

    KoeAudioProcessor& koeProcessor;
    kotoba::LookAndFeel lookAndFeel; // declared before the components that use it
    std::unique_ptr<Content> content;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KoeAudioProcessorEditor)
};
