#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "ChaosProcessor.h"

// Aspecto de los mandos: cuerpo negro con indicador blanco y marcas rojas
class PedalLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPosProportional, float rotaryStartAngle,
                           float rotaryEndAngle, juce::Slider&) override;
};

// Pedal de pie (se pisa con el raton)
class Footswitch : public juce::Component
{
public:
    std::function<void()> onDown, onUp;

    void setOn (bool shouldBeOn)
    {
        if (on != shouldBeOn)
        {
            on = shouldBeOn;
            repaint();
        }
    }

    bool isOn() const { return on; }

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent&) override { if (onDown) onDown(); }
    void mouseUp (const juce::MouseEvent&) override { if (onUp) onUp(); }

private:
    bool on = false;
};

class KenZoChaosEditor : public juce::AudioProcessorEditor,
                         private juce::Timer
{
public:
    explicit KenZoChaosEditor (KenZoChaosProcessor&);
    ~KenZoChaosEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Knob
    {
        juce::Slider slider { juce::Slider::RotaryVerticalDrag, juce::Slider::TextBoxBelow };
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    void setupKnob (Knob& knob, const juce::String& name, const juce::String& paramId);
    void setupFootswitch (Footswitch& fs, std::unique_ptr<juce::ParameterAttachment>& att,
                          const juce::String& paramId);
    bool isLatchOn() const;
    void timerCallback() override;

    PedalLookAndFeel lnf;
    KenZoChaosProcessor& proc;

    Knob panicKnob, chaosKnob, speedKnob, glideKnob, blendKnob, outputKnob, gritKnob;

    juce::ToggleButton latchButton { "LATCH" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> latchAttachment;

    Footswitch foot1, foot2;
    std::unique_ptr<juce::ParameterAttachment> foot1Attachment, foot2Attachment;
    juce::Label foot1Label, foot2Label;

    juce::Rectangle<int> logoArea;
    juce::Image texture;
    std::vector<juce::Path> scribbles;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KenZoChaosEditor)
};
