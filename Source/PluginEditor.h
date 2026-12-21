#pragma once
#include <JuceHeader.h>
#include <BinaryData.h>
#include "PluginProcessor.h"
#include "DSP/PresetBank.h"
#include "DSP/SetlistManager.h"
#include <array>
#include <deque>
#include <vector>
#include <initializer_list>

namespace HaloPalette
{
    inline const juce::Colour obsidian   { 0xff111214 };
    inline const juce::Colour gunmetal   { 0xff191B1F };
    inline const juce::Colour charcoal   { 0xff17191D };
    inline const juce::Colour recessed   { 0xff090A0C };
    inline const juce::Colour oled       { 0xff090A0C };
    inline const juce::Colour hairline   { 0xff2A2E35 };
    inline const juce::Colour steel      { 0xff2C3038 };
    inline const juce::Colour steelDark  { 0xff1A1C20 };
    inline const juce::Colour boneWhite  { 0xffDCE6F2 };
    inline const juce::Colour mutedText  { 0xff9DA3AE };
    inline const juce::Colour dimText    { 0xff5D626C };
    inline const juce::Colour amberGold  { 0xffE5A93C };
    inline const juce::Colour amberSoft  { 0xffF0C36B };
}

//==============================================================================
// Typography: geometric sans (Montserrat / Liberation Sans) + mono (JetBrains Mono / DejaVu Sans Mono)
//==============================================================================
namespace HaloType
{
    inline juce::Typeface::Ptr loadFirstFont (std::initializer_list<const char*> paths)
    {
        for (auto* path : paths)
        {
            const juce::File f (path);
            if (f.existsAsFile())
            {
                juce::MemoryBlock data;
                if (f.loadFileAsData (data) && data.getSize() > 0)
                    if (auto t = juce::Typeface::createSystemTypefaceFor (data.getData(), data.getSize()))
                        return t;
            }
        }
        return nullptr;
    }

    inline juce::Typeface::Ptr sansRegularType()
    {
        static auto t = loadFirstFont ({
            "/usr/share/fonts/julietaula-montserrat-fonts/Montserrat-Regular.otf",
            "/usr/share/fonts/truetype/montserrat/Montserrat-Regular.otf",
            "/usr/share/fonts/truetype/montserrat/Montserrat-Medium.otf",
            "/usr/share/fonts/truetype/inter/Inter-Regular.ttf"
        });
        return t;
    }

    inline juce::Typeface::Ptr sansMediumType()
    {
        static auto t = loadFirstFont ({
            "/usr/share/fonts/julietaula-montserrat-fonts/Montserrat-Medium.otf",
            "/usr/share/fonts/julietaula-montserrat-fonts/Montserrat-SemiBold.otf",
            "/usr/share/fonts/truetype/montserrat/Montserrat-Medium.otf",
            "/usr/share/fonts/truetype/inter/Inter-Medium.ttf"
        });
        return t;
    }

    inline juce::Typeface::Ptr sansBoldType()
    {
        static auto t = loadFirstFont ({
            "/usr/share/fonts/julietaula-montserrat-fonts/Montserrat-Bold.otf",
            "/usr/share/fonts/truetype/montserrat/Montserrat-Bold.otf",
            "/usr/share/fonts/truetype/inter/Inter-Bold.ttf"
        });
        return t;
    }

    inline juce::Typeface::Ptr monoRegularType()
    {
        static auto t = loadFirstFont ({
            "/usr/share/fonts/jetbrains-mono-fonts/JetBrainsMono-Regular.otf",
            "/usr/share/fonts/truetype/jetbrains-mono/JetBrainsMono-Regular.ttf",
            "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf"
        });
        return t;
    }

    inline juce::Typeface::Ptr monoBoldType()
    {
        static auto t = loadFirstFont ({
            "/usr/share/fonts/jetbrains-mono-fonts/JetBrainsMono-Bold.otf",
            "/usr/share/fonts/jetbrains-mono-nl-fonts/JetBrainsMonoNL-Bold.ttf",
            "/usr/share/fonts/truetype/jetbrains-mono/JetBrainsMono-Bold.ttf",
            "/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf"
        });
        return t;
    }

    inline juce::Font sans (float height, bool bold = false, float tracking = 0.0f)
    {
        auto opts = juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain);
        auto tp = bold ? sansBoldType() : sansMediumType();
        if (tp == nullptr)
            tp = sansRegularType();

        if (tp != nullptr)
            opts = opts.withTypeface (tp);
        else
            opts = opts.withName ("Liberation Sans").withStyle (bold ? "Bold" : "Regular");

        return juce::Font (opts.withKerningFactor (tracking));
    }

    inline juce::Font mono (float height, bool bold = true, float tracking = 0.0f)
    {
        auto opts = juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain);
        auto tp = bold ? monoBoldType() : monoRegularType();
        if (tp != nullptr)
            opts = opts.withTypeface (tp);
        else
            opts = opts.withName ("DejaVu Sans Mono").withStyle (bold ? "Bold" : "Regular");

        return juce::Font (opts.withKerningFactor (tracking));
    }

    inline juce::Font silkscreen (float height = 10.0f)
    {
        return sans (height, true, 0.09f);
    }
}

//==============================================================================
// Shared photoreal drawing helpers (top-left key light)
//==============================================================================
namespace HaloUi
{
    inline void drawHexScrew (juce::Graphics& g, float cx, float cy, float r)
    {
        // Countersunk recess
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.fillEllipse (cx - r * 1.55f, cy - r * 1.55f, r * 3.1f, r * 3.1f);
        g.setColour (juce::Colour (0xff08090B));
        g.fillEllipse (cx - r * 1.28f, cy - r * 1.28f, r * 2.56f, r * 2.56f);
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.drawEllipse (cx - r * 1.28f, cy - r * 1.28f, r * 2.56f, r * 2.56f, 0.8f);

        // Hex head
        juce::Path hex;
        for (int i = 0; i < 6; ++i)
        {
            const float a = static_cast<float> (i) * juce::MathConstants<float>::twoPi / 6.0f + 0.38f;
            const float px = cx + std::cos (a) * r;
            const float py = cy + std::sin (a) * r;
            if (i == 0) hex.startNewSubPath (px, py);
            else        hex.lineTo (px, py);
        }
        hex.closeSubPath();

        juce::ColourGradient hg (juce::Colour (0xff4A505A), cx - r, cy - r,
                                  juce::Colour (0xff191B1F), cx + r, cy + r, false);
        g.setGradientFill (hg);
        g.fillPath (hex);
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.strokePath (hex, juce::PathStrokeType (0.8f));

        // Torx socket
        g.setColour (juce::Colour (0xff07080A));
        g.fillEllipse (cx - r * 0.36f, cy - r * 0.36f, r * 0.72f, r * 0.72f);
        g.setColour (juce::Colours::white.withAlpha (0.10f));
        g.drawEllipse (cx - r * 0.36f, cy - r * 0.36f, r * 0.72f, r * 0.72f, 0.6f);

        // Specular rim catch
        juce::Path rim;
        rim.addCentredArc (cx, cy, r * 1.2f, r * 1.2f, 0.0f, -2.5f, -0.8f, true);
        g.setColour (juce::Colours::white.withAlpha (0.14f));
        g.strokePath (rim, juce::PathStrokeType (0.7f));
    }

