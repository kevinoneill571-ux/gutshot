#include "PluginEditor.h"
#include "Saturation.h"

using namespace juce;

namespace
{
    Font labelFont (float size, bool bold = true, float kern = 0.18f)
    {
        return Font (FontOptions (size, bold ? Font::bold : Font::plain)).withExtraKerningFactor (kern);
    }

    Font monoFont (float size)
    {
        return Font (FontOptions (Font::getDefaultMonospacedFontName(), size, Font::plain));
    }

    constexpr int W = 1072, H = 544;
    constexpr int knobColW = 164, knobRowX = 44, knobRowY = 388;
}

//==============================================================================
GutLookAndFeel::GutLookAndFeel()
{
    setColour (TooltipWindow::textColourId, Colour (0xff141416)); // value pop-up text
    setColour (Slider::rotarySliderFillColourId, Colour (0xffc9c7c1));
    setColour (Slider::thumbColourId, ui::text);
}

void GutLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                       float startAngle, float endAngle, Slider& s)
{
    const auto bounds = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (2.0f);
    const float r = jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const float cx = bounds.getCentreX(), cy = bounds.getCentreY();
    const float thick = jmax (3.5f, r * 0.085f);
    const float ar = r - thick * 0.5f;
    const float angle = startAngle + pos * (endAngle - startAngle);

    Path track;
    track.addCentredArc (cx, cy, ar, ar, 0.0f, startAngle, endAngle, true);
    g.setColour (ui::line);
    g.strokePath (track, PathStrokeType (thick, PathStrokeType::curved, PathStrokeType::rounded));

    if (pos > 0.001f)
    {
        Path value;
        value.addCentredArc (cx, cy, ar, ar, 0.0f, startAngle, angle, true);
        g.setColour (s.findColour (Slider::rotarySliderFillColourId));
        g.strokePath (value, PathStrokeType (thick, PathStrokeType::curved, PathStrokeType::rounded));
    }

    const float kr = ar * 0.74f;
    Path body;
    body.addEllipse (cx - kr, cy - kr, kr * 2.0f, kr * 2.0f);
    DropShadow (Colours::black.withAlpha (0.6f), roundToInt (kr * 0.25f), { 0, roundToInt (kr * 0.08f) + 1 }).drawForPath (g, body);
    g.setGradientFill (ColourGradient (Colour (0xff4a4d55), cx - kr * 0.3f, cy - kr * 0.4f,
                                       Colour (0xff23252a), cx + kr * 0.6f, cy + kr * 0.6f, true));
    g.fillPath (body);
    g.setColour (Colours::white.withAlpha (0.08f));
    g.drawEllipse (cx - kr, cy - kr, kr * 2.0f, kr * 2.0f, 1.0f);

    Path pointer;
    const float pw = jmax (2.5f, kr * 0.09f);
    pointer.addRoundedRectangle (-pw * 0.5f, -kr * 0.9f, pw, kr * 0.42f, pw * 0.5f);
    g.setColour (s.findColour (Slider::thumbColourId));
    g.fillPath (pointer, AffineTransform::rotation (angle).translated (cx, cy));
}

void GutLookAndFeel::drawBubble (Graphics& g, BubbleComponent&, const Point<float>&, const Rectangle<float>& body)
{
    Path p;
    p.addRoundedRectangle (body, 6.0f);
    DropShadow (Colours::black.withAlpha (0.55f), 10, { 0, 4 }).drawForPath (g, p);
    g.setColour (ui::text);
    g.fillPath (p);
}

Font GutLookAndFeel::getSliderPopupFont (Slider&) { return monoFont (14.0f); }
int GutLookAndFeel::getSliderPopupPlacement (Slider&) { return BubbleComponent::above; }

//==============================================================================
StyleSelector::StyleSelector (RangedAudioParameter& p)
    : attachment (p, [this] (float v) { selected = roundToInt (v); repaint(); })
{
    setMouseCursor (MouseCursor::PointingHandCursor);
    attachment.sendInitialUpdate();
}

int StyleSelector::indexAt (Point<int> pt) const
{
    const int rowH = 46, gap = 8;
    const int i = pt.y / (rowH + gap);
    return (i >= 0 && i < sat::numStyles && pt.y - i * (rowH + gap) < rowH) ? i : -1;
}

void StyleSelector::mouseDown (const MouseEvent& e)
{
    const int i = indexAt (e.getPosition());
    if (i >= 0)
        attachment.setValueAsCompleteGesture ((float) i);
}

