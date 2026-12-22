// ClipOnly2 DSP adapted from Airwindows, Copyright (c) 2016 airwindows.
// Airwindows uses the MIT license. See ../../../Airwindows-LICENSE.txt.
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <functional>

class Engine
{
public:
    static constexpr double threshold = 0.9549925859;

    struct MeterReadings
    {
        std::array<double, 2> peaks {};
        double ratio = 1.0;
    };

    struct Settings
    {
        float inputDb = 0.0f;
        float wetPercent = 100.0f;
        bool autoGain = false;
        bool bypass = false;
        bool delta = false;
    };

    void prepare(double sampleRate, Settings settings)
    {
        rampSamples = std::max(1, static_cast<int>(std::round(sampleRate * 0.010)));
        input.reset(settings.inputDb);
        updateGain();
        wet.reset(settings.wetPercent * 0.01);
        automatic.reset(settings.autoGain ? 1.0 : 0.0);
        bypass.reset(settings.bypass ? 1.0 : 0.0);
        delta.reset(settings.delta ? 1.0 : 0.0);
        states = {};
        takeReadings();
    }

    template <typename Sample>
    void process(Sample* const* channels, int numChannels, int frames, Settings settings)
    {
        input.target(settings.inputDb, rampSamples);
        wet.target(settings.wetPercent * 0.01, rampSamples);
        automatic.target(settings.autoGain ? 1.0 : 0.0, rampSamples);
        bypass.target(settings.bypass ? 1.0 : 0.0, rampSamples);
        delta.target(settings.delta ? 1.0 : 0.0, rampSamples);
        const bool meterEnabled = !settings.bypass && settings.wetPercent > 0.0f;

        MeterReadings block;
        for (int frame = 0; frame < frames; ++frame)
        {
            // Auto Gain compensates the previous frame leaving the clipper.
            const double compensation = 1.0 + automatic.next() * (inverseGain - 1.0);
            if (input.remaining > 0)
                updateGain();
            const double wetAmount = wet.next();
            const double bypassAmount = bypass.next();
            const double deltaAmount = delta.next();

            for (int channel = 0; channel < numChannels; ++channel)
            {
                auto& state = states[static_cast<std::size_t>(channel)];
                const Sample dryInput = channels[channel][frame];
                const Sample clipInput = static_cast<Sample>(dryInput * gain);
                const Sample clipped = state.clip(clipInput);

                if (meterEnabled)
                {
                    auto& peak = block.peaks[static_cast<std::size_t>(channel)];
                    peak = std::max(peak, std::abs(static_cast<double>(clipInput)));
                    if (state.valid)
                        block.ratio = std::min(block.ratio, reductionRatio(state.previousInput, clipped));
                }

                const double dry = state.previousDry;
                const double mixed = dry * (1.0 - wetAmount)
                                   + static_cast<double>(clipped) * compensation * wetAmount;
                // The clipper outputs the previous frame, including at block boundaries.
                const double difference = state.previousInput - clipped;
                const double monitored = mixed * (1.0 - deltaAmount) + difference * deltaAmount;
                channels[channel][frame] = static_cast<Sample>(monitored * (1.0 - bypassAmount)
                                                              + dry * bypassAmount);
                state.previousDry = dryInput;
                state.previousInput = clipInput;
                state.valid = true;
            }
        }
        for (std::size_t i = 0; i < peaks.size(); ++i)
            accumulate(peaks[i], block.peaks[i], std::greater<double>{});
        accumulate(intervalRatio, block.ratio, std::less<double>{});
        accumulate(minimumRatio, block.ratio, std::less<double>{});
    }

    MeterReadings takeReadings() noexcept
    {
        MeterReadings readings;
        for (std::size_t i = 0; i < peaks.size(); ++i)
            readings.peaks[i] = peaks[i].exchange(0.0, std::memory_order_relaxed);
        readings.ratio = intervalRatio.exchange(1.0, std::memory_order_relaxed);
        return readings;
    }

    float reductionDb() const noexcept
    {
        return static_cast<float>(20.0 * std::log10(minimumRatio.load(std::memory_order_relaxed)));
    }

    void resetMeter() noexcept { minimumRatio.store(1.0, std::memory_order_relaxed); }

private:
    struct Ramp
    {
        double value = 0.0;
        double destination = 0.0;
        double step = 0.0;
        int remaining = 0;

        void reset(double initial)
        {
            value = destination = initial;
            step = 0.0;
            remaining = 0;
        }

        void target(double next, int samples)
        {
            if (next == destination)
                return;
            destination = next;
            remaining = samples;
            step = (destination - value) / samples;
        }

        double next()
        {
            if (remaining > 0)
            {
                value += step;
                if (--remaining == 0)
                    value = destination;
            }
            return value;
        }
    };

    struct Channel
    {
        double lastSample = 0.0;
        double previousDry = 0.0;
        double previousInput = 0.0;
        bool positiveClip = false;
        bool negativeClip = false;
        bool valid = false;

        template <typename Sample>
        Sample clip(Sample sample)
        {
            // The upstream buffer shifts in descending order and therefore feeds
            // the current sample into lastSample at every sample rate. Preserve
            // that effective one-sample latency without its unused buffer slots.
            if (sample > 4.0) sample = 4.0;
            if (sample < -4.0) sample = -4.0;
            if (positiveClip)
            {
                if (sample < lastSample) lastSample = 0.7058208 + sample * 0.2609148;
                else lastSample = 0.2491717 + lastSample * 0.7390851;
            }
            positiveClip = false;
            if (sample > threshold)
            {
                positiveClip = true;
                sample = static_cast<Sample>(0.7058208 + lastSample * 0.2609148);
            }
            if (negativeClip)
            {
                if (sample > lastSample) lastSample = -0.7058208 + sample * 0.2609148;
                else lastSample = -0.2491717 + lastSample * 0.7390851;
            }
            negativeClip = false;
            if (sample < -threshold)
            {
                negativeClip = true;
                sample = static_cast<Sample>(-0.7058208 + lastSample * 0.2609148);
            }
            const Sample output = static_cast<Sample>(lastSample);
            lastSample = sample;
            return output;
        }
    };

    void updateGain()
    {
        gain = std::pow(10.0, input.next() / 20.0);
        inverseGain = 1.0 / gain;
    }

    static double reductionRatio(double before, double after)
    {
        const double inputMagnitude = std::abs(before);
        const double outputMagnitude = std::abs(after);
        if (inputMagnitude == 0.0 || outputMagnitude >= inputMagnitude)
            return 1.0;
        return outputMagnitude / inputMagnitude;
    }

    template <typename Compare>
    static void accumulate(std::atomic<double>& target, double value, Compare better) noexcept
    {
        double previous = target.load(std::memory_order_relaxed);
        while (better(value, previous)
               && !target.compare_exchange_weak(previous, value, std::memory_order_relaxed))
        {
        }
    }

    std::array<Channel, 2> states {};
    Ramp input, wet, automatic, bypass, delta;
    double gain = 1.0;
    double inverseGain = 1.0;
    int rampSamples = 441;
    static_assert(std::atomic<double>::is_always_lock_free);
    std::array<std::atomic<double>, 2> peaks {{ 0.0, 0.0 }};
    std::atomic<double> intervalRatio { 1.0 };
    std::atomic<double> minimumRatio { 1.0 };
};
