#include "Processor.h"
#include "Editor.h"
using namespace juce;
using crystal::numInputs;

static const std::array<float, 9> beatsPerRev { 0.5f, 1, 2, 3, 4, 8, 16, 32, 64 };
static const std::array<int, 5> cycleChoices { 1, 2, 4, 8, 16 };

AudioProcessor::BusesProperties CrystalProcessor::makeBuses()
{
    // Input 1 is the insert itself, stereo so that it can sit on a stereo
    // channel and pan. The other fifteen are mono side-chains.
    auto b = BusesProperties()
                 .withOutput ("Output", AudioChannelSet::stereo())
                 .withInput ("Input 1", AudioChannelSet::stereo());
    for (int n = 2; n <= numInputs; ++n)
        b = b.withInput ("Input " + String (n), AudioChannelSet::mono());
    return b;
}

static AudioProcessorValueTreeState::ParameterLayout makeParameters()
{
    AudioProcessorValueTreeState::ParameterLayout layout;
    auto number = [&] (const char* id, const char* name, float lo, float hi, float def, const char* unit = "", float centre = 0, int places = 2)
    {
        NormalisableRange<float> r (lo, hi);
        if (centre > 0) r.setSkewForCentre (centre);
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID (id, 1), name, r, def,
            AudioParameterFloatAttributes().withLabel (unit)
                .withStringFromValueFunction ([places] (float v, int) { return String (v, places); })));
    };
    auto toggle = [&] (const String& id, const String& name, bool def)
    { layout.add (std::make_unique<AudioParameterBool> (ParameterID (id, 1), name, def)); };
    auto choice = [&] (const char* id, const char* name, StringArray items, int def)
    { layout.add (std::make_unique<AudioParameterChoice> (ParameterID (id, 1), name, items, def)); };

    number ("speed", "Speed", 0.01f, 30, 0.5f, "rev/s", 1);
    number ("inertia", "Inertia", 0.05f, 10, 1, "s", 1);
    number ("torque", "Torque", 0.1f, 100, 20, "", 5);
    number ("friction", "Friction", 0, 1, 0.2f);
    number ("wobble", "Wobble", 0, 1, 0.1f);
    toggle ("run", "Run", true);
    toggle ("brake", "Brake", false);
    toggle ("reverse", "Reverse", false);
    toggle ("sync", "Tempo Sync", false);
    choice ("beats", "Beats per Rev", { "1/2", "1", "2", "3", "4", "8", "16", "32", "64" }, 4);
    toggle ("reset", "Reset on Play", true);
    number ("offset", "Rotor Offset", 0, 16, 0, "inputs");

    choice ("law", "Fade Law", { "Capacitive", "Equal Power", "Linear" }, 0);
    number ("width", "Vane Width", 0.25f, 2, 1);
    number ("gap", "Vane Gap", 0, 0.8f, 0.1f);
    toggle ("wrap", "Wrap 16 to 1", false);

    const StringArray cycles { "1", "2", "4", "8", "16" };
    number ("panDepth", "Pan Depth", 0, 1, 0);
    choice ("panCycles", "Pan Cycles", cycles, 0);
    number ("panPhase", "Pan Phase", 0, 1, 0);
    number ("tremDepth", "Tremolo Depth", 0, 1, 0);
    choice ("tremCycles", "Tremolo Cycles", cycles, 2);
    number ("tremPhase", "Tremolo Phase", 0, 1, 0);
    number ("vibDepth", "Vibrato Sweep", 0, crystal::Engine::maxSweepMs, 0, "ms", 2);
    choice ("vibCycles", "Vibrato Cycles", cycles, 0);
    number ("vibPhase", "Vibrato Phase", 0, 1, 0);
    number ("output", "Output", -24, 12, 0, "dB", 0, 1);

    for (int n = 1; n <= numInputs; ++n)
    {
        toggle ("patch" + String (n), "Patch " + String (n), n == 1);
        const auto id = "trim" + String (n), name = "Trim " + String (n);
        number (id.toRawUTF8(), name.toRawUTF8(), -24, 12, 0, "dB", 0, 1);
    }
    return layout;
}

CrystalProcessor::CrystalProcessor()
    : AudioProcessor (makeBuses()), state (*this, nullptr, "CrystalPalace", makeParameters())
{
    for (size_t n = 0; n < numInputs; ++n)
    {
        patchValues[n] = state.getRawParameterValue ("patch" + String (n + 1));
        trimValues[n] = state.getRawParameterValue ("trim" + String (n + 1));
    }
}

