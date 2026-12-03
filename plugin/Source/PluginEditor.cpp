#include "PluginEditor.h"
#include "Parameters.h"

#include <cmath>

using namespace OgdoadStyle;
using Kind = OgdSegments::Kind;

namespace
{
    // ---- geometry (panel units; the same numbers as the approved mock-up)
    constexpr float kKnobY = 357.0f, kRateX = 96.0f, kModX = 182.0f, kRing = 31.0f;
    constexpr float kLaneFirstMid = 77.5f, kLaneStep = 23.0f;
    constexpr float kLaneNumberX = 28.0f, kLaneLightX = 56.0f, kStripX = 76.0f, kStripW = 224.0f, kStripCentre = 188.0f;
    constexpr float kSpeedX = 310.0f, kCcX = 366.0f;
    constexpr float kLaneLightR = 8.0f, kExLightR = 6.0f, kTrigLightR = 8.0f;
    constexpr float kTrigY = 303.0f, kTrigSubY = 326.0f;
    constexpr float kTrigX[4] = { 500.5f, 570.5f, 640.5f, 710.5f };

    inline float laneMid (int i) { return kLaneFirstMid + kLaneStep * (float) i; }

    const juce::Font& capsFont()   { static const juce::Font f = font (11.0f, false, 2.0f); return f; }
    const juce::Font& subFont()    { static const juce::Font f = font (10.0f, false, 1.6f); return f; }
    const juce::Font& rowFont()    { static const juce::Font f = font (11.0f, false, 1.5f); return f; }

    // A path with softly rounded corners through the given points.
    juce::Path run (std::initializer_list<juce::Point<float>> pts)
    {
        juce::Path p;
        std::vector<juce::Point<float>> v (pts);
        p.startNewSubPath (v[0]);
        for (size_t i = 1; i < v.size(); ++i) p.lineTo (v[i]);
        return p.createPathWithRoundedCorners (4.0f);
    }

    void stroke (juce::Graphics& g, const juce::Path& p, float w = 0.9f, bool dotted = false)
    {
        g.setColour (gold());
        if (! dotted)
        {
            g.strokePath (p, juce::PathStrokeType (w));
            return;
        }
        juce::Path d;
        const float dash[2] = { 2.0f, 2.5f };
        juce::PathStrokeType (w).createDashedStroke (d, p, dash, 2);
        g.fillPath (d);
    }

    void node (juce::Graphics& g, float x, float y)
    {
        g.setColour (panel());
        g.fillEllipse (x - 2.6f, y - 2.6f, 5.2f, 5.2f);
        g.setColour (gold());
        g.drawEllipse (x - 2.6f, y - 2.6f, 5.2f, 5.2f, 0.9f);
    }

    double tri (double ph)
    {
        ph -= std::floor (ph);
        return ph < 0.5 ? -1.0 + 4.0 * ph : 3.0 - 4.0 * ph;
    }

    // ---- the sixteen Ogdoad Ex outputs: where each light sits
    struct ExLight
    {
        float cx, cy;
        int smooth;            // index into exValues (0..11), or -1 for a trig light
        int trig;              // trig number 0..3, or -1
        const char* name;      // shown beside the light (fold, steps), or nullptr
        bool ccBesideLight;    // Max / Min: the CC number sits beside the light on one line
    };
    const std::vector<ExLight>& exLights()
    {
        static const std::vector<ExLight> v = []
        {
            std::vector<ExLight> r;
            const char* foldNames[4] = { "1", "3", "5", "7" };
            for (int k = 0; k < 4; ++k) r.push_back ({ 465.5f + 70.0f * (float) k + 7.0f, 111.0f, k, -1, foldNames[k], false });
            // Max / Min: top row max (2+3, 6+7), bottom row min; engine order 4 = max 2+3, 5 = min 2+3, 6 = max 6+7, 7 = min 6+7
            r.push_back ({ 506.0f, 196.0f, 4, -1, nullptr, true });
            r.push_back ({ 506.0f, 228.0f, 5, -1, nullptr, true });
            r.push_back ({ 563.0f, 196.0f, 6, -1, nullptr, true });
            r.push_back ({ 563.0f, 228.0f, 7, -1, nullptr, true });
            const char* stepNames[4] = { "1-4", "5-8", "ODD", "EVEN" };
            const float sx[4] = { 640.5f, 696.5f, 640.5f, 696.5f }, sy[4] = { 185.0f, 185.0f, 222.0f, 222.0f };
            for (int k = 0; k < 4; ++k) r.push_back ({ sx[k], sy[k], 8 + k, -1, stepNames[k], false });
            for (int k = 0; k < 4; ++k) r.push_back ({ kTrigX[k], kTrigY, -1, k, nullptr, false });
            return r;
        }();
        return v;
    }

