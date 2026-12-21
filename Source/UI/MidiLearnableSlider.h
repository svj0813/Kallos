#pragma once
#include <JuceHeader.h>
#include "KallosTheme.h"

//==============================================================================
class MidiLearnableSlider : public juce::Slider
{
public:
    std::function<void()> onRightClick;

    void setMidiLearnState (int newBoundCC, bool newIsLearning)
    {
        if (boundCC != newBoundCC || isLearning != newIsLearning)
        {
            boundCC = newBoundCC;
            isLearning = newIsLearning;
            repaint();
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
        {
            if (onRightClick)
                onRightClick();
            return;
        }
        juce::Slider::mouseDown (e);
    }

    void paint (juce::Graphics& g) override
    {
        juce::Slider::paint (g);

        if (isLearning)
        {
            auto b = getLocalBounds().toFloat().reduced (1.0f);
            g.setColour (HaloPalette::amberGold);
            g.drawRoundedRectangle (b, 3.0f, 1.2f);

            auto badge = juce::Rectangle<float> (b.getRight() - 32.0f, b.getY() + 1.0f, 31.0f, 11.0f);
            g.setColour (HaloPalette::amberGold);
            g.fillRoundedRectangle (badge, 1.5f);
            g.setColour (HaloPalette::obsidian);
            g.setFont (HaloType::mono (7.2f, true));
            g.drawText ("LRN", badge, juce::Justification::centred);
        }
        else if (boundCC >= 0)
        {
            auto b = getLocalBounds().toFloat();
            auto badge = juce::Rectangle<float> (b.getRight() - 32.0f, b.getY() + 1.0f, 31.0f, 11.0f);
            g.setColour (HaloPalette::oled);
            g.fillRoundedRectangle (badge, 1.5f);
            g.setColour (HaloPalette::hairline);
            g.drawRoundedRectangle (badge, 1.5f, 0.8f);
            g.setColour (HaloPalette::amberGold);
            g.setFont (HaloType::mono (7.2f, true));
            g.drawText ("CC" + juce::String (boundCC), badge, juce::Justification::centred);
        }
    }

private:
    int  boundCC = -1;
    bool isLearning = false;
};
