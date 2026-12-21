#pragma once
#include <JuceHeader.h>
#include "KallosTheme.h"

//==============================================================================
// Flagship Hardware LookAndFeel
//==============================================================================
class BoutiqueLookAndFeel : public juce::LookAndFeel_V4
{
public:
    BoutiqueLookAndFeel();

    //--------------------------------------------------------------------------
    // Buttons / switches
    //--------------------------------------------------------------------------
    static juce::String buttonStyle (juce::Button& b);
    static bool buttonActive (juce::Button& b);

    void drawButtonBackground (juce::Graphics& g, juce::Button& button,
                               const juce::Colour& backgroundColour,
                               bool shouldDrawButtonAsHighlighted,
                               bool shouldDrawButtonAsDown) override;

    void drawButtonText (juce::Graphics& g, juce::TextButton& button,
                         bool shouldDrawButtonAsHighlighted,
                         bool shouldDrawButtonAsDown) override;

    //--------------------------------------------------------------------------
    // Combo / preset LCD
    //--------------------------------------------------------------------------
    juce::Font getComboBoxFont (juce::ComboBox&) override;

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override;

    void drawComboBox (juce::Graphics& g, int width, int height, bool,
                       int, int, int, int, juce::ComboBox& box) override;

    juce::Font getPopupMenuFont() override;

    //--------------------------------------------------------------------------
    // Labels + OLED readouts
    //--------------------------------------------------------------------------
    juce::Label* createSliderTextBox (juce::Slider& slider) override;

    juce::Font getLabelFont (juce::Label& label) override;

    void drawLabel (juce::Graphics& g, juce::Label& label) override;

    //--------------------------------------------------------------------------
    // Photoreal machined rotary knob
    //--------------------------------------------------------------------------
    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPosProportional, float rotaryStartAngle,
                           float rotaryEndAngle, juce::Slider& slider) override;

    //--------------------------------------------------------------------------
    // Machined vertical fader
    //--------------------------------------------------------------------------
    void drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPos, float, float,
                           const juce::Slider::SliderStyle style, juce::Slider& slider) override;
};
