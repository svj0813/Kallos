#pragma once
#include <JuceHeader.h>
#include <array>
#include <cmath>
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