    inline void drawRecessedBay (juce::Graphics& g, juce::Rectangle<float> r,
                                  float radius = 4.0f, bool screws = false)
    {
        // Outer milled seam
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.fillRoundedRectangle (r.expanded (1.0f), radius + 1.0f);

        // Recessed anodized face
        juce::ColourGradient base (juce::Colour (0xff131519), r.getX(), r.getY(),
                                    juce::Colour (0xff1A1D22), r.getRight(), r.getBottom(), false);
        g.setGradientFill (base);
        g.fillRoundedRectangle (r, radius);

        {
            juce::Graphics::ScopedSaveState save (g);
            juce::Path clip;
            clip.addRoundedRectangle (r, radius);
            g.reduceClipRegion (clip);

            // Dark top / left inner shadow
            juce::ColourGradient topSh (juce::Colours::black.withAlpha (0.62f), r.getX(), r.getY(),
                                         juce::Colours::transparentBlack, r.getX(), r.getY() + 11.0f, false);
            g.setGradientFill (topSh);
            g.fillRect (r.withHeight (11.0f));

            juce::ColourGradient leftSh (juce::Colours::black.withAlpha (0.46f), r.getX(), r.getY(),
                                          juce::Colours::transparentBlack, r.getX() + 9.0f, r.getY(), false);
            g.setGradientFill (leftSh);
            g.fillRect (r.withWidth (9.0f));

            // 1px specular catch-light on bottom / right bevel
            g.setColour (juce::Colours::white.withAlpha (0.075f));
            g.fillRect (r.getX() + radius, r.getBottom() - 1.0f, r.getWidth() - radius * 2.0f, 1.0f);
            g.setColour (juce::Colours::white.withAlpha (0.045f));
            g.fillRect (r.getRight() - 1.0f, r.getY() + radius, 1.0f, r.getHeight() - radius * 2.0f);
        }

        g.setColour (HaloPalette::hairline);
        g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);

        if (screws)
        {
            const float inset = 14.0f;
            drawHexScrew (g, r.getX() + inset, r.getY() + inset, 3.4f);
            drawHexScrew (g, r.getRight() - inset, r.getY() + inset, 3.4f);
            drawHexScrew (g, r.getX() + inset, r.getBottom() - inset, 3.4f);
            drawHexScrew (g, r.getRight() - inset, r.getBottom() - inset, 3.4f);
        }
    }

    inline void drawOledWell (juce::Graphics& g, juce::Rectangle<float> r, float radius = 3.0f)
    {
        g.setColour (juce::Colours::black.withAlpha (0.72f));
        g.fillRoundedRectangle (r.expanded (1.0f), radius + 1.0f);

        juce::ColourGradient bg (juce::Colour (0xff0A0C0F), r.getX(), r.getY(),
                                  juce::Colour (0xff060709), r.getRight(), r.getBottom(), false);
        g.setGradientFill (bg);
        g.fillRoundedRectangle (r, radius);

        {
            juce::Graphics::ScopedSaveState save (g);
            juce::Path clip;
            clip.addRoundedRectangle (r, radius);
            g.reduceClipRegion (clip);

            juce::ColourGradient topSh (juce::Colours::black.withAlpha (0.70f), r.getX(), r.getY(),
                                         juce::Colours::transparentBlack, r.getX(), r.getY() + 7.0f, false);
            g.setGradientFill (topSh);
            g.fillRect (r.withHeight (7.0f));

            g.setColour (juce::Colours::white.withAlpha (0.07f));
            g.fillRect (r.getX() + radius, r.getBottom() - 1.0f, r.getWidth() - radius * 2.0f, 1.0f);
            g.setColour (juce::Colours::white.withAlpha (0.04f));
            g.fillRect (r.getRight() - 1.0f, r.getY() + radius, 1.0f, r.getHeight() - radius * 2.0f);
        }

        g.setColour (juce::Colour (0xff030405));
        g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
    }

    inline void drawMetalPlate (juce::Graphics& g, juce::Rectangle<float> r, float radius,
                                 bool down, bool over, juce::Colour tint = juce::Colours::transparentBlack,
                                 bool dropShadow = true)
    {
        if (dropShadow)
        {
            g.setColour (juce::Colours::black.withAlpha (0.50f));
            g.fillRoundedRectangle (r.translated (1.2f, down ? 0.5f : 2.0f).reduced (0.5f), radius);
        }

        juce::Colour top (0xff2A2E36);
        juce::Colour bot (0xff131519);
        if (down) { top = juce::Colour (0xff16181C); bot = juce::Colour (0xff0D0F12); }
        else if (over) { top = top.brighter (0.10f); bot = bot.brighter (0.05f); }
        if (! tint.isTransparent())
        {
            top = top.interpolatedWith (tint, 0.35f);
            bot = bot.interpolatedWith (tint, 0.25f);
        }

        juce::ColourGradient cg (top, r.getX(), r.getY(), bot, r.getX(), r.getBottom(), false);
        g.setGradientFill (cg);
        g.fillRoundedRectangle (r, radius);

        // Top-left bevel highlight and bottom-right shade
        g.setColour (juce::Colours::white.withAlpha (down ? 0.05f : 0.16f));
        g.fillRect (r.getX() + radius, r.getY() + 0.6f, r.getWidth() - radius * 2.0f, 1.0f);
        g.setColour (juce::Colours::black.withAlpha (0.68f));
        g.fillRect (r.getX() + radius, r.getBottom() - 1.4f, r.getWidth() - radius * 2.0f, 1.0f);

        g.setColour (juce::Colours::black.withAlpha (0.82f));
        g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
    }

    inline void drawJewel (juce::Graphics& g, float cx, float cy, float r, bool on)
    {
        // Recessed bezel
        g.setColour (juce::Colours::black.withAlpha (0.85f));
        g.fillEllipse (cx - r - 1.4f, cy - r - 1.4f, (r + 1.4f) * 2.0f, (r + 1.4f) * 2.0f);
        g.setColour (juce::Colour (0xff2C3038));
        g.drawEllipse (cx - r - 1.2f, cy - r - 1.2f, (r + 1.2f) * 2.0f, (r + 1.2f) * 2.0f, 0.8f);

        if (on)
        {
            juce::ColourGradient cg (juce::Colour (0xffFFDC94), cx - r * 0.35f, cy - r * 0.4f,
                                      juce::Colour (0xffB47312), cx + r * 0.65f, cy + r * 0.65f, true);
            g.setGradientFill (cg);
            g.fillEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f);

            g.setColour (juce::Colour (0xffFFF3D2).withAlpha (0.88f));
            g.fillEllipse (cx - r * 0.45f, cy - r * 0.50f, r * 0.55f, r * 0.55f);

            g.setColour (HaloPalette::amberGold.withAlpha (0.25f));
            g.drawEllipse (cx - r - 1.9f, cy - r - 1.9f, (r + 1.9f) * 2.0f, (r + 1.9f) * 2.0f, 0.8f);
        }
        else
        {
            juce::ColourGradient cg (juce::Colour (0xff2A1C0D), cx - r * 0.35f, cy - r * 0.4f,
                                      juce::Colour (0xff090705), cx + r * 0.65f, cy + r * 0.65f, true);
            g.setGradientFill (cg);
            g.fillEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f);

            g.setColour (juce::Colours::white.withAlpha (0.12f));
            g.drawEllipse (cx - r + 0.4f, cy - r + 0.4f, r * 2.0f - 0.8f, r * 2.0f - 0.8f, 0.6f);
        }
    }

    inline void drawEtchedHorizontalSeam (juce::Graphics& g, float y, float x1, float x2)
    {
        g.setColour (juce::Colours::black.withAlpha (0.68f));
        g.fillRect (x1, y, x2 - x1, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.045f));
        g.fillRect (x1, y + 1.0f, x2 - x1, 1.0f);
    }

    inline void drawEtchedVerticalSeam (juce::Graphics& g, float x, float y1, float y2)
    {
        g.setColour (juce::Colours::black.withAlpha (0.62f));
        g.fillRect (x, y1, 1.0f, y2 - y1);
        g.setColour (juce::Colours::white.withAlpha (0.04f));
        g.fillRect (x + 1.0f, y1, 1.0f, y2 - y1);
    }
}

