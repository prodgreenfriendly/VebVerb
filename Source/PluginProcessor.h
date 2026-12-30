#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "ReverbEngine.h"

class VebVerbProcessor : public juce::AudioProcessor
{
public:
    VebVerbProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override { engine.reset(); }
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "VebVerb"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override;
    juce::AudioProcessorParameter* getBypassParameter() const override;
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    veb::Params readParams() const;

    // Presets: primero los de fabrica y despues los archivos .vebpreset del usuario
    static juce::File presetFolder();
    juce::StringArray factoryNames() const;
    juce::Array<juce::File> userPresets() const;
    void loadFactory (int index);
    bool loadPreset (const juce::File&);
    bool savePreset (const juce::File&);
    void stepPreset (int direction);
    juce::String presetName() const { return apvts.state.getProperty ("preset", "Default").toString(); }

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float> outputLevel { 0.0f };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void setValue (const char* id, float value);
    void resetToDefaults();
    veb::Engine engine;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VebVerbProcessor)
};
