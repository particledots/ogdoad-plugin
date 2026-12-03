// The Ogdoad panel in the "gold sections" look (0.2.3). Laid out at 780 x 526 units like the approved mock-up
// (2026-12-02) and scaled to the window (80% to 200%, proportions locked, as in 0.2.2).
//
// Drawing is split in two so the panel stays light to draw:
//   - the fixed artwork (frames, titles, labels, knob arcs, flow lines, the dark discs of the lights, the lane tracks) is
//     a child component drawn once into a stored picture (redrawn only when the window opens or its size changes);
//   - 30 times a second only the live areas are redrawn: the eight lanes (glow, bars, traces, speeds), the sixteen
//     Ogdoad Ex lights, the trig texts and the values under Rate and Mod.

#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "Controls.h"

class OgdoadPanel : public juce::Component, private juce::Timer, private juce::ValueTree::Listener
{
public:
    explicit OgdoadPanel (OgdoadProcessor&);
    ~OgdoadPanel() override;

    void paintOverChildren (juce::Graphics&) override;
    void resized() override {}

    // For the offline checks: every control and the parameter it moves.
    struct ControlInfo { juce::Component* control; juce::String paramId; };
    std::vector<ControlInfo> controls();
    // Moves a control the way a click would (a knob, a menu, a pill, a lamp or a round button). Used by the checks.
    static void operateForCheck (juce::Component&, double knobFraction, int menuOrPillIndex);

    // Lights | Waves: which view the eight lanes show. Saved with the project (not an audio parameter).
    OgdViewSwitch viewSwitch { { "LIGHTS", "WAVES" } };
    bool isWavesView() const { return waves; }
    static inline const juce::Identifier wavesViewProperty { "wavesView" };

    static constexpr int kWidth = OgdoadStyle::panelW, kHeight = OgdoadStyle::panelH;   // the design size

    // For the checks: the fixed artwork layer, and the areas redrawn 30 times a second (panel units).
    juce::Component& getBackdrop() { return backdrop; }
    static juce::Array<juce::Rectangle<int>> liveAreas();
    juce::StringArray getSpeedTexts() const;              // the read-outs, as drawn
    const juce::String& getRateText() const { return rateText; }
    const juce::String& getModText() const { return modText; }
    void refreshTexts() { updateTexts(); }

    // Every text that must fit its place: what it is, its width as drawn, the room it has (panel units).
    struct FitItem { juce::String what; float width, room; };
    static std::vector<FitItem> fitItems();

private:
    struct Backdrop : public juce::Component
    {
        explicit Backdrop (OgdoadPanel& p) : owner (p) {}
        void paint (juce::Graphics& g) override { owner.paintBackdrop (g); }
        OgdoadPanel& owner;
    };

    void timerCallback() override;
    void valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier&) override;
    void valueTreeRedirected (juce::ValueTree&) override;
    void showView (bool wavesOn);
    void updateTexts();
    void paintBackdrop (juce::Graphics&);
    void paintLanes (juce::Graphics&);
    void paintEx (juce::Graphics&);
    OgdKnob& knob (const char* id, float cx, float cy);
    OgdSegments& segs (const char* id, juce::StringArray labels, juce::Rectangle<int> r, OgdSegments::Kind kind);

    OgdoadProcessor& proc;
    OgdLookAndFeel lnf;
    Backdrop backdrop { *this };
    std::vector<std::unique_ptr<OgdKnob>> knobs;
    std::vector<std::unique_ptr<OgdSegments>> segments;
    juce::ComboBox modSourceBox, channelBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modSourceAtt, channelAtt;
    std::array<OgdSegments*, ogdoad::kNumTrigs> useSwitch {};
    OgdSegments* exOnSwitch = nullptr;
    OgdSegments* trigModeSwitch = nullptr;

    bool waves = false;
    juce::String rateText, modText;
    std::array<unsigned, ogdoad::kNumTrigs> lastPulses {};
    std::array<int, ogdoad::kNumTrigs> flashFrames {};      // counts down from kFlashFrames: the trig light fades out
    static constexpr int kFlashFrames = 8;                  // about 270 ms at 30 frames a second

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OgdoadPanel)
};

// The plugin window: resizable between 80% and 200% of the design width, proportions locked. The panel is drawn at its
// design size and scaled to fit, so every control, light and letter grows together. The width is saved with the project.
class OgdoadEditor : public juce::AudioProcessorEditor
{
public:
    explicit OgdoadEditor (OgdoadProcessor&);
    ~OgdoadEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    // For the offline checks (they forward to the panel).
    std::vector<OgdoadPanel::ControlInfo> controls() { return panel.controls(); }
    bool isWavesView() const { return panel.isWavesView(); }

    static constexpr int kWidth = OgdoadPanel::kWidth, kHeight = OgdoadPanel::kHeight;
    static constexpr int kMinWidth = 624, kMaxWidth = 1560;     // 80% and 200%
    static inline const juce::Identifier widthProperty { "editorWidth" };
    static int heightForWidth (int width) { return juce::roundToInt ((double) width * kHeight / kWidth); }

    OgdoadPanel panel;

private:
    OgdoadProcessor& proc;
    juce::ComponentBoundsConstrainer constrainer;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OgdoadEditor)
};
