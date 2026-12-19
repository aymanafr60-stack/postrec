#include "PluginEditor.h"
#include "BinaryData.h"

using namespace juce;

namespace ui
{
// ============================================================ fonts
Fonts::Fonts()
{
    label = Typeface::createSystemTypefaceFor (BinaryData::Manrope800_ttf, (size_t) BinaryData::Manrope800_ttfSize);
    mono  = Typeface::createSystemTypefaceFor (BinaryData::PlexMono700_ttf, (size_t) BinaryData::PlexMono700_ttfSize);
}

Font Fonts::make (Typeface::Ptr t, float h, float kern) const
{
    auto o = t != nullptr ? FontOptions (t) : FontOptions();
    Font f (o.withPointHeight (h));
    const float ratio = f.getHeight() / jmax (1.0f, h);
    return f.withExtraKerningFactor (kern / jmax (0.5f, ratio));
}

// ============================================================ drawing helpers
static void drawScrew (Graphics& g, float cx, float cy)
{
    const float r = 7.0f;
    g.setColour (Colours::black.withAlpha (0.25f));
    g.fillEllipse (cx - r - 2, cy - r - 2, (r + 2) * 2, (r + 2) * 2);
    ColourGradient body (Colour (0xfff4f4f4), cx - r * 0.3f, cy - r * 0.4f, Colour (0xff4a4a4a), cx + r, cy + r, true);
    body.addColour (0.55, Colour (0xff8a8a8a));
    g.setGradientFill (body);
    g.fillEllipse (cx - r, cy - r, r * 2, r * 2);
    Path slot;
    slot.addRoundedRectangle (-5.0f, -1.0f, 10.0f, 2.0f, 1.0f);
    g.setColour (Colour (0xff3a3a3a));
    g.fillPath (slot, AffineTransform::rotation (degreesToRadians (-35.0f)).translated (cx, cy));
}

static void drawLed (Graphics& g, float cx, float cy, bool on)
{
    if (on)
    {
        g.setColour (accent.withAlpha (0.28f));
        g.fillEllipse (cx - 10, cy - 10, 20, 20);
    }
    g.setColour (on ? accent : Colour (0xff5b4a2e));
    g.fillEllipse (cx - 5, cy - 5, 10, 10);
    g.setColour (Colours::black.withAlpha (0.45f));
    g.drawEllipse (cx - 5, cy - 5, 10, 10, 1.0f);
    if (on)
    {
        g.setColour (Colours::white.withAlpha (0.55f));
        g.fillEllipse (cx - 2.5f, cy - 3.0f, 3, 3);
    }
}

static Image makeTolex()
{
    Image img (Image::ARGB, 160, 160, true);
    Graphics g (img);
    g.fillAll (Colour (0xff151413));
    Random r (7);
    for (int i = 0; i < 2600; ++i)
    {
        const float x = r.nextFloat() * 160.0f, y = r.nextFloat() * 160.0f, s = 1.0f + r.nextFloat() * 1.2f;
        const bool light = r.nextFloat() < 0.55f;
        g.setColour (light ? Colours::white.withAlpha (0.035f + 0.05f * r.nextFloat())
                           : Colours::black.withAlpha (0.35f + 0.3f * r.nextFloat()));
        g.fillEllipse (x, y, s, s);
    }
    return img;
}

static void innerShadow (Graphics& g, Rectangle<float> r, float depth, float alpha)
{
    auto edge = [&] (Rectangle<float> area, Point<float> from, Point<float> to)
    {
        g.setGradientFill (ColourGradient (Colours::black.withAlpha (alpha), from, Colours::transparentBlack, to, false));
        g.fillRect (area);
    };
    edge (r.withHeight (depth), r.getTopLeft(), r.getTopLeft().translated (0, depth));
    edge (r.withTrimmedTop (r.getHeight() - depth), r.getBottomLeft(), r.getBottomLeft().translated (0, -depth));
    edge (r.withWidth (depth), r.getTopLeft(), r.getTopLeft().translated (depth, 0));
    edge (r.withTrimmedLeft (r.getWidth() - depth), r.getTopRight(), r.getTopRight().translated (-depth, 0));
}

static void drawCorner (Graphics& g, float x, float y)
{
    const Rectangle<float> r (x, y, 34, 34);
    g.setColour (Colours::black.withAlpha (0.55f));
    g.fillRoundedRectangle (r.translated (0, 3), 8.0f);
    ColourGradient grad (Colour (0xfff2f3f5), x + 10, y + 8, Colour (0xff5c5f63), x + 34, y + 34, true);
    grad.addColour (0.55, Colour (0xff9a9da2));
    g.setGradientFill (grad);
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (Colours::white.withAlpha (0.7f));
    g.drawLine (x + 6, y + 1.5f, x + 28, y + 1.5f, 1.0f);
}

static void drawPlate (Graphics& g, Rectangle<float> r, int seed)
{
    // shadow cast into the rack
    for (int i = 0; i < 4; ++i)
    {
        g.setColour (Colours::black.withAlpha (0.22f));
        g.fillRoundedRectangle (r.translated (0, 2.0f + i * 1.8f).expanded (i * 0.8f, 0), 3.0f);
    }
    // brushed aluminium
    ColourGradient grad (Colour (0xffeceef1), 0, r.getY(), Colour (0xffa7aaaf), 0, r.getBottom(), false);
    grad.addColour (0.45, Colour (0xffc3c6cb));
    g.setGradientFill (grad);
    g.fillRoundedRectangle (r, 3.0f);

    Random rnd (seed);
    for (float y = r.getY() + 2; y < r.getBottom() - 2; y += 1.5f)
    {
        const bool light = rnd.nextBool();
        g.setColour (light ? Colours::white.withAlpha (0.05f + 0.09f * rnd.nextFloat())
                           : Colours::black.withAlpha (0.015f + 0.035f * rnd.nextFloat()));
        g.fillRect (r.getX() + 44, y, r.getWidth() - 88, 0.75f);
    }
    g.setColour (Colours::white.withAlpha (0.95f));
    g.fillRect (r.getX() + 2, r.getY(), r.getWidth() - 4, 1.5f);
    g.setColour (Colours::black.withAlpha (0.3f));
    g.fillRect (r.getX() + 2, r.getBottom() - 2.5f, r.getWidth() - 4, 2.5f);

    // rack ears with screws
    for (int side = 0; side < 2; ++side)
    {
        const auto ear = side == 0 ? r.withWidth (44) : r.withTrimmedLeft (r.getWidth() - 44);
        ColourGradient eg (Colour (0xff9ea1a6), ear.getX(), 0, Colour (0xff8d9095), ear.getRight(), 0, false);
        eg.addColour (0.4, Colour (0xffc9ccd0));
        g.setGradientFill (eg);
        g.fillRect (ear.reduced (0, 1.5f));
        g.setColour (Colours::black.withAlpha (0.3f));
        g.fillRect (side == 0 ? ear.getRight() - 1.5f : ear.getX(), ear.getY() + 1, 1.5f, ear.getHeight() - 2);
        g.setColour (Colours::white.withAlpha (0.5f));
        g.fillRect (side == 0 ? ear.getRight() : ear.getX() - 1.0f, ear.getY() + 1, 1.0f, ear.getHeight() - 2);
        drawScrew (g, ear.getCentreX(), ear.getY() + 21);
        drawScrew (g, ear.getCentreX(), ear.getBottom() - 21);
    }
}

static void engraved (Graphics& g, const String& text, Rectangle<float> r, Justification j, Colour c)
{
    g.setColour (Colours::white.withAlpha (0.6f));
    g.drawText (text, r.translated (0, 1), j, false);
    g.setColour (c);
    g.drawText (text, r, j, false);
}

// ============================================================ knob
void RackLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                        float startAngle, float endAngle, Slider&)
{
    const float cx = x + w * 0.5f, cy = y + h * 0.5f - 2.0f;
    const float r = jmin (w, h) * 0.5f - 15.0f;

    for (int i = 0; i < 4; ++i)
    {
        const float rr = r + 6 + i * 2.0f;
        g.setColour (Colours::black.withAlpha (0.12f));
        g.fillEllipse (cx - rr, cy + 5 + i * 1.5f - rr, rr * 2, rr * 2);
    }
    g.setColour (Colour (0xff2a2b2e));
    g.fillEllipse (cx - r - 6, cy - r - 6, (r + 6) * 2, (r + 6) * 2);
    g.setColour (Colours::white.withAlpha (0.45f));
    g.drawEllipse (cx - r - 6.5f, cy - r - 6.5f, (r + 6.5f) * 2, (r + 6.5f) * 2, 1.0f);

    ColourGradient body (Colour (0xff6a6b70), cx - r * 0.24f, cy - r * 0.4f, Colour (0xff0e0e10), cx + r, cy + r, true);
    body.addColour (0.32, Colour (0xff2a2b2f));
    g.setGradientFill (body);
    g.fillEllipse (cx - r, cy - r, r * 2, r * 2);
    g.setColour (Colour (0xff050505));
    g.drawEllipse (cx - r, cy - r, r * 2, r * 2, 3.0f);

    const float angle = startAngle + pos * (endAngle - startAngle);
    Path p;
    p.addRoundedRectangle (-2.0f, -r + 5.0f, 4.0f, 20.0f, 2.0f);
    g.setColour (Colour (0xfff6efdc));
    g.fillPath (p, AffineTransform::rotation (angle).translated (cx, cy));
}