    juce::String trigSubText (int mode, int k)
    {
        static const char* notes[4] = { "C1", "C#1", "D1", "D#1" };
        const juce::String cc = juce::String (ogdoad::kTrigCc[k]);
        if (mode == 0) return "CC " + cc;
        if (mode == 1) return "NOTE " + juce::String (notes[k]);
        return cc + juce::String::fromUTF8 (" \xc2\xb7 ") + notes[k];
    }

    const char* kLegend = "FASTEST AT TOP \xc2\xb7 AMBER UP, BLUE DOWN";
    const char* kTagline = "EIGHT LFOS  \xc2\xb7  MIDI CC";
    const char* kOutNote = "14-BIT CC  \xc2\xb7  YOUR NOTES PASS THROUGH";
    const char* kFootnote1 = "In use off: that output is silent,";
    const char* kFootnote2 = "its triggers pass on to the next one.";

    struct FrameDef { float x, y, w, h; const char* title; };
    const FrameDef kFrames[] = { { 14.5f, 48.5f, 409.0f, 240.0f, "EIGHT LFOS" },
                                 { 14.5f, 300.5f, 409.0f, 152.0f, "SPEED" },
                                 { 445.5f, 48.5f, 320.0f, 404.0f, "OGDOAD EX" },
                                 { 14.5f, 464.5f, 751.0f, 46.0f, "MIDI OUT" } };
    const FrameDef kSubFrames[] = { { 457.5f, 80.5f, 296.0f, 58.0f, "FOLD \xc3\x97 2" },
                                    { 457.5f, 150.5f, 160.0f, 98.0f, "MAX \xc2\xb7 MIN" },
                                    { 625.5f, 150.5f, 128.0f, 98.0f, "STEPS" },
                                    { 457.5f, 260.5f, 296.0f, 100.0f, "TRIG CHAIN" } };
}

// ================================================================================================ panel

OgdoadPanel::OgdoadPanel (OgdoadProcessor& p) : proc (p)
{
    setLookAndFeel (&lnf);
    auto& vts = proc.getValueTreeState();

    // The fixed artwork, drawn once into a stored picture
    backdrop.setBounds (0, 0, kWidth, kHeight);
    backdrop.setInterceptsMouseClicks (false, false);
    backdrop.setBufferedToImage (true);
    addAndMakeVisible (backdrop);

    // Speed
    knob (OgdoadParams::rate, kRateX, kKnobY);
    knob (OgdoadParams::modAmount, kModX, kKnobY);

    for (int k = 0; k < OgdoadParams::modSourceNames.size(); ++k) modSourceBox.addItem ("Mod source: " + OgdoadParams::modSourceNames[k], k + 1);
    modSourceBox.setBounds (228, 346, 182, 22);
    modSourceBox.setComponentID (OgdoadParams::modSource);
    addAndMakeVisible (modSourceBox);
    modSourceAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (vts, OgdoadParams::modSource, modSourceBox);

    juce::StringArray driftLabels;
    for (auto& n : OgdoadParams::driftNames) driftLabels.add (n.toUpperCase());
    segs (OgdoadParams::drift, driftLabels, { 228, 391, 166, 22 }, Kind::Pill);
    segs (OgdoadParams::hold, { "HOLD" }, { 228, 416, juce::roundToInt (OgdSegments::naturalWidth ("HOLD", Kind::Round)), 34 }, Kind::Round);
    segs (OgdoadParams::holdPedal, { "PEDAL" }, { 330, 420, juce::roundToInt (OgdSegments::naturalWidth ("PEDAL", Kind::Option)), 26 }, Kind::Option);

    // MIDI out
    for (int ch = 1; ch <= 16; ++ch) channelBox.addItem (juce::String (ch), ch);
    channelBox.setBounds (100, 476, 52, 22);
    channelBox.setComponentID (OgdoadParams::outChannel);
    addAndMakeVisible (channelBox);
    channelAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (vts, OgdoadParams::outChannel, channelBox);

    // Ogdoad Ex
    exOnSwitch = &segs (OgdoadParams::exOn, { "ON" }, { 721, 53, juce::roundToInt (OgdSegments::naturalWidth ("ON", Kind::Option)), 26 }, Kind::Option);
    for (int k = 0; k < ogdoad::kNumTrigs; ++k)
        useSwitch[(size_t) k] = &segs (OgdoadParams::trigUse[k], { "IN USE" },
                                       { juce::roundToInt (kTrigX[k] - 27.0f), 331, juce::roundToInt (OgdSegments::naturalWidth ("IN USE", Kind::Option)), 26 }, Kind::Option);
    juce::StringArray trigLabels;
    for (auto& n : OgdoadParams::trigModeNames) trigLabels.add (n.toUpperCase());
    trigModeSwitch = &segs (OgdoadParams::trigMode, trigLabels, { 458, 389, 296, 22 }, Kind::Pill);

    // Lights | Waves: one or the other; the choice is kept in the saved state.
    viewSwitch.setBounds (267, 260, 144, 22);
    viewSwitch.setComponentID ("viewSwitch");
    viewSwitch.onChange = [this] (int i) { proc.getValueTreeState().state.setProperty (wavesViewProperty, i == 1, nullptr); };
    addAndMakeVisible (viewSwitch);
    showView ((bool) vts.state.getProperty (wavesViewProperty, false));
    vts.state.addListener (this);

    setSize (kWidth, kHeight);
    updateTexts();
    startTimerHz (30);
}

