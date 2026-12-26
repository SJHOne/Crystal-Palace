#include "Editor.h"
using namespace juce;
using crystal::numInputs;

/** Each plugged source has a colour of its own, as wires had: sixteen that can be told apart and still look like old plastic. */
static Colour sourceColour (int source)
{
    static const uint32 wires[] = { 0xffd9552b, 0xffe0b233, 0xff4f9a4d, 0xff3f7fc1, 0xffe9dfc6, 0xffa2559b, 0xffe07f2e, 0xff45a9a0, 0xffc53a45, 0xffa9b93c, 0xff6b6fc4, 0xffd88aa0, 0xff9a6a3c, 0xff78b5dc, 0xffcfc089, 0xff7f8c8c };
    return source < 0 ? Colour (0xff3c4040) : Colour (wires[source % 16]);
}
static void plugOrUnplug (CrystalProcessor& processor, int n)
{
    if (auto* p = processor.state.getParameter ("patch" + String (n + 1)))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->getValue() > 0.5f ? 0.0f : 1.0f);
        p->endChangeGesture();
    }
}

//==============================================================================
SocketsView::SocketsView (CrystalProcessor& p) : processor (p)
{
    setTooltip ("Click a socket to plug or unplug that input. An unplugged input carries the sound of the last plugged one above it.");
    sources.fill (-2); timerCallback(); startTimerHz (20);
}
void SocketsView::timerCallback()
{
    const auto params = processor.readParams(); const auto now = crystal::resolveNormalling (params.patched, params.wrap);
    bool same = plugged == params.patched; for (size_t k = 0; k < sources.size(); ++k) same = same && sources[k] == now[k];
    if (! same) { for (size_t k = 0; k < sources.size(); ++k) sources[k] = now[k]; plugged = params.patched; repaint(); }
}
void SocketsView::mouseDown (const MouseEvent& e)
{
    const auto at = e.position + getPosition().toFloat();
    for (int n = 0; n < numInputs; ++n) if (std::abs (at.y - place::socket (n).y) < 14.7f && at.x > 36 && at.x < 140) { plugOrUnplug (processor, n); timerCallback(); return; }
}
void SocketsView::paint (Graphics& g)
{
    g.addTransform (AffineTransform::translation (-getPosition().toFloat()));
    for (int n = 0; n < numInputs; ++n)
    {
        const auto k = (size_t) n; const auto c = place::socket (n); const auto colour = sourceColour (sources[k]);
        const float rise = 172.0f * ((float) n - 7.5f) / 7.5f; const Point<float> from (139, c.y), to (place::drum.x - std::sqrt (236.0f * 236.0f - rise * rise), place::drum.y + rise);
        g.setColour (Colour (0xff0a0c0c)); g.fillEllipse (Rectangle<float> (8, 8).withCentre (to));
        Path wire; wire.startNewSubPath (from); wire.cubicTo (from.translated (30, 2), to.translated (-34, 4), to);
        const PathStrokeType round (3.4f, PathStrokeType::curved, PathStrokeType::rounded);
        g.setColour (Colours::black.withAlpha (0.28f)); g.strokePath (wire, PathStrokeType (4.0f, PathStrokeType::curved, PathStrokeType::rounded), AffineTransform::translation (3, 4.5f));
        g.setColour (colour.darker (0.45f)); g.strokePath (wire, round); g.setColour (colour); g.strokePath (wire, PathStrokeType (2.2f, PathStrokeType::curved, PathStrokeType::rounded), AffineTransform::translation (-0.3f, -0.5f));
        g.setColour (Colours::white.withAlpha (0.4f)); g.strokePath (wire, PathStrokeType (0.7f, PathStrokeType::curved, PathStrokeType::rounded), AffineTransform::translation (-0.5f, -1.0f));

        if (plugged[k]) { g.setOpacity (1); g.setImageResamplingQuality (Graphics::highResamplingQuality); g.drawImage (art::picture (artdata::plug_png, artdata::plug_pngSize), Rectangle<float> (42, 42).withCentre (c)); g.setColour (colour); g.drawEllipse (Rectangle<float> (12.5f, 12.5f).withCentre (c), 3.2f); }
        g.setFont (art::face (11, plugged[k])); g.setColour (Colours::black.withAlpha (0.55f)); const Rectangle<float> words (24, c.y - 8, 30, 16); g.drawText (String (n + 1), words.translated (0.4f, 0.9f), Justification::centredRight);
        g.setColour (plugged[k] ? Colours::white : art::cream); g.drawText (String (n + 1), words, Justification::centredRight);
    }
}

