#include "KallosLookAndFeel.h"

namespace
{
    juce::String comboBoxStyle (juce::ComboBox& box)
    {
        return box.getProperties().getWithDefault ("haloStyle", juce::String()).toString();
    }
}

BoutiqueLookAndFeel::BoutiqueLookAndFeel()
    {
        setColour (juce::Slider::thumbColourId, HaloPalette::boneWhite);
        setColour (juce::Slider::rotarySliderFillColourId, HaloPalette::boneWhite);
        setColour (juce::Slider::rotarySliderOutlineColourId, HaloPalette::hairline);
        setColour (juce::Slider::textBoxBackgroundColourId, HaloPalette::oled);
        setColour (juce::Slider::textBoxTextColourId, HaloPalette::boneWhite);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);

        setColour (juce::TextButton::buttonColourId, HaloPalette::charcoal);
        setColour (juce::TextButton::buttonOnColourId, HaloPalette::amberGold);
        setColour (juce::TextButton::textColourOffId, HaloPalette::mutedText);
        setColour (juce::TextButton::textColourOnId, HaloPalette::obsidian);

        setColour (juce::ComboBox::backgroundColourId, HaloPalette::oled);
        setColour (juce::ComboBox::textColourId, HaloPalette::boneWhite);
        setColour (juce::ComboBox::outlineColourId, HaloPalette::hairline);
        setColour (juce::ComboBox::arrowColourId, HaloPalette::amberGold);
        setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff14161A));
        setColour (juce::PopupMenu::textColourId, HaloPalette::boneWhite);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, HaloPalette::amberGold.withAlpha (0.85f));
        setColour (juce::PopupMenu::highlightedTextColourId, HaloPalette::obsidian);
        setColour (juce::PopupMenu::headerTextColourId, HaloPalette::mutedText);
        setColour (juce::ScrollBar::thumbColourId, HaloPalette::hairline);
        setColour (juce::Label::textColourId, HaloPalette::mutedText);
        setColour (juce::TextEditor::backgroundColourId, HaloPalette::oled);
        setColour (juce::TextEditor::textColourId, HaloPalette::boneWhite);
        setColour (juce::TextEditor::highlightColourId, HaloPalette::amberGold.withAlpha (0.30f));
        setColour (juce::TextEditor::focusedOutlineColourId, HaloPalette::amberGold.withAlpha (0.55f));
    }

    //--------------------------------------------------------------------------
    // Buttons / switches
    //--------------------------------------------------------------------------

juce::String BoutiqueLookAndFeel::buttonStyle (juce::Button& b)
    {
        return b.getProperties().getWithDefault ("haloStyle", juce::String()).toString();
    }


bool BoutiqueLookAndFeel::buttonActive (juce::Button& b)
    {
        return b.getToggleState()
            || static_cast<bool> (b.getProperties().getWithDefault ("active", false));
    }


void BoutiqueLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button,
                               const juce::Colour& backgroundColour,
                               bool shouldDrawButtonAsHighlighted,
                               bool shouldDrawButtonAsDown)
    {
        const auto style = buttonStyle (button);
        const bool active = buttonActive (button);
        const bool down = shouldDrawButtonAsDown;
        const bool over = shouldDrawButtonAsHighlighted;
        auto b = button.getLocalBounds().toFloat();

        if (style == "step")
        {
            auto r = b.reduced (1.5f);
            HaloUi::drawMetalPlate (g, r, 2.0f, down, over);

            // Milled inner recess for the chevron
            g.setColour (juce::Colours::black.withAlpha (0.25f));
            g.drawRoundedRectangle (r.reduced (2.5f), 1.2f, 0.8f);
            return;
        }

        if (style == "stomp")
        {
            auto r = b.reduced (1.5f);
            HaloUi::drawMetalPlate (g, r, 4.0f, down, over,
                                    active ? HaloPalette::amberGold.withAlpha (0.14f) : juce::Colours::transparentBlack);

            // Rocker face
            auto face = r.reduced (2.4f);
            face.removeFromLeft (15.0f);
            juce::ColourGradient fg (active ? juce::Colour (0xff24221D) : juce::Colour (0xff1E2127),
                                      face.getX(), face.getY(),
                                      active ? juce::Colour (0xff12110E) : juce::Colour (0xff0E1013),
                                      face.getX(), face.getBottom(), false);
            g.setGradientFill (fg);
            g.fillRoundedRectangle (face, 2.2f);
            g.setColour (juce::Colours::white.withAlpha (0.10f));
            g.fillRect (face.getX() + 2.0f, face.getY() + 0.7f, face.getWidth() - 4.0f, 1.0f);
            g.setColour (juce::Colours::black.withAlpha (0.72f));
            g.drawRoundedRectangle (face.reduced (0.5f), 2.2f, 1.0f);

            // Recessed jewel LED
            HaloUi::drawJewel (g, r.getX() + 11.0f, r.getCentreY(), 3.5f, active);
            return;
        }

        if (style == "key" || style == "octave")
        {
            auto r = b.reduced (1.2f);
            const auto tint = active ? HaloPalette::amberGold.withAlpha (style == "octave" ? 0.20f : 0.12f)
                                     : juce::Colours::transparentBlack;
            HaloUi::drawMetalPlate (g, r, 3.0f, down, over, tint);

            // Small rocker bevel
            auto face = r.reduced (2.0f);
            face.removeFromTop (4.0f);
            g.setColour (juce::Colours::black.withAlpha (0.45f));
            g.fillRoundedRectangle (face, 1.8f);
            g.setColour (juce::Colours::white.withAlpha (0.07f));
            g.fillRect (face.getX() + 2.0f, face.getY() + 0.6f, face.getWidth() - 4.0f, 1.0f);

            // Jewel LED
            HaloUi::drawJewel (g, r.getCentreX(), r.getY() + 6.4f, 2.15f, active);
            return;
        }

        if (style == "tab")
        {
            auto r = b.reduced (1.5f);
            if (active)
            {
                g.setColour (juce::Colours::black.withAlpha (0.50f));
                g.fillRoundedRectangle (r.translated (1.0f, 2.0f), 3.0f);

                juce::ColourGradient cg (juce::Colour (0xffEEF3FA), r.getX(), r.getY(),
                                          juce::Colour (0xffAEBBCC), r.getX(), r.getBottom(), false);
                g.setGradientFill (cg);
                g.fillRoundedRectangle (r, 3.0f);

                g.setColour (juce::Colours::white.withAlpha (0.65f));
                g.fillRect (r.getX() + 3.0f, r.getY() + 0.7f, r.getWidth() - 6.0f, 1.0f);
                g.setColour (juce::Colours::black.withAlpha (0.55f));
                g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);
            }
            else
            {
                HaloUi::drawMetalPlate (g, r, 3.0f, down, over);
            }
            return;
        }

        // Default mini machined button
        auto r = b.reduced (1.2f);
        HaloUi::drawMetalPlate (g, r, 2.0f, down, over,
                                active ? HaloPalette::amberGold.withAlpha (0.25f) : juce::Colours::transparentBlack,
                                false);
        juce::ignoreUnused (backgroundColour);
    }


void BoutiqueLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& button,
                         bool shouldDrawButtonAsHighlighted,
                         bool shouldDrawButtonAsDown)
    {
        const auto style = buttonStyle (button);
        const bool active = buttonActive (button);
        auto b = button.getLocalBounds().toFloat();

        juce::Colour col = button.findColour (active ? juce::TextButton::textColourOnId
                                                     : juce::TextButton::textColourOffId);
        juce::Font f = HaloType::sans (9.5f, true, 0.10f);
        auto textArea = b;

        if (style == "stomp")
        {
            col = active ? HaloPalette::amberGold : HaloPalette::mutedText;
            f = HaloType::sans (9.5f, true, 0.14f);
            textArea.removeFromLeft (19.0f);
            textArea.removeFromRight (4.0f);
        }
        else if (style == "key")
        {
            col = active ? HaloPalette::amberGold : HaloPalette::mutedText;
            f = HaloType::sans (9.5f, true, 0.04f);
            textArea = textArea.withTrimmedTop (6.0f);
        }
        else if (style == "octave")
        {
            col = active ? HaloPalette::amberGold : HaloPalette::mutedText;
            f = HaloType::sans (9.5f, true, 0.08f);
            textArea = textArea.withTrimmedTop (6.0f);
        }
        else if (style == "tab")
        {
            col = active ? HaloPalette::obsidian : HaloPalette::mutedText;
            f = HaloType::sans (9.8f, true, 0.12f);
        }
        else if (style == "step")
        {
            col = shouldDrawButtonAsHighlighted ? HaloPalette::amberGold : HaloPalette::boneWhite;
            f = HaloType::sans (13.5f, true, 0.0f);
        }
        else
        {
            col = button.findColour (active ? juce::TextButton::textColourOnId
                                            : juce::TextButton::textColourOffId);
            if (style == "mini")
                f = HaloType::sans (9.0f, true, 0.10f);
        }

        if (! button.isEnabled())
            col = col.withAlpha (0.4f);

        g.setColour (col);
        g.setFont (f);
        g.drawFittedText (button.getButtonText(), textArea.toNearestInt(),
                          juce::Justification::centred, 1, 0.78f);

        juce::ignoreUnused (shouldDrawButtonAsDown);
    }

    //--------------------------------------------------------------------------
    // Combo / preset LCD
    //--------------------------------------------------------------------------