OgdoadPanel::~OgdoadPanel()
{
    stopTimer();
    proc.getValueTreeState().state.removeListener (this);
    setLookAndFeel (nullptr);
}

OgdKnob& OgdoadPanel::knob (const char* id, float cx, float cy)
{
    knobs.push_back (std::make_unique<OgdKnob> (proc.getValueTreeState(), id));
    auto& k = *knobs.back();
    k.setBounds (juce::roundToInt (cx - kRing), juce::roundToInt (cy - kRing), 62, 62);
    k.setComponentID (id);
    addAndMakeVisible (k);
    return k;
}

OgdSegments& OgdoadPanel::segs (const char* id, juce::StringArray labels, juce::Rectangle<int> r, Kind kind)
{
    auto* prm = dynamic_cast<juce::RangedAudioParameter*> (proc.getValueTreeState().getParameter (id));
    jassert (prm != nullptr);
    segments.push_back (std::make_unique<OgdSegments> (*prm, std::move (labels), kind));
    auto& s = *segments.back();
    s.setBounds (r);
    s.setComponentID (id);
    addAndMakeVisible (s);
    return s;
}

void OgdoadPanel::showView (bool wavesOn)
{
    waves = wavesOn;
    viewSwitch.setSelected (wavesOn ? 1 : 0);
    repaint();
}

void OgdoadPanel::valueTreeRedirected (juce::ValueTree& tree)
{
    if (tree == proc.getValueTreeState().state)
        showView ((bool) tree.getProperty (wavesViewProperty, false));
}

void OgdoadPanel::valueTreePropertyChanged (juce::ValueTree& tree, const juce::Identifier& property)
{
    if (property == wavesViewProperty && tree == proc.getValueTreeState().state)
        showView ((bool) tree.getProperty (wavesViewProperty, false));
}

std::vector<OgdoadPanel::ControlInfo> OgdoadPanel::controls()
{
    std::vector<ControlInfo> v;
    auto add = [&] (const char* id)
    {
        for (auto& k : knobs)    if (k->getComponentID() == id) { v.push_back ({ k.get(), id }); return; }
        for (auto& s : segments) if (s->getComponentID() == id) { v.push_back ({ s.get(), id }); return; }
        if (modSourceBox.getComponentID() == id) { v.push_back ({ &modSourceBox, id }); return; }
        if (channelBox.getComponentID() == id)   { v.push_back ({ &channelBox, id }); return; }
    };
    for (auto id : { OgdoadParams::rate, OgdoadParams::modAmount, OgdoadParams::modSource, OgdoadParams::hold, OgdoadParams::holdPedal,
                     OgdoadParams::drift, OgdoadParams::outChannel, OgdoadParams::exOn, OgdoadParams::trigUse[0], OgdoadParams::trigUse[1],
                     OgdoadParams::trigUse[2], OgdoadParams::trigUse[3], OgdoadParams::trigMode })
        add (id);
    return v;
}

void OgdoadPanel::operateForCheck (juce::Component& c, double knobFraction, int index)
{
    if (auto* s = dynamic_cast<juce::Slider*> (&c))
        s->setValue (s->getMinimum() + (s->getMaximum() - s->getMinimum()) * knobFraction, juce::sendNotificationSync);
    else if (auto* b = dynamic_cast<juce::ComboBox*> (&c))
        b->setSelectedItemIndex (index, juce::sendNotificationSync);
    else if (auto* g = dynamic_cast<OgdSegments*> (&c))
    {
        if (g->isToggle()) g->press(); else g->choose (index);
    }
}

