// Loads the built VST3 through JUCE's plugin host and exercises every input bus.
#include <juce_audio_processors/juce_audio_processors.h>
#include <cstdio>
using namespace juce;

static int failures = 0;
static void check (bool ok, const String& what)
{
    std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8());
    if (! ok) ++failures;
}

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI init;
    if (argc < 2) return 2;
    VST3PluginFormat format;
    OwnedArray<PluginDescription> found;
    format.findAllTypesForFile (found, String::fromUTF8 (argv[1]));
    check (found.size() == 1, "VST3 scans");
    if (found.isEmpty()) return 1;
    String error;
    auto plugin = format.createInstanceFromDescription (*found[0], 48000, 256, error);
    check (plugin != nullptr, "loads " + error);
    if (plugin == nullptr) return 1;

    check (plugin->getBusCount (true) == 16, "16 input buses, got " + String (plugin->getBusCount (true)));
    auto parameter = [&] (const String& name) -> AudioProcessorParameter*
    {
        for (auto* p : plugin->getParameters()) if (p->getName (64) == name) return p;
        check (false, "parameter missing: " + name);
        return nullptr;
    };
    auto set = [&] (const String& name, float v) { if (auto* p = parameter (name)) p->setValue (v); };

    {   // As a music program first puts it on a track: side-chains off, nothing touched.
        auto layout = plugin->getBusesLayout(); for (int n = 1; n < layout.inputBuses.size(); ++n) layout.inputBuses.getReference (n) = AudioChannelSet::disabled();
        plugin->releaseResources(); check (plugin->setBusesLayout (layout), "accepts side-chains that are off");
        plugin->setRateAndBufferSizeDetails (48000, 256); plugin->prepareToPlay (48000, 256); AudioBuffer<float> buffer (jmax (plugin->getTotalNumInputChannels(), 2), 256); MidiBuffer midi; double phase = 0;
        auto seconds = [&] (double t) { float l = 0, r = 0, gap = 0; for (int b = 0; b < (int) (t * 187.5); ++b) { buffer.clear(); for (int i = 0; i < 256; ++i) { const float v = 0.5f * (float) std::sin (phase += 0.05); buffer.setSample (0, i, v); buffer.setSample (1, i, v); } plugin->processBlock (buffer, midi); const float x = buffer.getMagnitude (0, 0, 256), y = buffer.getMagnitude (1, 0, 256); l = jmax (l, x); r = jmax (r, y); gap = jmax (gap, std::abs (x - y)); } return std::array<float, 3> { l, r, gap }; };
        auto got = seconds (3); check (std::abs (got[0] - 0.5f) < 0.01f && std::abs (got[1] - 0.5f) < 0.01f && got[2] < 0.001f, "a sound goes through unchanged: " + String (got[0], 3) + ", " + String (got[1], 3));
        set ("Pan Depth", 1); got = seconds (3); check (got[2] > 0.6f, "and circles once Pan is up: " + String (got[2], 3)); set ("Pan Depth", 0);
        set ("Patch 9", 1); float least = 1; for (int k = 0; k < 40; ++k) least = jmin (least, seconds (0.1)[0]); check (least < 0.001f, "socket 9, with nothing sent to it, is silent for half the turn"); set ("Patch 9", 0);
    }
    for (bool stereoAux : { false, true })
    {
        auto layout = plugin->getBusesLayout();
        for (int n = 1; n < layout.inputBuses.size(); ++n)
            layout.inputBuses.getReference (n) = stereoAux ? AudioChannelSet::stereo() : AudioChannelSet::mono();
        plugin->releaseResources();
        check (plugin->setBusesLayout (layout), stereoAux ? "accepts stereo side-chains" : "accepts mono side-chains");
        plugin->setRateAndBufferSizeDetails (48000, 256);
        plugin->prepareToPlay (48000, 256);

        AudioBuffer<float> buffer (jmax (plugin->getTotalNumInputChannels(), plugin->getTotalNumOutputChannels()), 256);
        MidiBuffer midi;
        auto settle = [&]
        {
            for (int block = 0; block < 100; ++block)
            {
                for (int n = 0; n < plugin->getBusCount (true); ++n)
                {
                    auto bus = plugin->getBusBuffer (buffer, true, n);
                    for (int c = 0; c < bus.getNumChannels(); ++c)
                        FloatVectorOperations::fill (bus.getWritePointer (c), 0.05f * (float) (n + 1), 256);
                }
                plugin->processBlock (buffer, midi);
            }
            return buffer.getSample (0, 255);
        };

        set ("Run", 0); set ("Brake", 1);
        for (int n = 1; n <= 16; ++n) set ("Patch " + String (n), 1);
        set ("Reset on Play", 0);
        // Let the rotor stop, then find where it is parked by its output.
        const float parked = settle() / 0.05f - 1.0f;
        bool separate = true;
        String seen;
        for (int n = 0; n < 16; ++n)
        {
            set ("Rotor Offset", (float) n / 16.0f);
            const float got = settle() / 0.05f - 1.0f;
            seen << String (got, 2) << " ";
            const float want = std::fmod (parked + (float) n, 16.0f);
            // Between 16 and 1 the blend is not a simple count, so skip that wrap.
            if (want <= 15.0f && std::abs (got - want) > 0.05f) separate = false;
        }
        check (separate, "each bus arrives on its own input: " + seen);

        for (int n = 1; n <= 16; ++n) set ("Patch " + String (n), n == 1 || n == 8 ? 1.0f : 0.0f);
        set ("Rotor Offset", 4.0f / 16); const float five = settle();
        set ("Rotor Offset", 11.0f / 16); const float twelve = settle();
        check (std::abs (five - 0.05f) < 0.001f && std::abs (twelve - 0.4f) < 0.001f, "normalling: input 5 hears 1, input 12 hears 8");
        set ("Rotor Offset", 0);
    }

    MemoryBlock saved;
    set ("Vane Gap", 0.5f);
    plugin->getStateInformation (saved);
    set ("Vane Gap", 0.0f);
    plugin->setStateInformation (saved.getData(), (int) saved.getSize());
    if (auto* p = parameter ("Vane Gap")) check (std::abs (p->getValue() - 0.5f) < 0.01f, "state saves and restores");
    plugin->releaseResources();
    std::printf ("\n%d failure(s)\n", failures);
    return failures != 0;
}
