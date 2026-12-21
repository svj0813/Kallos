#pragma once
#include <JuceHeader.h>
#include "../DSP/WavetableOsc.h"
#include "KallosTheme.h"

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
