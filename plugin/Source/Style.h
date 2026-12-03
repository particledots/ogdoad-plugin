// Colours, fonts and text helpers of the Ogdoad panel.
// The "gold sections" look of the Anamnesis plugin (0.3.1): black panel, gold hairline frames and flow lines, cream knob
// caps on black skirts, blue lamps for "on" / "chosen". Ogdoad's signal lights keep amber (above the middle) and blue
// (below the middle) as in 0.2.x, so a light still tells you the direction.

#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>

namespace OgdoadStyle
{
    inline juce::Colour panel()       { return juce::Colour (0xFF0B0B0C); }
    inline juce::Colour window()      { return juce::Colour (0xFF0B0B0C); }   // behind the rounded panel corners
    inline juce::Colour gold()        { return juce::Colour (0xFFB08D57); }   // frames, lines, outlines
    inline juce::Colour goldText()    { return juce::Colour (0xFFD4B27A); }   // the title, section and row titles
    inline juce::Colour text()        { return juce::Colour (0xFFE8E1D0); }   // labels, chosen settings
    inline juce::Colour soft()        { return juce::Colour (0xFFB5AC98); }   // labels of switches that are off
    inline juce::Colour muted()       { return juce::Colour (0xFFA39886); }   // values, choices not chosen
    inline juce::Colour faint()       { return juce::Colour (0xFF5E574B); }
    inline juce::Colour lamp()        { return juce::Colour (0xFF4C9BFF); }   // lit lamps; signal below the middle
    inline juce::Colour lampText()    { return juce::Colour (0xFF7DB6FF); }
    inline juce::Colour lampFill()    { return juce::Colour (0xFF1B3A66); }   // a lit round button
    inline juce::Colour amber()       { return juce::Colour (0xFFD9A441); }   // signal above the middle (soft gold-amber)
    inline juce::Colour skirt()       { return juce::Colour (0xFF121212); }   // knob skirts, round buttons, light discs
    inline juce::Colour skirtLine()   { return juce::Colour (0xFF2E2A22); }
    inline juce::Colour cap()         { return juce::Colour (0xFFE9E2D2); }   // knob caps
    inline juce::Colour capLine()     { return juce::Colour (0xFFBFB6A2); }
    inline juce::Colour pointer()     { return juce::Colour (0xFF161514); }
    inline juce::Colour menu()        { return juce::Colour (0xFF16161A); }   // pop-up menus

    // How strongly a light shines for a level from 0 to 1: a faint glow at 0, clearly lit already at 30%, full at 1.
    inline float lightAlpha (double level)
    {
        return 0.10f + 0.90f * (float) std::pow (juce::jlimit (0.0, 1.0, level), 0.6);
    }

    // The panel is designed at 780 x 526 units (the width is the old window's, so saved window sizes keep their meaning)
    // and scaled to the window.
    inline constexpr int panelW = 780;
    inline constexpr int panelH = 526;

    // The title "OGDOAD" is centred at x = 390 and must stay between these two x positions at every size (inside the two
    // gold ornament lines; checked by OgdoadPreview, also in the drawn pixels).
    inline constexpr float titleCentre = 390.0f, titleLeft = 310.0f, titleRight = 470.0f, titleSize = 24.0f, titleBaseline = 33.0f;
    inline constexpr float ornamentLeftEnd = 298.0f, ornamentRightStart = 482.0f;

    // Space Grotesk (built in, so every Mac and the check measure the same). size = the draft's font size;
    // spacing = extra letter spacing in units.
    juce::Font font (float size, bool medium = false, float spacing = 0.0f);
    // Marcellus (built in): the title.
    juce::Font titleFont();

    inline void textIn (juce::Graphics& g, const juce::String& s, const juce::Font& f, float x, float y, juce::Colour c,
                        juce::Justification just)
    {
        g.setColour (c);
        g.setFont (f);
        const float asc = f.getAscent(), h = f.getHeight();
        const float w = 600.0f;
        juce::Rectangle<float> r;
        if (just == juce::Justification::centredLeft)       r = { x, y - asc, w, h };
        else if (just == juce::Justification::centredRight) r = { x - w, y - asc, w, h };
        else                                                 r = { x - w * 0.5f, y - asc, w, h };
        g.drawText (s, r, just, false);
    }

    // Text centred on x (or starting / ending at x), with y as its baseline.
    inline void textAt (juce::Graphics& g, const juce::String& s, float x, float y, juce::Colour c, float size = 11.0f,
                        juce::Justification just = juce::Justification::centred, bool medium = false, float spacing = 0.0f)
    {
        textIn (g, s, font (size, medium, spacing), x, y, c, just);
    }

    inline float widthOf (const juce::String& s, const juce::Font& f)
    {
        juce::GlyphArrangement ga;
        ga.addLineOfText (f, s, 0.0f, 0.0f);
        return ga.getBoundingBox (0, -1, true).getWidth();
    }
    inline float textWidth (const juce::String& s, float size, bool medium = false, float spacing = 0.0f)
    {
        return widthOf (s, font (size, medium, spacing));
    }
    inline float titleWidth() { return widthOf ("OGDOAD", titleFont()); }

    // A lamp: lit = blue with a soft halo; off = a thin ring.
    inline void drawLamp (juce::Graphics& g, float cx, float cy, bool lit, float r = 3.2f)
    {
        if (lit)
        {
            g.setColour (lamp().withAlpha (0.22f));
            g.fillEllipse (cx - r * 2.2f, cy - r * 2.2f, r * 4.4f, r * 4.4f);
            g.setColour (lamp());
            g.fillEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f);
        }
        else
        {
            g.setColour (muted());
            g.drawEllipse (cx - r + 0.3f, cy - r + 0.3f, r * 2.0f - 0.6f, r * 2.0f - 0.6f, 0.9f);
        }
    }

    // A signal light, in two parts so the fixed part can live in the stored picture:
    //   lightDisc: the dark disc with its gold ring (fixed artwork);
    //   lightGlow: the shining part, drawn over it, 30 times a second. level: -1 .. +1 (amber above 0, blue below 0).
    inline void lightDisc (juce::Graphics& g, float cx, float cy, float r)
    {
        g.setColour (skirt());
        g.fillEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f);
        g.setColour (gold().withAlpha (0.55f));
        g.drawEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f, 0.9f);
    }
    inline void lightGlow (juce::Graphics& g, float cx, float cy, float r, double level)
    {
        const auto colour = level < 0.0 ? lamp() : amber();
        const float lv = (float) juce::jlimit (0.0, 1.0, std::fabs (level));
        if (lv > 0.15f)
        {
            g.setColour (colour.withAlpha (0.10f * lv));
            g.fillEllipse (cx - r - 5.0f, cy - r - 5.0f, 2.0f * (r + 5.0f), 2.0f * (r + 5.0f));
            g.setColour (colour.withAlpha (0.18f * lv));
            g.fillEllipse (cx - r - 3.0f, cy - r - 3.0f, 2.0f * (r + 3.0f), 2.0f * (r + 3.0f));
        }
        g.setColour (colour.withAlpha (lightAlpha (lv)));
        g.fillEllipse (cx - r + 0.5f, cy - r + 0.5f, 2.0f * r - 1.0f, 2.0f * r - 1.0f);
    }
}