void OgdoadPanel::updateTexts()
{
    auto& vts = proc.getValueTreeState();
    if (auto* r = vts.getParameter (OgdoadParams::rate))      rateText = r->getCurrentValueAsText();
    if (auto* m = vts.getParameter (OgdoadParams::modAmount)) modText = m->getCurrentValueAsText();
}

juce::Array<juce::Rectangle<int>> OgdoadPanel::liveAreas()
{
    juce::Array<juce::Rectangle<int>> a;
    a.add ({ 26, 62, 390, 190 });                                  // the eight lanes: lights, bars or traces, speeds
    a.add ({ 460, 94, 290, 156 });                                  // the twelve smooth Ogdoad Ex lights (with their halos)
    a.add ({ 468, 284, 276, 46 });                                  // the four trig lights and their texts (they follow Trig out)
    a.add ({ juce::roundToInt (kRateX) - 46, juce::roundToInt (kKnobY) + 59, 92, 16 });       // the values under Rate and Mod
    a.add ({ juce::roundToInt (kModX) - 46, juce::roundToInt (kKnobY) + 59, 92, 16 });
    return a;
}

void OgdoadPanel::timerCallback()
{
    for (int k = 0; k < ogdoad::kNumTrigs; ++k)
    {
        const unsigned n = proc.trigPulses[(size_t) k].load();
        if (n != lastPulses[(size_t) k]) { lastPulses[(size_t) k] = n; flashFrames[(size_t) k] = kFlashFrames; }
        else if (flashFrames[(size_t) k] > 0) --flashFrames[(size_t) k];
    }
    updateTexts();
    for (const auto& r : liveAreas()) repaint (r);
}

// ------------------------------------------------------------------------------------------------ fixed artwork

