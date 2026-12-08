#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"

//==============================================================================
namespace JMBColors
{
    const juce::Colour bg          { 0xFF0A0A0A };
    const juce::Colour bgLight     { 0xFF141414 };
    const juce::Colour bgSurface   { 0xFF1C1C1C };
    const juce::Colour border      { 0xFF2A2A2A };
    const juce::Colour gold        { 0xFFC9A961 };
    const juce::Colour goldHover   { 0xFFD4B472 };
    const juce::Colour goldSoft    { 0xFF8A7540 };
    const juce::Colour text        { 0xFFE8E8E8 };
    const juce::Colour textMuted   { 0xFF6B6B6B };
    const juce::Colour meterLow    { 0xFF4CAF50 };
    const juce::Colour meterMid    { 0xFFFFC107 };
    const juce::Colour meterHigh   { 0xFFF44336 };
    const juce::Colour scOk        { 0xFF4CAF50 };
    const juce::Colour scOff       { 0xFF3A2A2A };
    const juce::Colour testOrange  { 0xFFFF6B35 };
}

//==============================================================================
class JMBLookAndFeel : public juce::LookAndFeel_V4
{
public:
    JMBLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                           juce::Slider&) override;

    juce::Font getLabelFont (juce::Label&) override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
};

//==============================================================================
class GenrePillButton : public juce::Button
{
public:
    GenrePillButton (const juce::String& labelText);
    void paintButton (juce::Graphics&, bool shouldDrawHighlighted, bool shouldDrawDown) override;

private:
    juce::String labelText;
};

//==============================================================================
class CollisionMeter : public juce::Component, private juce::Timer
{
public:
    explicit CollisionMeter (JMBVoxFitAudioProcessor& p);
    ~CollisionMeter() override;

    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;

    JMBVoxFitAudioProcessor& processor;
    float displayedValue = 0.0f;
};

//==============================================================================
class SidechainLevelMeter : public juce::Component, private juce::Timer
{
public:
    explicit SidechainLevelMeter (JMBVoxFitAudioProcessor& p);
    ~SidechainLevelMeter() override;

    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;

    JMBVoxFitAudioProcessor& processor;
    float displayedValue = 0.0f;
    bool busOk = false;
};

//==============================================================================
/** Display numerico de la atenuacion actual en dB (debug). */
class AttenDbDisplay : public juce::Component, private juce::Timer
{
public:
    explicit AttenDbDisplay (JMBVoxFitAudioProcessor& p);
    ~AttenDbDisplay() override;

    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;

    JMBVoxFitAudioProcessor& processor;
    float displayedDb = 0.0f;
};

//==============================================================================
class SidechainWarning : public juce::Component, private juce::Timer
{
public:
    explicit SidechainWarning (JMBVoxFitAudioProcessor& p);
    ~SidechainWarning() override;

    void paint (juce::Graphics&) override;
    bool isActive() const noexcept { return visible; }

private:
    void timerCallback() override;

    JMBVoxFitAudioProcessor& processor;
    bool visible = false;
};

//==============================================================================
class JMBVoxFitAudioProcessorEditor : public juce::AudioProcessorEditor,
                                      private juce::AudioProcessorValueTreeState::Listener
{
public:
    explicit JMBVoxFitAudioProcessorEditor (JMBVoxFitAudioProcessor&);
    ~JMBVoxFitAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    //==============================================================================
    void parameterChanged (const juce::String& parameterID, float newValue) override;
    void updateGenreButtons (int selectedIdx);
    void setGenreFromButton (int idx);

    //==============================================================================
    JMBVoxFitAudioProcessor& processor;
    JMBLookAndFeel lookAndFeel;

    juce::Label titleLabel;
    juce::Label subtitleLabel;
    juce::Label versionLabel;

    juce::Label genreTitleLabel;
    GenrePillButton urbanoBtn, popBtn, hipHopBtn, offBtn;

    juce::Slider fitKnob;
    juce::Label fitLabel;
    juce::Label fitValueLabel;

    juce::Label collisionLabel;
    CollisionMeter collisionMeter;
    AttenDbDisplay attenDisplay;

    juce::Label scLevelLabel;
    SidechainLevelMeter scLevelMeter;

    SidechainWarning sidechainWarning;

    juce::TextButton bypassBtn { "BYPASS" };
    juce::TextButton testBtn   { "TEST" };

    juce::Label footerLabel;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> fitAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> testAttach;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (JMBVoxFitAudioProcessorEditor)
};