// ============================================================ buttons
PlateButton::PlateButton (const Fonts& f, const String& text, Style s) : Button (text), fonts (f), style (s)
{
    if (style != Style::normal) setClickingTogglesState (true);
}

void PlateButton::paintButton (Graphics& g, bool highlighted, bool down)
{
    const bool on = style == Style::normal ? lit : getToggleState();
    const bool bypassed = style == Style::bypass && ! getToggleState();
    const bool pressedIn = down || bypassed;
    const bool glow = (style == Style::normal && lit) || (style == Style::litWhenOn && on);

    auto b = getLocalBounds().toFloat();
    auto body = b.withTrimmedBottom (4.0f).translated (0, pressedIn ? 2.5f : 0.0f);

    g.setColour (Colour (0xff0a0a0b));
    g.fillRoundedRectangle (b.withTrimmedTop (4.0f), 6.0f);

    if (glow)
    {
        ColourGradient grad (accent.brighter (0.25f), 0, body.getY(), accent.darker (0.15f), 0, body.getBottom(), false);
        g.setGradientFill (grad);
    }
    else
    {
        ColourGradient grad (Colour (0xff4a4b51), 0, body.getY(), Colour (0xff1f2024), 0, body.getBottom(), false);
        g.setGradientFill (grad);
    }
    g.fillRoundedRectangle (body, 6.0f);
    g.setColour (Colour (0xff050505));
    g.drawRoundedRectangle (body.reduced (0.5f), 6.0f, 1.0f);
    g.setColour (Colours::white.withAlpha (glow ? 0.45f : 0.22f));
    g.drawLine (body.getX() + 5, body.getY() + 1.5f, body.getRight() - 5, body.getY() + 1.5f, 1.0f);
    if (highlighted && ! glow)
    {
        g.setColour (Colours::white.withAlpha (0.05f));
        g.fillRoundedRectangle (body, 6.0f);
    }

    const Colour textCol = glow ? accentText : (bypassed ? bypassRed : Colour (0xffe4ded0));
    g.setColour (textCol);
    if (arrow != 0)
    {
        Path tri;
        const float cx = body.getCentreX(), cy = body.getCentreY();
        if (arrow < 0) tri.addTriangle (cx + 4, cy - 6, cx + 4, cy + 6, cx - 5, cy);
        else           tri.addTriangle (cx - 4, cy - 6, cx - 4, cy + 6, cx + 5, cy);
        g.fillPath (tri);
        return;
    }
    if (sub.isEmpty())
    {
        g.setFont (fonts.small (textH, 0.1f));
        g.drawText (getButtonText(), body, Justification::centred, false);
    }
    else
    {
        g.setFont (fonts.small (16.0f, 0.0f));
        g.drawText (getButtonText(), body.withTrimmedBottom (14), Justification::centredBottom, false);
        g.setFont (fonts.small (8.0f, 0.08f));
        g.drawText (sub, body.withTrimmedTop (body.getHeight() - 19).withTrimmedBottom (5), Justification::centred, false);
    }
}