void StyleSelector::paint (Graphics& g)
{
    for (int i = 0; i < sat::numStyles; ++i)
    {
        const auto r = Rectangle<float> (0.0f, (float) i * 54.0f, (float) getWidth(), 46.0f).reduced (0.5f);
        const bool on = i == selected;
        g.setColour (on ? accent : ui::raised);
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (on ? accent : ui::edge);
        g.drawRoundedRectangle (r, 8.0f, 1.0f);

        auto t = r.reduced (14.0f, 6.0f);
        g.setColour (on ? Colour (0xff16110a) : ui::text);
        g.setFont (labelFont (15.0f, true, 0.16f));
        g.drawText (sat::styles[i].name, t.removeFromTop (19.0f), Justification::bottomLeft);
        g.setColour (on ? Colour (0xff3a2a12) : ui::muted);
        g.setFont (labelFont (11.0f, false, 0.04f));
        g.drawText (sat::styles[i].desc, t, Justification::topLeft);
    }
}

//==============================================================================
void LatchButton::paintButton (Graphics& g, bool over, bool)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    const bool on = getToggleState();

    if (kind == fingerblast)
    {
        Path shape;
        shape.addRoundedRectangle (r, 10.0f);
        if (on)
        {
            Graphics::ScopedSaveState s (g);
            g.reduceClipRegion (shape);
            g.fillAll (ui::hot);
            g.setColour (Colour (0xffe8462a));
            for (float x = -r.getHeight(); x < r.getRight(); x += 28.0f)
            {
                Path stripe;
                stripe.startNewSubPath (x, r.getBottom());
                stripe.lineTo (x + 14.0f, r.getBottom());
                stripe.lineTo (x + 14.0f + r.getHeight(), r.getY());
                stripe.lineTo (x + r.getHeight(), r.getY());
                stripe.closeSubPath();
                g.fillPath (stripe);
            }
        }
        else
        {
            g.setColour (over ? ui::raised.brighter (0.08f) : ui::raised);
            g.fillPath (shape);
        }
        g.setColour (on ? ui::hot : Colour (0xff4a3a36));
        g.strokePath (shape, PathStrokeType (1.0f));

        const String label = "SLAM IT!";
        const auto font = labelFont (17.0f, true, 0.24f);
        const float tw = GlyphArrangement::getStringWidth (font, label);
        const float total = 12.0f + 12.0f + tw;
        const float x0 = r.getCentreX() - total * 0.5f;
        const auto led = Rectangle<float> (x0, r.getCentreY() - 6.0f, 12.0f, 12.0f);
        if (on)
        {
            g.setColour (Colour (0xfffff1e0).withAlpha (0.5f));
            g.fillEllipse (led.expanded (3.0f));
        }
        g.setColour (on ? Colour (0xfffff1e0) : Colour (0xff4a2a24));
        g.fillEllipse (led);
        g.setColour (on ? Colour (0xff1a0904) : ui::text);
        g.setFont (font);
        g.drawText (label, Rectangle<float> (x0 + 24.0f, r.getY(), tw + 4.0f, r.getHeight()), Justification::centredLeft);
    }
    else
    {
        g.setColour (over ? ui::raised.brighter (0.08f) : ui::raised);
        g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        g.setColour (ui::edge);
        g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.0f);

        const auto led = Rectangle<float> (r.getX() + 16.0f, r.getCentreY() - 5.0f, 10.0f, 10.0f);
        if (on)
        {
            g.setColour (ui::amber.withAlpha (0.4f));
            g.fillEllipse (led.expanded (3.0f));
        }
        g.setColour (on ? ui::amber : Colour (0xff3a3324));
        g.fillEllipse (led);
        g.setColour (ui::text);
        g.setFont (labelFont (13.0f, true, 0.14f));
        g.drawText (getName(), r.withTrimmedLeft (36.0f), Justification::centredLeft);
    }
}

