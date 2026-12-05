#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

namespace ui
{
    const juce::Colour chassis  { 0xff1b1c1f };
    const juce::Colour panel    { 0xff161719 };
    const juce::Colour well     { 0xff111214 };
    const juce::Colour raised   { 0xff232428 };
    const juce::Colour line     { 0xff2c2e33 };
    const juce::Colour edge     { 0xff34363c };
    const juce::Colour text     { 0xffebe9e4 };
    const juce::Colour muted    { 0xff9a9ca3 };
    const juce::Colour amber    { 0xffffb000 };
    const juce::Colour hot      { 0xffff5a36 };
    const juce::Colour green    { 0xff6fd0a0 };
}

class GutLookAndFeel : public juce::LookAndFeel_V4
{
public:
    GutLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawBubble (juce::Graphics&, juce::BubbleComponent&, const juce::Point<float>& tip,
                     const juce::Rectangle<float>& body) override;
    juce::Font getSliderPopupFont (juce::Slider&) override;
    int getSliderPopupPlacement (juce::Slider&) override;
};

// Five-way circuit selector bound to the "style" choice parameter.
class StyleSelector : public juce::Component
{
public:
    explicit StyleSelector (juce::RangedAudioParameter& p);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    juce::Colour accent = ui::amber;
private:
    int indexAt (juce::Point<int>) const;
    juce::ParameterAttachment attachment;
    int selected = 1;
};

// Big latching switch (used for FINGERBLAST and AUTO GAIN).
class LatchButton : public juce::Button
{
public:
    enum Kind { fingerblast, pill };
    LatchButton (const juce::String& name, Kind k) : juce::Button (name), kind (k) { setClickingTogglesState (true); }
    void paintButton (juce::Graphics&, bool over, bool down) override;
private:
    Kind kind;
};

class GutshotEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit GutshotEditor (GutshotProcessor&);
    ~GutshotEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void drawTransfer (juce::Graphics&, juce::Rectangle<float>);

    struct Knob
    {
        juce::String label;
        juce::Slider slider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    };

    GutshotProcessor& proc;
    GutLookAndFeel lnf;

    Knob drive;
    std::array<Knob, 6> knobs;
    StyleSelector styles;
    LatchButton fbButton { "SLAM IT!", LatchButton::fingerblast };
    LatchButton autoButton { "AUTO GAIN", LatchButton::pill };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> fbAtt, autoAtt;

    float meterIn = 0.0f, meterOut = 0.0f;
    bool fbOn = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GutshotEditor)
};