juce::Font BoutiqueLookAndFeel::getComboBoxFont (juce::ComboBox& box)
    {
        if (comboBoxStyle (box) == "arp")
            return HaloType::sans (8.6f, true, 0.0f);
        return HaloType::sans (11.0f, true, 0.03f);
    }


void BoutiqueLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
    {
        if (comboBoxStyle (box) == "arp")
            label.setBounds (7, 1, box.getWidth() - 17, box.getHeight() - 2);
        else
            label.setBounds (11, 1, box.getWidth() - 34, box.getHeight() - 2);

        label.setFont (getComboBoxFont (box));
        label.setJustificationType (juce::Justification::centredLeft);
        label.setColour (juce::Label::textColourId, HaloPalette::boneWhite);
        label.setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    }


void BoutiqueLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool,
                       int, int, int, int, juce::ComboBox& box)
    {
        const bool compact = comboBoxStyle (box) == "arp";
        auto b = juce::Rectangle<float> (0.0f, 0.0f, static_cast<float> (width), static_cast<float> (height))
                     .reduced (compact ? 0.5f : 1.0f);
        HaloUi::drawOledWell (g, b, compact ? 2.0f : 2.5f);

        // Subtle amber left-side status pip
        g.setColour (box.isEnabled() ? HaloPalette::amberGold.withAlpha (0.65f)
                                     : HaloPalette::dimText.withAlpha (0.4f));
        g.fillRoundedRectangle (b.getX() + (compact ? 2.0f : 3.0f), b.getCentreY() - (compact ? 3.0f : 4.0f),
                                compact ? 1.2f : 1.6f, compact ? 6.0f : 8.0f, 0.6f);

        // Milled chevron
        juce::Path arrow;
        const float cx = static_cast<float> (width) - (compact ? 8.0f : 11.0f);
        const float cy = static_cast<float> (height) * 0.5f;
        const float aw = compact ? 2.4f : 3.2f;
        arrow.startNewSubPath (cx - aw, cy - 1.4f);
        arrow.lineTo (cx, cy + 1.6f);
        arrow.lineTo (cx + aw, cy - 1.4f);
        g.setColour (HaloPalette::amberGold);
        g.strokePath (arrow, juce::PathStrokeType (compact ? 1.1f : 1.5f,
                                                   juce::PathStrokeType::curved,
                                                   juce::PathStrokeType::rounded));
    }


juce::Font BoutiqueLookAndFeel::getPopupMenuFont ()
    {
        return HaloType::sans (11.0f, false, 0.02f);
    }

    //--------------------------------------------------------------------------
    // Labels + OLED readouts
    //--------------------------------------------------------------------------

juce::Label* BoutiqueLookAndFeel::createSliderTextBox (juce::Slider& slider)
    {
        auto* l = LookAndFeel_V2::createSliderTextBox (slider);
        if (l == nullptr)
            return nullptr;

        const auto accent = slider.findColour (juce::Slider::rotarySliderFillColourId);
        const bool amber = accent.getSaturation() > 0.25f && accent.getRed() > accent.getBlue() + 20;
        const auto oledCol = amber ? HaloPalette::amberGold : HaloPalette::boneWhite;

        l->setFont (HaloType::mono (9.0f, true, 0.02f));
        l->setColour (juce::Label::backgroundColourId, HaloPalette::oled);
        l->setColour (juce::Label::textColourId, oledCol);
        l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
        l->setColour (juce::TextEditor::backgroundColourId, HaloPalette::oled);
        l->setColour (juce::TextEditor::textColourId, oledCol);
        l->setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
        l->setColour (juce::TextEditor::focusedOutlineColourId, HaloPalette::amberGold.withAlpha (0.55f));
        l->setBorderSize (juce::BorderSize<int> (1, 2, 1, 2));
        l->setJustificationType (juce::Justification::centred);
        l->getProperties().set ("haloOled", true);
        return l;
    }