void OgdoadPanel::paintBackdrop (juce::Graphics& g)
{
    g.setColour (panel());
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 12.0f);

    // Header
    textIn (g, "OGDOAD", titleFont(), titleCentre, titleBaseline, goldText(), juce::Justification::centred);
    g.setColour (gold());
    g.fillRect (196.0f, 24.6f, ornamentLeftEnd - 196.0f, 0.8f);
    g.fillRect (ornamentRightStart, 24.6f, 584.0f - ornamentRightStart, 0.8f);
    g.fillEllipse (194.2f, 23.2f, 3.6f, 3.6f);
    g.fillEllipse (582.2f, 23.2f, 3.6f, 3.6f);
    textAt (g, "PARTICLEDOTS", 22.0f, 29.0f, muted(), 11.0f, juce::Justification::centredLeft, false, 2.5f);
    textAt (g, juce::String::fromUTF8 (kTagline), 758.0f, 29.0f, muted(), 11.0f, juce::Justification::centredRight, false, 2.0f);

    // Frames, each with its title set into the top line
    auto drawFrame = [&] (const FrameDef& f, bool sub)
    {
        g.setColour (gold().withAlpha (sub ? 0.6f : 1.0f));
        g.drawRoundedRectangle (f.x, f.y, f.w, f.h, sub ? 8.0f : 10.0f, sub ? 0.7f : 0.9f);
        const juce::String t = juce::String::fromUTF8 (f.title);
        const auto& tf = sub ? subFont() : capsFont();
        const float tw = widthOf (t, tf);
        const float tx = f.x + (sub ? 14.0f : 18.0f);
        g.setColour (panel());
        g.fillRect (tx - 6.0f, f.y - 5.0f, tw + 12.0f, 10.0f);
        textIn (g, t, tf, tx, f.y + 4.0f, goldText(), juce::Justification::centredLeft);
    };
    for (const auto& f : kFrames) drawFrame (f, false);
    for (const auto& f : kSubFrames) drawFrame (f, true);

    // Lanes: number, the dark disc of the light, the track of the bar, the CC number
    for (int i = 0; i < ogdoad::kNumLanes; ++i)
    {
        const float mid = laneMid (i);
        textAt (g, juce::String (i + 1), kLaneNumberX, mid + 4.0f, goldText(), 11.0f, juce::Justification::centredLeft);
        lightDisc (g, kLaneLightX, mid, kLaneLightR);
        g.setColour (skirt());
        g.fillRoundedRectangle (kStripX, mid - 6.0f, kStripW, 12.0f, 6.0f);
        g.setColour (gold().withAlpha (0.45f));
        g.drawRoundedRectangle (kStripX + 0.35f, mid - 5.65f, kStripW - 0.7f, 11.3f, 5.65f, 0.7f);
        g.setColour (gold().withAlpha (0.6f));
        g.fillRect (kStripCentre - 0.4f, mid - 7.5f, 0.8f, 15.0f);
        textAt (g, "CC " + juce::String (ogdoad::kLfoMsbCc + i), kCcX, mid + 4.0f, muted(), 11.0f, juce::Justification::centredLeft, false, 1.0f);
    }
    textAt (g, juce::String::fromUTF8 (kLegend), 28.0f, 271.0f, muted(), 10.0f, juce::Justification::centredLeft, false, 0.8f);

    // Speed: the knobs' range arcs (7:30 round to 4:30) with a dot at each end, their labels
    struct K { float x; const char* name; };
    const K ks[] = { { kRateX, "RATE" }, { kModX, "MOD" } };
    for (const auto& k : ks)
    {
        juce::Path arc;
        arc.addCentredArc (k.x, kKnobY, kRing, kRing, 0.0f, juce::degreesToRadians (-135.0f), juce::degreesToRadians (135.0f), true);
        g.setColour (gold());
        g.strokePath (arc, juce::PathStrokeType (0.9f));
        const float d = kRing * 0.70710678f;
        g.fillEllipse (k.x - d - 1.8f, kKnobY + d - 1.8f, 3.6f, 3.6f);
        g.fillEllipse (k.x + d - 1.8f, kKnobY + d - 1.8f, 3.6f, 3.6f);
        textIn (g, k.name, capsFont(), k.x, kKnobY + 56.0f, text(), juce::Justification::centred);
    }
    textAt (g, juce::String::fromUTF8 ("\xe2\x88\x92"), kModX - 22.0f, kKnobY + 36.0f, muted(), 11.0f);
    textAt (g, "+", kModX + 22.0f, kKnobY + 36.0f, muted(), 11.0f);
    textIn (g, "MOD SOURCE", rowFont(), 228.0f, 338.0f, goldText(), juce::Justification::centredLeft);
    textIn (g, "DRIFT", rowFont(), 228.0f, 384.0f, goldText(), juce::Justification::centredLeft);

    // Ogdoad Ex: the dark discs, the names and CC numbers, the table headings, the chain
    for (const auto& l : exLights())
    {
        lightDisc (g, l.cx, l.cy, l.trig >= 0 ? kTrigLightR : kExLightR);
        if (l.smooth >= 0)
        {
            const juce::String cc = "CC " + juce::String (ogdoad::kExMsbCc[l.smooth]);
            if (l.ccBesideLight)
                textAt (g, cc, l.cx + 12.0f, l.cy + 4.0f, muted(), 10.0f, juce::Justification::centredLeft, false, 0.5f);
            else
            {
                textAt (g, l.name, l.cx + 12.0f, l.cy - 1.5f, text(), 11.0f, juce::Justification::centredLeft, false, 1.0f);
                textAt (g, cc, l.cx + 12.0f, l.cy + 11.0f, muted(), 10.0f, juce::Justification::centredLeft, false, 0.5f);
            }
        }
        else
            textAt (g, "TRIG " + juce::String (2 * (l.trig + 1)), l.cx, 286.0f, text(), 10.5f, juce::Justification::centred, false, 1.2f);
    }
    textAt (g, "2+3", 527.0f, 176.0f, goldText(), 10.0f, juce::Justification::centred, false, 1.0f);
    textAt (g, "6+7", 584.0f, 176.0f, goldText(), 10.0f, juce::Justification::centred, false, 1.0f);
    textAt (g, "MAX", 467.0f, 200.0f, goldText(), 10.0f, juce::Justification::centredLeft, false, 1.0f);
    textAt (g, "MIN", 467.0f, 232.0f, goldText(), 10.0f, juce::Justification::centredLeft, false, 1.0f);
    g.setColour (gold());
    for (int k = 0; k < 3; ++k)
    {
        const float xa = kTrigX[k] + 10.0f, xb = kTrigX[k + 1] - 11.0f;
        g.fillRect (xa, kTrigY - 0.45f, xb - xa, 0.9f);
        juce::Path head;
        head.addTriangle (xb, kTrigY, xb - 5.0f, kTrigY - 3.0f, xb - 5.0f, kTrigY + 3.0f);
        g.fillPath (head);
    }
    textIn (g, "TRIG OUT", rowFont(), 457.5f, 382.0f, goldText(), juce::Justification::centredLeft);
    textAt (g, kFootnote1, 457.5f, 432.0f, muted(), 11.0f, juce::Justification::centredLeft, false, 0.2f);
    textAt (g, kFootnote2, 457.5f, 447.0f, muted(), 11.0f, juce::Justification::centredLeft, false, 0.2f);

    // MIDI out
    textIn (g, "CHANNEL", rowFont(), 28.0f, 492.0f, goldText(), juce::Justification::centredLeft);
    textAt (g, juce::String::fromUTF8 (kOutNote), 168.0f, 492.0f, muted(), 11.0f, juce::Justification::centredLeft, false, 1.2f);
    textAt (g, "V" + juce::String (JucePlugin_VersionString), 752.0f, 492.0f, muted(), 11.0f, juce::Justification::centredRight, false, 1.2f);

    // Flow lines: Rate (and Mod, dotted, joining it) up into the eight LFOs; the Mod source into Mod; the eight LFOs into
    // Ogdoad Ex and down into MIDI out; Ogdoad Ex down into MIDI out; the chain's order; the chain into Trig out.
    stroke (g, run ({ { kRateX, kKnobY - kRing }, { kRateX, 288.5f } }));
    stroke (g, run ({ { kModX, kKnobY - kRing }, { kModX, 294.5f }, { kRateX + 4.0f, 294.5f } }), 0.9f, true);
    stroke (g, run ({ { kModX + kRing, kKnobY }, { 228.5f, kKnobY } }));
    stroke (g, run ({ { 425.5f, 168.0f }, { 443.5f, 168.0f } }));
    stroke (g, run ({ { 434.5f, 168.0f }, { 434.5f, 464.5f } }));
    stroke (g, run ({ { 700.0f, 452.5f }, { 700.0f, 464.5f } }));
    stroke (g, run ({ { 644.0f, 360.5f }, { 644.0f, 389.0f } }));
    node (g, kRateX, 300.5f);   node (g, kRateX, 288.5f);   node (g, kModX, 300.5f);   node (g, 228.5f, kKnobY);
    node (g, 423.5f, 168.0f);   node (g, 445.5f, 168.0f);   node (g, 434.5f, 464.5f);
    node (g, 700.0f, 452.5f);   node (g, 700.0f, 464.5f);   node (g, 644.0f, 360.5f);   node (g, 644.0f, 389.0f);
    g.setColour (gold());
    g.fillEllipse (kRateX - 2.0f, 294.5f - 2.0f, 4.0f, 4.0f);
    g.fillEllipse (434.5f - 2.0f, 168.0f - 2.0f, 4.0f, 4.0f);
}

