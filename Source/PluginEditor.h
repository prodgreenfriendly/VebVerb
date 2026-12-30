#pragma once
#include "PluginProcessor.h"

namespace ui
{
const juce::Colour night  { 0xff17131f }, plum { 0xff221c2f }, edge { 0xff3a3150 },
                   ivory  { 0xfff0e9dc }, mist { 0xffa79db8 }, brass { 0xffdcb775 }, aqua { 0xff72c7c2 };

struct Look : juce::LookAndFeel_V4
{
    Look();
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
};

struct Knob : juce::Component
{
    Knob (juce::AudioProcessorValueTreeState&, const juce::String& id, const juce::String& title);
    void resized() override;
    juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
    juce::Label label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

// Dibujo de la cola: reflexiones tempranas y caida de graves/agudos segun los controles
struct TailView : juce::Component
{
    explicit TailView (VebVerbProcessor& p) : processor (p) {}
    void paint (juce::Graphics&) override;
    VebVerbProcessor& processor;
    float glow = 0.0f;
};

// Contenido a tamano fijo; el editor lo escala al redimensionar
struct Panel : juce::Component, private juce::Timer
{
    explicit Panel (VebVerbProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void timerCallback() override;
    void showPresetMenu();
    void choosePreset (bool saving);

    VebVerbProcessor& processor;
    TailView tail;
    juce::OwnedArray<Knob> knobs;
    juce::OwnedArray<juce::TextButton> modeButtons;
    juce::TextButton freeze { "Freeze" }, bypass { "Bypass" }, previous { "<" }, next { ">" },
                     preset, save { "Guardar" }, load { "Cargar" };
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Image background;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> freezeAtt, bypassAtt;
    std::unique_ptr<juce::ParameterAttachment> modeAtt;
};
}

class VebVerbEditor : public juce::AudioProcessorEditor
{
public:
    explicit VebVerbEditor (VebVerbProcessor&);
    ~VebVerbEditor() override;
    void resized() override;

private:
    ui::Look look;
    ui::Panel panel;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VebVerbEditor)
};