bool CrystalProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    if (l.getMainOutputChannelSet() != AudioChannelSet::stereo()) return false;
    for (int n = 0; n < l.inputBuses.size(); ++n)
    {
        const auto& s = l.inputBuses.getReference (n);
        if (s != AudioChannelSet::mono() && s != AudioChannelSet::stereo() && ! (n > 0 && s.isDisabled()))
            return false;
    }
    return true;
}

void CrystalProcessor::prepareToPlay (double sampleRate, int maxBlock)
{
    mono.setSize (numInputs, jmax (1, maxBlock));
    engine.prepare (sampleRate);
}

crystal::Params CrystalProcessor::readParams() const
{
    crystal::Params p;
    for (size_t n = 0; n < numInputs; ++n)
    {
        p.patched[n] = patchValues[n]->load() > 0.5f;
        p.trim[n] = Decibels::decibelsToGain (trimValues[n]->load());
    }
    p.wrap = value ("wrap") > 0.5f;
    p.law = (crystal::FadeLaw) (int) value ("law");
    p.vaneWidth = value ("width");
    p.gap = value ("gap");
    p.offset = value ("offset");
    p.motor.speed = value ("speed") * (value ("reverse") > 0.5f ? -1.0f : 1.0f);
    p.motor.inertia = value ("inertia");
    p.motor.torque = value ("torque");
    p.motor.friction = value ("friction");
    p.motor.wobble = value ("wobble");
    p.motor.run = value ("run") > 0.5f;
    p.motor.brake = value ("brake") > 0.5f;
    p.beatsPerRev = value ("sync") > 0.5f ? beatsPerRev[(size_t) value ("beats")] : 0.0f;
    p.pan     = { value ("panDepth"),  cycleChoices[(size_t) value ("panCycles")],  value ("panPhase") };
    p.tremolo = { value ("tremDepth"), cycleChoices[(size_t) value ("tremCycles")], value ("tremPhase") };
    p.vibrato = { value ("vibDepth"),  cycleChoices[(size_t) value ("vibCycles")],  value ("vibPhase") };
    p.output = Decibels::decibelsToGain (value ("output"));
    return p;
}

void CrystalProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;
    const int total = buffer.getNumSamples();
    const auto params = readParams();
    const bool resetOnPlay = value ("reset") > 0.5f;

    crystal::Transport transport;
    if (auto* head = getPlayHead())
        if (auto position = head->getPosition())
        {
            transport.bpm = jmax (1.0, position->getBpm().orFallback (120.0));
            if (auto ppq = position->getPpqPosition())
            {
                transport.ppq = *ppq;
                transport.playing = position->getIsPlaying();
            }
        }

    auto out = getBusBuffer (buffer, false, 0);
    // Work in pieces in case the host exceeds the block size it promised.
    for (int start = 0; start < total;)
    {
        const int count = jmin (total - start, mono.getNumSamples());
        const float* in[numInputs] {};
        for (int n = 0; n < jmin (numInputs, getBusCount (true)); ++n)
        {
            const auto bus = getBusBuffer (buffer, true, n);
            const int channels = bus.getNumChannels();
            if (channels == 0) continue;
            mono.copyFrom (n, 0, bus, 0, start, count);
            if (channels > 1)
            {
                mono.addFrom (n, 0, bus, 1, start, count);
                mono.applyGain (n, 0, count, 0.5f);
            }
            in[n] = mono.getReadPointer (n);
            const float peak = mono.getMagnitude (n, 0, count); auto& most = arrived[(size_t) n]; if (peak > most.load()) most = peak;
        }
        engine.process (in, out.getWritePointer (0, start), out.getWritePointer (1, start),
                        count, params, transport, resetOnPlay);
        transport.ppq += count * transport.bpm / (60.0 * getSampleRate());
        start += count;
    }

    shownAngle = (float) engine.pickupAngle();
    shownSpeed = (float) engine.motor.velocity;
}

void CrystalProcessor::getStateInformation (MemoryBlock& block)
{
    if (auto xml = state.copyState().createXml()) copyXmlToBinary (*xml, block);
}

void CrystalProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (state.state.getType())) state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* CrystalProcessor::createEditor() { return new CrystalEditor (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new CrystalProcessor(); }