//==============================================================================
LampsView::LampsView (CrystalProcessor& p) : processor (p) { for (auto& a : processor.arrived) a = 0; startTimerHz (20); }
void LampsView::look (int64 now)
{
    blink = now % 700 < 420; bool same = true;
    for (int n = 0; n < numInputs; ++n) { const auto k = (size_t) n; level[k] = jmax (processor.arrived[k].exchange (0.0f), level[k] * 0.8f); const float l = light (n); same = same && std::abs (l - shown[k]) < 0.02f; }
    if (! same) { for (int n = 0; n < numInputs; ++n) shown[(size_t) n] = light (n); repaint(); }
}
float LampsView::light (int n) const
{
    const float db = Decibels::gainToDecibels (level[(size_t) n]); if (db < -60) return 0;
    return plugged (n) ? jlimit (0.45f, 1.0f, jmap (db, -48.0f, -12.0f, 0.45f, 1.0f)) : blink ? 1.0f : 0.0f;
}
String LampsView::about (int n) const
{
    const String name ("input " + String (n + 1)); const bool sound = level[(size_t) n] > 0.001f, in = plugged (n);
    return sound ? (in ? "Sound is arriving at " + name + "." : "Sound is arriving at " + name + ", but its socket is not plugged in, so it is not heard. Click to plug it in.")
                 : (in ? "No sound is arriving at " + name + ", so its vanes are silent." : "No sound is arriving at " + name + ".");
}
void LampsView::mouseDown (const MouseEvent& e) { plugOrUnplug (processor, at (e.y)); }
void LampsView::paint (Graphics& g)
{
    for (int n = 0; n < numInputs; ++n)
    {
        const Point<float> c ((float) getWidth() / 2, place::socket (n).y - (float) getY()); const float l = shown[(size_t) n]; const auto glass = Rectangle<float> (7.4f, 7.4f).withCentre (c);
        g.setColour (Colours::white.withAlpha (0.3f)); g.fillEllipse (glass.expanded (1.1f).translated (0.3f, 0.6f)); g.setColour (Colour (0xff0d0f0f)); g.fillEllipse (glass.expanded (1.1f));
        if (l > 0.02f) { const Colour warm (0xffffa21e); g.setGradientFill (ColourGradient (warm.withAlpha (0.75f * l), c, warm.withAlpha (0.0f), c.translated (9, 0), true)); g.fillEllipse (Rectangle<float> (18, 18).withCentre (c)); }
        g.setColour (Colour (0xff4a2a12).interpolatedWith (Colour (0xffffd98a), l)); g.fillEllipse (glass); g.setColour (Colours::white.withAlpha (0.55f)); g.fillEllipse (Rectangle<float> (2.2f, 1.8f).withCentre (c.translated (-1.3f, -1.5f)));
    }
}

