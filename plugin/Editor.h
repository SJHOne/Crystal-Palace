#pragma once
#include "Processor.h"

/** Top view of the machine: click a jack to patch it. */
class RotorView : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit RotorView (CrystalProcessor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
private:
    void timerCallback() override { repaint(); }
    juce::Point<float> jackPosition (int n) const;
    CrystalProcessor& processor;
};

class CrystalEditor : public juce::AudioProcessorEditor
{
public:
    explicit CrystalEditor (CrystalProcessor&);
    ~CrystalEditor() override { setLookAndFeel (nullptr); }
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using State = juce::AudioProcessorValueTreeState;
    struct Knob { juce::Slider slider; juce::Label label; std::unique_ptr<State::SliderAttachment> link; };
    struct Menu { juce::ComboBox box; juce::Label label; std::unique_ptr<State::ComboBoxAttachment> link; };
    struct Toggle { juce::ToggleButton button; std::unique_ptr<State::ButtonAttachment> link; };
    struct Section { juce::String title; juce::Rectangle<int> area; int columns; std::vector<juce::Component*> items; };

    juce::Component* knob (const juce::String& id, const juce::String& name);
    juce::Component* menu (const juce::String& id, const juce::String& name);
    juce::Component* toggle (const juce::String& id, const juce::String& name);

    CrystalProcessor& processor;
    juce::LookAndFeel_V4 look;
    juce::Component content;
    RotorView rotor;
    juce::OwnedArray<Knob> knobs;
    juce::OwnedArray<Menu> menus;
    juce::OwnedArray<Toggle> toggles;
    std::vector<Section> sections;
    juce::TooltipWindow tips { this };
};
