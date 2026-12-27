#pragma once
#include "Art.h"

/** A small dark label with a gilt edge, on the wood. On paper it is dark on light. */
class Tag : public juce::Button
{
public:
    explicit Tag (const juce::String& t, bool onPaper = false) : juce::Button (t), paper (onPaper) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto r = getLocalBounds().toFloat().reduced (1); g.setColour (paper ? juce::Colour (over ? 0xffe4d6b0 : 0xffefe4c6) : juce::Colour (over ? 0xff3a2015 : 0xff1c0f0a)); g.fillRoundedRectangle (r, 3);
        g.setColour (paper ? art::ink : art::gilt.withAlpha (0.8f)); g.drawRoundedRectangle (r, 3, hasKeyboardFocus (true) ? 2.0f : 0.8f); g.setFont (art::face (12)); const auto t = r.translated (0, down ? 1.0f : 0.0f);
        if (paper) { g.setColour (art::ink); g.drawText (getButtonText(), t, juce::Justification::centred); } else art::gold (g, getButtonText(), t, juce::Justification::centred);
    }
private:
    const bool paper;
};

/** Words that open a page in the web browser. */
class Link : public juce::Button
{
public:
    Link (const juce::String& words, const juce::String& page) : juce::Button (words), address (page) { setTooltip (page); setMouseCursor (juce::MouseCursor::PointingHandCursor); onClick = [this] { address.launchInDefaultBrowser(); }; }
    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        const auto f = art::face (12, false, true); const auto r = getLocalBounds().toFloat().reduced (2, 0); g.setFont (f); g.setColour (over ? art::red : juce::Colour (0xff1f5a60)); g.drawText (getButtonText(), r, juce::Justification::centredLeft, true);
        g.fillRect (r.getX(), r.getCentreY() + 8, juce::jmin (r.getWidth(), juce::GlyphArrangement::getStringWidth (f, getButtonText())), 0.8f); if (hasKeyboardFocus (true)) { g.setColour (art::red); g.drawRect (getLocalBounds(), 1); }
    }
    const juce::URL address;
};

/** The card that says what this is, whose idea it was, and where it was learned. */
class About : public juce::Component
{
public:
    struct Source { const char* title; const char* by; const char* gave; const char* page; };
    static inline const Source sources[] = {
        { "Radiophonic Workshop: Early Days", "Ray White", "How the machine was made, what its sockets did, and where it was heard", "https://whitefiles.org/rws/r02.htm" },
        { "Crystal Palace for VCV Rack", "David Peterson", "The ring of vanes, and the four outputs. None of its code is used", "https://github.com/djpeterso23662/CrystalPalace" } };

    About()
    {
        setTitle ("About Crystal Palace"); setDescription ("In tribute to Dave Young, who built the first Crystal Palace at the BBC Radiophonic Workshop."); setWantsKeyboardFocus (true); setFocusContainerType (FocusContainerType::keyboardFocusContainer);
        for (auto& s : sources) addAndMakeVisible (links.add (new Link (s.title, s.page))); addAndMakeVisible (done); done.onClick = [this] { close(); };
    }
    void show() { setVisible (true); toFront (false); if (isShowing()) done.grabKeyboardFocus(); }
    void close() { setVisible (false); }
    bool keyPressed (const juce::KeyPress& k) override { if (k == juce::KeyPress::escapeKey) close(); return true; }
    void mouseDown (const juce::MouseEvent& e) override { if (! card().contains (e.getPosition())) close(); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override {}
    void resized() override { const auto r = card(); for (int i = 0; i < links.size(); ++i) links[i]->setBounds (r.getX() + left - 2, source (i), r.getWidth() - 2 * left, 20); done.setBounds (r.getCentreX() - 48, r.getBottom() - 54, 96, 28); }
    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colours::black.withAlpha (0.55f)); const auto r = card(); const auto f = r.toFloat();
        for (int i = 6; i > 0; --i) { g.setColour (juce::Colours::black.withAlpha (0.1f)); g.fillRoundedRectangle (f.translated (0, 1.5f * (float) i).expanded ((float) i), 4); }
        g.setColour (juce::Colour (0xfff6ecd2)); g.fillRoundedRectangle (f, 3); g.setColour (art::red); g.drawRect (f.reduced (10), 1.5f); g.drawRect (f.reduced (14), 0.6f);
        const auto line = [&] (const juce::String& t, int y, int high, juce::Font font, juce::Colour c, juce::Justification j = juce::Justification::topLeft) { g.setFont (font); g.setColour (c); g.drawFittedText (t, r.getX() + left, y, r.getWidth() - 2 * left, high, j, 4, 1.0f); };
        line ("Crystal Palace", r.getY() + 34, 34, art::face (24, true), art::ink); line ("Version " JucePlugin_VersionString, r.getY() + 68, 18, art::face (11), art::pencil);
        line ("In tribute to Dave Young, who built the first Crystal Palace at the BBC Radiophonic Workshop, by hand, in a clear box, with the motor of a dictation machine and the gold nib of a fountain pen.", r.getY() + 98, 66, art::face (14, false, true), art::ink);
        line ("Brian Hodgson used one in The Machine Stops. Three more were asked for.", r.getY() + 172, 20, art::face (12), art::ink);
        line ("Where this was learned", r.getY() + 208, 20, art::face (13, true), art::red);
        for (int i = 0; i < links.size(); ++i) line (juce::String (sources[i].by) + ". " + sources[i].gave + ".", source (i) + 21, 18, art::face (11), art::pencil);
        line (juce::String::fromUTF8 ("Copyright \xc2\xa9 2026 Stephen Hobley.\nFree software, with no warranty, under the GNU Affero General Public License, version 3.\nAn independent tribute, not made or endorsed by the BBC."), r.getBottom() - 108, 44, art::face (10.5f), art::pencil, juce::Justification::centred);
    }
    Tag done { "Close", true }; juce::OwnedArray<Link> links;
private:
    static constexpr int left = 56;
    juce::Rectangle<int> card() const { return getLocalBounds().withSizeKeepingCentre (660, 460); }
    int source (int i) const { return card().getY() + 236 + 48 * i; }
};