// ------------------------------------------------------------------------------------------------ live drawing

void OgdoadPanel::paintLanes (juce::Graphics& g)
{
    const double window = 2.0;                     // seconds shown in each trace
    for (int i = 0; i < ogdoad::kNumLanes; ++i)
    {
        const float mid = laneMid (i);
        const auto& lane = proc.lanes[(size_t) i];
        const double v = lane.value.load(), hz = lane.hz.load(), ph = lane.phase.load();

        lightGlow (g, kLaneLightX, mid, kLaneLightR, v);

        if (! waves)
        {
            // Lights view: a bar that grows from the middle mark (right = up, left = down), shining like the light.
            const float half = (float) (112.0 * std::fabs (v));
            if (half >= 1.0f)
            {
                const float x0 = v >= 0.0 ? kStripCentre : kStripCentre - half;
                g.setColour ((v >= 0.0 ? amber() : lamp()).withAlpha (0.28f + 0.62f * (float) std::pow (std::fabs (v), 0.6)));
                g.fillRoundedRectangle (x0, mid - 5.0f, half, 10.0f, juce::jmin (5.0f, half * 0.5f));
            }
        }
        else
        {
            // Waves view: the last two seconds, now at the right edge.
            const float amp = 6.0f;
            if (hz * window > 60.0)
            {
                g.setColour (amber().withAlpha (0.45f));
                g.fillRect (kStripX + 4.0f, mid - 7.0f, kStripW - 8.0f, 14.0f);
            }
            else
            {
                juce::Path p;
                const int points = juce::jmax (2, (int) kStripW);
                for (int k = 0; k <= points; ++k)
                {
                    const double secondsAgo = window * (1.0 - (double) k / points);
                    const double val = hz > 0.0 ? tri (ph - hz * secondsAgo) : v;
                    const float px = kStripX + kStripW * (float) k / (float) points;
                    const float py = mid - amp * (float) val;
                    if (k == 0) p.startNewSubPath (px, py); else p.lineTo (px, py);
                }
                g.setColour (amber());
                g.strokePath (p, juce::PathStrokeType (1.0f));
            }
        }

        textAt (g, OgdoadParams::speedText (hz), kSpeedX, mid + 4.0f, text(), 11.0f, juce::Justification::centredLeft, false, 0.3f);
    }
}

