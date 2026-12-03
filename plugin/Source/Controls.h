// The panel's own controls: knobs, switches (pill rows, option lamps, round buttons), the Lights | Waves switch, and the
// look of menus and pop-ups. Reused from the Anamnesis plugin (0.3.1).

#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <functional>
#include "Style.h"

class OgdLookAndFeel : public juce::LookAndFeel_V4
{
public:
    OgdLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return OgdoadStyle::font (11.0f, false, 1.0f); }
    juce::Font getPopupMenuFont() override { return OgdoadStyle::font (13.0f); }
    juce::Font getSliderPopupFont (juce::Slider&) override { return OgdoadStyle::font (13.0f); }
    juce::Font getLabelFont (juce::Label&) override { return OgdoadStyle::font (11.0f, false, 1.0f); }

    // The text a menu box shows: capitals, without the "Mod source: " style prefix (the menu itself keeps its texts).
    static juce::String comboShownText (const juce::ComboBox&);
};

// A knob bound to one parameter: a black skirt with a cream cap and a dark pointer line. Its gold range arc is part of
// the panel's fixed artwork. The bounds are the arc's square (62 x 62 units), so the whole ring can be grabbed.
class OgdKnob : public juce::Slider
{
public:
    OgdKnob (juce::AudioProcessorValueTreeState&, const char* paramId);
private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

namespace OgdDraw
{
    inline constexpr float roundR = 13.0f;      // a round button's radius
    inline constexpr float roundTextGap = 9.0f; // from the button's edge to its label
    inline constexpr float labelSize = 11.0f, labelSpacing = 1.6f;
    inline constexpr float pillSize = 11.0f, pillSpacing = 1.2f;

    void roundButton (juce::Graphics&, juce::Rectangle<float> r, const juce::String& text, bool lit);
    // A pill of choices in a gold outline; the chosen one has a blue lamp before its label.
    void pill (juce::Graphics&, juce::Rectangle<float> bounds, const juce::StringArray& labels, int selected);
    // The width a pill segment needs for a label (the lamp sits before the label).
    float pillSegmentNeeds (const juce::String& label);
}

// A switch bound to one parameter, drawn in one of three ways:
//   Pill:   a row of choices in a gold pill (Drift, Trig out); the chosen one is lit by a blue lamp.
//   Option: one on / off lamp with its label (Pedal, On, in use).
//   Round:  one on / off round button with its label (Hold).
class OgdSegments : public juce::Component
{
public:
    enum class Kind { Pill, Option, Round };
    OgdSegments (juce::RangedAudioParameter&, juce::StringArray labels, Kind kind);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    int selectedIndex() const { return selected; }
    const juce::StringArray& getLabels() const { return labels; }
    bool isToggle() const { return kind == Kind::Option || kind == Kind::Round; }
    void press();                                     // what a click does on an on / off switch
    void choose (int index);                          // what a click does on a pill

    // The width this switch needs for its labels (Option and Round), in panel units.
    static float naturalWidth (const juce::String& label, Kind kind);

private:
    juce::RangedAudioParameter& param;
    juce::StringArray labels;
    Kind kind;
    int selected = 0;
    juce::ParameterAttachment attachment;
};

// The Lights | Waves switch: a pill that is not an audio parameter (the panel keeps the choice in the saved state).
class OgdViewSwitch : public juce::Component
{
public:
    OgdViewSwitch (juce::StringArray labels) : labels (std::move (labels)) {}
    void paint (juce::Graphics& g) override { OgdDraw::pill (g, getLocalBounds().toFloat(), labels, selected); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        choose (juce::jlimit (0, labels.size() - 1, (int) ((float) e.x / (float) getWidth() * (float) labels.size())));
    }
    void choose (int index) { if (index != selected) { selected = index; repaint(); if (onChange) onChange (index); } }
    void setSelected (int index) { if (index != selected) { selected = index; repaint(); } }
    int getSelected() const { return selected; }
    const juce::StringArray& getLabels() const { return labels; }
    std::function<void (int)> onChange;
private:
    juce::StringArray labels;
    int selected = 0;
};