//==============================================================================
DrumView::DrumView (CrystalProcessor& p) : processor (p)
{
    setTooltip ("Sixteen fixed vanes, one for each input, and one that turns past them without touching. Click a vane to plug or unplug its input.");
    startTimerHz (60);
}
void DrumView::mouseDown (const MouseEvent& e)
{
    const auto c = getLocalBounds().toFloat().getCentre(); const float r = c.getDistanceFrom (e.position); if (r < 130 || r > 241) return;
    plugOrUnplug (processor, (roundToInt (c.getAngleToPoint (e.position) / MathConstants<float>::twoPi * numInputs) + numInputs) % numInputs);
}
void DrumView::paint (Graphics& g)
{
    const auto params = processor.readParams(); const auto sources = crystal::resolveNormalling (params.patched, params.wrap);
    const float angle = processor.shownAngle, pitch = MathConstants<float>::twoPi / numInputs; const auto c = getLocalBounds().toFloat().getCentre();
    std::array<float, numInputs> level {}; const auto gains = crystal::Pickup::gains (angle, params.vaneWidth, params.gap, params.law);
    for (size_t k = 0; k < crystal::Pickup::span; ++k) level[(size_t) gains.channel[k]] += gains.gain[k];

    const auto sector = [&] (float mid, float width, float inner, float outer) { Path p; p.addPieSegment (c.x - outer, c.y - outer, 2 * outer, 2 * outer, mid - width / 2, mid + width / 2, inner / outer); return p; };
    const auto metal = [&] (const Path& p, const Image& i, float alpha) { Graphics::ScopedSaveState keep (g); g.reduceClipRegion (p); g.setOpacity (alpha); g.drawImage (i, Rectangle<float> (420, 420).withCentre (c)); };
    const auto edge = [&] (const Path& p, float alpha) { g.setColour (Colours::black.withAlpha (0.6f * alpha)); g.strokePath (p, PathStrokeType (1), AffineTransform::translation (0.5f, 0.7f)); g.setColour (Colours::white.withAlpha (0.38f * alpha)); g.strokePath (p, PathStrokeType (0.8f)); };
    const auto alu = art::picture (artdata::alu_jpg, artdata::alu_jpgSize), brass = art::picture (artdata::brass_jpg, artdata::brass_jpgSize);

    for (int n = 0; n < numInputs; ++n)
    {
        const auto k = (size_t) n; const auto colour = sourceColour (sources[k]); const float mid = pitch * (float) n, on = jlimit (0.0f, 1.0f, level[k]); const auto vane = sector (mid, pitch * (1 - params.gap), 132, 204);
        g.setColour (Colours::black.withAlpha (0.4f)); g.fillPath (vane, AffineTransform::translation (3, 4)); metal (vane, alu, 1); g.setColour (Colour (0xff101414).withAlpha (0.5f * (1 - on))); g.fillPath (vane); g.setColour (colour.withAlpha (0.3f + 0.55f * on)); g.fillPath (vane);
        if (on > 0.01f) { g.setColour (colour.brighter (0.8f).withAlpha (0.45f * on)); g.fillPath (vane); g.setColour (colour.brighter (0.5f).withAlpha (0.35f * on)); g.strokePath (vane, PathStrokeType (5)); }
        edge (vane, 1);
        const auto at = c.getPointOnCircumference (219.5f, mid); const Rectangle<float> words (30, 18); const bool in = params.patched[k];
        g.setFont (art::face (in ? 14.5f : 12.0f, in)); art::engraved (g, String (n + 1), words.withCentre (at), Justification::centred);
    }

    // What turns. When it goes too fast to be followed it is spread along its way, as the eye would see it.
    const float turned = std::abs (processor.shownSpeed.load()) / 60 * numInputs; const int copies = jlimit (1, 12, 1 + (int) (turned * 1.5f)); const float back = processor.shownSpeed < 0 ? 1.0f : -1.0f;
    for (int i = copies; --i >= 0;)
    {
        const float a = angle * MathConstants<float>::twoPi + back * pitch * jmin (turned, 16.0f) * (float) i / (float) copies, alpha = copies == 1 ? 1.0f : jmin (1.0f, 1.7f / (float) copies); const auto vane = sector (a, pitch * params.vaneWidth, 30, 170);
        g.setColour (Colours::black.withAlpha (0.45f * alpha)); g.fillPath (vane, AffineTransform::translation (5, 7)); metal (vane, brass, alpha); edge (vane, alpha);
    }
    Path hub; hub.addEllipse (Rectangle<float> (74, 74).withCentre (c)); g.setColour (Colours::black.withAlpha (0.45f)); g.fillPath (hub, AffineTransform::translation (4, 6)); metal (hub, brass, 1); edge (hub, 1);
    Path cap; cap.addEllipse (Rectangle<float> (46, 46).withCentre (c)); metal (cap, alu, 1); edge (cap, 1);
    for (int i = 0; i < 3; ++i) { const auto s = Rectangle<float> (5, 5).withCentre (c.getPointOnCircumference (30, angle * MathConstants<float>::twoPi + MathConstants<float>::twoPi * (float) i / 3)); g.setColour (Colour (0xff2a1e10)); g.fillEllipse (s); g.setColour (Colours::white.withAlpha (0.35f)); g.drawEllipse (s, 0.6f); }

    art::piece (g, art::picture (artdata::pen_png, artdata::pen_pngSize), c);

    // The clear lid over it all: only its shine is seen.
    Path lid; lid.addEllipse (Rectangle<float> (480, 480).withCentre (c)); Graphics::ScopedSaveState keep (g); g.reduceClipRegion (lid);
    for (auto [x, w, a] : { std::tuple (-150.0f, 70.0f, 0.075f), std::tuple (-58.0f, 22.0f, 0.06f), std::tuple (190.0f, 40.0f, 0.04f) }) { Path p; p.addQuadrilateral (c.x + x + 130, c.y - 245, c.x + x + 130 + w, c.y - 245, c.x + x - 130 + w, c.y + 245, c.x + x - 130, c.y + 245); g.setColour (Colours::white.withAlpha (a)); g.fillPath (p); }
}