void OgdoadPanel::paintEx (juce::Graphics& g)
{
    const bool on = exOnSwitch != nullptr && exOnSwitch->selectedIndex() == 1;
    const int mode = trigModeSwitch != nullptr ? trigModeSwitch->selectedIndex() : 0;
    for (const auto& l : exLights())
    {
        if (l.smooth >= 0)
        {
            if (on) lightGlow (g, l.cx, l.cy, kExLightR, (double) proc.exValues[(size_t) l.smooth].load());
        }
        else
        {
            const int k = l.trig;
            const bool inUse = useSwitch[(size_t) k] != nullptr && useSwitch[(size_t) k]->selectedIndex() == 1;
            if (on && inUse)
            {
                const double flash = proc.trigOn[(size_t) k].load() ? 1.0 : (double) flashFrames[(size_t) k] / (double) kFlashFrames;
                lightGlow (g, l.cx, l.cy, kTrigLightR, flash);
            }
            textAt (g, trigSubText (mode, k), l.cx, kTrigSubY, on && inUse ? muted() : faint(), 10.0f, juce::Justification::centred, false, 0.5f);
        }
    }
}

void OgdoadPanel::paintOverChildren (juce::Graphics& g)
{
    paintLanes (g);
    paintEx (g);
    textAt (g, rateText, kRateX, kKnobY + 71.0f, muted(), 11.0f, juce::Justification::centred, false, 0.4f);
    textAt (g, modText, kModX, kKnobY + 71.0f, muted(), 11.0f, juce::Justification::centred, false, 0.4f);
}

// ------------------------------------------------------------------------------------------------ fit list

