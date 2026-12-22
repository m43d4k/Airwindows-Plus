#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine.h"

class Processor final : public juce::AudioProcessor
{
public:
    Processor();
    const juce::String getName() const override { return JucePlugin_Name; }
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    bool supportsDoublePrecisionProcessing() const override { return true; }
    void prepareToPlay(double, int) override;
    void releaseResources() override {}
    void reset() override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlock(juce::AudioBuffer<double>&, juce::MidiBuffer&) override;
    juce::AudioProcessorParameter* getBypassParameter() const override { return bypass; }

    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;

    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    Engine::MeterReadings takeReadings() { return engine.takeReadings(); }
    float reductionDb() const { return engine.reductionDb(); }
    void resetMeter() { engine.resetMeter(); }
    juce::AudioProcessorValueTreeState parameters;

private:
    Engine::Settings settings() const;
    Engine engine;
    const std::atomic<float>* input = parameters.getRawParameterValue("inputGain");
    const std::atomic<float>* mix = parameters.getRawParameterValue("mix");
    const std::atomic<float>* automatic = parameters.getRawParameterValue("autoGain");
    juce::RangedAudioParameter* bypass = parameters.getParameter("bypass");
    const std::atomic<float>* delta = parameters.getRawParameterValue("delta");
};