//==============================================================================
// Flagship Hardware LookAndFeel
//==============================================================================
class BoutiqueLookAndFeel : public juce::LookAndFeel_V4
{
public:
    BoutiqueLookAndFeel()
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
    static juce::String buttonStyle (juce::Button& b)
    {
        return b.getProperties().getWithDefault ("haloStyle", juce::String()).toString();
    }

    static bool buttonActive (juce::Button& b)
    {
        return b.getToggleState()
            || static_cast<bool> (b.getProperties().getWithDefault ("active", false));
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& button,
                               const juce::Colour& backgroundColour,
                               bool shouldDrawButtonAsHighlighted,
                               bool shouldDrawButtonAsDown) override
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

    void drawButtonText (juce::Graphics& g, juce::TextButton& button,
                         bool shouldDrawButtonAsHighlighted,
                         bool shouldDrawButtonAsDown) override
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
    juce::Font getComboBoxFont (juce::ComboBox&) override
    {
        return HaloType::sans (11.0f, true, 0.03f);
    }

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (11, 1, box.getWidth() - 34, box.getHeight() - 2);
        label.setFont (getComboBoxFont (box));
        label.setJustificationType (juce::Justification::centredLeft);
        label.setColour (juce::Label::textColourId, HaloPalette::boneWhite);
        label.setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    }

    void drawComboBox (juce::Graphics& g, int width, int height, bool,
                       int, int, int, int, juce::ComboBox& box) override
    {
        auto b = juce::Rectangle<float> (0.0f, 0.0f, static_cast<float> (width), static_cast<float> (height)).reduced (1.0f);
        HaloUi::drawOledWell (g, b, 2.5f);

        // Subtle amber left-side status pip
        g.setColour (box.isEnabled() ? HaloPalette::amberGold.withAlpha (0.65f)
                                     : HaloPalette::dimText.withAlpha (0.4f));
        g.fillRoundedRectangle (b.getX() + 3.0f, b.getCentreY() - 4.0f, 1.6f, 8.0f, 0.8f);

        // Milled chevron
        juce::Path arrow;
        const float cx = static_cast<float> (width) - 11.0f;
        const float cy = static_cast<float> (height) * 0.5f;
        arrow.startNewSubPath (cx - 3.2f, cy - 1.7f);
        arrow.lineTo (cx, cy + 1.9f);
        arrow.lineTo (cx + 3.2f, cy - 1.7f);
        g.setColour (HaloPalette::amberGold);
        g.strokePath (arrow, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    juce::Font getPopupMenuFont() override
    {
        return HaloType::sans (11.0f, false, 0.02f);
    }

    //--------------------------------------------------------------------------
    // Labels + OLED readouts
    //--------------------------------------------------------------------------
    juce::Label* createSliderTextBox (juce::Slider& slider) override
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

    juce::Font getLabelFont (juce::Label& label) override
    {
        return label.getFont();
    }

    void drawLabel (juce::Graphics& g, juce::Label& label) override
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
    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPosProportional, float rotaryStartAngle,
                           float rotaryEndAngle, juce::Slider& slider) override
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
    void drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPos, float, float,
                           const juce::Slider::SliderStyle style, juce::Slider& slider) override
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
};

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

//==============================================================================
class WavetablePreviewComponent : public juce::Component
{
public:
    WavetablePreviewComponent (const WavetableBank& bankRef, juce::Colour accentCol)
        : bank (bankRef), accent (accentCol) {}

