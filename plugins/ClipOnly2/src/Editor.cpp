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

class Editor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit Editor (Processor& owner)
        : AudioProcessorEditor (owner), processor (owner)
    {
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
        setSize (480, 290);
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
        g.drawText ("Warf", 375, 24, 80, 20, juce::Justification::centredRight);
        g.setColour (panel);
        g.drawHorizontalLine (66, 24, 456);
        g.setColour (muted);
        g.setFont (juce::FontOptions (12.0f));
        g.drawText ("INPUT GAIN", 24, 83, 130, 18, juce::Justification::centred);
        g.drawText ("DRY / WET", 174, 83, 130, 18, juce::Justification::centred);
        g.drawText ("MAX REDUCTION", 324, 90, 132, 18, juce::Justification::centred);
    }

    void resized() override
    {
        input.setBounds (34, 106, 110, 110);
        mix.setBounds (184, 106, 110, 110);
        inputValue.setBounds (29, 220, 120, 32);
        mixValue.setBounds (179, 220, 120, 32);
        reduction.setBounds (324, 112, 132, 38);
        autoGain.setBounds (324, 161, 132, 29);
        delta.setBounds (324, 197, 132, 29);
        bypass.setBounds (324, 233, 132, 29);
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
