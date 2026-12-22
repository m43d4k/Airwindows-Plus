#include "Processor.h"
#include <cmath>
#include <memory>

namespace
{
const juce::Colour background { 0xff171b1d };
const juce::Colour panel { 0xff22282b };
const juce::Colour text { 0xffe9ede8 };
const juce::Colour muted { 0xff8c989c };
const juce::Colour accent { 0xffb9d67a };

class Appearance final : public juce::LookAndFeel_V4
{
public:
    Appearance()
    {
        setColour (juce::Label::textColourId, text);
        setColour (juce::TextEditor::textColourId, text);
        setColour (juce::TextEditor::backgroundColourId, background);
        setColour (juce::TextEditor::highlightColourId, accent.withAlpha (0.3f));
        setColour (juce::TextEditor::outlineColourId, accent);
        setColour (juce::TextButton::textColourOffId, muted);
        setColour (juce::TextButton::textColourOnId, background);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                           float position, float start, float end, juce::Slider&) override
    {
        auto bounds = juce::Rectangle<float> ((float) x, (float) y,
                                              (float) width, (float) height).reduced (10.0f);
        const auto radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto centre = bounds.getCentre();
        const auto angle = start + position * (end - start);
        juce::Path track, active;
        track.addCentredArc (centre.x, centre.y, radius, radius, 0, start, end, true);
        active.addCentredArc (centre.x, centre.y, radius, radius, 0, start, angle, true);
        const juce::PathStrokeType stroke (3.0f, juce::PathStrokeType::curved,
                                          juce::PathStrokeType::rounded);
        g.setColour (background);
        g.strokePath (track, stroke);
        g.setColour (accent);
        g.strokePath (active, stroke);
        g.setColour (juce::Colour (0xff323b3e));
        g.fillEllipse (centre.x - radius + 7, centre.y - radius + 7,
                       (radius - 7) * 2, (radius - 7) * 2);
        g.setColour (text);
        g.drawLine (centre.x + std::sin (angle) * radius * 0.45f,
                    centre.y - std::cos (angle) * radius * 0.45f,
                    centre.x + std::sin (angle) * radius * 0.70f,
                    centre.y - std::cos (angle) * radius * 0.70f, 2.5f);
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& button,
                               const juce::Colour&, bool over, bool down) override
    {
        auto colour = button.getToggleState() ? accent : panel;
        if (over || down)
            colour = colour.brighter (0.12f);
        g.setColour (colour);
        g.fillRoundedRectangle (button.getLocalBounds().toFloat(), 6.0f);
    }
};

class Knob final : public juce::Slider
{
public:
    Knob()
    {
        setSliderStyle (juce::Slider::RotaryVerticalDrag);
        setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        setScrollWheelEnabled (false);
    }

    void mouseDown (const juce::MouseEvent& event) override
    {
        previousY = event.position.y;
        proportion = valueToProportionOfLength (getValue());
        juce::Slider::mouseDown (event);
    }

    void mouseDrag (const juce::MouseEvent& event) override
    {
        if (! event.mods.isLeftButtonDown())
            return;
        const auto sensitivity = event.mods.isShiftDown() ? 1800.0 : 180.0;
        proportion = juce::jlimit (0.0, 1.0,
            proportion + (previousY - event.position.y) / sensitivity);
        previousY = event.position.y;
        setValue (proportionOfLengthToValue (proportion), juce::sendNotificationSync);
    }

private:
    float previousY = 0;
    double proportion = 0;
};

class Meters final : public juce::Component, private juce::Timer
{
public:
    explicit Meters (Processor& owner) : processor (owner)
    {
        processor.takeReadings(); // Discard peaks accumulated while the editor was closed.
        startTimerHz (60);
    }