    void updateState (int newTable, float newPos, float newWarp, int newWarpMode)
    {
        if (tableIdx != newTable || std::abs (wtPos - newPos) > 0.002f
            || std::abs (warpAmt - newWarp) > 0.002f || warpMode != newWarpMode)
        {
            tableIdx = newTable;
            wtPos = newPos;
            warpAmt = newWarp;
            warpMode = newWarpMode;
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        auto well = b.reduced (1.0f);
        HaloUi::drawOledWell (g, well, 3.0f);

        // Fine precision scope grid (10% opacity)
        {
            juce::Graphics::ScopedSaveState save (g);
            juce::Path clip;
            clip.addRoundedRectangle (well, 3.0f);
            g.reduceClipRegion (clip);

            const float gridX = well.getX() + 5.0f;
            const float gridW = well.getWidth() - 10.0f;
            const float gridY = well.getY() + 4.0f;
            const float gridH = well.getHeight() - 8.0f;
            g.setColour (HaloPalette::boneWhite.withAlpha (0.10f));
            for (int i = 1; i < 8; ++i)
                g.fillRect (gridX + gridW * static_cast<float> (i) / 8.0f, gridY, 0.7f, gridH);
            for (int i = 1; i < 4; ++i)
                g.fillRect (gridX, gridY + gridH * static_cast<float> (i) / 4.0f, gridW, 0.7f);

            g.setColour (HaloPalette::boneWhite.withAlpha (0.16f));
            g.fillRect (gridX, well.getCentreY(), gridW, 0.8f);

            for (int layer = 2; layer >= 1; --layer)
            {
                float ghostPos = juce::jlimit (0.0f, 1.0f, wtPos + layer * 0.08f);
                juce::Path ghostPath;
                const int pts = 64;
                for (int i = 0; i < pts; ++i)
                {
                    float normX = static_cast<float> (i) / static_cast<float> (pts - 1);
                    float sample = bank.getPreviewSample (tableIdx, ghostPos, normX);
                    float px = gridX + normX * gridW;
                    float py = well.getCentreY() - sample * (well.getHeight() * 0.34f) - layer * 2.0f;
                    if (i == 0) ghostPath.startNewSubPath (px, py);
                    else ghostPath.lineTo (px, py);
                }
                g.setColour (accent.withAlpha (0.14f / static_cast<float> (layer)));
                g.strokePath (ghostPath, juce::PathStrokeType (1.0f));
            }

            juce::Path wavePath;
            const int steps = 96;
            for (int i = 0; i < steps; ++i)
            {
                double p = static_cast<double> (i) / static_cast<double> (steps - 1);
                double warpedP = p;
                if (warpAmt > 0.001f && warpMode == 1)
                {
                    double pivot = 0.5 - warpAmt * 0.42;
                    warpedP = (p < pivot) ? (0.5 * (p / pivot)) : (0.5 + 0.5 * ((p - pivot) / (1.0 - pivot)));
                }
                else if (warpAmt > 0.001f && warpMode == 2)
                {
                    double synced = p * (1.0 + warpAmt * 2.5);
                    warpedP = synced - std::floor (synced);
                }

                float sample = bank.getPreviewSample (tableIdx, wtPos, static_cast<float> (warpedP));
                float px = gridX + static_cast<float> (p) * gridW;
                float py = well.getCentreY() - sample * (well.getHeight() * 0.38f);
                if (i == 0) wavePath.startNewSubPath (px, py);
                else wavePath.lineTo (px, py);
            }

            g.setColour (accent.withAlpha (0.16f));
            g.strokePath (wavePath, juce::PathStrokeType (3.0f));
            g.setColour (accent);
            g.strokePath (wavePath, juce::PathStrokeType (1.35f));
        }
    }

private:
    const WavetableBank& bank;
    juce::Colour accent;
    int tableIdx = 0;
    float wtPos = 0.5f;
    float warpAmt = 0.0f;
    int warpMode = 0;
};

//==============================================================================
// Recessed glass-covered OLED vector scope (X/Y Morph Field)
//==============================================================================
class MorphPadComponent : public juce::Component
{
public:
    MorphPadComponent (HaloEngineAudioProcessor& proc) : processor (proc), apvts (proc.apvts) {}

    void resized() override
    {
        rebuildScopeCache();
    }