std::vector<OgdoadPanel::FitItem> OgdoadPanel::fitItems()
{
    std::vector<FitItem> v;
    auto add = [&] (const juce::String& what, float width, float room) { v.push_back ({ what, width, room }); };

    add ("title OGDOAD", titleWidth(), titleRight - titleLeft);
    add ("PARTICLEDOTS", textWidth ("PARTICLEDOTS", 11.0f, false, 2.5f), 194.0f - 22.0f - 8.0f);
    add ("tagline", textWidth (juce::String::fromUTF8 (kTagline), 11.0f, false, 2.0f), 758.0f - 584.0f - 10.0f);
    for (const auto& f : kFrames)    add (juce::String ("frame title ") + f.title, widthOf (f.title, capsFont()) + 12.0f, f.w - 36.0f);
    for (const auto& f : kSubFrames) add (juce::String ("frame title ") + f.title, widthOf (juce::String::fromUTF8 (f.title), subFont()) + 12.0f, f.w - 28.0f);

    // lanes: the speed read-outs (the longest and the odd ones) and the CC numbers
    for (double hz : { 0.0, 0.00066, 0.0017, 0.016, 0.1, 0.5, 0.72, 4.9, 10.0, 99.0, 160.0 })
        add ("lane speed '" + OgdoadParams::speedText (hz) + "'", textWidth (OgdoadParams::speedText (hz), 11.0f, false, 0.3f), kCcX - kSpeedX - 4.0f);
    add ("lane CC", textWidth ("CC 27", 11.0f, false, 1.0f), 411.0f - kCcX);
    add ("lane legend", textWidth (juce::String::fromUTF8 (kLegend), 10.0f, false, 0.8f), 267.0f - 28.0f - 8.0f);
    add ("lane view switch: LIGHTS", OgdDraw::pillSegmentNeeds ("LIGHTS"), 144.0f / 2.0f);
    add ("lane view switch: WAVES", OgdDraw::pillSegmentNeeds ("WAVES"), 144.0f / 2.0f);

    // speed section
    for (const char* t : { "LFO 1 160 Hz", "LFO 1 4.9 Hz", "LFO 1 0.72 Hz", "LFO 1 25.0 min", "LFO 1 19 s" })
        add (juce::String ("Rate value '") + t + "'", textWidth (t, 11.0f, false, 0.4f), 92.0f);
    for (const char* t : { "-100%", "+100%", "+37%", "0%" })
        add (juce::String ("Mod value '") + t + "'", textWidth (t, 11.0f, false, 0.4f), 92.0f);
    for (auto& n : OgdoadParams::modSourceNames)
        add ("Mod source '" + n + "'", textWidth (n.toUpperCase(), 11.0f, false, 1.0f) + 14.0f + 12.0f, 182.0f);
    for (auto& n : OgdoadParams::driftNames)
        add ("Drift '" + n + "'", OgdDraw::pillSegmentNeeds (n.toUpperCase()), 166.0f / 3.0f);
    add ("DRIFT row title", textWidth ("DRIFT", 11.0f, false, 1.5f), 166.0f);
    add ("MOD SOURCE row title", textWidth ("MOD SOURCE", 11.0f, false, 1.5f), 182.0f);
    add ("Hold button, to Pedal", OgdSegments::naturalWidth ("HOLD", Kind::Round), 330.0f - 228.0f - 4.0f);
    add ("Pedal lamp, to the frame edge", OgdSegments::naturalWidth ("PEDAL", Kind::Option), 410.0f - 330.0f);

    // Ogdoad Ex
    add ("ON lamp", OgdSegments::naturalWidth ("ON", Kind::Option), 765.5f - 721.0f - 4.0f);
    for (const auto& l : exLights())
    {
        if (l.smooth < 0) continue;
        const float cellRoom = l.ccBesideLight ? 38.0f : (l.smooth < 4 ? 51.0f : 37.0f);
        const juce::String cc = "CC " + juce::String (ogdoad::kExMsbCc[l.smooth]);
        add ("Ex CC '" + cc + "'", textWidth (cc, 10.0f, false, 0.5f), cellRoom);
        if (l.name != nullptr) add (juce::String ("Ex name '") + l.name + "'", textWidth (l.name, 11.0f, false, 1.0f), cellRoom);
    }
    for (int k = 0; k < ogdoad::kNumTrigs; ++k)
    {
        add ("TRIG name " + juce::String (2 * (k + 1)), textWidth ("TRIG " + juce::String (2 * (k + 1)), 10.5f, false, 1.2f), 66.0f);
        for (int mode = 0; mode < 3; ++mode)
            add ("trig text '" + trigSubText (mode, k) + "'", textWidth (trigSubText (mode, k), 10.0f, false, 0.5f), 66.0f);
    }
    add ("IN USE lamp", OgdSegments::naturalWidth ("IN USE", Kind::Option), 66.0f);
    for (auto& n : OgdoadParams::trigModeNames)
        add ("Trig out '" + n + "'", OgdDraw::pillSegmentNeeds (n.toUpperCase()), 296.0f / 3.0f);
    add ("TRIG OUT row title", textWidth ("TRIG OUT", 11.0f, false, 1.5f), 296.0f);
    add ("footnote line 1", textWidth (kFootnote1, 11.0f, false, 0.2f), 296.0f);
    add ("footnote line 2", textWidth (kFootnote2, 11.0f, false, 0.2f), 296.0f);
    add ("MAX / MIN heading '2+3'", textWidth ("2+3", 10.0f, false, 1.0f), 57.0f);

    // MIDI out
    add ("CHANNEL row title, to its menu", textWidth ("CHANNEL", 11.0f, false, 1.5f) + 28.0f, 100.0f - 4.0f);
    add ("channel menu '16'", textWidth ("16", 11.0f, false, 1.0f) + 14.0f + 12.0f, 52.0f);
    add ("MIDI out note, to the version", textWidth (juce::String::fromUTF8 (kOutNote), 11.0f, false, 1.2f) + 168.0f,
         752.0f - textWidth ("V" + juce::String (JucePlugin_VersionString), 11.0f, false, 1.2f) - 12.0f);
    return v;
}

// ================================================================================================ editor

OgdoadEditor::OgdoadEditor (OgdoadProcessor& p)
    : AudioProcessorEditor (&p), panel (p), proc (p)
{
    addAndMakeVisible (panel);

    constrainer.setFixedAspectRatio ((double) kWidth / (double) kHeight);
    constrainer.setSizeLimits (kMinWidth, heightForWidth (kMinWidth), kMaxWidth, heightForWidth (kMaxWidth));
    setConstrainer (&constrainer);
    setResizable (true, true);                       // with the drag corner

    const int saved = (int) proc.getValueTreeState().state.getProperty (widthProperty, kWidth);
    const int width = juce::jlimit (kMinWidth, kMaxWidth, saved);
    setSize (width, heightForWidth (width));
}

OgdoadEditor::~OgdoadEditor() = default;

void OgdoadEditor::paint (juce::Graphics& g)
{
    g.fillAll (OgdoadStyle::window());
}

void OgdoadEditor::resized()
{
    const double scale = juce::jmin ((double) getWidth() / kWidth, (double) getHeight() / kHeight);
    panel.setTransform (juce::AffineTransform::scale ((float) scale));
    panel.setBounds (0, 0, kWidth, kHeight);

    // Keep the chosen size with the project.
    auto& state = proc.getValueTreeState().state;
    if ((int) state.getProperty (widthProperty, -1) != getWidth())
        state.setProperty (widthProperty, getWidth(), nullptr);
}
