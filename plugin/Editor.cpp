#include "Editor.h"
using namespace juce;
using crystal::numInputs;

static constexpr int designWidth = 980, designHeight = 720;
static const Colour background { 0xff20262a }, panel { 0xff2b3338 }, ink { 0xffdfe6e4 },
                    dim { 0xff8a979b }, brass { 0xffd9a441 };

static Colour sourceColour (int source)
{
    return source < 0 ? Colour (0xff4a5459)
                      : Colour::fromHSV (std::fmod ((float) source * 0.381966f + 0.1f, 1.0f), 0.5f, 0.92f, 1.0f);
}

RotorView::RotorView (CrystalProcessor& p) : processor (p)
{
    setTooltip ("Click a jack to plug or unplug that input. Unplugged inputs carry the previous plugged one.");
    startTimerHz (60);
}

Point<float> RotorView::jackPosition (int n) const
{
    const auto r = getLocalBounds().toFloat();
    return r.getCentre().getPointOnCircumference (r.getWidth() * 0.43f, MathConstants<float>::twoPi * (float) n / numInputs);
}

void RotorView::mouseDown (const MouseEvent& e)
{
    for (int n = 0; n < numInputs; ++n)
        if (jackPosition (n).getDistanceFrom (e.position) < 19.0f)
            if (auto* p = processor.state.getParameter ("patch" + String (n + 1)))
            {
                p->beginChangeGesture();
                p->setValueNotifyingHost (p->getValue() > 0.5f ? 0.0f : 1.0f);
                p->endChangeGesture();
            }
}

void RotorView::paint (Graphics& g)
{
    const auto params = processor.readParams();
    const auto sources = crystal::resolveNormalling (params.patched, params.wrap);
    const float angle = processor.shownAngle;
    const auto bounds = getLocalBounds().toFloat();
    const auto centre = bounds.getCentre();
    const float size = bounds.getWidth(), pitch = MathConstants<float>::twoPi / numInputs;

    std::array<float, numInputs> level {};
    const auto gains = crystal::Pickup::gains (angle, params.vaneWidth, params.gap, params.law);
    for (size_t k = 0; k < crystal::Pickup::span; ++k) level[(size_t) gains.channel[k]] += gains.gain[k];

    auto sector = [&] (float mid, float width, float inner, float outer)
    {
        Path p;
        p.addPieSegment (centre.x - outer, centre.y - outer, 2 * outer, 2 * outer, mid - width / 2, mid + width / 2, inner / outer);
        return p;
    };

    g.setColour (Colours::white.withAlpha (0.05f));
    g.fillEllipse (bounds.withSizeKeepingCentre (size * 0.72f, size * 0.72f));

    for (int n = 0; n < numInputs; ++n)
    {
        const auto k = (size_t) n;
        const auto colour = sourceColour (sources[k]);
        g.setColour (colour.withAlpha (0.2f + 0.8f * jlimit (0.0f, 1.0f, level[k])));
        g.fillPath (sector (pitch * (float) n, pitch * (1 - params.gap), size * 0.27f, size * 0.35f));

        const auto jack = Rectangle<float> (34, 34).withCentre (jackPosition (n));
        g.setColour (params.patched[k] ? colour : panel);
        g.fillEllipse (jack);
        g.setColour (colour);
        g.drawEllipse (jack, 2);
        g.setColour (params.patched[k] ? background : ink);
        g.setFont (FontOptions (14.0f, Font::bold));
        g.drawText (String (n + 1), jack, Justification::centred);
    }

    g.setColour (brass);
    g.fillPath (sector (angle * MathConstants<float>::twoPi, pitch * params.vaneWidth, size * 0.13f, size * 0.26f));
    g.fillEllipse (Rectangle<float> (size * 0.24f, size * 0.24f).withCentre (centre));
    g.setColour (background);
    g.setFont (FontOptions (18.0f, Font::bold));
    g.drawText (String (std::abs (processor.shownSpeed.load()), 2), Rectangle<float> (100, 22).withCentre (centre.translated (0, -7)), Justification::centred);
    g.setFont (FontOptions (12.0f));
    g.drawText ("rev/s", Rectangle<float> (100, 16).withCentre (centre.translated (0, 11)), Justification::centred);
}

Component* CrystalEditor::knob (const String& id, const String& name)
{
    auto* k = knobs.add (new Knob);
    k->slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    k->slider.setTextBoxStyle (Slider::TextBoxBelow, false, 76, 17);
    k->slider.setTitle (name);
    k->label.setText (name, dontSendNotification);
    k->label.setJustificationType (Justification::centred);
    k->label.setFont (FontOptions (13.0f));
    k->link = std::make_unique<State::SliderAttachment> (processor.state, id, k->slider);
    content.addAndMakeVisible (k->slider);
    content.addAndMakeVisible (k->label);
    return &k->slider;
}

Component* CrystalEditor::menu (const String& id, const String& name)
{
    auto* m = menus.add (new Menu);
    if (auto* p = dynamic_cast<AudioParameterChoice*> (processor.state.getParameter (id))) m->box.addItemList (p->choices, 1);
    m->box.setTitle (name);
    m->label.setText (name, dontSendNotification);
    m->label.setJustificationType (Justification::centred);
    m->label.setFont (FontOptions (13.0f));
    m->link = std::make_unique<State::ComboBoxAttachment> (processor.state, id, m->box);
    content.addAndMakeVisible (m->box);
    content.addAndMakeVisible (m->label);
    return &m->box;
}

