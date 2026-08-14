#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

class VoxframeLookAndFeel : public juce::LookAndFeel_V4
{
public:
    VoxframeLookAndFeel()
    {
        setColour(juce::Slider::thumbColourId, juce::Colour(0xffe0e0e0));
        setColour(juce::ToggleButton::textColourId, juce::Colours::black);
    }

    void drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPos, float minSliderPos, float maxSliderPos,
                          const juce::Slider::SliderStyle style, juce::Slider& slider) override
    {
        juce::Rectangle<int> area(x, y, width, height);
        g.setColour(juce::Colour(0xffe6e6e6));
        g.fillRoundedRectangle(area.toFloat(), 8.0f);

        // track
        g.setColour(juce::Colour(0xffcfcfcf));
        g.fillRect(area.reduced(6));

        // thumb
        g.setColour(juce::Colour(0xfff2f2f2));
        g.fillEllipse((float)sliderPos - 8.0f, (float)area.getCentreY() - 8.0f, 16.0f, 16.0f);
    }

    void drawToggleButton(juce::Graphics& g, juce::ToggleButton& toggle, bool /*isMouseOver*/, bool /*isMouseDown*/) override
    {
        auto area = toggle.getLocalBounds().toFloat().reduced(4.0f);
        // neomorphic raised or inset
        if (toggle.getToggleState())
        {
            g.setColour(juce::Colour(0xffdcdcdc));
            g.fillRoundedRectangle(area, 6.0f);
        }
        else
        {
            g.setColour(juce::Colour(0xffefefef));
            g.fillRoundedRectangle(area, 6.0f);
        }

        g.setColour(juce::Colours::black);
        g.setFont(13.0f);
        g.drawFittedText(toggle.getButtonText(), toggle.getLocalBounds(), juce::Justification::centred, 1);
    }
};
