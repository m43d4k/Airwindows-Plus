#include "Processor.h"
#include <iostream>
#include <stdexcept>
#include <string>
#include <type_traits>

namespace
{
void require(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

void set(Processor& processor, const char* id, float value)
{
    auto* parameter = processor.parameters.getParameter(id);
    require(parameter != nullptr, id);
    parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
}

template <typename Sample>
void checkReference(double rate)
{
    // Captured from Airwindows ClipOnly2Proc.cpp at 6d87013e5091dbc907af7d62ab9451c0afb44b6e.
    // The upstream float path rounds intermediate samples differently from the double path.
    Sample signal[] {0, 0.25, 0.9549, 0.955, 1.25, 6, 0.125, -0.75, -1.5, -6, -0.5, 2, -5, 5, 0, 0};
    constexpr float expected32[] {
        0, 0, 0.25f, 0.954900026f, 0.954974592f, 0.954988956f, 0.738435149f, 0.125f,
        -0.75f, -0.915462017f, -0.8362782f, -0.5f, -0.337838411f, -0.575712264f, 0.705820799f, 0};
    constexpr double expected64[] {
        0, 0, 0.25, 0.9549, 0.95497457292822852, 0.95498895344053802, 0.73843515000000004, 0.125,
        -0.75, -0.91546201733719001, -0.8362782, -0.5, -0.33783839999999998, -0.57571228478347725,
        0.7058208, 0};

    Engine engine;
    engine.prepare(rate, {});
    Sample* first[] {signal};
    Sample* rest[] {signal + 5};
    engine.process(first, 1, 5, {});
    static_assert(std::size(signal) == std::size(expected32) && std::size(signal) == std::size(expected64));
    engine.process(rest, 1, std::size(signal) - 5, {});
    for (std::size_t i = 0; i < std::size(signal); ++i)
    {
        const auto expected = std::is_same_v<Sample, float> ? expected32[i] : expected64[i];
        if (signal[i] != expected)
            throw std::runtime_error("Airwindows mismatch at sample " + std::to_string(i));
    }
}

template <typename Sample>
void checkLatencyAndMeter(double rate)
{
    Processor processor;
    processor.prepareToPlay(rate, 8);
    juce::MidiBuffer midi;
    juce::AudioBuffer<Sample> audio(2, 8);
    audio.clear();
    audio.setSample(0, 7, 0.5);
    audio.setSample(1, 7, -0.5);
    processor.processBlock(audio, midi);
    require(processor.getLatencySamples() == 1 && audio.getMagnitude(0, 8) == 0,
            "Reported or actual latency");

    audio.clear();
    processor.processBlock(audio, midi);
    require(audio.getSample(0, 0) == 0.5 && audio.getSample(1, 0) == -0.5
            && processor.reductionDb() == 0, "Unclipped impulse across blocks");

    for (int offset : {2, 7})
    {
        audio.clear();
        audio.setSample(0, offset, 1);
        audio.setSample(1, offset, -2);
        processor.processBlock(audio, midi);
        if (offset == 7)
        {
            require(processor.reductionDb() == 0, "Meter updated before delayed output");
            audio.clear();
            processor.processBlock(audio, midi);
        }
        const int output = (offset + 1) % 8;
        require(std::abs(audio.getSample(0, output) - 0.7058208) < 1e-6
                && std::abs(audio.getSample(1, output) + 0.7058208) < 1e-6, "Stereo clipping");
        const float held = processor.reductionDb();
        require(std::abs(held - 20 * std::log10(0.7058208 / 2)) < 1e-5, "Stereo peak reduction");
        processor.prepareToPlay(rate, 8);
        require(processor.reductionDb() == held, "Meter hold on reinitialisation");
        auto impulse = [&] {
            audio.clear();
            audio.setSample(0, 0, 4);
            processor.processBlock(audio, midi);
        };
        set(processor, "bypass", 1);
        impulse();
        require(processor.reductionDb() == held, "Meter hold during bypass");
        set(processor, "bypass", 0);
        set(processor, "mix", 0);
        impulse();
        require(processor.reductionDb() == held, "Meter hold while dry");
        set(processor, "mix", 100);
        impulse();
        require(processor.reductionDb() < held, "Meter did not resume");
        processor.resetMeter();
        require(processor.reductionDb() == 0, "Meter reset");
        processor.prepareToPlay(rate, 8);
    }
}

template <typename Sample>
void checkRouting(double rate)
{
    Processor processor;
    juce::MidiBuffer midi;
    juce::AudioBuffer<Sample> audio(2, 2);
    const double gain = std::pow(10.0, 6.0 / 20);
    set(processor, "inputGain", 6);
    auto check = [&](bool automatic, float mix, bool delta, bool bypass) {
        set(processor, "autoGain", automatic);
        set(processor, "mix", mix);
        set(processor, "delta", delta);
        set(processor, "bypass", bypass);
        processor.prepareToPlay(rate, 2);
        processor.resetMeter();
        audio.clear();
        audio.setSample(0, 1, 1);
        processor.processBlock(audio, midi);
        require(audio.getMagnitude(0, 2) == 0, "Routing latency");
        audio.clear();
        processor.processBlock(audio, midi);

        const double wet = automatic ? 0.7058208 / gain : 0.7058208;
        const double mixed = 1 + (wet - 1) * mix / 100;
        const double expected = bypass ? 1 : delta ? gain - 0.7058208 : mixed;
        const double reduction = bypass || mix == 0 ? 0 : 20 * std::log10(0.7058208 / gain);
        if (!(std::abs(audio.getSample(0, 0) - expected) < 1e-6 && audio.getSample(1, 0) == 0
              && std::abs(processor.reductionDb() - reduction) < 1e-5))
            throw std::runtime_error("Routing or meter mismatch, Auto Gain=" + std::to_string(automatic)
                                     + ", mix=" + std::to_string(mix) + ", Delta=" + std::to_string(delta)
                                     + ", bypass=" + std::to_string(bypass));
    };

    for (bool automatic : {false, true})
        for (float mix : {0.0f, 50.0f, 100.0f})
            for (bool delta : {false, true})
                for (bool bypass : {false, true})
                    check(automatic, mix, delta, bypass);
}

template <typename Sample>
void checkGainRamp(double rate)
{
    const int frames = static_cast<int>(std::round(rate * 0.010));
    for (bool automatic : {false, true})
    {
        Engine engine;
        Engine::Settings settings {0, 100, automatic};
        engine.prepare(rate, settings);
        settings.inputDb = 6;
        for (int i = 0; i <= frames + 1; ++i)
        {
            Sample sample = 0.125;
            Sample* mono[] {&sample};
            engine.process(mono, 1, 1, settings);
            const double db = automatic ? 0 : 6.0 * std::min(i, frames) / frames;
            const double expected = i == 0 ? 0 : 0.125 * std::pow(10.0, db / 20);
            require(std::abs(sample - expected) < 1e-7, "10 ms ramp or Auto Gain alignment");
        }
    }
}

void checkState()
{
    Processor processor;
    auto value = [&](const char* id) {
        auto* parameter = processor.parameters.getRawParameterValue(id);
        require(parameter != nullptr, id);
        return parameter->load();
    };
    require(value("autoGain") == 1, "Auto Gain default");
    set(processor, "inputGain", 6);
    set(processor, "mix", 50);
    set(processor, "autoGain", 0);
    set(processor, "bypass", 1);
    set(processor, "delta", 1);
    // Compare the actual snapped parameter values across the round trip.
    const float savedGain = value("inputGain");
    const float savedMix = value("mix");
    require(std::abs(savedGain - 6) < 1e-5 && std::abs(savedMix - 50) < 1e-5, "Gain and mix setup");
    juce::MemoryBlock data;
    processor.getStateInformation(data);

    set(processor, "inputGain", 0);
    set(processor, "mix", 100);
    set(processor, "autoGain", 1);
    set(processor, "bypass", 0);
    set(processor, "delta", 0);
    processor.prepareToPlay(48000, 2);
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> audio(2, 2);
    audio.clear();
    audio.setSample(0, 0, 2);
    processor.processBlock(audio, midi);
    require(processor.reductionDb() < 0, "Meter before restore");
    processor.setStateInformation(data.getData(), static_cast<int>(data.getSize()));
    auto expectValue = [&](const char* id, float expected) {
        const float actual = value(id);
        if (actual != expected)
            throw std::runtime_error(std::string("Restored ") + id + " = " + std::to_string(actual)
                                     + ", expected " + std::to_string(expected));
    };
    expectValue("inputGain", savedGain);
    expectValue("mix", savedMix);
    expectValue("autoGain", 0);
    expectValue("bypass", 1);
    expectValue("delta", 1);
    require(processor.reductionDb() == 0, "Meter reset on restore");

    auto xml = juce::AudioProcessor::getXmlFromBinary(data.getData(), static_cast<int>(data.getSize()));
    require(xml && xml->hasTagName("ClipOnly2Plus"), "State format");
    auto* delta = xml->getChildByAttribute("id", "delta");
    require(delta != nullptr, "Missing saved Delta");
    xml->removeChildElement(delta, true);
    juce::AudioProcessor::copyXmlToBinary(*xml, data);
    processor.setStateInformation(data.getData(), static_cast<int>(data.getSize()));
    require(value("delta") == 0 && value("mix") == savedMix, "Legacy state without Delta");
}

template <typename Sample>
void checkLiveMeters(double rate)
{
    Engine engine;
    Engine::Settings settings {6, 100, true, false, true};
    engine.prepare(rate, settings);
    Sample left[] {0.25, 0}, right[] {-1, 0};
    Sample* first[] {left, right};
    Sample* rest[] {left + 1, right + 1};
    engine.process(first, 2, 1, settings);
    engine.process(rest, 2, 1, settings);
    const auto readings = engine.takeReadings();
    const double gain = std::pow(10.0, 6.0 / 20);
    require(std::abs(readings.peaks[0] - gain * 0.25) < 1e-6
            && std::abs(readings.peaks[1] - gain) < 1e-6, "Independent post-gain peaks");
    require(std::abs(readings.ratio - 0.7058208 / gain) < 1e-6, "Stereo GR across blocks");
    auto expectEmpty = [&] {
        const auto empty = engine.takeReadings();
        require(empty.peaks[0] == 0 && empty.peaks[1] == 0 && empty.ratio == 1, "Inactive meters");
    };
    expectEmpty();
    require(engine.reductionDb() < 0, "Reading live GR cleared maximum");
    for (bool bypass : {true, false})
    {
        settings.bypass = bypass;
        settings.wetPercent = bypass ? 100 : 0;
        left[0] = 2;
        engine.process(first, 1, 2, settings);
        expectEmpty();
    }
    settings.wetPercent = 100;
    left[0] = -1;
    engine.process(first, 1, 2, settings);
    const auto mono = engine.takeReadings();
    require(mono.peaks[0] > 1 && mono.peaks[1] == 0 && mono.ratio < 1, "Mono meter resume");
}

template <typename Sample>
void checkAudio(double rate)
{
    try
    {
        checkReference<Sample>(rate);
        checkLiveMeters<Sample>(rate);
        checkLatencyAndMeter<Sample>(rate);
        checkRouting<Sample>(rate);
        checkGainRamp<Sample>(rate);
    }
    catch (const std::exception&)
    {
        std::cerr << rate << " Hz, " << sizeof(Sample) * 8 << " bit: ";
        throw;
    }
}
}

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    try
    {
        checkState();
        for (double rate : {44100, 48000, 88200, 96000, 176400, 192000, 384000, 705600})
        {
            checkAudio<float>(rate);
            checkAudio<double>(rate);
        }
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
