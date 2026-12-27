#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "MasteringEngine.h"
#include "Presets.h"

class FelinoProcessor : public juce::AudioProcessor {
public:
    FelinoProcessor();
    const juce::String getName() const override { return "MASTERING FELINO"; }
    void prepareToPlay(double, int) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    bool supportsDoublePrecisionProcessing() const override { return true; }
    void processBlock(juce::AudioBuffer<float>& b, juce::MidiBuffer&) override { run(b); }
    void processBlock(juce::AudioBuffer<double>& b, juce::MidiBuffer&) override { run(b); }
    juce::AudioProcessorParameter* getBypassParameter() const override { return apvts.getParameter("bypass"); }
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    // gestor de presets (hilo de mensajes)
    static juce::File userFolder();
    juce::StringArray presetNames() const;
    bool loadPreset(const juce::String& name);
    bool savePreset(const juce::String& name);
    juce::String presetName() const { return apvts.state.getProperty("preset", "Music Master HD"); }
    bool presetModified() const;
    void setParam(const juce::String& id, float value);
    float value(const char* id) const { return apvts.getRawParameterValue(id)->load(); }

    juce::AudioProcessorValueTreeState apvts;
    felino::Engine engine;
    juce::AbstractFifo fifo{8192};
    std::array<float, 8192> fifoData{};
private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    felino::Settings settings() const;
    void remember();
    template <typename F> void run(juce::AudioBuffer<F>&);
};