void SpeedView::paint (Graphics& g)
{
    const float v = processor.shownSpeed; const auto r = getLocalBounds().toFloat().reduced (10, 0); g.setFont (art::face (11, false, true)); g.setColour (art::cream.withAlpha (0.7f)); g.drawText ("Turning at", r, Justification::centredLeft);
    g.setFont (art::face (16, true)); g.setColour (art::gilt); g.drawText (String (std::abs (v), 2) + " rev/s", r, Justification::centredRight);
}

//==============================================================================
CrystalEditor::Control& CrystalEditor::add (Component* c, const char* label, Rectangle<int> labelArea, const char* tip)
{
    Control k; k.part.reset (c); k.label = label; k.labelArea = labelArea; c->setTitle (label); if (auto* t = dynamic_cast<SettableTooltipClient*> (c)) t->setTooltip (tip);
    content.addAndMakeVisible (c); controls.push_back (std::move (k)); return controls.back();
}
void CrystalEditor::knob (const char* id, const char* label, int x, int y, const char* tip)
{
    auto* s = new Slider (Slider::RotaryHorizontalVerticalDrag, Slider::TextBoxBelow); auto& k = add (s, label, { x - 50, y - 44, 100, 15 }, tip);
    s->setTextBoxStyle (Slider::TextBoxBelow, false, 70, 16); s->setBounds (x - 35, y - 28, 70, 72); k.slider = std::make_unique<State::SliderAttachment> (processor.state, id, *s);
}
void CrystalEditor::lever (const char* id, const char* label, int x, int y, int length, const char* tip)
{
    auto* s = new Slider (Slider::LinearHorizontal, Slider::TextBoxRight); auto& k = add (s, label, { x, y - 29, length, 15 }, tip);
    s->setTextBoxStyle (Slider::TextBoxRight, false, 44, 18); s->setBounds (x, y - 28, length + 48, 56); k.slider = std::make_unique<State::SliderAttachment> (processor.state, id, *s);
}
void CrystalEditor::menu (const char* id, const char* label, int x, int y, int w, const char* tip)
{
    auto* b = new ComboBox; auto& k = add (b, label, { x, y - 18, w, 15 }, tip); if (auto* p = dynamic_cast<AudioParameterChoice*> (processor.state.getParameter (id))) b->addItemList (p->choices, 1);
    b->setBounds (x, y, w, 24); k.box = std::make_unique<State::ComboBoxAttachment> (processor.state, id, *b);
}
void CrystalEditor::toggle (const char* id, const char* label, int x, int y, int w, const char* tip)
{
    auto* b = new ToggleButton (label); auto& k = add (b, label, {}, tip); b->setBounds (x, y - 9, w, 58); k.button = std::make_unique<State::ButtonAttachment> (processor.state, id, *b);
}