//==============================================================================
GutshotEditor::GutshotEditor (GutshotProcessor& p)
    : AudioProcessorEditor (&p), proc (p), styles (*p.apvts.getParameter ("style"))
{
    setLookAndFeel (&lnf);

    auto setupKnob = [this] (Knob& k, const String& id, const String& label, bool popup)
    {
        k.label = label;
        auto& s = k.slider;
        s.setSliderStyle (Slider::RotaryVerticalDrag);
        s.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
        s.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
        s.setMouseDragSensitivity (220);
        s.setVelocityModeParameters (0.35, 1, 0.0, true, ModifierKeys::shiftModifier); // Shift = fine
        s.setMouseCursor (MouseCursor::UpDownResizeCursor);
        s.setTitle (label);
        if (popup)
            s.setPopupDisplayEnabled (true, false, this); // value box while dragging, gone on release
        addAndMakeVisible (s);
        k.att = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, s);

        auto* param = proc.apvts.getParameter (id);
        s.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
    };

    setupKnob (drive, "drive", "DRIVE", false);
    const char* ids[]    = { "lowcut", "highcut", "tone", "thump", "mix", "output" };
    const char* labels[] = { "LOW CUT", "HIGH CUT", "TONE", "THUMP", "MIX", "OUTPUT" };
    for (size_t i = 0; i < knobs.size(); ++i)
        setupKnob (knobs[i], ids[i], labels[i], true);
    knobs[3].slider.setColour (Slider::rotarySliderFillColourId, ui::green);

    addAndMakeVisible (styles);
    addAndMakeVisible (fbButton);
    addAndMakeVisible (autoButton);
    fbAtt   = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "fingerblast", fbButton);
    autoAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "autogain", autoButton);

    setSize (W, H);
    timerCallback();
    startTimerHz (30);
}

GutshotEditor::~GutshotEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void GutshotEditor::resized()
{
    autoButton.setBounds (W - 24 - 150, 18, 150, 44);
    styles.setBounds (24, 102, 232, 262);
    drive.slider.setBounds (274 + 250 - 84, 92, 168, 168);
    fbButton.setBounds (374, 304, 300, 52);
    for (size_t i = 0; i < knobs.size(); ++i)
        knobs[i].slider.setBounds (knobRowX + (int) i * knobColW + (knobColW - 64) / 2, knobRowY + 14, 64, 64);
}

void GutshotEditor::timerCallback()
{
    fbOn = proc.apvts.getRawParameterValue ("fingerblast")->load() > 0.5f;
    const auto accent = fbOn ? ui::hot : ui::amber;
    drive.slider.setColour (Slider::rotarySliderFillColourId, accent);
    drive.slider.setColour (Slider::thumbColourId, accent);
    styles.accent = accent;
    styles.repaint();

    const auto norm = [] (float peak) { return jlimit (0.0f, 1.0f, (Decibels::gainToDecibels (peak, -48.0f) + 48.0f) / 48.0f); };
    meterIn  = jmax (norm (proc.inPeak.exchange (0.0f)),  meterIn * 0.85f);
    meterOut = jmax (norm (proc.outPeak.exchange (0.0f)), meterOut * 0.85f);
    repaint();
}

void GutshotEditor::drawTransfer (Graphics& g, Rectangle<float> r)
{
    Graphics::ScopedSaveState s (g);
    g.reduceClipRegion (r.toNearestInt());

    const float cx = r.getCentreX(), cy = r.getCentreY(), scale = r.getHeight() * 0.31f;
    g.setColour (Colour (0xff24262b));
    g.drawLine (cx, r.getY(), cx, r.getBottom(), 1.0f);
    g.drawLine (r.getX(), cy, r.getRight(), cy, 1.0f);

    Path diag;
    diag.startNewSubPath (r.getX(), cy + scale);
    diag.lineTo (r.getRight(), cy - scale);
    Path dashed;
    const float dashes[] = { 4.0f, 4.0f };
    PathStrokeType (1.5f).createDashedStroke (dashed, diag, dashes, 2);
    g.setColour (Colour (0xff3a3d44));
    g.fillPath (dashed);

    const int style = (int) proc.apvts.getRawParameterValue ("style")->load();
    const float gain = sat::driveGain (proc.apvts.getRawParameterValue ("drive")->load(), fbOn);
    Path curve;
    constexpr int pts = 120;
    for (int i = 0; i <= pts; ++i)
    {
        const float x = (float) i / pts * 2.0f - 1.0f;
        const float y = sat::shape (style, fbOn, x * gain);
        const Point<float> p (r.getX() + (float) i / pts * r.getWidth(), cy - y * scale);
        if (i == 0) curve.startNewSubPath (p); else curve.lineTo (p);
    }
    g.setColour (fbOn ? ui::hot : ui::amber);
    g.strokePath (curve, PathStrokeType (2.5f, PathStrokeType::curved, PathStrokeType::rounded));
}

