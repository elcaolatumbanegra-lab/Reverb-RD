#pragma once
#include <vector>
#include "RDLookAndFeel.h"

namespace rd::ui
{
/** Visualizador de la onda inversa (swell) con cursor de reproduccion. */
class WaveformView : public juce::Component
{
public:
    void setPeaks (std::vector<float> mn, std::vector<float> mx)
    {
        mins = std::move (mn);
        maxs = std::move (mx);
        repaint();
    }

    void setPlayhead (float p)
    {
        if (std::abs (p - playhead) > 1.0e-5f)
        {
            playhead = p;
            repaint();
        }
    }

    void setCapture (bool active, float progress)
    {
        if (active != capturing || (active && std::abs (progress - captureProgress) > 0.001f))
        {
            capturing = active;
            captureProgress = progress;
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (2.0f);

        juce::ColourGradient bg (juce::Colour (0xff031006), r.getX(), r.getY(), juce::Colour (0xff010301), r.getX(), r.getBottom(), false);
        g.setGradientFill (bg);
        g.fillRoundedRectangle (r, 14.0f);

        const auto inner = r.reduced (12.0f, 10.0f);
        const float cy = inner.getCentreY();

        // Rejilla
        g.setColour (neon.withAlpha (0.06f));
        for (float gx = inner.getX(); gx < inner.getRight(); gx += 40.0f)
            g.drawVerticalLine ((int) gx, inner.getY(), inner.getBottom());
        for (float gy = cy - 40.0f * 2; gy <= cy + 40.0f * 2; gy += 40.0f)
            g.drawHorizontalLine ((int) gy, inner.getX(), inner.getRight());

        g.setColour (neon.withAlpha (0.55f));
        g.drawHorizontalLine ((int) cy, inner.getX(), inner.getRight());

        const int n = (int) mins.size();
        if (n > 0 && mins.size() == maxs.size())
        {
            const float amp = inner.getHeight() * 0.48f;
            for (int pass = 0; pass < 2; ++pass)
            {
                g.setColour (pass == 0 ? neon.withAlpha (0.16f) : neon);
                const float thick = pass == 0 ? 4.0f : 1.5f;
                for (float px = inner.getX(); px < inner.getRight(); px += 1.5f)
                {
                    const int idx = juce::jlimit (0, n - 1, (int) ((px - inner.getX()) / inner.getWidth() * (float) n));
                    const float top = cy - maxs[(size_t) idx] * amp;
                    const float bot = cy - mins[(size_t) idx] * amp;
                    g.drawLine (px, juce::jmin (top, cy - 0.7f), px, juce::jmax (bot, cy + 0.7f), thick);
                }
            }
        }
        else if (! capturing)
        {
            g.setColour (juce::Colours::white.withAlpha (0.45f));
            g.setFont (makeFont (20.0f, false));
            g.drawText ("Pulsa CAPTURE y toca audio, o usa LOAD para cargar un archivo",
                        inner, juce::Justification::centred, false);
        }

        if (capturing)
        {
            g.setColour (neon);
            g.setFont (makeFont (24.0f, true, true));
            g.drawText ("CAPTURANDO...", inner, juce::Justification::centred, false);
            g.setColour (neon.withAlpha (0.8f));
            g.fillRoundedRectangle (inner.getX(), inner.getBottom() - 6.0f, inner.getWidth() * captureProgress, 4.0f, 2.0f);
        }

        // Cursor
        const float px = inner.getX() + playhead * inner.getWidth();
        g.setColour (neon.withAlpha (0.25f));
        g.fillRect (px - 3.0f, inner.getY(), 6.0f, inner.getHeight());
        g.setColour (neon);
        g.fillRect (px - 1.0f, inner.getY(), 2.0f, inner.getHeight());

        drawGlowRect (g, r, 14.0f, neon, 1.6f);
    }

private:
    std::vector<float> mins, maxs;
    float playhead = 0.0f, captureProgress = 0.0f;
    bool capturing = false;
};

} // namespace rd::ui