// ============================================================ meters
void GrMeter::setReduction (float db)
{
    const int n = jlimit (0, 10, roundToInt (db / 1.0f)); // 1 dB per segment
    if (n != lit) { lit = n; repaint(); }
}

void GrMeter::paint (Graphics& g)
{
    g.fillAll (Colour (0xffb9bcc1)); // plate colour behind the rounded window
    auto r = getLocalBounds().toFloat();
    g.setColour (Colour (0xff0b0b0c));
    g.fillRoundedRectangle (r, 3.0f);
    innerShadow (g, r, 4.0f, 0.8f);
    const float segW = 9.0f, gap = 3.0f;
    const float total = 10 * segW + 9 * gap;
    float x = r.getCentreX() - total * 0.5f;
    for (int i = 0; i < 10; ++i, x += segW + gap)
    {
        g.setColour (i < lit ? accent : Colour (0xff2b2b2e));
        g.fillRoundedRectangle (x, r.getCentreY() - 9, segW, 18, 1.0f);
    }
}

void VuMeter::setLevel (float rms)
{
    // 0 VU = -18 dBFS RMS; scale from -20 VU to +3 VU
    const float vu = jlimit (-20.0f, 3.0f, Decibels::gainToDecibels (rms, -100.0f) + 18.0f);
    const float a = jmap (vu, -20.0f, 3.0f, -0.9f, 0.9f);
    if (std::abs (a - angle) > 0.003f) { angle = a; repaint(); }
}

