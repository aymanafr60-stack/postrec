#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

namespace ui
{
const juce::Colour accent     { 0xffffb03a };
const juce::Colour accentText { 0xff1a1200 };
const juce::Colour cream      { 0xffefe8d8 };
const juce::Colour plateText  { 0xff17171a };
const juce::Colour plateSub   { 0xff36363a };
const juce::Colour bypassRed  { 0xffff5a3c };

struct Fonts
{
    juce::Typeface::Ptr label, mono;
    Fonts();
    juce::Font make (juce::Typeface::Ptr t, float h, float kern = 0.0f) const;
    juce::Font title() const { return make (label, 28.0f, 0.2f); }
    juce::Font unitName() const { return make (label, 20.0f, 0.12f); }
    juce::Font small (float h = 10.0f, float kern = 0.12f) const { return make (label, h, kern); }
    juce::Font lcd (float h) const { return make (mono, h, 0.06f); }
    juce::Font body (float h) const { return juce::Font (juce::FontOptions().withHeight (h)); }
};

// black knob with a metal ring, cream pointer
struct RackLookAndFeel : juce::LookAndFeel_V4
{
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
};

// raised hardware push button
class PlateButton : public juce::Button
{
public:
    enum class Style { normal, litWhenOn, bypass };
    PlateButton (const Fonts& f, const juce::String& text, Style s = Style::normal);
    void setLit (bool l) { if (l != lit) { lit = l; repaint(); } }
    void setArrow (int dir) { arrow = dir; }
    void setSubText (const juce::String& s) { sub = s; }
    void setTextHeight (float h) { textH = h; }
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;

private:
    const Fonts& fonts;
    Style style;
    bool lit = false;
    int arrow = 0;
    juce::String sub;
    float textH = 9.0f;
};

class GrMeter : public juce::Component
{
public:
    GrMeter() { setOpaque (true); }
    void setReduction (float db);
    void paint (juce::Graphics&) override;
private:
    int lit = 0;
};

class VuMeter : public juce::Component
{
public:
    explicit VuMeter (const Fonts& f) : fonts (f) { setOpaque (true); }
    void setLevel (float rms);
    void paint (juce::Graphics&) override;
private:
    const Fonts& fonts;
    float angle = -0.9f;
};

class Lcd : public juce::Component
{
public:
    Lcd (const Fonts& f, PostrecProcessor& p) : fonts (f), proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    std::function<void()> onPresetChosen;
private:
    const Fonts& fonts;
    PostrecProcessor& proc;
};

// the whole front panel, drawn at 900 x 820 and scaled by the editor
class RackView : public juce::Component, private juce::Timer
{
public:
    static constexpr int canvasW = 900, canvasH = 820;

    explicit RackView (PostrecProcessor&);
    ~RackView() override;
    void paint (juce::Graphics&) override;
    void resized() override {}

private:
    void timerCallback() override;
    void stepPreset (int dir);
    void refreshSelectors();

    PostrecProcessor& proc;
    Fonts fonts;
    RackLookAndFeel lnf;
    juce::Image tolex;

    struct Unit { const char* name; const char* desc; const char* lo; const char* hi; int y, h; };
    std::vector<Unit> units;

    juce::Slider tight, chug, mud, fizz, output;
    std::unique_ptr<juce::SliderParameterAttachment> aTight, aChug, aMud, aFizz, aOutput;

    PlateButton bTight, bChug, bMud, bFizz, bAuto;
    std::unique_ptr<juce::ButtonParameterAttachment> abTight, abChug, abMud, abFizz, abAuto;

    PlateButton tabStyle, tabSong, prev, next;
    PlateButton tuneE, tuneA, tuneB, tuneC, tuneStd;
    Lcd lcd;
    GrMeter gr;
    VuMeter vu;

    bool ledState[4] { true, true, true, true };
    int shownPreset = -1, shownTab = -1, shownTuning = -1;
};
} // namespace ui

class PostrecEditor : public juce::AudioProcessorEditor
{
public:
    explicit PostrecEditor (PostrecProcessor&);
    void resized() override;
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colours::black); }

private:
    ui::RackView view;
};