Component* CrystalEditor::toggle (const String& id, const String& name)
{
    auto* t = toggles.add (new Toggle);
    t->button.setButtonText (name);
    t->link = std::make_unique<State::ButtonAttachment> (processor.state, id, t->button);
    content.addAndMakeVisible (t->button);
    return &t->button;
}

CrystalEditor::CrystalEditor (CrystalProcessor& p) : AudioProcessorEditor (p), processor (p), rotor (p)
{
    look.setColour (Slider::rotarySliderFillColourId, brass);
    look.setColour (Slider::rotarySliderOutlineColourId, background);
    look.setColour (Slider::thumbColourId, ink);
    look.setColour (Slider::textBoxTextColourId, ink);
    look.setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    look.setColour (ComboBox::backgroundColourId, background);
    look.setColour (ToggleButton::tickColourId, brass);
    look.setColour (Label::textColourId, dim);
    setLookAndFeel (&look);

    addAndMakeVisible (content);
    content.addAndMakeVisible (rotor);
    rotor.setBounds (16, 46, 440, 440);

    sections = {
        { "Motor", { 472, 46, 492, 286 }, 5,
          { knob ("speed", "Speed"), knob ("inertia", "Inertia"), knob ("torque", "Torque"), knob ("friction", "Friction"), knob ("wobble", "Wobble"),
            toggle ("run", "Run"), toggle ("brake", "Brake"), toggle ("reverse", "Reverse"), toggle ("sync", "Sync"), menu ("beats", "Beats / rev") } },
        { "Pickup", { 472, 342, 492, 144 }, 5,
          { menu ("law", "Fade law"), knob ("width", "Vane width"), knob ("gap", "Vane gap"), knob ("offset", "Rotor offset"), knob ("output", "Output") } },
        { "Pan", { 16, 496, 306, 144 }, 3, { knob ("panDepth", "Depth"), menu ("panCycles", "Cycles / rev"), knob ("panPhase", "Phase") } },
        { "Tremolo", { 337, 496, 306, 144 }, 3, { knob ("tremDepth", "Depth"), menu ("tremCycles", "Cycles / rev"), knob ("tremPhase", "Phase") } },
        { "Vibrato", { 658, 496, 306, 144 }, 3, { knob ("vibDepth", "Sweep"), menu ("vibCycles", "Cycles / rev"), knob ("vibPhase", "Phase") } },
        { "Options", { 16, 650, 948, 56 }, 4, { toggle ("wrap", "Wrap 16 to 1"), toggle ("reset", "Reset on play") } } };

    for (auto& s : sections)
    {
        const bool strip = s.area.getHeight() < 100;
        auto inner = strip ? s.area.withTrimmedLeft (100).reduced (6) : s.area.withTrimmedTop (28).reduced (6, 4);
        const int rows = ((int) s.items.size() + s.columns - 1) / s.columns;
        const int w = inner.getWidth() / s.columns, h = inner.getHeight() / rows;
        for (int i = 0; i < (int) s.items.size(); ++i)
        {
            const Rectangle<int> cell (inner.getX() + (i % s.columns) * w, inner.getY() + (i / s.columns) * h, w, h);
            auto* item = s.items[(size_t) i];
            for (auto* k : knobs) if (item == &k->slider)
            {
                auto c = cell.reduced (2);
                k->label.setBounds (c.removeFromTop (18));
                k->slider.setBounds (c);
            }
            for (auto* m : menus) if (item == &m->box)
            {
                auto c = cell.reduced (3, 2);
                m->label.setBounds (c.removeFromTop (18));
                m->box.setBounds (c.withSizeKeepingCentre (c.getWidth(), 26));
            }
            for (auto* t : toggles) if (item == &t->button)
                t->button.setBounds (cell.reduced (3).withSizeKeepingCentre (cell.getWidth() - 6, 26));
        }
    }

    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio ((double) designWidth / designHeight);
    setResizeLimits (designWidth * 2 / 3, designHeight * 2 / 3, designWidth * 2, designHeight * 2);
    setSize (designWidth, designHeight);
}

void CrystalEditor::resized()
{
    content.setBounds (0, 0, designWidth, designHeight);
    content.setTransform (AffineTransform::scale ((float) getWidth() / designWidth));
}

void CrystalEditor::paint (Graphics& g)
{
    g.fillAll (background);
    g.addTransform (AffineTransform::scale ((float) getWidth() / designWidth));
    g.setColour (ink);
    g.setFont (FontOptions (22.0f, Font::bold));
    g.drawText ("Crystal Palace", 18, 8, 400, 30, Justification::centredLeft);
    for (auto& s : sections)
    {
        g.setColour (panel);
        g.fillRoundedRectangle (s.area.toFloat(), 6);
        g.setColour (ink);
        g.setFont (FontOptions (15.0f, Font::bold));
        g.drawText (s.title, s.area.reduced (12, 0).withHeight (s.area.getHeight() < 100 ? s.area.getHeight() : 30), Justification::centredLeft);
    }
}