juce::Font BoutiqueLookAndFeel::getLabelFont (juce::Label& label)
    {
        return label.getFont();
    }


void BoutiqueLookAndFeel::drawLabel (juce::Graphics& g, juce::Label& label)
    {
        const bool isOled = static_cast<bool> (label.getProperties().getWithDefault ("haloOled", false))
                         || label.findColour (juce::Label::backgroundColourId).getAlpha() > 0;
        const float alpha = label.isEnabled() ? 1.0f : 0.5f;
        auto textArea = label.getBorderSize().subtractedFrom (label.getLocalBounds());

        if (isOled)
        {
            auto r = label.getLocalBounds().toFloat().reduced (0.5f);
            HaloUi::drawOledWell (g, r, 2.0f);

            if (! label.isBeingEdited())
            {
                g.setColour (label.findColour (juce::Label::textColourId).withMultipliedAlpha (alpha));
                g.setFont (label.getFont());
                g.drawFittedText (label.getText(), textArea, label.getJustificationType(), 1, 0.72f);
            }
            return;
        }

        if (! label.isBeingEdited())
        {
            g.setColour (label.findColour (juce::Label::textColourId).withMultipliedAlpha (alpha));
            g.setFont (label.getFont());
            g.drawFittedText (label.getText().toUpperCase(), textArea, label.getJustificationType(), 1, 0.78f);
        }
    }

    //--------------------------------------------------------------------------
    // Photoreal machined rotary knob
    //--------------------------------------------------------------------------

void BoutiqueLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPosProportional, float rotaryStartAngle,
                           float rotaryEndAngle, juce::Slider& slider)
    {
        auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (2.0f);
        const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        if (radius < 7.0f)
            return;

        const float cx = bounds.getCentreX();
        const float cy = bounds.getCentreY();
        const float toAngle = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);
        const bool isPrimary = static_cast<bool> (slider.getProperties().getWithDefault ("isPrimaryMacro", false));
        const bool enabled = slider.isEnabled();

        juce::Colour accent = slider.findColour (juce::Slider::rotarySliderFillColourId);
        if (accent.getSaturation() < 0.22f)
            accent = HaloPalette::boneWhite;
        if (! enabled)
            accent = accent.withMultipliedAlpha (0.4f);

        const float arcR = radius - 1.5f;
        const float knobR = juce::jmax (5.0f, arcR - (isPrimary ? 6.4f : 6.0f));
        const float shadowX = juce::jlimit (1.6f, 3.0f, radius * 0.13f);
        const float shadowY = shadowX * 2.0f;

        // Directional soft drop shadow (top-left light -> bottom-right shadow)
        for (int i = 4; i >= 1; --i)
        {
            const float e = knobR + static_cast<float> (i) * 1.35f;
            g.setColour (juce::Colours::black.withAlpha (0.085f));
            g.fillEllipse (cx - e + shadowX, cy - e + shadowY, e * 2.0f, e * 2.0f);
        }

        // Recessed dark track groove
        juce::Path groove;
        groove.addCentredArc (cx, cy, arcR, arcR, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.strokePath (groove, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (juce::Colour (0xff0A0B0D));
        g.strokePath (groove, juce::PathStrokeType (3.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Perimeter tick marks (7 o'clock to 5 o'clock)
        for (int i = 0; i <= 10; ++i)
        {
            const float t = static_cast<float> (i) / 10.0f;
            const float a = rotaryStartAngle + t * (rotaryEndAngle - rotaryStartAngle);
            const bool major = (i == 0 || i == 5 || i == 10);
            const float r0 = arcR - (major ? 5.6f : 4.8f);
            const float r1 = arcR - 2.9f;
            const float s = std::sin (a);
            const float c = -std::cos (a);
            g.setColour (HaloPalette::boneWhite.withAlpha (major ? 0.34f : 0.14f));
            g.drawLine (cx + s * r0, cy + c * r0, cx + s * r1, cy + c * r1, major ? 1.1f : 0.8f);
        }

        // 2px refined value arc with a restrained under-glow
        if (enabled && sliderPosProportional > 0.002f)
        {
            juce::Path valueArc;
            valueArc.addCentredArc (cx, cy, arcR, arcR, 0.0f, rotaryStartAngle, toAngle, true);
            g.setColour (accent.withAlpha (0.16f));
            g.strokePath (valueArc, juce::PathStrokeType (4.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (accent);
            g.strokePath (valueArc, juce::PathStrokeType (1.9f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // Knob body outer recess
        g.setColour (juce::Colours::black.withAlpha (0.65f));
        g.fillEllipse (cx - knobR - 1.2f, cy - knobR - 1.2f, (knobR + 1.2f) * 2.0f, (knobR + 1.2f) * 2.0f);

        // Knurled outer grip ring
        juce::ColourGradient gripGrad (juce::Colour (0xff333842), cx - knobR * 0.8f, cy - knobR * 0.9f,
                                        juce::Colour (0xff0D0E11), cx + knobR * 0.9f, cy + knobR, false);
        g.setGradientFill (gripGrad);
        g.fillEllipse (cx - knobR, cy - knobR, knobR * 2.0f, knobR * 2.0f);

        const int numKnurl = juce::jmax (24, static_cast<int> (knobR * 2.6f));
        for (int i = 0; i < numKnurl; ++i)
        {
            const float a = static_cast<float> (i) * juce::MathConstants<float>::twoPi / static_cast<float> (numKnurl);
            const float s = std::sin (a);
            const float c = -std::cos (a);
            const float r0 = knobR * 0.80f;
            const float r1 = knobR * 0.97f;
            const bool bright = (i % 2) == 0;
            g.setColour (bright ? juce::Colours::white.withAlpha (0.075f)
                                : juce::Colours::black.withAlpha (0.34f));
            g.drawLine (cx + s * r0, cy + c * r0, cx + s * r1, cy + c * r1, 0.9f);
        }

        // Inner machined cap
        const float capR = knobR * 0.77f;
        juce::ColourGradient capGrad (juce::Colour (0xff363B45), cx - capR * 0.42f, cy - capR * 0.50f,
                                       juce::Colour (0xff181A1E), cx + capR * 0.55f, cy + capR * 0.65f, true);
        capGrad.addColour (0.42, juce::Colour (0xff2C3038));
        capGrad.addColour (0.78, juce::Colour (0xff1E2126));
        g.setGradientFill (capGrad);
        g.fillEllipse (cx - capR, cy - capR, capR * 2.0f, capR * 2.0f);

        // Recessed groove between grip ring and cap
        g.setColour (juce::Colours::black.withAlpha (0.70f));
        g.drawEllipse (cx - capR - 0.5f, cy - capR - 0.5f, (capR + 0.5f) * 2.0f, (capR + 0.5f) * 2.0f, 1.1f);
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.drawEllipse (cx - capR + 0.7f, cy - capR + 0.7f, (capR - 0.7f) * 2.0f, (capR - 0.7f) * 2.0f, 0.6f);

        // Lathe-turned conic sheen arcs
        juce::Path sheen;
        sheen.addCentredArc (cx, cy, capR * 0.88f, capR * 0.88f, 0.0f, -2.55f, -0.75f, true);
        g.setColour (juce::Colours::white.withAlpha (0.18f));
        g.strokePath (sheen, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        juce::Path sheen2;
        sheen2.addCentredArc (cx, cy, capR * 0.88f, capR * 0.88f, 0.0f, 0.65f, 2.35f, true);
        g.setColour (juce::Colours::black.withAlpha (0.24f));
        g.strokePath (sheen2, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Fine concentric lathe grooves
        for (float f : { 0.36f, 0.56f, 0.74f })
        {
            const float rr = capR * f;
            g.setColour (juce::Colours::black.withAlpha (0.13f));
            g.drawEllipse (cx - rr, cy - rr, rr * 2.0f, rr * 2.0f, 0.6f);
            g.setColour (juce::Colours::white.withAlpha (0.035f));
            g.drawEllipse (cx - rr + 0.6f, cy - rr + 0.6f, rr * 2.0f - 1.2f, rr * 2.0f - 1.2f, 0.5f);
        }

        // 1px top-edge specular rim highlight
        juce::Path rim;
        rim.addCentredArc (cx, cy, capR - 0.4f, capR - 0.4f, 0.0f, -2.65f, -0.55f, true);
        g.setColour (juce::Colours::white.withAlpha (0.34f));
        g.strokePath (rim, juce::PathStrokeType (0.95f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Center cap dot
        g.setColour (juce::Colours::black.withAlpha (0.52f));
        g.fillEllipse (cx - 1.5f, cy - 1.5f, 3.0f, 3.0f);
        g.setColour (juce::Colours::white.withAlpha (0.10f));
        g.drawEllipse (cx - 1.9f, cy - 1.9f, 3.8f, 3.8f, 0.5f);

        // Sharp machined indicator line with illuminated tip
        const float dirAngle = toAngle - juce::MathConstants<float>::halfPi;
        const float dx = std::cos (dirAngle);
        const float dy = std::sin (dirAngle);
        const float ir0 = capR * 0.24f;
        const float ir1 = capR * 0.86f;

        g.setColour (juce::Colours::black.withAlpha (0.82f));
        g.drawLine (cx + dx * ir0, cy + dy * ir0, cx + dx * ir1, cy + dy * ir1, 2.9f);
        g.setColour (isPrimary ? accent : HaloPalette::boneWhite);
        g.drawLine (cx + dx * ir0, cy + dy * ir0, cx + dx * ir1, cy + dy * ir1, 1.35f);

        const float tipX = cx + dx * (ir1 - 0.8f);
        const float tipY = cy + dy * (ir1 - 0.8f);
        g.setColour (accent.withAlpha (0.22f));
        g.fillEllipse (tipX - 3.2f, tipY - 3.2f, 6.4f, 6.4f);
        g.setColour (accent);
        g.fillEllipse (tipX - 1.55f, tipY - 1.55f, 3.1f, 3.1f);
        g.setColour (juce::Colours::white.withAlpha (0.55f));
        g.fillEllipse (tipX - 0.65f, tipY - 0.75f, 1.05f, 1.05f);
    }

    //--------------------------------------------------------------------------
    // Machined vertical fader
    //--------------------------------------------------------------------------

void BoutiqueLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPos, float, float,
                           const juce::Slider::SliderStyle style, juce::Slider& slider)
    {
        if (style != juce::Slider::LinearVertical)
            return;

        juce::Colour accent = slider.findColour (juce::Slider::thumbColourId);
        if (accent.getSaturation() < 0.22f)
            accent = HaloPalette::boneWhite;

        const float cx = static_cast<float> (x) + static_cast<float> (width) * 0.5f;
        const float top = static_cast<float> (y);
        const float bot = static_cast<float> (y + height);
        const float trackW = 6.0f;

        // Recessed fader slot
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillRoundedRectangle (cx - trackW * 0.5f - 1.5f, top - 1.0f, trackW + 3.0f, bot - top + 2.0f, 2.0f);
        g.setColour (HaloPalette::recessed);
        g.fillRoundedRectangle (cx - trackW * 0.5f, top, trackW, bot - top, 1.5f);
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.fillRect (cx + trackW * 0.5f - 0.5f, top + 2.0f, 1.0f, bot - top - 4.0f);

        // Filled level
        const float fillTop = juce::jlimit (top, bot, sliderPos);
        if (bot - fillTop > 0.5f)
        {
            g.setColour (accent.withAlpha (0.18f));
            g.fillRect (cx - 2.2f, fillTop, 4.4f, bot - fillTop);
            g.setColour (accent.withAlpha (0.82f));
            g.fillRect (cx - 1.0f, fillTop, 2.0f, bot - fillTop);
        }

        // Machined thumb bar
        const float thumbW = juce::jmin (22.0f, static_cast<float> (width) - 2.0f);
        const float thumbH = 9.0f;
        auto thumb = juce::Rectangle<float> (cx - thumbW * 0.5f, sliderPos - thumbH * 0.5f, thumbW, thumbH);

        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.fillRoundedRectangle (thumb.translated (1.5f, 2.5f), 2.0f);

        juce::ColourGradient tg (juce::Colour (0xff4A505A), thumb.getX(), thumb.getY(),
                                  juce::Colour (0xff1A1C20), thumb.getX(), thumb.getY() + thumbH, false);
        g.setGradientFill (tg);
        g.fillRoundedRectangle (thumb, 2.0f);

        g.setColour (juce::Colours::white.withAlpha (0.28f));
        g.fillRect (thumb.getX() + 2.0f, thumb.getY() + 0.7f, thumb.getWidth() - 4.0f, 1.0f);
        g.setColour (HaloPalette::amberGold);
        g.fillRect (thumb.getX() + 3.0f, thumb.getCentreY() - 0.6f, thumb.getWidth() - 6.0f, 1.2f);
        g.setColour (juce::Colours::black.withAlpha (0.8f));
        g.drawRoundedRectangle (thumb.reduced (0.5f), 2.0f, 1.0f);
    }