CrystalEditor::CrystalEditor (CrystalProcessor& p) : AudioProcessorEditor (p), sockets (p), lamps (p), drum (p), processor (p), speed (p)
{
    setLookAndFeel (&look); setOpaque (true); addAndMakeVisible (content); content.setInterceptsMouseClicks (false, true);
    content.addAndMakeVisible (sockets); sockets.setBounds (24, 62, 330, 490); content.addAndMakeVisible (lamps); lamps.setBounds (22, 70, 18, 472); content.addAndMakeVisible (drum); drum.setBounds (170, 55, 500, 500); content.addAndMakeVisible (speed); speed.setBounds (933, 207, 194, 36);

    lever ("speed", "Speed, turns a second", 706, 122, 190, "How fast the motor is asked to turn. Sync takes over from it.");
    lever ("inertia", "Inertia, seconds", 706, 178, 190, "How heavy the turning part is: how long it takes to reach its speed, and to run down.");
    knob ("torque", "Torque", 985, 136, "How hard the motor pulls"); knob ("friction", "Friction", 1050, 136, "How soon it slows down when the motor is off"); knob ("wobble", "Wobble", 1115, 136, "How unevenly it turns");
    toggle ("run", "Run", 700, 206, 100, "The motor. Switched off, the vane runs down by itself."); toggle ("brake", "Brake", 810, 206, 100, "Stops it quickly"); toggle ("reverse", "Reverse", 700, 262, 105, "Slows down, stops, and turns the other way"); toggle ("sync", "Sync", 810, 262, 100, "Keeps one turn to a number of beats of the song");
    menu ("beats", "Beats in a turn", 930, 282, 200, "With Sync on, how many beats one whole turn takes");
    menu ("law", "How they fade", 706, 398, 136, "Capacitive is how vanes behave. The others are smoother or plainer than the machine.");
    knob ("width", "Vane width", 905, 398, "How wide the turning vane is, in inputs. Wider, more inputs are heard together."); knob ("gap", "Vane gap", 1000, 398, "The space between the fixed vanes"); knob ("offset", "Rotor offset", 1095, 398, "Turns the vane by hand. With the motor stopped, a fader across all sixteen.");
    toggle ("wrap", "Wrap 16 to 1", 890, 464, 140, "The last source goes on round to the first inputs. The machine did not do this."); toggle ("reset", "Reset on play", 890, 508, 140, "Starts from the same place each time the song plays, so that every mixdown is alike");
    knob ("output", "Output", 1095, 507, "How loud it leaves, in decibels");

    const auto effect = [this] (int x, const char* depth, const char* depthName, const char* cycles, const char* phase, const char* tip) { knob (depth, depthName, x + 120, 624, tip); menu (cycles, "Times in a turn", x + 178, 622, 92, "How many times it goes round for one turn of the vane"); knob (phase, "Phase", x + 312, 624, "Where in the turn it starts"); };
    effect (52, "panDepth", "Depth", "panCycles", "panPhase", "How far the sound moves from side to side as the vane turns"); effect (421, "tremDepth", "Depth", "tremCycles", "tremPhase", "How much the loudness rises and falls as the vane turns"); effect (791, "vibDepth", "Sweep, ms", "vibCycles", "vibPhase", "How much the pitch bends as the vane turns");

    content.addAndMakeVisible (help); help.setBounds (1078, 8, 48, 26); help.setTooltip ("Opens the manual, a PDF"); help.onClick = [this] { openManual(); };
    content.addAndMakeVisible (about); about.setBounds (1132, 8, 54, 26); about.setTooltip ("What this is, whose idea it was, and where it was learned"); about.onClick = [this] { card.show(); };
    content.addChildComponent (card); card.setBounds (0, 0, place::width, place::height);
    setResizable (true, true); getConstrainer()->setFixedAspectRatio ((double) place::width / place::height); setResizeLimits (place::width * 2 / 3, place::height * 2 / 3, place::width * 2, place::height * 2); setSize (place::width, place::height);
}
File CrystalEditor::manualFor (const File& program)
{
    const String name ("Crystal Palace Manual.pdf"); for (auto& f : { program.getSiblingFile (name), program.getParentDirectory().getSiblingFile ("Resources").getChildFile (name) }) if (f.existsAsFile()) return f;
    return {};
}
void CrystalEditor::openManual()
{
    const auto f = manualFor (File::getSpecialLocation (File::currentExecutableFile));
    if (f == File() || ! f.startAsProcess()) AlertWindow::showMessageBoxAsync (MessageBoxIconType::InfoIcon, "Crystal Palace", "The manual could not be opened. It is \"Crystal Palace Manual.pdf\", which came with the plugin.");
}
void CrystalEditor::resized() { content.setBounds (0, 0, place::width, place::height); content.setTransform (AffineTransform::scale ((float) getWidth() / place::width)); }
void CrystalEditor::paint (Graphics& g)
{
    g.fillAll (Colours::black); g.addTransform (AffineTransform::scale ((float) getWidth() / place::width)); g.setImageResamplingQuality (Graphics::mediumResamplingQuality); backdrop.draw (g);
    g.setFont (art::face (18.5f, true)); art::gold (g, "Crystal Palace", { 16, 6, 300, 30 }, Justification::centredLeft); g.setFont (art::face (11.5f, false, true)); art::gold (g, "Sixteen sounds, one turning vane", { 660, 6, 400, 30 }, Justification::centredRight);
    g.setFont (art::face (13, true)); for (auto [t, x, y] : { std::tuple ("Motor", 710, 64), std::tuple ("Pickup", 710, 347), std::tuple ("Four outputs", 710, 463), std::tuple ("Pan", 74, 574), std::tuple ("Tremolo", 443, 574), std::tuple ("Vibrato", 812, 574) }) art::engraved (g, t, Rectangle<int> (x, y, 200, 18).toFloat(), Justification::centredLeft);
    g.setFont (art::face (11)); for (auto& c : controls) if (! c.labelArea.isEmpty()) art::engraved (g, c.label, c.labelArea.toFloat(), dynamic_cast<Slider*> (c.part.get()) != nullptr && static_cast<Slider*> (c.part.get())->isRotary() ? Justification::centred : Justification::centredLeft);
}