void VuMeter::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.fillAll (Colour (0xff1a1a1c));
    auto face = r.reduced (3.0f);
    ColourGradient grad (Colour (0xfffff4d6), face.getCentreX(), face.getBottom(), Colour (0xffe3d6b0), face.getCentreX(), face.getY() - 30, true);
    g.setGradientFill (grad);
    g.fillRect (face);
    innerShadow (g, face, 6.0f, 0.35f);

    const float px = face.getCentreX(), py = face.getBottom() - 12.0f, rad = 56.0f;
    auto arcAt = [&] (float from, float to, float thick, Colour c)
    {
        Path p;
        p.addCentredArc (px, py, rad, rad, 0.0f, from, to, true);
        g.setColour (c);
        g.strokePath (p, PathStrokeType (thick));
    };
    arcAt (-0.9f, 0.9f, 1.6f, Colour (0xff2a2620));
    arcAt (jmap (0.0f, -20.0f, 3.0f, -0.9f, 0.9f), 0.9f, 4.0f, Colour (0xffb8321f));
    g.setColour (Colour (0xff2a2620));
    for (float v : { -20.0f, -10.0f, -7.0f, -5.0f, -3.0f, -1.0f, 0.0f, 1.0f, 2.0f, 3.0f })
    {
        const float a = jmap (v, -20.0f, 3.0f, -0.9f, 0.9f);
        const auto p1 = Point<float> (px, py).getPointOnCircumference (rad, a);
        const auto p2 = Point<float> (px, py).getPointOnCircumference (rad + 5.0f, a);
        g.drawLine ({ p1, p2 }, 1.2f);
    }
    g.setFont (fonts.small (10.0f, 0.1f));
    g.drawText ("VU", Rectangle<float> (face.getX() + 8, face.getBottom() - 20, 30, 14), Justification::centredLeft, false);

    const auto tip = Point<float> (px, py).getPointOnCircumference (rad + 2.0f, angle);
    g.setColour (Colour (0xff141210));
    g.drawLine ({ Point<float> (px, py), tip }, 1.8f);
    g.fillEllipse (px - 4, py - 4, 8, 8);
}

