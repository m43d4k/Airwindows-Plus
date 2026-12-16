#include "Processor.h"

namespace
{
juce::AudioProcessorValueTreeState::ParameterLayout parameterLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add(std::make_unique<AudioParameterFloat>(
        ParameterID{"inputGain", 1}, "Input Gain", NormalisableRange<float>{-24, 24, 0.1f},
        0.0f, AudioParameterFloatAttributes().withLabel("dB")));
    layout.add(std::make_unique<AudioParameterFloat>(
        ParameterID{"mix", 1}, "Dry/Wet", NormalisableRange<float>{0, 100, 0.1f},
        100.0f, AudioParameterFloatAttributes().withLabel("%")));
    layout.add(std::make_unique<AudioParameterBool>(ParameterID{"autoGain", 1}, "Auto Gain", false));
    layout.add(std::make_unique<AudioParameterBool>(ParameterID{"bypass", 1}, "Bypass", false));
    layout.add(std::make_unique<AudioParameterBool>(ParameterID{"delta", 1}, "Delta", false));
    return layout;
}
}

Processor::Processor()
    : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true)
                                     .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      parameters(*this, nullptr, "ClipOnly2Plus", parameterLayout())
{
    setLatencySamples(1);
}

bool Processor::isBusesLayoutSupported(const BusesLayout& layout) const
{
    const auto channels = layout.getMainInputChannelSet();
    return channels == layout.getMainOutputChannelSet()
        && (channels == juce::AudioChannelSet::mono() || channels == juce::AudioChannelSet::stereo());
}

Engine::Settings Processor::settings() const
{
    // Restore exact unity after the host's normalised 0.1 dB step conversion.
    const float decibels = std::round(input->load() * 10.0f) / 10.0f;
    return {decibels, mix->load(), automatic->load() >= 0.5f,
            bypass->getValue() >= 0.5f, delta->load() >= 0.5f};
}

void Processor::prepareToPlay(double rate, int)
{
    engine.prepare(rate, settings());
}

void Processor::reset()
{
    engine.prepare(getSampleRate(), settings());
}

void Processor::processBlock(juce::AudioBuffer<float>& audio, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    engine.process(audio.getArrayOfWritePointers(), audio.getNumChannels(), audio.getNumSamples(), settings());
}

void Processor::processBlock(juce::AudioBuffer<double>& audio, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    engine.process(audio.getArrayOfWritePointers(), audio.getNumChannels(), audio.getNumSamples(), settings());
}

void Processor::getStateInformation(juce::MemoryBlock& data)
{
    auto xml = parameters.copyState().createXml();
    copyXmlToBinary(*xml, data);
}

void Processor::setStateInformation(const void* data, int bytes)
{
    auto xml = getXmlFromBinary(data, bytes);
    if (xml && xml->hasTagName(parameters.state.getType().toString()))
    {
        auto state = juce::ValueTree::fromXml(*xml);
        if (!state.getChildWithProperty("id", "delta").isValid())
            state.appendChild(juce::ValueTree("PARAM", {{"id", "delta"}, {"value", 0.0f}}), nullptr);
        parameters.replaceState(state);
        resetMeter();
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new Processor();
}
