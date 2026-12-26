#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "ArtData.h"

/** The rendered pictures. Two of their dots are one of the window as designed. */
namespace art
{
inline juce::Image picture (const void* d, int n) { return juce::ImageCache::getFromMemory (d, n); }
inline const juce::Colour gilt { 0xffdeb668 }, cream { 0xffecdebe }, ink { 0xff221c18 }, red { 0xff96281e }, pencil { 0xff4a464a };
/** Heights are as in print. */
inline juce::Font face (float size, bool bold = false, bool italic = false) { return juce::Font (juce::FontOptions ("Georgia", size, (bold ? juce::Font::bold : 0) | (italic ? juce::Font::italic : 0)).withPointHeight (size)); }
/** Gold leaf on wood. */
inline void gold (juce::Graphics& g, const juce::String& t, juce::Rectangle<float> r, juce::Justification j) { g.setColour (juce::Colours::black.withAlpha (0.5f)); g.drawText (t, r.translated (0.5f, 1), j); g.setColour (gilt); g.drawText (t, r, j); }
/** Cut into aluminium and filled with black. */
inline void engraved (juce::Graphics& g, const juce::String& t, juce::Rectangle<float> r, juce::Justification j) { g.setColour (juce::Colours::white.withAlpha (0.5f)); g.drawText (t, r.translated (0.4f, 0.8f), j); g.setColour (juce::Colour (0xff15171a)); g.drawText (t, r, j); }

/** A picture kept at the size at which the screen shows it. */
struct Backdrop
{
    juce::Image image; float scale = 0;
    void draw (juce::Graphics& g)
    {
        const float s = juce::jlimit (0.5f, 2.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
        if (std::abs (s - scale) > 0.001f) { scale = s; const auto whole = picture (artdata::window_jpg, artdata::window_jpgSize); image = whole.rescaled (juce::roundToInt ((float) whole.getWidth() * s / 2), juce::roundToInt ((float) whole.getHeight() * s / 2), juce::Graphics::highResamplingQuality); }
        g.setOpacity (1); g.drawImageTransformed (image, juce::AffineTransform::scale (1 / scale));
    }
};

/** A small picture with its shadow, two dots to one of the window's measure. */
inline void piece (juce::Graphics& g, const juce::Image& i, juce::Point<float> c) { g.setOpacity (1); g.setImageResamplingQuality (juce::Graphics::highResamplingQuality); g.drawImage (i, juce::Rectangle<float> ((float) i.getWidth() / 2, (float) i.getHeight() / 2).withCentre (c)); }

/** A Bakelite knob. The sheet shows the turn of one of its 24 flutes, so the light on it stands still while it turns. */
inline void knob (juce::Graphics& g, juce::Point<float> c, float radius, float angle)
{
    const auto sheet = picture (artdata::knobs_png, artdata::knobs_pngSize); const int w = sheet.getHeight(), steps = sheet.getWidth() / w; constexpr double flute = juce::MathConstants<double>::twoPi / 24;
    const double at = (angle / flute - std::floor (angle / flute)) * steps; const int nearest = juce::roundToInt (at);
    g.setOpacity (1); g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImageTransformed (sheet.getClippedImage ({ nearest % steps * w, 0, w, w }), juce::AffineTransform::translation (-(float) w / 2, -(float) w / 2).rotated ((float) ((at - nearest) * flute / steps)).scaled (radius * 2.45f / (float) w).translated (c));
    g.setColour (juce::Colour (0xfff4f2ea)); g.drawLine ({ c.getPointOnCircumference (radius * 0.46f, angle), c.getPointOnCircumference (radius * 0.9f, angle) }, 2.2f);
}

class Look : public juce::LookAndFeel_V4
{
public:
    Look()
    {
        using namespace juce; const Colour none (0x00000000), dark (0xff211c18);
        for (int id : { (int) Slider::textBoxOutlineColourId, (int) Slider::textBoxBackgroundColourId, (int) ComboBox::outlineColourId, (int) ComboBox::backgroundColourId }) setColour (id, none);
        setColour (Slider::textBoxTextColourId, Colour (0xff15171a)); setColour (Slider::textBoxHighlightColourId, gilt.withAlpha (0.4f)); setColour (Label::textColourId, cream); setColour (ComboBox::textColourId, cream); setColour (TextEditor::textColourId, cream); setColour (TextEditor::backgroundColourId, dark); setColour (TextEditor::focusedOutlineColourId, gilt); setColour (CaretComponent::caretColourId, gilt);
        setColour (PopupMenu::backgroundColourId, dark); setColour (PopupMenu::textColourId, cream); setColour (PopupMenu::highlightedBackgroundColourId, Colour (0xff5b2a1a)); setColour (PopupMenu::highlightedTextColourId, Colours::white); setColour (TooltipWindow::backgroundColourId, cream); setColour (TooltipWindow::textColourId, ink); setColour (TooltipWindow::outlineColourId, ink);
    }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return face (12); }
    juce::Font getPopupMenuFont() override { return face (13.5f); }
    juce::Font getLabelFont (juce::Label&) override { return face (10.5f); }
    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& b) override
    {
        if (! b.getProperties().contains ("framed")) { const auto r = juce::Rectangle<int> (w, h).toFloat().reduced (1); g.setColour (juce::Colours::white.withAlpha (0.45f)); g.drawRoundedRectangle (r.translated (0, 0.8f), 3, 1); g.setGradientFill (juce::ColourGradient (juce::Colour (0xff16140f), 0, 0, juce::Colour (0xff2c2822), 0, (float) h, false)); g.fillRoundedRectangle (r, 3); g.setColour (juce::Colour (0xff0c0b09)); g.drawRoundedRectangle (r, 3, 1); }
        juce::Path p; p.addTriangle ((float) w - 17, (float) h / 2 - 2, (float) w - 8, (float) h / 2 - 2, (float) w - 12.5f, (float) h / 2 + 3.5f); g.setColour (gilt); g.fillPath (p); if (b.hasKeyboardFocus (false)) g.drawRect (3, 3, w - 6, h - 6);
    }
    void positionComboBoxText (juce::ComboBox& b, juce::Label& l) override { l.setBounds (5, 1, b.getWidth() - 23, b.getHeight() - 2); l.setFont (face (b.getProperties().contains ("framed") ? 13.0f : 11.5f)); }
    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float at, float a0, float a1, juce::Slider& s) override
    {
        const juce::Point<float> c ((float) x + (float) w / 2, (float) y + (float) h / 2); for (int m = 0; m <= 10; ++m) { const float a = a0 + (a1 - a0) * (float) m / 10; g.setColour (juce::Colour (0xff15171a)); g.drawLine ({ c.getPointOnCircumference (22.5f, a), c.getPointOnCircumference (m % 5 == 0 ? 26.5f : 25.0f, a) }, 1.2f); }
        knob (g, c, 18.5f, a0 + (a1 - a0) * at); if (s.hasKeyboardFocus (false)) { g.setColour (red); g.drawEllipse (juce::Rectangle<float> (43, 43).withCentre (c), 1); }
    }
    /** The levers: a black knob on a stalk that comes up through a slot in the plate. */
    int getSliderThumbRadius (juce::Slider&) override { return 11; }
    void drawLinearSlider (juce::Graphics& g, int, int y, int, int h, float at, float, float, juce::Slider::SliderStyle, juce::Slider& s) override
    {
        const juce::Point<float> c (at, (float) y + (float) h / 2); g.setOpacity (1); g.setImageResamplingQuality (juce::Graphics::highResamplingQuality); g.drawImage (picture (artdata::lever_png, artdata::lever_pngSize), juce::Rectangle<float> (62, 62).withCentre (c));
        if (s.hasKeyboardFocus (false)) { g.setColour (red); g.drawEllipse (juce::Rectangle<float> (21, 21).withCentre (c), 1.2f); }
    }
    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
    {
        // The ivory itself is in the picture. Pressed, it goes into its own shadow.
        const auto r = b.getLocalBounds().toFloat().reduced (0.5f); if (down) { g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.62f), r.getTopLeft(), juce::Colours::black.withAlpha (0.12f), { r.getX() + 3, r.getY() + 11 }, false)); g.fillRoundedRectangle (r, 3); } else if (over) { g.setColour (juce::Colours::white.withAlpha (0.18f)); g.fillRoundedRectangle (r, 3); }
        if (b.hasKeyboardFocus (false)) { g.setColour (juce::Colour (0xff8a5a20)); g.drawRoundedRectangle (r.reduced (3), 2, 1); }
    }
    void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool down) override { g.setFont (face (12.5f)); g.setColour (ink.withAlpha (b.isEnabled() ? 1.0f : 0.4f)); g.drawText (b.getButtonText(), b.getLocalBounds().translated (0, down ? 1 : 0), juce::Justification::centred); }
    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool, bool) override
    {
        const float h = (float) b.getHeight(); g.setOpacity (1); g.setImageResamplingQuality (juce::Graphics::highResamplingQuality); g.drawImage (b.getToggleState() ? picture (artdata::on_png, artdata::on_pngSize) : picture (artdata::off_png, artdata::off_pngSize), juce::Rectangle<float> (60, 60).withCentre ({ 24, h / 2 }));
        const auto r = b.getLocalBounds().toFloat().withTrimmedLeft (42); g.setFont (face (11.5f)); engraved (g, b.getButtonText(), r, juce::Justification::centredLeft); if (b.hasKeyboardFocus (false)) { g.setColour (red); g.drawRoundedRectangle (r.reduced (-2, 9), 3, 1); }
    }
};
}
