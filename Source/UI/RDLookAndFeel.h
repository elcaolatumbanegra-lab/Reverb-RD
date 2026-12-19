#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

#ifndef RD_FONT_NAME
 #define RD_FONT_NAME "Segoe UI"   // fuente de Windows 10/11
#endif

namespace rd::ui
{
inline const juce::Colour neon    { 0xff39ff14 };
inline const juce::Colour neonDim { 0xff1faa0c };

/** Segoe UI en Windows; si no existe, la fuente sans-serif por defecto del sistema. */
inline const juce::String& uiFontName()
{
    static const juce::String name = juce::Font::findAllTypefaceNames().contains (RD_FONT_NAME)
                                         ? juce::String (RD_FONT_NAME)
                                         : juce::Font::getDefaultSansSerifFontName();
    return name;
}

inline juce::Font makeFont (float height, bool bold = true, bool italic = false)
{
    const int style = (bold ? juce::Font::bold : 0) | (italic ? juce::Font::italic : 0);
    return juce::Font (juce::FontOptions (uiFontName(), height, style));
}

inline float textWidth (const juce::Font& f, const juce::String& s)
{
    juce::GlyphArrangement ga;
    ga.addLineOfText (f, s, 0.0f, 0.0f);
    return ga.getBoundingBox (0, -1, true).getWidth();
}

/** Borde luminoso verde: varias pasadas tenues + linea solida. */
inline void drawGlowRect (juce::Graphics& g, juce::Rectangle<float> r, float corner,
                          juce::Colour c, float thickness = 1.6f)
{
    for (int i = 4; i >= 1; --i)
    {
        g.setColour (c.withAlpha (0.07f));
        g.drawRoundedRectangle (r.expanded ((float) i * 1.4f), corner + (float) i * 1.4f, 1.8f);
    }
    g.setColour (c.withAlpha (0.95f));
    g.drawRoundedRectangle (r, corner, thickness);
}

//==============================================================================
class RDLookAndFeel : public juce::LookAndFeel_V4
{
public:
    RDLookAndFeel()
    {
        setColour (juce::Slider::textBoxTextColourId, juce::Colours::white);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxHighlightColourId, neonDim);
    }

    juce::Font getLabelFont (juce::Label& label) override
    {
        if (dynamic_cast<juce::Slider*> (label.getParentComponent()) != nullptr)
            return makeFont (20.0f, true);
        return label.getFont();
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override
    {
        auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.0f);
        const float d = juce::jmin (bounds.getWidth(), bounds.getHeight());
        const auto c = bounds.getCentre();
        const float r = d * 0.5f;
        const float angle = startAngle + pos * (endAngle - startAngle);

        // Disco exterior oscuro
        g.setColour (juce::Colour (0xff010201));
        g.fillEllipse (c.x - r, c.y - r, d, d);

        // Pista + arco de valor con brillo
        const float arcR = r - r * 0.07f;
        const float stroke = juce::jmax (3.0f, r * 0.09f);

        juce::Path track;
        track.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
        g.setColour (neon.withAlpha (0.14f));
        g.strokePath (track, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        if (pos > 0.001f)
        {
            juce::Path val;
            val.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, angle, true);
            g.setColour (neon.withAlpha (0.10f));
            g.strokePath (val, juce::PathStrokeType (stroke * 2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (neon.withAlpha (0.22f));
            g.strokePath (val, juce::PathStrokeType (stroke * 1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (neon);
            g.strokePath (val, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // Cuerpo metalico
        const float kr = r * 0.74f;
        juce::ColourGradient body (juce::Colour (0xff5a605a), c.x - kr * 0.5f, c.y - kr * 0.7f,
                                   juce::Colour (0xff060706), c.x + kr * 0.6f, c.y + kr * 0.9f, true);
        body.addColour (0.45, juce::Colour (0xff1c201c));
        g.setGradientFill (body);
        g.fillEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f);

        g.setColour (juce::Colour (0xffb8beb8).withAlpha (0.55f));
        g.drawEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f, 1.6f);

        const float ir = kr * 0.78f;
        juce::ColourGradient face (juce::Colour (0xff222622), c.x - ir * 0.3f, c.y - ir * 0.6f,
                                   juce::Colour (0xff030403), c.x + ir * 0.4f, c.y + ir * 0.8f, true);
        g.setGradientFill (face);
        g.fillEllipse (c.x - ir, c.y - ir, ir * 2.0f, ir * 2.0f);
        g.setColour (juce::Colours::white.withAlpha (0.10f));
        g.drawEllipse (c.x - ir, c.y - ir, ir * 2.0f, ir * 2.0f, 1.0f);

        // Indicador luminoso
        const float dist = kr * 0.80f;
        const float dx = c.x + dist * std::sin (angle);
        const float dy = c.y - dist * std::cos (angle);
        const float dr = juce::jmax (3.0f, r * 0.075f);
        g.setColour (neon.withAlpha (0.25f));
        g.fillEllipse (dx - dr * 2.0f, dy - dr * 2.0f, dr * 4.0f, dr * 4.0f);
        g.setColour (neon);
        g.fillEllipse (dx - dr, dy - dr, dr * 2.0f, dr * 2.0f);
    }
};

} // namespace rd::ui