// ============================================================ preset display
void Lcd::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (Colour (0xff050505));
    g.fillRoundedRectangle (r, 4.0f);
    auto screen = r.reduced (2.0f);
    g.setColour (Colour (0xff140e02));
    g.fillRoundedRectangle (screen, 3.0f);
    innerShadow (g, screen, 7.0f, 0.9f);
    Path glass;
    glass.startNewSubPath (screen.getX(), screen.getY());
    glass.lineTo (screen.getRight(), screen.getY());
    glass.lineTo (screen.getRight(), screen.getY() + 4);
    glass.lineTo (screen.getX(), screen.getY() + screen.getHeight() * 0.62f);
    glass.closeSubPath();
    g.setColour (Colours::white.withAlpha (0.06f));
    g.fillPath (glass);

    const int idx = proc.getPresetIndex();
    const auto& p = kPresets[idx];
    int pos = 0, count = 0;
    for (int i = 0; i < kNumPresets; ++i)
        if (kPresets[i].category == p.category) { ++count; if (i <= idx) ++pos; }

    g.setColour (accent);
    g.setFont (fonts.lcd (20.0f));
    g.drawText (p.name, screen.withTrimmedLeft (14).withTrimmedRight (60), Justification::centredLeft, true);
    g.setColour (accent.withAlpha (0.8f));
    g.setFont (fonts.lcd (12.0f));
    g.drawText (String (pos) + "/" + String (count), screen.withTrimmedRight (14), Justification::centredRight, false);
}

void Lcd::mouseDown (const MouseEvent&)
{
    PopupMenu m;
    for (int cat = 0; cat < 2; ++cat)
    {
        m.addSectionHeader (cat == 0 ? "STYLE" : "SONG");
        for (int i = 0; i < kNumPresets; ++i)
            if (kPresets[i].category == cat)
                m.addItem (i + 1, kPresets[i].name, true, i == proc.getPresetIndex());
    }
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (this), [this] (int result)
    {
        if (result > 0)
        {
            proc.applyPreset (result - 1);
            if (onPresetChosen) onPresetChosen();
        }
    });
}

// ============================================================ the panel
namespace layout
{
constexpr float rackX = 32, rackY = 90, rackW = 836, rackH = 693;
constexpr int topY = 102, topH = 136;
constexpr int knobX = 417;   // knob centre
constexpr int ledX = 720, byX = 740;
}