    void tickAnimation (float audioLevel, float modWheel, float expression)
    {
        animPhase += 0.042f;
        if (animPhase > juce::MathConstants<float>::twoPi * 100.0f)
            animPhase -= juce::MathConstants<float>::twoPi * 100.0f;

        float targetEnergy = juce::jlimit (0.0f, 1.0f, audioLevel * 2.6f);
        if (targetEnergy > reactiveEnergy)
            reactiveEnergy += 0.28f * (targetEnergy - reactiveEnergy);
        else
            reactiveEnergy += 0.08f * (targetEnergy - reactiveEnergy);

        liveModAmt  = modWheel;
        liveExprAmt = expression;

        float mx = *apvts.getRawParameterValue ("MORPH_X");
        float my = *apvts.getRawParameterValue ("MORPH_Y");

        auto pad = getLocalBounds().toFloat().reduced (28.0f);
        if (pad.getWidth() > 10.0f && pad.getHeight() > 10.0f)
        {
            float px = pad.getX() + mx * pad.getWidth();
            float py = pad.getBottom() - my * pad.getHeight();

            float distMoved = std::hypot (px - lastOrbX, py - lastOrbY);
            if (distMoved > 1.2f || isDragging)
            {
                trailPoints.push_back ({ px, py, 1.0f });
                if (trailPoints.size() > 34)
                    trailPoints.pop_front();
                lastOrbX = px;
                lastOrbY = py;
            }
            else if (trailPoints.empty())
            {
                lastOrbX = px;
                lastOrbY = py;
            }
        }

        for (auto it = trailPoints.begin(); it != trailPoints.end();)
        {
            it->life -= 0.032f;
            if (it->life <= 0.0f)
                it = trailPoints.erase (it);
            else
                ++it;
        }

        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();

        if (scopeCache.isValid())
            g.drawImageAt (scopeCache, 0, 0);

        auto pad = b.reduced (28.0f);

        float mx = *apvts.getRawParameterValue ("MORPH_X");
        float my = *apvts.getRawParameterValue ("MORPH_Y");
        float px = pad.getX() + mx * pad.getWidth();
        float py = pad.getBottom() - my * pad.getHeight();

        // Dynamic corner telemetry (monospace, subtle amber)
        g.setFont (HaloType::mono (9.5f, true, 0.03f));
        g.setColour (HaloPalette::amberGold.withAlpha (0.92f));
        juce::String telemetry = "X: " + juce::String (mx, 2) + " // Y: " + juce::String (my, 2);
        g.drawText (telemetry, 16, 12, 260, 14, juce::Justification::left);

        g.setColour (HaloPalette::dimText);
        g.setFont (HaloType::mono (8.2f, false, 0.05f));
        g.drawText ("MORPH FIELD // DUAL AXIS", getWidth() - 236, 12, 220, 14, juce::Justification::right);

        // Tracking crosshair
        {
            juce::Graphics::ScopedSaveState save (g);
            juce::Path clip;
            clip.addRoundedRectangle (pad, 2.0f);
            g.reduceClipRegion (clip);

            g.setColour (HaloPalette::amberGold.withAlpha (0.15f));
            g.fillRect (pad.getX(), py, pad.getWidth(), 1.0f);
            g.fillRect (px, pad.getY(), 1.0f, pad.getHeight());

            // Fading precision trails
            if (trailPoints.size() >= 2)
            {
                for (size_t i = 1; i < trailPoints.size(); ++i)
                {
                    const auto& p0 = trailPoints[i - 1];
                    const auto& p1 = trailPoints[i];
                    float alpha = juce::jlimit (0.0f, 1.0f, p1.life);
                    juce::Colour trailCol = HaloPalette::amberGold.interpolatedWith (HaloPalette::boneWhite, alpha);
                    g.setColour (trailCol.withAlpha (alpha * 0.14f));
                    g.drawLine (p0.x, p0.y, p1.x, p1.y, 1.5f + alpha * 4.0f);
                    g.setColour (trailCol.withAlpha (alpha * 0.50f));
                    g.drawLine (p0.x, p0.y, p1.x, p1.y, 0.7f + alpha * 1.2f);
                }
            }
            for (const auto& tp : trailPoints)
            {
                float r = 1.0f + tp.life * 2.4f;
                g.setColour (HaloPalette::amberSoft.withAlpha (tp.life * 0.24f));
                g.fillEllipse (tp.x - r, tp.y - r, r * 2.0f, r * 2.0f);
            }

            // Concentric radar rings around the reticle puck
            float breathe = 0.5f + 0.5f * std::sin (animPhase * 0.9f);
            float ring1R = 20.0f + reactiveEnergy * 13.0f + breathe * 2.0f + liveModAmt * 5.0f;
            float ring2R = 32.0f + reactiveEnergy * 22.0f + (1.0f - breathe) * 2.5f;
            g.setColour (HaloPalette::amberGold.withAlpha (0.15f + reactiveEnergy * 0.16f + liveExprAmt * 0.05f));
            g.drawEllipse (px - ring2R, py - ring2R, ring2R * 2.0f, ring2R * 2.0f, 0.9f);
            g.setColour (HaloPalette::boneWhite.withAlpha (0.20f + reactiveEnergy * 0.18f));
            g.drawEllipse (px - ring1R, py - ring1R, ring1R * 2.0f, ring1R * 2.0f, 1.0f);

            // Small radar tick marks on outer ring
            g.setColour (HaloPalette::boneWhite.withAlpha (0.18f));
            for (int i = 0; i < 4; ++i)
            {
                float a = static_cast<float> (i) * juce::MathConstants<float>::halfPi;
                float s = std::sin (a), c = -std::cos (a);
                g.drawLine (px + s * (ring2R - 3.0f), py + c * (ring2R - 3.0f),
                            px + s * (ring2R + 3.0f), py + c * (ring2R + 3.0f), 0.8f);
            }

            // Precision reticle puck
            const float puckR = 8.4f + reactiveEnergy * 1.0f;
            g.setColour (juce::Colours::black.withAlpha (0.55f));
            g.fillEllipse (px - puckR + 1.8f, py - puckR + 3.2f, puckR * 2.0f, puckR * 2.0f);

            juce::ColourGradient puckGrad (juce::Colour (0xff343A44), px - puckR * 0.4f, py - puckR * 0.5f,
                                            juce::Colour (0xff101216), px + puckR * 0.6f, py + puckR * 0.7f, true);
            g.setGradientFill (puckGrad);
            g.fillEllipse (px - puckR, py - puckR, puckR * 2.0f, puckR * 2.0f);

            g.setColour (HaloPalette::boneWhite.withAlpha (0.55f));
            g.drawEllipse (px - puckR, py - puckR, puckR * 2.0f, puckR * 2.0f, 1.0f);

            g.setColour (HaloPalette::oled);
            g.fillEllipse (px - puckR * 0.62f, py - puckR * 0.62f, puckR * 1.24f, puckR * 1.24f);
            g.setColour (HaloPalette::amberGold.withAlpha (0.85f));
            g.drawEllipse (px - puckR * 0.62f, py - puckR * 0.62f, puckR * 1.24f, puckR * 1.24f, 0.9f);

            g.setColour (HaloPalette::amberGold.withAlpha (0.25f));
            g.fillEllipse (px - 3.6f, py - 3.6f, 7.2f, 7.2f);
            g.setColour (HaloPalette::amberSoft);
            g.fillEllipse (px - 2.2f, py - 2.2f, 4.4f, 4.4f);
            g.setColour (juce::Colours::white.withAlpha (0.75f));
            g.fillEllipse (px - 1.15f, py - 1.25f, 1.5f, 1.5f);

            // Reticle ticks
            g.setColour (HaloPalette::boneWhite.withAlpha (0.42f));
            g.drawLine (px - puckR - 3.0f, py, px - puckR - 0.8f, py, 0.9f);
            g.drawLine (px + puckR + 0.8f, py, px + puckR + 3.0f, py, 0.9f);
            g.drawLine (px, py - puckR - 3.0f, px, py - puckR - 0.8f, 0.9f);
            g.drawLine (px, py + puckR + 0.8f, px, py + puckR + 3.0f, 0.9f);
        }

        // MIDI Learn / CC Binding indicators
        bool learningX = processor.isLearningParam ("MORPH_X");
        bool learningY = processor.isLearningParam ("MORPH_Y");
        int ccX = processor.getMidiCCForParam ("MORPH_X");
        int ccY = processor.getMidiCCForParam ("MORPH_Y");

        if (learningX || learningY)
        {
            g.setColour (HaloPalette::amberGold);
            g.drawEllipse (px - 13.0f, py - 13.0f, 26.0f, 26.0f, 1.4f);
            juce::String msg = learningX ? "MIDI LEARN: MOVE CC FOR MORPH X..." : "MIDI LEARN: MOVE CC FOR MORPH Y...";
            g.setFont (HaloType::mono (8.6f, true, 0.04f));
            g.setColour (HaloPalette::amberGold);
            g.drawText (msg, b.reduced (12.0f).withTrimmedBottom (8.0f), juce::Justification::centredBottom);
        }
        else if (ccX >= 0 || ccY >= 0)
        {
            juce::String tag;
            if (ccX >= 0) tag += "X:CC" + juce::String (ccX);
            if (ccX >= 0 && ccY >= 0) tag += "  //  ";
            if (ccY >= 0) tag += "Y:CC" + juce::String (ccY);
            g.setFont (HaloType::mono (8.4f, true, 0.04f));
            g.setColour (HaloPalette::amberGold.withAlpha (0.85f));
            g.drawText (tag, b.reduced (12.0f).withTrimmedBottom (8.0f), juce::Justification::centredBottom);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
        {
            showAxisContextMenu();
            return;
        }
        isDragging = true;
        updateFromMouse (e);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
            return;
        updateFromMouse (e);
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        isDragging = false;
    }

private:
    struct TrailPoint
    {
        float x = 0.0f;
        float y = 0.0f;
        float life = 0.0f;
    };

    void rebuildScopeCache()
    {
        const int w = getWidth();
        const int h = getHeight();
        if (w <= 0 || h <= 0)
            return;

        scopeCache = juce::Image (juce::Image::ARGB, w, h, true);
        juce::Graphics g (scopeCache);

        auto b = juce::Rectangle<float> (0.0f, 0.0f, static_cast<float> (w), static_cast<float> (h));
        auto outer = b.reduced (2.0f);

        // Milled bezel with corner hex screws
        HaloUi::drawRecessedBay (g, outer, 4.0f, true);

        auto well = outer.reduced (22.0f);
        HaloUi::drawOledWell (g, well, 3.0f);

        auto pad = b.reduced (28.0f);

        {
            juce::Graphics::ScopedSaveState save (g);
            juce::Path clip;
            clip.addRoundedRectangle (well, 3.0f);
            g.reduceClipRegion (clip);

            // Scope glass gradient + subtle diagonal reflection
            juce::ColourGradient glass (juce::Colour (0xff0C0F13), well.getX(), well.getY(),
                                         juce::Colour (0xff060709), well.getRight(), well.getBottom(), false);
            g.setGradientFill (glass);
            g.fillRect (well);

            juce::Path reflection;
            reflection.startNewSubPath (well.getX(), well.getY());
            reflection.lineTo (well.getX() + well.getWidth() * 0.62f, well.getY());
            reflection.lineTo (well.getX() + well.getWidth() * 0.28f, well.getBottom());
            reflection.lineTo (well.getX(), well.getBottom());
            reflection.closeSubPath();
            juce::ColourGradient refl (juce::Colours::white.withAlpha (0.045f), well.getX(), well.getY(),
                                        juce::Colours::white.withAlpha (0.0f), well.getX() + well.getWidth() * 0.5f, well.getBottom(), false);
            g.setGradientFill (refl);
            g.fillPath (reflection);

            // Fine precision crosshair grid (10% opacity)
            g.setColour (HaloPalette::boneWhite.withAlpha (0.10f));
            for (int i = 1; i < 10; ++i)
            {
                const float fx = pad.getX() + pad.getWidth() * static_cast<float> (i) / 10.0f;
                g.fillRect (fx, pad.getY(), 0.7f, pad.getHeight());
            }
            for (int i = 1; i < 10; ++i)
            {
                const float fy = pad.getY() + pad.getHeight() * static_cast<float> (i) / 10.0f;
                g.fillRect (pad.getX(), fy, pad.getWidth(), 0.7f);
            }

            // Stronger centerline and radar rings
            g.setColour (HaloPalette::boneWhite.withAlpha (0.16f));
            g.fillRect (pad.getCentreX(), pad.getY(), 0.8f, pad.getHeight());
            g.fillRect (pad.getX(), pad.getCentreY(), pad.getWidth(), 0.8f);

            g.setColour (HaloPalette::boneWhite.withAlpha (0.12f));
            for (float frac : { 0.16f, 0.32f, 0.48f })
            {
                const float r = pad.getWidth() * frac;
                g.drawEllipse (pad.getCentreX() - r, pad.getCentreY() - r * 0.72f,
                               r * 2.0f, r * 1.44f, 0.8f);
            }

            // Axis corner labels
            auto inner = well.reduced (12.0f);
            g.setFont (HaloType::sans (8.2f, true, 0.14f));
            g.setColour (HaloPalette::dimText);
            g.drawText ("BRIGHT",          inner.withTrimmedTop (20.0f), juce::Justification::topLeft);
            g.drawText ("CRYSTAL / CHIME", inner.withTrimmedTop (20.0f), juce::Justification::topRight);
            g.drawText ("SILK / WARM",     inner.withTrimmedBottom (8.0f), juce::Justification::bottomLeft);
            g.drawText ("HALO SHIMMER",    inner.withTrimmedBottom (8.0f), juce::Justification::bottomRight);
        }

        // Glass edge highlight / corner ticks
        g.setColour (HaloPalette::boneWhite.withAlpha (0.12f));
        const float tick = 10.0f;
        g.drawLine (well.getX() + 6.0f, well.getY() + 6.0f, well.getX() + 6.0f + tick, well.getY() + 6.0f, 1.0f);
        g.drawLine (well.getX() + 6.0f, well.getY() + 6.0f, well.getX() + 6.0f, well.getY() + 6.0f + tick, 1.0f);
        g.drawLine (well.getRight() - 6.0f, well.getY() + 6.0f, well.getRight() - 6.0f - tick, well.getY() + 6.0f, 1.0f);
        g.drawLine (well.getRight() - 6.0f, well.getY() + 6.0f, well.getRight() - 6.0f, well.getY() + 6.0f + tick, 1.0f);
    }

    void showAxisContextMenu()
    {
        int  ccX = processor.getMidiCCForParam ("MORPH_X");
        int  ccY = processor.getMidiCCForParam ("MORPH_Y");
        bool lrnX = processor.isLearningParam ("MORPH_X");
        bool lrnY = processor.isLearningParam ("MORPH_Y");

        juce::PopupMenu menu;
        menu.addSectionHeader ("MORPH X (TIMBRE)" + (ccX >= 0 ? " - CC " + juce::String (ccX) : juce::String()));
        menu.addItem (1, lrnX ? "Cancel MIDI Learn (Morph X)" : "MIDI Learn Morph X");
        menu.addItem (2, "Clear MIDI CC (Morph X)", ccX >= 0);
        menu.addSeparator();
        menu.addSectionHeader ("MORPH Y (BRIGHTNESS)" + (ccY >= 0 ? " - CC " + juce::String (ccY) : juce::String()));
        menu.addItem (3, lrnY ? "Cancel MIDI Learn (Morph Y)" : "MIDI Learn Morph Y");
        menu.addItem (4, "Clear MIDI CC (Morph Y)", ccY >= 0);

        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                            [this, lrnX, lrnY] (int result)
        {
            if (result == 1)
            {
                if (lrnX) processor.cancelMidiLearn();
                else      processor.startMidiLearn ("MORPH_X");
            }
            else if (result == 2)
            {
                processor.clearMidiCC ("MORPH_X");
            }
            else if (result == 3)
            {
                if (lrnY) processor.cancelMidiLearn();
                else      processor.startMidiLearn ("MORPH_Y");
            }
            else if (result == 4)
            {
                processor.clearMidiCC ("MORPH_Y");
            }
            repaint();
        });
    }