void GutshotEditor::paint (Graphics& g)
{
    const auto accent = fbOn ? ui::hot : ui::amber;
    g.fillAll (ui::chassis);
    g.setColour (fbOn ? ui::hot.withAlpha (0.55f) : ui::line);
    g.drawRect (getLocalBounds(), fbOn ? 2 : 1);

    // Header
    const auto titleFont = labelFont (30.0f, true, 0.14f);
    const float tw = GlyphArrangement::getStringWidth (titleFont, "GUTSHOT");
    g.setColour (ui::text);
    g.setFont (titleFont);
    g.drawText ("GUTSHOT", Rectangle<float> (24.0f, 20.0f, tw + 8.0f, 40.0f), Justification::centredLeft);
    g.setColour (ui::muted);
    g.setFont (labelFont (12.0f, false, 0.22f));
    g.drawText ("ANALOG SATURATOR", Rectangle<float> (24.0f + tw + 18.0f, 26.0f, 240.0f, 40.0f), Justification::centredLeft);

    // Circuit column
    g.setFont (labelFont (12.0f, false, 0.22f));
    g.drawText ("CIRCUIT", Rectangle<int> (24, 78, 232, 16), Justification::centredLeft);

    // Centre panel
    const auto centre = Rectangle<float> (274.0f, 78.0f, 500.0f, 292.0f);
    g.setColour (ui::panel);
    g.fillRoundedRectangle (centre, 12.0f);
    g.setColour (Colour (0xff2a2c31));
    g.drawRoundedRectangle (centre.reduced (0.5f), 12.0f, 1.0f);

    g.setColour (ui::text);
    g.setFont (labelFont (16.0f, true, 0.22f));
    g.drawText ("DRIVE", Rectangle<int> (274, 266, 244, 24), Justification::centredRight);
    g.setColour (accent);
    g.setFont (monoFont (15.0f));
    g.drawText (drive.slider.getTextFromValue (drive.slider.getValue()), Rectangle<int> (530, 266, 244, 24), Justification::centredLeft);

    // Transfer + meters
    g.setColour (ui::muted);
    g.setFont (labelFont (12.0f, false, 0.22f));
    g.drawText ("TRANSFER", Rectangle<int> (792, 78, 256, 16), Justification::centredLeft);
    const int style = (int) proc.apvts.getRawParameterValue ("style")->load();
    g.setColour (accent);
    g.setFont (labelFont (12.0f, true, 0.14f));
    g.drawText (String (sat::styles[jlimit (0, 4, style)].name) + (fbOn ? " + SLAM" : ""),
                Rectangle<int> (792, 78, 256, 16), Justification::centredRight);

    const auto scope = Rectangle<float> (792.0f, 104.0f, 256.0f, 168.0f);
    g.setColour (ui::well);
    g.fillRoundedRectangle (scope, 10.0f);
    drawTransfer (g, scope.reduced (1.0f));
    g.setColour (Colour (0xff2a2c31));
    g.drawRoundedRectangle (scope.reduced (0.5f), 10.0f, 1.0f);

    const auto meter = [&] (const char* name, int yy, float level, Colour c)
    {
        g.setColour (ui::muted);
        g.setFont (labelFont (11.0f, false, 0.16f));
        g.drawText (name, Rectangle<int> (792, yy - 5, 36, 20), Justification::centredLeft);
        const auto bar = Rectangle<float> (832.0f, (float) yy, 216.0f, 10.0f);
        g.setColour (ui::well);
        g.fillRoundedRectangle (bar, 5.0f);
        g.setColour (c);
        g.fillRoundedRectangle (bar.withWidth (jmax (0.0f, bar.getWidth() * level)), 5.0f);
    };
    meter ("IN", 292, meterIn, ui::green);
    meter ("OUT", 314, meterOut, accent);

    // Knob row
    const auto row = Rectangle<float> (24.0f, (float) knobRowY, 1024.0f, 136.0f);
    g.setColour (ui::panel);
    g.fillRoundedRectangle (row, 12.0f);
    g.setColour (Colour (0xff2a2c31));
    g.drawRoundedRectangle (row.reduced (0.5f), 12.0f, 1.0f);

    for (size_t i = 0; i < knobs.size(); ++i)
    {
        const int x = knobRowX + (int) i * knobColW;
        g.setColour (ui::text);
        g.setFont (labelFont (12.0f, true, 0.18f));
        g.drawText (knobs[i].label, Rectangle<int> (x, knobRowY + 84, knobColW, 16), Justification::centred);
        g.setColour (ui::muted);
        g.setFont (monoFont (12.0f));
        g.drawText (knobs[i].slider.getTextFromValue (knobs[i].slider.getValue()),
                    Rectangle<int> (x, knobRowY + 102, knobColW, 16), Justification::centred);
    }
}