RackView::RackView (PostrecProcessor& p)
    : proc (p),
      bTight (fonts, "BYPASS", PlateButton::Style::bypass), bChug (fonts, "BYPASS", PlateButton::Style::bypass),
      bMud (fonts, "BYPASS", PlateButton::Style::bypass), bFizz (fonts, "BYPASS", PlateButton::Style::bypass),
      bAuto (fonts, "AUTO", PlateButton::Style::litWhenOn),
      tabStyle (fonts, "STYLE"), tabSong (fonts, "SONG"), prev (fonts, {}), next (fonts, {}),
      tuneE (fonts, "E"), tuneA (fonts, "A"), tuneB (fonts, "B"), tuneC (fonts, "C"), tuneStd (fonts, "E"),
      lcd (fonts, p), vu (fonts)
{
    using namespace layout;
    setSize (canvasW, canvasH);
    tolex = makeTolex();

    lnf.setColour (BubbleComponent::backgroundColourId, Colour (0xff141416));
    lnf.setColour (BubbleComponent::outlineColourId, accent);
    lnf.setColour (TooltipWindow::textColourId, cream);

    units = {
        { "Tight",  "High-pass. Clears the sub for the bass.",   "40 Hz",  "140 Hz", 247, 92 },
        { "Chug",   "Tames low-end bloom on palm mutes only.",   "Off",    "Max",    348, 92 },
        { "Mud",    "Wide cut in the boxy low-mids.",            "Off",    "Max",    449, 92 },
        { "Fizz",   "Smooths harsh highs and top-end fizz.",     "Off",    "Max",    550, 92 },
        { "Output", "Level after cleanup.",                      "-12 dB", "+12 dB", 651, 120 },
    };

    juce::Slider* knobs[] = { &tight, &chug, &mud, &fizz, &output };
    const char* ids[] = { "tight", "chug", "mud", "fizz", "output" };
    for (int i = 0; i < 5; ++i)
    {
        auto& k = *knobs[i];
        k.setLookAndFeel (&lnf);
        k.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
        k.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
        k.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
        k.setMouseDragSensitivity (220);
        const int cy = units[(size_t) i].y + units[(size_t) i].h / 2;
        k.setBounds (knobX - 48, cy - 48, 96, 96);
        addAndMakeVisible (k);
        k.setPopupDisplayEnabled (true, true, this, 900);
        if (auto* param = proc.apvts.getParameter (ids[i]))
            k.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
    }
    aTight  = std::make_unique<SliderParameterAttachment> (*proc.apvts.getParameter ("tight"), tight);
    aChug   = std::make_unique<SliderParameterAttachment> (*proc.apvts.getParameter ("chug"), chug);
    aMud    = std::make_unique<SliderParameterAttachment> (*proc.apvts.getParameter ("mud"), mud);
    aFizz   = std::make_unique<SliderParameterAttachment> (*proc.apvts.getParameter ("fizz"), fizz);
    aOutput = std::make_unique<SliderParameterAttachment> (*proc.apvts.getParameter ("output"), output);

    PlateButton* bys[] = { &bTight, &bChug, &bMud, &bFizz };
    for (int i = 0; i < 4; ++i)
    {
        const int cy = units[(size_t) i].y + units[(size_t) i].h / 2;
        bys[i]->setBounds (byX, cy - 24, 44, 48);
        addAndMakeVisible (*bys[i]);
    }
    abTight = std::make_unique<ButtonParameterAttachment> (*proc.apvts.getParameter ("tightOn"), bTight);
    abChug  = std::make_unique<ButtonParameterAttachment> (*proc.apvts.getParameter ("chugOn"), bChug);
    abMud   = std::make_unique<ButtonParameterAttachment> (*proc.apvts.getParameter ("mudOn"), bMud);
    abFizz  = std::make_unique<ButtonParameterAttachment> (*proc.apvts.getParameter ("fizzOn"), bFizz);

    {
        const int cy = units[4].y + units[4].h / 2;
        bAuto.setBounds (byX, cy - 32, 44, 48);
        addAndMakeVisible (bAuto);
        abAuto = std::make_unique<ButtonParameterAttachment> (*proc.apvts.getParameter ("autoGain"), bAuto);
        vu.setBounds (540, cy - 42, 150, 84);
        addAndMakeVisible (vu);
    }
    {
        const int cy = units[1].y + units[1].h / 2;
        gr.setBounds (548, cy - 22, 130, 30);
        addAndMakeVisible (gr);
    }

    // top unit: tabs, preset display, tuning
    tabStyle.setBounds (100, 118, 64, 28);
    tabSong.setBounds (170, 118, 64, 28);
    for (auto* t : { &tabStyle, &tabSong })
    {
        t->setTextHeight (9.0f);
        addAndMakeVisible (*t);
    }
    auto chooseTab = [this] (int t)
    {
        proc.setTab (t);
        if (kPresets[proc.getPresetIndex()].category != t)
            for (int i = 0; i < kNumPresets; ++i)
                if (kPresets[i].category == t) { proc.applyPreset (i); break; }
        refreshSelectors();
    };
    tabStyle.onClick = [chooseTab] { chooseTab (0); };
    tabSong.onClick  = [chooseTab] { chooseTab (1); };

    prev.setArrow (-1);
    next.setArrow (1);
    prev.setBounds (100, 154, 44, 48);
    lcd.setBounds (152, 154, 360, 44);
    next.setBounds (520, 154, 44, 48);
    prev.onClick = [this] { stepPreset (-1); };
    next.onClick = [this] { stepPreset (1); };
    lcd.onPresetChosen = [this] { refreshSelectors(); };
    addAndMakeVisible (prev);
    addAndMakeVisible (lcd);
    addAndMakeVisible (next);

    PlateButton* tunes[] = { &tuneE, &tuneA, &tuneB, &tuneC, &tuneStd };
    const char* subs[] = { "8 DROP", "6 DROP", "6 DROP", "6 DROP", "6 STD" };
    for (int i = 0; i < 5; ++i)
    {
        tunes[i]->setSubText (subs[i]);
        tunes[i]->setBounds (580 + i * 45, 140, 40, 52);
        tunes[i]->onClick = [this, i]
        {
            if (auto* t = proc.apvts.getParameter ("tuning"))
            {
                t->beginChangeGesture();
                t->setValueNotifyingHost (t->convertTo0to1 ((float) i));
                t->endChangeGesture();
            }
            refreshSelectors();
        };
        addAndMakeVisible (*tunes[i]);
    }

    refreshSelectors();
    startTimerHz (30);
}

