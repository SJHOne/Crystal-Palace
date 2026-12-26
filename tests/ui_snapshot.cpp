// Tries the window, and reports processing cost. With a name, also renders the window to a PNG: ui_snapshot [out.png [width [fast|about]]]
#include "../plugin/Editor.h"
#include <cstdio>
#include <set>
using namespace juce;
AudioProcessor* JUCE_CALLTYPE createPluginFilter();
static int failures = 0;
static void check (bool ok, const String& what) { std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8()); if (! ok) ++failures; }

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI init;
    std::unique_ptr<AudioProcessor> base (createPluginFilter());
    auto& p = static_cast<CrystalProcessor&> (*base);
    auto set = [&] (const String& id, float v) { p.state.getParameter (id)->setValueNotifyingHost (v); };
    auto on = [&] (int n) { return p.state.getRawParameterValue ("patch" + String (n))->load() > 0.5f; };
    std::unique_ptr<AudioProcessorEditor> e (p.createEditor()); auto& w = static_cast<CrystalEditor&> (*e);
    auto click = [&] (Component& c, Point<float> at) { const auto t = Time::getCurrentTime(); c.mouseDown (MouseEvent (Desktop::getInstance().getMainMouseSource(), at, ModifierKeys::leftButtonModifier, 1, 0, 0, 0, 0, &c, &c, t, at, t, 1, false)); };

    bool right = true;
    for (int n = 1; n <= 16; ++n) { const bool was = on (n); const auto at = place::socket (n - 1) - w.sockets.getPosition().toFloat(); right = right && w.sockets.hitTest ((int) at.x, (int) at.y); click (w.sockets, at); right = right && on (n) != was; click (w.sockets, at); right = right && on (n) == was; }
    check (right, "each socket plugs and unplugs its own input"); right = true;
    for (int n = 1; n <= 16; ++n) { const bool was = on (n); const auto at = w.drum.getLocalBounds().toFloat().getCentre().getPointOnCircumference (180, MathConstants<float>::twoPi * (float) (n - 1) / 16); click (w.drum, at); right = right && on (n) != was; click (w.drum, at); right = right && on (n) == was; }
    check (right, "and so does each vane"); click (w.drum, w.drum.getLocalBounds().toFloat().getCentre()); right = on (1); for (int n = 2; n <= 16; ++n) right = right && ! on (n); check (right, "the middle of the drum does nothing");
    std::set<String> shown; std::function<void (Component&)> look = [&] (Component& c) { if (c.getTitle().isNotEmpty() && (dynamic_cast<Slider*> (&c) || dynamic_cast<ComboBox*> (&c) || dynamic_cast<ToggleButton*> (&c))) shown.insert (c.getTitle() + String (c.getX()) + "," + String (c.getY())); for (auto* k : c.getChildren()) look (*k); }; look (w);
    check (shown.size() == p.state.processor.getParameters().size() - 32u, "every setting but the sixteen patches and trims has a control: " + String (shown.size()));

    auto& a = w.card; check (! a.isVisible(), "the About card is away at first"); w.about.onClick(); check (a.isVisible(), "About shows it"); check (a.keyPressed (KeyPress (KeyPress::spaceKey)) && a.isVisible(), "other keys stay with it"); a.keyPressed (KeyPress (KeyPress::escapeKey)); check (! a.isVisible(), "Escape puts it away");
    right = a.links.size() == 2; for (auto* l : a.links) right = right && l->address.isWellFormed() && l->address.toString (false).startsWith ("https://"); check (right, "its sources can be opened");
    const auto built = File::getSpecialLocation (File::currentExecutableFile).getParentDirectory().getParentDirectory().getSiblingFile ("CrystalPalace_artefacts").getChildFile ("Release");
    for (auto* n : { "VST3/Crystal Palace.vst3/Contents/x86_64-win/Crystal Palace.vst3", "Standalone/Crystal Palace.exe" }) check (CrystalEditor::manualFor (built.getChildFile (n)).getSize() > 100000, "the manual is found from " + String (n)); check (CrystalEditor::manualFor (File ("C:\\nowhere\\x.exe")) == File() && w.help.onClick != nullptr, "its absence is noticed, and Help is there");

    for (auto* id : { "patch4", "patch8", "patch13" }) set (id, 1);
    set ("panDepth", 1); set ("tremDepth", 0.5f); set ("vibDepth", 0.2f); const String how (argc > 3 ? argv[3] : ""); if (how == "fast") set ("speed", 0.9f);
    p.enableAllBuses();
    p.setRateAndBufferSizeDetails (48000, 256);
    p.prepareToPlay (48000, 256);
    AudioBuffer<float> b (jmax (p.getTotalNumInputChannels(), 2), 256);
    MidiBuffer m;
    const int blocks = 48000 * 20 / 256;
    const auto t0 = Time::getMillisecondCounterHiRes();
    for (int i = 0; i < blocks; ++i) { b.clear(); b.setSample (0, 0, 1); p.processBlock (b, m); }
    std::printf ("CPU: %.2f%% of one core at 48 kHz\n", (Time::getMillisecondCounterHiRes() - t0) / 20000 * 100);

    e.reset(); e.reset (p.createEditor()); auto& drum = static_cast<CrystalEditor&> (*e).drum;                   // opened again, it shows what was set
    if (argc > 2) { const int wide = String (argv[2]).getIntValue(); e->setSize (wide, wide * place::height / place::width); }

    { Image i (Image::ARGB, 500, 500, true); Graphics g (i); const auto from = Time::getMillisecondCounterHiRes(); for (int k = 0; k < 40; ++k) drum.paintEntireComponent (g, true); std::printf ("The drum takes %.1f ms to draw\n", (Time::getMillisecondCounterHiRes() - from) / 40); }
    if (how == "about") static_cast<CrystalEditor&> (*e).card.show();
    if (argc > 1)
    {
        auto image = e->createComponentSnapshot (e->getLocalBounds());
        File f (File::getCurrentWorkingDirectory().getChildFile (String::fromUTF8 (argv[1])));
        f.deleteFile();
        FileOutputStream out (f);
        PNGImageFormat().writeImageToStream (image, out);
    }
    e.reset(); std::printf ("%d failure(s)\n", failures); return failures != 0;
}