    void updateFromMouse (const juce::MouseEvent& e)
    {
        auto pad = getLocalBounds().toFloat().reduced (28.0f);
        float nx = juce::jlimit (0.0f, 1.0f, (e.position.x - pad.getX()) / pad.getWidth());
        float ny = juce::jlimit (0.0f, 1.0f, 1.0f - (e.position.y - pad.getY()) / pad.getHeight());

        if (auto* px = apvts.getParameter ("MORPH_X"))
            px->setValueNotifyingHost (nx);
        if (auto* py = apvts.getParameter ("MORPH_Y"))
            py->setValueNotifyingHost (ny);

        repaint();
    }

    HaloEngineAudioProcessor& processor;
    juce::AudioProcessorValueTreeState& apvts;

    juce::Image scopeCache;
    std::deque<TrailPoint> trailPoints;
    float animPhase = 0.0f;
    float reactiveEnergy = 0.0f;
    float liveModAmt = 0.0f;
    float liveExprAmt = 1.0f;
    float lastOrbX = -1.0f;
    float lastOrbY = -1.0f;
    bool  isDragging = false;
};

//==============================================================================
// FLEX-Style Sound Pack Artwork & Clickable Preset Browser Card
//==============================================================================
class FlexPackBrowserComponent : public juce::Component,
                                 private juce::ListBoxModel
{
public:
    std::function<void (int)> onPresetSelected;

    FlexPackBrowserComponent()
    {
        artworks[0] = juce::ImageCache::getFromMemory (BinaryData::art_crystal_halo_png,     BinaryData::art_crystal_halo_pngSize);
        artworks[1] = juce::ImageCache::getFromMemory (BinaryData::art_cathedral_choir_png,  BinaryData::art_cathedral_choir_pngSize);
        artworks[2] = juce::ImageCache::getFromMemory (BinaryData::art_supersaw_horizon_png, BinaryData::art_supersaw_horizon_pngSize);
        artworks[3] = juce::ImageCache::getFromMemory (BinaryData::art_bowed_cello_png,      BinaryData::art_bowed_cello_pngSize);
        artworks[4] = juce::ImageCache::getFromMemory (BinaryData::art_celestial_harp_png,   BinaryData::art_celestial_harp_pngSize);
        artworks[5] = juce::ImageCache::getFromMemory (BinaryData::art_velvet_sanctuary_png, BinaryData::art_velvet_sanctuary_pngSize);

        presetListBox.setModel (this);
        presetListBox.setRowHeight (25);
        presetListBox.setColour (juce::ListBox::backgroundColourId, HaloPalette::oled);
        presetListBox.setColour (juce::ListBox::outlineColourId, juce::Colours::transparentBlack);
        presetListBox.setOutlineThickness (0);
        addAndMakeVisible (presetListBox);
    }

    void refreshPresets (const std::vector<HaloPreset>& newPresets, int selectedIdx)
    {
        presets = newPresets;
        selectedIndex = presets.empty() ? -1 : juce::jlimit (0, static_cast<int> (presets.size()) - 1, selectedIdx);
        presetListBox.updateContent();
        if (selectedIndex >= 0)
            presetListBox.selectRow (selectedIndex, true, false);
        repaint();
    }

    void setSelectedPresetIndex (int idx)
    {
        if (presets.empty())
            return;
        selectedIndex = juce::jlimit (0, static_cast<int> (presets.size()) - 1, idx);
        presetListBox.selectRow (selectedIndex, true, false);
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        HaloUi::drawRecessedBay (g, b.reduced (1.0f), 4.0f, false);

        // Recessed cover artwork window
        auto artRect = juce::Rectangle<float> (7.0f, 7.0f, b.getWidth() - 14.0f, 128.0f);
        g.setColour (juce::Colours::black.withAlpha (0.65f));
        g.fillRoundedRectangle (artRect.expanded (1.0f), 3.5f);

        const int artIdx = (selectedIndex >= 0) ? (selectedIndex % 6) : 0;
        const auto& artImg = artworks[static_cast<size_t> (artIdx)];

        {
            juce::Graphics::ScopedSaveState save (g);
            juce::Path clip;
            clip.addRoundedRectangle (artRect, 2.5f);
            g.reduceClipRegion (clip);

            if (artImg.isValid())
                g.drawImage (artImg, artRect, juce::RectanglePlacement::fillDestination);

            // Dark editorial scrim over artwork bottom
            juce::ColourGradient scrim (juce::Colour (0x00101215), artRect.getX(), artRect.getY() + 40.0f,
                                         juce::Colour (0xF20B0C0E), artRect.getX(), artRect.getBottom(), false);
            g.setGradientFill (scrim);
            g.fillRect (artRect);

            g.setFont (HaloType::sans (8.0f, true, 0.16f));
            g.setColour (HaloPalette::amberGold);
            g.drawText ("HALO  //  SCORING COLLECTION", 18, 84, getWidth() - 36, 12, juce::Justification::left);

            juce::String activeName = (selectedIndex >= 0 && selectedIndex < static_cast<int> (presets.size()))
                                        ? presets[static_cast<size_t> (selectedIndex)].name
                                        : "INIT // RAW SAW";
            g.setFont (HaloType::sans (13.0f, true, 0.02f));
            g.setColour (HaloPalette::boneWhite);
            g.drawText (activeName, 18, 98, getWidth() - 36, 18, juce::Justification::left, true);

            g.setFont (HaloType::sans (8.0f, false, 0.12f));
            g.setColour (HaloPalette::mutedText);
            g.drawText ("DUAL WAVETABLE  /  FDN SHIMMER CLOUD", 18, 118, getWidth() - 36, 12, juce::Justification::left);

            // Inset glass catch-light
            g.setColour (juce::Colours::white.withAlpha (0.08f));
            g.fillRect (artRect.getX() + 2.0f, artRect.getBottom() - 1.0f, artRect.getWidth() - 4.0f, 1.0f);
        }
        g.setColour (juce::Colour (0xff060708));
        g.drawRoundedRectangle (artRect, 2.5f, 1.0f);

        // Hairline & Browser Header
        HaloUi::drawEtchedHorizontalSeam (g, 143.0f, 8.0f, static_cast<float> (getWidth() - 8));

        g.setFont (HaloType::sans (8.8f, true, 0.14f));
        g.setColour (HaloPalette::mutedText);
        g.drawText ("PRESET LIBRARY", 12, 149, 140, 14, juce::Justification::left);

        g.setFont (HaloType::mono (7.8f, true, 0.03f));
        g.setColour (HaloPalette::dimText);
        g.drawText (juce::String (presets.size()) + " PATCHES", getWidth() - 102, 149, 90, 14, juce::Justification::right);

        // Corner screws at bottom of bay
        HaloUi::drawHexScrew (g, 12.0f, static_cast<float> (getHeight() - 11.0f), 3.2f);
        HaloUi::drawHexScrew (g, static_cast<float> (getWidth() - 12), static_cast<float> (getHeight() - 11.0f), 3.2f);
    }

    void resized() override
    {
        presetListBox.setBounds (7, 168, getWidth() - 14, getHeight() - 192);
    }

private:
    int getNumRows() override { return static_cast<int> (presets.size()); }

    void paintListBoxItem (int rowNumber, juce::Graphics& g, int width, int height, bool rowIsSelected) override
    {
        if (rowNumber < 0 || rowNumber >= static_cast<int> (presets.size()))
            return;

        auto r = juce::Rectangle<float> (0.0f, 0.0f, static_cast<float> (width), static_cast<float> (height));
        if (rowIsSelected)
        {
            juce::ColourGradient sel (juce::Colour (0xff25201A), r.getX(), r.getY(),
                                       juce::Colour (0xff151412), r.getX(), r.getBottom(), false);
            g.setGradientFill (sel);
            g.fillRect (r);
            g.setColour (HaloPalette::amberGold);
            g.fillRect (0.0f, 2.0f, 2.2f, static_cast<float> (height - 4));
            g.setColour (HaloPalette::amberGold.withAlpha (0.20f));
            g.fillRect (2.2f, 0.0f, static_cast<float> (width) - 2.2f, 1.0f);
        }
        else
        {
            g.setColour (juce::Colour (0xff0E1013).withAlpha ((rowNumber % 2 == 0) ? 0.35f : 0.0f));
            g.fillRect (r);
        }

        g.setColour (HaloPalette::hairline.withAlpha (0.35f));
        g.fillRect (6.0f, static_cast<float> (height - 1), static_cast<float> (width - 12), 1.0f);

        const auto& preset = presets[static_cast<size_t> (rowNumber)];
        g.setFont (HaloType::sans (10.0f, rowIsSelected, 0.02f));
        g.setColour (rowIsSelected ? HaloPalette::boneWhite : HaloPalette::mutedText);
        g.drawText (preset.name, 12, 0, width - 64, height, juce::Justification::centredLeft, true);

        g.setFont (HaloType::mono (7.4f, true, 0.05f));
        g.setColour (rowIsSelected ? HaloPalette::amberGold : HaloPalette::dimText);
        g.drawText (preset.bank, width - 58, 0, 46, height, juce::Justification::centredRight);
    }

    void listBoxItemClicked (int row, const juce::MouseEvent&) override
    {
        if (row >= 0 && row < static_cast<int> (presets.size()))
        {
            selectedIndex = row;
            if (onPresetSelected)
                onPresetSelected (row);
            repaint();
        }
    }

    std::array<juce::Image, 6> artworks;
    std::vector<HaloPreset> presets;
    int selectedIndex = 0;
    juce::ListBox presetListBox;
};

//==============================================================================
class PluginEditor : public juce::AudioProcessorEditor,
                     private juce::Timer
{
public:
    PluginEditor (HaloEngineAudioProcessor&);
    ~PluginEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void parentHierarchyChanged() override;

private:
    void timerCallback() override;
    void setActiveTab (int tabIndex);
    void refreshPresetList (int selectIndex);
    void loadPresetIndex (int newIndex);
    void triggerSavePresetDialog();
    void triggerAddSetlistSlotDialog();
    void showMidiLearnMenuForParam (juce::Component* target, const juce::String& paramID, const juce::String& displayName);
    void rebuildChassisCache();

    HaloEngineAudioProcessor& audioProcessor;
    BoutiqueLookAndFeel customLookAndFeel;
    HaloSetlistManager setlistManager;

    juce::Image chassisImage;

    int currentTab = 0;
    int currentPresetIdx = 0;

    // Header Navigation & Preset Bar
    juce::TextButton stageTabButton { "STAGE" };
    juce::TextButton synthTabButton { "ENGINE" };
    juce::TextButton prevPresetButton { "<" };
    juce::TextButton nextPresetButton { ">" };
    juce::ComboBox   presetSelector;
    juce::TextButton initPresetButton { "INIT" };
    juce::TextButton savePresetButton { "SAVE" };
    juce::TextButton audioMidiButton { "AUDIO / MIDI" };
    MidiLearnableSlider masterVolSlider;
    juce::Label         masterVolLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> masterVolAtt;

    // Global Performance Root Key + Octave + Drone / Swell
    std::array<juce::TextButton, 12> globalKeyButtons;
    std::array<juce::TextButton, 3>  octaveButtons;
    juce::TextButton dronePowerButton  { "DRONE" };
    juce::TextButton prayerMacroButton { "SWELL" };

    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> dronePowerAtt, prayerMacroAtt;

    // TAB 0: 3-Zone STAGE VIEW
    MorphPadComponent        morphPad;
    FlexPackBrowserComponent packBrowser;

    juce::TextButton prevSongButton   { "< PREV" };
    juce::TextButton nextSongButton   { "NEXT >" };
    juce::TextButton addSongButton    { "+ PIN" };
    juce::TextButton removeSongButton { "DEL" };

    MidiLearnableSlider droneLevelSlider, timbreMacroSlider, shimmerSlider, spaceMixSlider;
    MidiLearnableSlider spaceWarpSlider,  spaceModSlider,    spaceDampSlider, airMacroSlider;
    juce::Label         droneLevelLabel,  timbreMacroLabel,  shimmerLabel,  spaceMixLabel;
    juce::Label         spaceWarpLabel,   spaceModLabel,     spaceDampLabel, airMacroLabel;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> droneLevelAtt, timbreMacroAtt, shimmerAtt, spaceMixAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> spaceWarpAtt,  spaceModAtt,    spaceDampAtt, airMacroAtt;

    // TAB 1: SYNTH ENGINE
    WavetablePreviewComponent oscAPreview;
    WavetablePreviewComponent oscBPreview;

    juce::ComboBox oscATableBox, oscAWarpModeBox;
    juce::Slider   oscAPosSlider, oscAWarpSlider, oscALevelSlider;
    juce::Label    oscAPosLabel, oscAWarpLabel, oscALevelLabel;

    juce::ComboBox oscBTableBox;
    juce::Slider   oscBPosSlider, oscBOctSlider, oscBLevelSlider, airNoiseSlider;
    juce::Label    oscBPosLabel, oscBOctLabel, oscBLevelLabel, airNoiseLabel;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> oscATableAtt, oscAWarpModeAtt, oscBTableAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>   oscAPosAtt, oscAWarpAtt, oscALevelAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>   oscBPosAtt, oscBOctAtt, oscBLevelAtt, airNoiseAtt;

    juce::ComboBox filterModeBox, lfo1ShapeBox, lfo2ShapeBox;
    juce::Slider   filterResSlider, filterEnvSlider, driveSlider;
    juce::Slider   lfo1RateSlider, lfo1WtSlider, lfo2RateSlider, lfo2CutSlider;
    juce::Label    filterResLabel, filterEnvLabel, driveLabel;
    juce::Label    lfo1RateLabel, lfo1WtLabel, lfo2RateLabel, lfo2CutLabel;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> filterModeAtt, lfo1ShapeAtt, lfo2ShapeAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>   filterResAtt, filterEnvAtt, driveAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>   lfo1RateAtt, lfo1WtAtt, lfo2RateAtt, lfo2CutAtt;

    std::array<juce::Slider, 6> voiceFaders;
    std::array<juce::Label, 6>  voiceLabels;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 6> voiceAtts;

    juce::Slider detuneSlider, widthSlider, glideSlider, attackSlider, releaseSlider;
    juce::Label  detuneLabel, widthLabel, glideLabel, attackLabel, releaseLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> detuneAtt, widthAtt, glideAtt, attackAtt, releaseAtt;

    juce::MidiKeyboardComponent midiKeyboard;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginEditor)
};
