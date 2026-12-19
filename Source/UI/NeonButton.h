#pragma once
#include "RDLookAndFeel.h"

namespace rd::ui
{
/** Boton propio: LOAD / CAPTURE / PLAY (con icono), LED (REVERSE ONLY) y plano (TREMOLO, MIRROR). */
class NeonButton : public juce::Button
{
public:
    enum class Kind { Folder, Camera, Play, Led, Plain };

    NeonButton (const juce::String& label, Kind k) : juce::Button (label), kind (k)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void setLit (bool shouldBeLit)
    {
        if (lit != shouldBeLit)
        {
            lit = shouldBeLit;
            repaint();
        }
    }

    void paintButton (juce::Graphics& g, bool isOver, bool isDown) override
    {
        auto b = getLocalBounds().toFloat().reduced (3.0f);
        const bool toggled = getToggleState();
        const bool isPlay = kind == Kind::Play;
        const bool glowing = (kind == Kind::Plain && toggled) || lit || isPlay;
        const float corner = juce::jmin (12.0f, b.getHeight() * 0.3f);

        juce::ColourGradient fill (isPlay ? juce::Colour (0xff0c3a0a) : juce::Colour (0xff1e241e), b.getX(), b.getY(),
                                   isPlay ? juce::Colour (0xff031203) : juce::Colour (0xff050705), b.getX(), b.getBottom(), false);
        g.setGradientFill (fill);
        g.fillRoundedRectangle (b, corner);

        if (isDown)
        {
            g.setColour (juce::Colours::black.withAlpha (0.35f));
            g.fillRoundedRectangle (b, corner);
        }

        if (glowing)
        {
            drawGlowRect (g, b, corner, neon, isOver ? 2.2f : 1.8f);
        }
        else
        {
            g.setColour (isOver ? neon.withAlpha (0.8f) : juce::Colour (0xff566056));
            g.drawRoundedRectangle (b, corner, 1.4f);
        }

        // Contenido
        const auto font = isPlay ? makeFont (30.0f, true, true) : makeFont (22.0f, false);
        const auto caption = getButtonText();
        const float tw = textWidth (font, caption);
        const float iconW = (kind == Kind::Plain) ? 0.0f : (kind == Kind::Led ? 22.0f : 34.0f);
        const float gap = iconW > 0.0f ? 14.0f : 0.0f;
        const float x0 = b.getCentreX() - (iconW + gap + tw) * 0.5f;
        const juce::Rectangle<float> icon (x0, b.getCentreY() - 14.0f, iconW, 28.0f);

        switch (kind)
        {
            case Kind::Folder:
            {
                juce::Path p;
                p.addRoundedRectangle (icon.getX(), icon.getY() + 6.0f, icon.getWidth(), 22.0f, 3.0f);
                p.addRoundedRectangle (icon.getX(), icon.getY() + 1.0f, 14.0f, 10.0f, 2.0f);
                g.setColour (neon);
                g.fillPath (p);
                break;
            }
            case Kind::Camera:
            {
                g.setColour (neon);
                g.fillRoundedRectangle (icon.getX(), icon.getY() + 5.0f, icon.getWidth(), 23.0f, 4.0f);
                g.fillRoundedRectangle (icon.getX() + 10.0f, icon.getY(), 14.0f, 8.0f, 2.0f);
                const auto cc = juce::Point<float> (icon.getCentreX(), icon.getY() + 17.0f);
                g.setColour (juce::Colour (0xff031203));
                g.fillEllipse (cc.x - 7.5f, cc.y - 7.5f, 15.0f, 15.0f);
                g.setColour (juce::Colours::white.withAlpha (0.8f));
                g.drawEllipse (cc.x - 5.0f, cc.y - 5.0f, 10.0f, 10.0f, 1.4f);
                break;
            }
            case Kind::Play:
            {
                juce::Path p;
                p.addTriangle (icon.getX() + 4.0f, icon.getY() + 1.0f, icon.getX() + 4.0f, icon.getBottom() - 1.0f,
                               icon.getRight(), icon.getCentreY());
                g.setColour (neon);
                g.fillPath (p);
                break;
            }
            case Kind::Led:
            {
                const auto cc = icon.getCentre();
                if (toggled)
                {
                    g.setColour (neon.withAlpha (0.25f));
                    g.fillEllipse (cc.x - 14.0f, cc.y - 14.0f, 28.0f, 28.0f);
                    juce::ColourGradient led (juce::Colours::white, cc.x - 3.0f, cc.y - 3.0f, neonDim, cc.x + 8.0f, cc.y + 8.0f, true);
                    led.addColour (0.35, neon);
                    g.setGradientFill (led);
                }
                else
                {
                    g.setColour (juce::Colour (0xff2a302a));
                }
                g.fillEllipse (cc.x - 9.0f, cc.y - 9.0f, 18.0f, 18.0f);
                break;
            }
            case Kind::Plain: break;
        }

        g.setFont (font);
        g.setColour (isPlay ? neon : juce::Colours::white);
        g.drawText (caption, juce::Rectangle<float> (x0 + iconW + gap, b.getY(), tw + 6.0f, b.getHeight()),
                    juce::Justification::centredLeft, false);
    }

private:
    Kind kind;
    bool lit = false;
};

} // namespace rd::ui
