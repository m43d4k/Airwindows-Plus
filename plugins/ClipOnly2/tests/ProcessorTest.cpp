#include "Processor.h"
#include <iostream>

template <typename Sample>
bool check(double rate)
{
    Processor processor;
    processor.prepareToPlay(rate, 8);
    juce::MidiBuffer midi;
    juce::AudioBuffer<Sample> audio(2, 8);
    audio.clear();
    audio.setSample(0, 7, 0.5);
    audio.setSample(1, 7, -0.5);
    processor.processBlock(audio, midi);
    if (processor.getLatencySamples() != 1 || audio.getMagnitude(0, 8) != 0)
        return false;

    audio.clear();
    audio.setSample(0, 2, 2);
    processor.processBlock(audio, midi);
    return audio.getSample(0, 0) == 0.5 && audio.getSample(1, 0) == -0.5
        && std::abs(audio.getSample(0, 3) - 0.7058208) < 1e-6
        && audio.getSample(1, 3) == 0 && processor.reductionDb() < 0;
}

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    for (double rate : {44100, 48000, 96000, 192000})
        if (!check<float>(rate) || !check<double>(rate))
        {
            std::cerr << "ClipOnly2 processing or latency mismatch at " << rate << " Hz\n";
            return 1;
        }
}