RackView::~RackView()
{
    stopTimer();
    for (auto* k : { &tight, &chug, &mud, &fizz, &output })
        k->setLookAndFeel (nullptr);
}

void RackView::stepPreset (int dir)
{
    const int tab = proc.getTab();
    std::vector<int> list;
    for (int i = 0; i < kNumPresets; ++i)
        if (kPresets[i].category == tab) list.push_back (i);
    if (list.empty()) return;
    int pos = -1;
    for (int k = 0; k < (int) list.size(); ++k)
        if (list[(size_t) k] == proc.getPresetIndex()) pos = k;
    pos = pos < 0 ? 0 : (pos + dir + (int) list.size()) % (int) list.size();
    proc.applyPreset (list[(size_t) pos]);
    refreshSelectors();
}

void RackView::refreshSelectors()
{
    const int preset = proc.getPresetIndex(), tab = proc.getTab();
    const int tuning = (int) proc.apvts.getRawParameterValue ("tuning")->load();
    if (preset != shownPreset || tab != shownTab)
    {
        shownPreset = preset;
        shownTab = tab;
        tabStyle.setLit (tab == 0);
        tabSong.setLit (tab == 1);
        lcd.repaint();
        repaint (96, 202, 500, 34); // hint text
    }
    if (tuning != shownTuning)
    {
        shownTuning = tuning;
        tuneE.setLit (tuning == 0);
        tuneA.setLit (tuning == 1);
        tuneB.setLit (tuning == 2);
        tuneC.setLit (tuning == 3);
        tuneStd.setLit (tuning == 4);
    }
}

void RackView::timerCallback()
{
    gr.setReduction (proc.chain.chugReductionDb.load());
    vu.setLevel (proc.chain.outputRms.load());
    refreshSelectors();

    const char* ids[] = { "tightOn", "chugOn", "mudOn", "fizzOn" };
    for (int i = 0; i < 4; ++i)
    {
        const bool on = proc.apvts.getRawParameterValue (ids[i])->load() > 0.5f;
        if (on != ledState[i])
        {
            ledState[i] = on;
            const int cy = units[(size_t) i].y + units[(size_t) i].h / 2;
            repaint (layout::ledX - 12, cy - 12, 24, 24);
        }
    }
}

