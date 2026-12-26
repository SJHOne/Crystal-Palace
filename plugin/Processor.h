#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine.h"

class CrystalProcessor : public juce::AudioProcessor
{
public:
    CrystalProcessor();

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Crystal Palace"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    crystal::Params readParams() const;

    juce::AudioProcessorValueTreeState state;
    std::atomic<float> shownAngle { 0 }, shownSpeed { 0 };
    /** The loudest that has arrived at each input since the window last looked, whether or not it is plugged in. The window sets it back to 0. */
    std::array<std::atomic<float>, crystal::numInputs> arrived {};

private:
    static BusesProperties makeBuses();
    float value (const char* id) const { return state.getRawParameterValue (id)->load(); }

    crystal::Engine engine;
    juce::AudioBuffer<float> mono;
    std::array<std::atomic<float>*, crystal::numInputs> patchValues {}, trimValues {};
};
