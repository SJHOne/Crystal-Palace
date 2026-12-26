#pragma once
#include "Processor.h"
#include "About.h"

/** Where things are in the rendered picture, in the window's own measure. The same numbers are in art/bench.py. */
namespace place
{
constexpr int width = 1200, height = 712;
inline const juce::Point<float> drum { 420, 305 };
inline juce::Point<float> socket (int n) { return { 78, 84 + 29.5f * (float) n }; }
}

/** The column of sixteen sockets, and their wires to the drum: click a socket to plug or unplug that input. */
class SocketsView : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit SocketsView (CrystalProcessor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    bool hitTest (int x, int) override { return x < 140 - getX(); }
private:
    void timerCallback() override;
    CrystalProcessor& processor; std::array<int, crystal::numInputs> sources {}; std::array<bool, crystal::numInputs> plugged {};
};

/** A small lamp beside each socket: steady when sound arrives at one that is plugged in, and blinking when it is not, since that sound goes unheard. */
class LampsView : public juce::Component, public juce::TooltipClient, private juce::Timer
{
public:
    explicit LampsView (CrystalProcessor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    juce::String getTooltip() override { return about (at (getMouseXYRelative().y)); }
    /** 0 to 1 */
    float light (int n) const;
    juce::String about (int n) const;
    void look (juce::int64 milliseconds);
private:
    void timerCallback() override { look (juce::Time::currentTimeMillis()); }
    int at (int y) const { return juce::jlimit (0, crystal::numInputs - 1, juce::roundToInt (((float) (y + getY()) - place::socket (0).y) / 29.5f)); }
    bool plugged (int n) const { return processor.state.getRawParameterValue ("patch" + juce::String (n + 1))->load() > 0.5f; }
    CrystalProcessor& processor; std::array<float, crystal::numInputs> level {}, shown {}; bool blink = true;
};

/** The drum from above: the fixed vanes, the one that turns past them, and the pen nib that takes the sound from its shaft. */
class DrumView : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit DrumView (CrystalProcessor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    bool hitTest (int x, int y) override { return getLocalBounds().getCentre().getDistanceFrom ({ x, y }) < 241; }
private:
    void timerCallback() override { repaint(); }
    CrystalProcessor& processor;
};

/** How fast it really turns, which is not what is asked for until the motor has got there. */
class SpeedView : public juce::Component, private juce::Timer
{
public:
    explicit SpeedView (CrystalProcessor& p) : processor (p) { startTimerHz (10); setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override { repaint(); }
    CrystalProcessor& processor;
};

class CrystalEditor : public juce::AudioProcessorEditor
{
public:
    explicit CrystalEditor (CrystalProcessor&);
    ~CrystalEditor() override { setLookAndFeel (nullptr); }
    void paint (juce::Graphics&) override;
    void resized() override;

    /** The PDF: inside the plugin's own folder, or beside the program that runs alone. A program is given to test this. */
    static juce::File manualFor (const juce::File& program);
    SocketsView sockets; LampsView lamps; DrumView drum; Tag help { "Help" }, about { "About" }; About card;
private:
    using State = juce::AudioProcessorValueTreeState;
    struct Control { std::unique_ptr<juce::Component> part; juce::String label; juce::Rectangle<int> labelArea; std::unique_ptr<State::SliderAttachment> slider; std::unique_ptr<State::ComboBoxAttachment> box; std::unique_ptr<State::ButtonAttachment> button; };
    void knob (const char* id, const char* label, int x, int y, const char* tip);
    void lever (const char* id, const char* label, int x, int y, int length, const char* tip);
    void menu (const char* id, const char* label, int x, int y, int w, const char* tip);
    void toggle (const char* id, const char* label, int x, int y, int w, const char* tip);
    void openManual();
    Control& add (juce::Component*, const char* label, juce::Rectangle<int> labelArea, const char* tip);

    CrystalProcessor& processor;
    art::Look look; art::Backdrop backdrop;
    juce::Component content; SpeedView speed;
    std::vector<Control> controls;
    juce::TooltipWindow tips { this };
};