    void paint (juce::Graphics& g) override
    {
        const juce::Colour orange { 0xffff9957 };
        const bool mono = processor.getTotalNumInputChannels() == 1;
        g.setColour (muted);
        g.setFont (juce::FontOptions (12.0f));
        g.drawText ("IN", 28, 0, 30, 18, juce::Justification::centred);
        g.drawText ("GR", 70, 0, 24, 18, juce::Justification::centred);
        g.setFont (juce::FontOptions (11.0f));
        for (int db : { 6, 3, 0, -3, -6, -12, -18, -24 })
        {
            g.setColour (db == 0 ? text : muted);
            g.drawText ((db > 0 ? "+" : "") + juce::String (db), 0, inputY (db) - 7,
                        23, 14, juce::Justification::centredRight);
        }
        g.setColour (muted);
        for (int db : { 0, -1, -3, -6, -9, -12 })
            g.drawText (juce::String (db), 95, grY (db) - 7, 24, 14, juce::Justification::centredLeft);

        const int zero = inputY (0);
        for (std::size_t i = 0; i < (mono ? 1u : 2u); ++i)
        {
            const int x = mono ? 36 : (i == 0 ? 28 : 44);
            const int y = inputY (levels[i]);
            g.setColour (panel);
            g.fillRect (x, top, 14, bottom - top);
            g.setColour (accent);
            g.fillRect (x, std::max (zero, y), 14, bottom - std::max (zero, y));
            if (y < zero)
            {
                g.setColour (orange);
                g.fillRect (x, y, 14, zero - y);
            }
            if (held[i] > -24)
            {
                g.setColour (held[i] > 0 ? orange.brighter() : text);
                g.fillRect (x, inputY (held[i]), 14, 2);
            }
            g.setColour (muted);
            g.drawText (mono ? "M" : (i == 0 ? "L" : "R"), x, bottom + 3, 14, 14,
                        juce::Justification::centred);
        }
        g.setColour (text);
        g.fillRect (26, zero, 34, 1);
        g.setColour (panel);
        g.fillRect (75, top, 14, bottom - top);
        g.setColour (orange);
        g.fillRect (75, top, 14, grY (gr) - top);
    }

private:
    static constexpr int top = 28, bottom = 172;
    static int inputY (double db)
    {
        return juce::roundToInt (juce::jmap (db, -24.0, 6.0, double (bottom), double (top)));
    }
    static int grY (double db) { return top + juce::roundToInt (-db * 12); }

    void timerCallback() override
    {
        const auto now = juce::Time::getMillisecondCounterHiRes();
        const auto elapsed = (now - lastUpdate) * 0.001;
        lastUpdate = now;
        const auto readings = processor.takeReadings();
        const auto previousLevels = levels;
        const auto previousHeld = held;
        const auto previousGr = gr;
        for (std::size_t i = 0; i < levels.size(); ++i)
        {
            const auto peak = juce::Decibels::gainToDecibels (readings.peaks[i] / Engine::threshold, -24.0);
            levels[i] = std::min (6.0, std::max (peak, levels[i] - elapsed * 24));
            if (peak >= held[i])
            {
                held[i] = levels[i];
                holdUntil[i] = now + 1000;
            }
            else if (now >= holdUntil[i])
                held[i] = std::max (levels[i], held[i] - elapsed * 24);
        }
        gr = std::min (juce::Decibels::gainToDecibels (readings.ratio, -12.0), gr + elapsed * 12);
        if (levels != previousLevels || held != previousHeld || gr != previousGr)
            repaint();
    }

    Processor& processor;
    double lastUpdate = juce::Time::getMillisecondCounterHiRes();
    std::array<double, 2> levels { -24, -24 }, held { -24, -24 }, holdUntil {};
    double gr = 0;
};

class Editor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit Editor (Processor& owner)
        : AudioProcessorEditor (owner), processor (owner), meters (owner)
    {
        addAndMakeVisible (meters);
        setLookAndFeel (&appearance);
        configureKnob (input, inputValue, "inputGain", " dB", 0.0);
        configureKnob (mix, mixValue, "mix", " %", 100.0);
        input.setName ("Input Gain");
        mix.setName ("Dry/Wet");
        inputAttachment = std::make_unique<SliderAttachment> (processor.parameters, "inputGain", input);
        mixAttachment = std::make_unique<SliderAttachment> (processor.parameters, "mix", mix);
        addAndMakeVisible (autoGain);
        addAndMakeVisible (bypass);
        addAndMakeVisible (delta);
        delta.setClickingTogglesState (true);
        delta.setTooltip ("Listen to the difference between clipper input and output.");
        autoGain.setClickingTogglesState (true);
        bypass.setClickingTogglesState (true);
        autoAttachment = std::make_unique<ButtonAttachment> (processor.parameters, "autoGain", autoGain);
        bypassAttachment = std::make_unique<ButtonAttachment> (processor.parameters, "bypass", bypass);
        deltaAttachment = std::make_unique<ButtonAttachment> (processor.parameters, "delta", delta);
        addAndMakeVisible (reduction);
        reduction.setName ("Maximum gain reduction");
        reduction.setTooltip ("Maximum gain reduction. Click to reset.");
        reduction.onClick = [this] { processor.resetMeter(); updateMeter(); };
        updateValues();
        updateMeter();
        setSize (600, 290);
        startTimerHz (20);
    }

