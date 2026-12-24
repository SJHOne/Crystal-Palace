// Renders the editor to a PNG and reports processing cost. Usage: ui_snapshot out.png
#include "../plugin/Processor.h"
#include <cstdio>
using namespace juce;
AudioProcessor* JUCE_CALLTYPE createPluginFilter();

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI init;
    std::unique_ptr<AudioProcessor> base (createPluginFilter());
    auto& p = static_cast<CrystalProcessor&> (*base);
    auto set = [&] (const char* id, float v) { p.state.getParameter (id)->setValueNotifyingHost (v); };
    for (auto* id : { "patch4", "patch8", "patch13" }) set (id, 1);
    set ("panDepth", 1); set ("tremDepth", 0.5f); set ("vibDepth", 0.2f);
    p.enableAllBuses();
    p.setRateAndBufferSizeDetails (48000, 256);
    p.prepareToPlay (48000, 256);
    AudioBuffer<float> b (jmax (p.getTotalNumInputChannels(), 2), 256);
    MidiBuffer m;
    const int blocks = 48000 * 20 / 256;
    const auto t0 = Time::getMillisecondCounterHiRes();
    for (int i = 0; i < blocks; ++i) { b.clear(); b.setSample (0, 0, 1); p.processBlock (b, m); }
    std::printf ("CPU: %.2f%% of one core at 48 kHz\n", (Time::getMillisecondCounterHiRes() - t0) / 20000 * 100);
    if (argc > 1)
    {
        std::unique_ptr<AudioProcessorEditor> e (p.createEditor());
        auto image = e->createComponentSnapshot (e->getLocalBounds());
        File f (File::getCurrentWorkingDirectory().getChildFile (String::fromUTF8 (argv[1])));
        f.deleteFile();
        FileOutputStream out (f);
        PNGImageFormat().writeImageToStream (image, out);
    }
    return 0;
}