void RackView::paint (Graphics& g)
{
    using namespace layout;
    const auto all = getLocalBounds().toFloat();

    // leather (tolex) case
    g.setTiledImageFill (tolex, 0, 0, 1.0f);
    g.fillRoundedRectangle (all, 16.0f);
    innerShadow (g, all, 16.0f, 0.65f);
    g.setColour (Colours::white.withAlpha (0.12f));
    g.drawLine (16, 1, all.getWidth() - 16, 1, 1.5f);
    drawCorner (g, 0, 0);
    drawCorner (g, all.getWidth() - 34, 0);
    drawCorner (g, 0, all.getHeight() - 34);
    drawCorner (g, all.getWidth() - 34, all.getHeight() - 34);

    // header
    g.setColour (cream);
    g.setFont (fonts.title());
    g.drawText ("POSTREC", Rectangle<float> (40, 24, 400, 36), Justification::centredLeft, false);
    g.setColour (Colour (0xffaea99e));
    g.setFont (fonts.small (10.0f, 0.16f));
    g.drawText (String::fromUTF8 ("8-STRING POST-AMP CLEANUP \xc2\xb7 V0.3"), Rectangle<float> (41, 60, 400, 16), Justification::centredLeft, false);
    drawLed (g, 792, 67, true);
    g.setColour (Colour (0xffd8d2c4));
    g.setFont (fonts.small (10.0f, 0.16f));
    g.drawText ("POWER", Rectangle<float> (804, 60, 60, 16), Justification::centredLeft, false);

    // the rack well
    const Rectangle<float> well (rackX, rackY, rackW, rackH);
    ColourGradient wg (Colour (0xff050506), 0, rackY, Colour (0xff111113), 0, rackY + rackH, false);
    g.setGradientFill (wg);
    g.fillRoundedRectangle (well, 6.0f);
    innerShadow (g, well, 18.0f, 0.9f);

    // top unit
    drawPlate (g, Rectangle<float> (rackX, (float) topY, rackW, (float) topH), 101);
    g.setFont (fonts.small (12.0f, 0.12f));
    engraved (g, "TUNING", Rectangle<float> (580, 118, 220, 16), Justification::centred, plateText);
    g.setColour (plateSub);
    g.setFont (fonts.body (12.0f));
    g.drawFittedText (kPresets[proc.getPresetIndex()].hint, Rectangle<int> (100, 206, 464, 30), Justification::topLeft, 2, 1.0f);

    // control units
    for (size_t i = 0; i < units.size(); ++i)
    {
        const auto& u = units[i];
        const Rectangle<float> plate (rackX, (float) u.y, rackW, (float) u.h);
        drawPlate (g, plate, 200 + (int) i);
        const float cy = (float) u.y + u.h * 0.5f;

        g.setFont (fonts.unitName());
        engraved (g, String (u.name).toUpperCase(), Rectangle<float> (100, cy - 30, 220, 26), Justification::centredLeft, plateText);
        g.setColour (plateSub);
        g.setFont (fonts.body (12.0f));
        g.drawFittedText (u.desc, Rectangle<int> (100, (int) cy, 210, 32), Justification::topLeft, 2, 1.0f);

        g.setFont (fonts.small (10.0f, 0.04f));
        g.setColour (plateSub);
        g.drawText (u.lo, Rectangle<float> ((float) knobX - 104, cy - 10, 52, 16), Justification::centredRight, false);
        g.drawText (u.hi, Rectangle<float> ((float) knobX + 52, cy - 10, 56, 16), Justification::centredLeft, false);

        if (i < 4)
            drawLed (g, (float) ledX, cy, ledState[i]);
        if (i == 1)
        {
            g.setFont (fonts.small (9.0f, 0.14f));
            g.setColour (plateSub);
            g.drawText ("GAIN REDUCTION", Rectangle<float> (538, cy + 12, 150, 14), Justification::centred, false);
        }
        if (i == 4)
        {
            g.setFont (fonts.body (11.0f));
            g.setColour (plateSub);
            g.drawText ("Auto-gain", Rectangle<float> ((float) byX - 18, cy + 18, 80, 14), Justification::centred, false);
        }
    }
}
} // namespace ui

// ============================================================ editor
PostrecEditor::PostrecEditor (PostrecProcessor& p) : AudioProcessorEditor (p), view (p)
{
    addAndMakeVisible (view);
    setResizable (true, true);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) ui::RackView::canvasW / (double) ui::RackView::canvasH);
    setResizeLimits (540, 492, 1350, 1230);
    setSize (765, 697);
}

void PostrecEditor::resized()
{
    const float scale = (float) getWidth() / (float) ui::RackView::canvasW;
    view.setBounds (0, 0, ui::RackView::canvasW, ui::RackView::canvasH);
    view.setTransform (AffineTransform::scale (scale));
}