    ~Editor() override
    {
        stopTimer();
        setLookAndFeel (nullptr);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (background);
        g.setColour (text);
        g.setFont (juce::FontOptions (25.0f, juce::Font::bold));
        g.drawText ("ClipOnly2+", 24, 17, 290, 35, juce::Justification::centredLeft);
        g.setColour (muted);
        g.setFont (juce::FontOptions (13.0f));
        g.drawText ("Warf", 495, 24, 80, 20, juce::Justification::centredRight);
        g.setColour (panel);
        g.drawHorizontalLine (66, 24, 576);
        g.setColour (muted);
        g.setFont (juce::FontOptions (12.0f));
        g.drawText ("INPUT GAIN", 144, 83, 130, 18, juce::Justification::centred);
        g.drawText ("DRY / WET", 294, 83, 130, 18, juce::Justification::centred);
        g.drawText ("MAX REDUCTION", 444, 90, 132, 18, juce::Justification::centred);
    }

    void resized() override
    {
        meters.setBounds (18, 77, 120, 192);
        input.setBounds (154, 106, 110, 110);
        mix.setBounds (304, 106, 110, 110);
        inputValue.setBounds (149, 220, 120, 32);
        mixValue.setBounds (299, 220, 120, 32);
        reduction.setBounds (444, 112, 132, 38);
        autoGain.setBounds (444, 161, 132, 29);
        delta.setBounds (444, 197, 132, 29);
        bypass.setBounds (444, 233, 132, 29);
    }

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    void configureKnob (Knob& knob, juce::Label& value, const juce::String& id,
                        const juce::String& suffix, double initial)
    {
        addAndMakeVisible (knob);
        addAndMakeVisible (value);
        knob.setDoubleClickReturnValue (true, initial);
        value.setJustificationType (juce::Justification::centred);
        value.setFont (juce::FontOptions (19.0f));
        value.setEditable (false, true, false);
        value.setTooltip ("Double-click to enter a value.");
        knob.setTooltip ("Drag to adjust. Shift-drag for fine adjustment. Double-click to reset.");
        knob.onValueChange = [&knob, &value, suffix]
        {
            if (! value.isBeingEdited())
                value.setText (juce::String (knob.getValue(), 1) + suffix, juce::dontSendNotification);
        };
        value.onTextChange = [this, &knob, &value, id]
        {
            auto* parameter = processor.parameters.getParameter (id);
            parameter->beginChangeGesture();
            knob.setValue (value.getText().getDoubleValue(), juce::sendNotificationSync);
            parameter->endChangeGesture();
            updateValues();
        };
    }

    void updateValues()
    {
        if (! inputValue.isBeingEdited())
            inputValue.setText (juce::String (input.getValue(), 1) + " dB", juce::dontSendNotification);
        if (! mixValue.isBeingEdited())
            mixValue.setText (juce::String (mix.getValue(), 1) + " %", juce::dontSendNotification);
    }

    void updateMeter()
    {
        const auto db = processor.reductionDb();
        const auto display = db < -0.05f
            ? juce::String::fromUTF8 ("−") + juce::String (-db, 1) + " dB"
            : juce::String ("0.0 dB");
        reduction.setButtonText (display);
    }

    void timerCallback() override { updateMeter(); }

    Processor& processor;
    Appearance appearance;
    Meters meters;
    Knob input, mix;
    juce::Label inputValue, mixValue;
    juce::TextButton autoGain { "Auto Gain" }, bypass { "Bypass" }, delta { "Delta" }, reduction;
    std::unique_ptr<SliderAttachment> inputAttachment, mixAttachment;
    std::unique_ptr<ButtonAttachment> autoAttachment, bypassAttachment, deltaAttachment;
};
}

juce::AudioProcessorEditor* Processor::createEditor()
{
    return new Editor (*this);
}
