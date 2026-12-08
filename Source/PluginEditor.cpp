#include "PluginEditor.h"

namespace
{
    inline juce::String u8 (const char* text)
    {
        return juce::String (juce::CharPointer_UTF8 (text));
    }
}

//==============================================================================
// JMBLookAndFeel
//==============================================================================
JMBLookAndFeel::JMBLookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, JMBColors::bg);
    setColour (juce::Slider::rotarySliderFillColourId,    JMBColors::gold);
    setColour (juce::Slider::rotarySliderOutlineColourId, JMBColors::border);
    setColour (juce::Slider::thumbColourId,               JMBColors::gold);
    setColour (juce::Label::textColourId,                 JMBColors::text);
    setColour (juce::TextButton::buttonColourId,          JMBColors::bgSurface);
    setColour (juce::TextButton::buttonOnColourId,        JMBColors::gold);
    setColour (juce::TextButton::textColourOffId,         JMBColors::textMuted);
    setColour (juce::TextButton::textColourOnId,          JMBColors::bg);
}

void JMBLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                       float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                                       juce::Slider& /*slider*/)
{
    const auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (6.0f);
    const auto centre = bounds.getCentre();
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const float lineW = juce::jmax (4.0f, radius * 0.08f);
    const float arcRadius = radius - lineW * 0.5f;

    juce::Path trackArc;
    trackArc.addCentredArc (centre.x, centre.y, arcRadius, arcRadius,
                            0.0f, rotaryStartAngle, rotaryEndAngle, true);
    g.setColour (JMBColors::border);
    g.strokePath (trackArc, juce::PathStrokeType (lineW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float toAngle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);
    juce::Path valueArc;
    valueArc.addCentredArc (centre.x, centre.y, arcRadius, arcRadius,
                            0.0f, rotaryStartAngle, toAngle, true);

    juce::ColourGradient grad (JMBColors::goldSoft, centre.x - arcRadius, centre.y,
                               JMBColors::gold, centre.x + arcRadius, centre.y, false);
    g.setGradientFill (grad);
    g.strokePath (valueArc, juce::PathStrokeType (lineW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path pointer;
    const float pointerLength = radius * 0.55f;
    const float pointerThickness = 3.0f;
    pointer.addRectangle (-pointerThickness * 0.5f, -arcRadius + lineW,
                          pointerThickness, pointerLength);
    pointer.applyTransform (juce::AffineTransform::rotation (toAngle).translated (centre.x, centre.y));
    g.setColour (JMBColors::gold);
    g.fillPath (pointer);

    const float innerRadius = radius * 0.65f;
    g.setColour (JMBColors::bgSurface);
    g.fillEllipse (centre.x - innerRadius, centre.y - innerRadius, innerRadius * 2.0f, innerRadius * 2.0f);

    g.setColour (JMBColors::border);
    g.drawEllipse (centre.x - innerRadius, centre.y - innerRadius, innerRadius * 2.0f, innerRadius * 2.0f, 1.5f);
}

juce::Font JMBLookAndFeel::getLabelFont (juce::Label& label)
{
    return juce::Font (juce::FontOptions ((float) label.getFont().getHeight()));
}

juce::Font JMBLookAndFeel::getTextButtonFont (juce::TextButton& button, int buttonHeight)
{
    juce::ignoreUnused (button);
    return juce::Font (juce::FontOptions (juce::jmin (16.0f, (float) buttonHeight * 0.45f)).withStyle ("Bold"));
}

//==============================================================================
// GenrePillButton
//==============================================================================
GenrePillButton::GenrePillButton (const juce::String& txt)
    : juce::Button (txt), labelText (txt)
{
    setClickingTogglesState (true);
}

void GenrePillButton::paintButton (juce::Graphics& g, bool shouldDrawHighlighted, bool shouldDrawDown)
{
    const auto bounds = getLocalBounds().toFloat().reduced (1.0f);
    const bool active = getToggleState();
    const float radius = bounds.getHeight() * 0.5f;

    if (active)
    {
        juce::ColourGradient grad (JMBColors::gold, bounds.getX(), bounds.getY(),
                                   JMBColors::goldHover, bounds.getRight(), bounds.getBottom(), false);
        g.setGradientFill (grad);
    }
    else if (shouldDrawHighlighted || shouldDrawDown)
    {
        g.setColour (JMBColors::bgSurface.brighter (0.15f));
    }
    else
    {
        g.setColour (JMBColors::bgSurface);
    }
    g.fillRoundedRectangle (bounds, radius);

    g.setColour (active ? JMBColors::gold : JMBColors::border);
    g.drawRoundedRectangle (bounds, radius, active ? 1.5f : 1.0f);

    g.setColour (active ? JMBColors::bg : JMBColors::text);
    g.setFont (juce::Font (juce::FontOptions (13.0f).withStyle ("Bold")));
    g.drawText (labelText, bounds, juce::Justification::centred, false);
}

//==============================================================================
// CollisionMeter
//==============================================================================
CollisionMeter::CollisionMeter (JMBVoxFitAudioProcessor& p) : processor (p)
{
    startTimerHz (30);
}

CollisionMeter::~CollisionMeter() { stopTimer(); }

void CollisionMeter::timerCallback()
{
    const float raw = processor.collisionAmount.load();
    const float smoothing = (raw > displayedValue) ? 0.5f : 0.1f;
    displayedValue = displayedValue + (raw - displayedValue) * smoothing;
    repaint();
}

void CollisionMeter::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    const float radius = bounds.getHeight() * 0.5f;

    g.setColour (JMBColors::bgSurface);
    g.fillRoundedRectangle (bounds, radius);
    g.setColour (JMBColors::border);
    g.drawRoundedRectangle (bounds, radius, 1.0f);

    if (displayedValue > 0.001f)
    {
        const float fillWidth = bounds.getWidth() * juce::jlimit (0.0f, 1.0f, displayedValue);
        auto fillBounds = bounds.withWidth (fillWidth).reduced (2.0f);

        juce::ColourGradient gradient (JMBColors::meterLow, bounds.getX(), 0.0f,
                                       JMBColors::meterHigh, bounds.getRight(), 0.0f, false);
        gradient.addColour (0.55, JMBColors::meterMid);
        g.setGradientFill (gradient);
        g.fillRoundedRectangle (fillBounds, juce::jmax (0.0f, radius - 2.0f));
    }
}

//==============================================================================
// SidechainLevelMeter
//==============================================================================
SidechainLevelMeter::SidechainLevelMeter (JMBVoxFitAudioProcessor& p) : processor (p)
{
    startTimerHz (30);
}

SidechainLevelMeter::~SidechainLevelMeter() { stopTimer(); }

void SidechainLevelMeter::timerCallback()
{
    const float raw = processor.sidechainLevel.load();
    const float smoothing = (raw > displayedValue) ? 0.6f : 0.15f;
    displayedValue = displayedValue + (raw - displayedValue) * smoothing;
    busOk = processor.sidechainBusOk.load();
    repaint();
}

void SidechainLevelMeter::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    const float radius = 4.0f;

    g.setColour (busOk ? JMBColors::bgSurface : JMBColors::scOff);
    g.fillRoundedRectangle (bounds, radius);
    g.setColour (busOk ? JMBColors::border : JMBColors::meterHigh.withAlpha (0.4f));
    g.drawRoundedRectangle (bounds, radius, 1.0f);

    if (busOk && displayedValue > 0.001f)
    {
        const float fillHeight = bounds.getHeight() * juce::jlimit (0.0f, 1.0f, displayedValue);
        auto fillBounds = juce::Rectangle<float> (bounds.getX() + 2.0f,
                                                   bounds.getBottom() - fillHeight,
                                                   bounds.getWidth() - 4.0f,
                                                   fillHeight - 2.0f);

        juce::ColourGradient gradient (JMBColors::meterHigh, 0.0f, bounds.getY(),
                                       JMBColors::meterLow, 0.0f, bounds.getBottom(), false);
        gradient.addColour (0.5, JMBColors::meterMid);
        g.setGradientFill (gradient);
        g.fillRoundedRectangle (fillBounds, 2.0f);
    }
}

//==============================================================================
// AttenDbDisplay
//==============================================================================
AttenDbDisplay::AttenDbDisplay (JMBVoxFitAudioProcessor& p) : processor (p)
{
    startTimerHz (15);
}

AttenDbDisplay::~AttenDbDisplay() { stopTimer(); }

void AttenDbDisplay::timerCallback()
{
    const float raw = processor.currentAttenDb.load();
    displayedDb = displayedDb + (raw - displayedDb) * 0.3f;
    repaint();
}

void AttenDbDisplay::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();

    g.setColour (JMBColors::textMuted);
    g.setFont (juce::Font (juce::FontOptions (10.0f).withStyle ("Bold")));
    const auto topArea = bounds.removeFromTop (14.0f);
    g.drawText ("ATTN", topArea, juce::Justification::centred, false);

    g.setColour (displayedDb < -0.1f ? JMBColors::gold : JMBColors::textMuted);
    g.setFont (juce::Font (juce::FontOptions (16.0f).withStyle ("Bold")));
    g.drawText (juce::String (displayedDb, 1) + " dB", bounds, juce::Justification::centred, false);
}

//==============================================================================
// SidechainWarning
//==============================================================================
SidechainWarning::SidechainWarning (JMBVoxFitAudioProcessor& p) : processor (p)
{
    startTimerHz (4);
}

SidechainWarning::~SidechainWarning() { stopTimer(); }

void SidechainWarning::timerCallback()
{
    const bool testOn = processor.apvts.getRawParameterValue ("testMode")->load() > 0.5f;
    const bool nowVisible = ! testOn
                         && processor.sidechainLevel.load() < 0.005f
                         && processor.collisionAmount.load() < 0.001f;
    if (nowVisible != visible)
    {
        visible = nowVisible;
        repaint();
    }
}

void SidechainWarning::paint (juce::Graphics& g)
{
    if (! visible) return;

    const auto bounds = getLocalBounds().toFloat().reduced (1.0f);

    g.setColour (juce::Colour (0xFF2A1F0A));
    g.fillRoundedRectangle (bounds, 6.0f);
    g.setColour (JMBColors::goldSoft);
    g.drawRoundedRectangle (bounds, 6.0f, 1.0f);

    g.setColour (JMBColors::gold);
    g.setFont (juce::Font (juce::FontOptions (11.0f).withStyle ("Bold")));
    g.drawText (u8 ("⚠  No llega señal al sidechain. Enrutá el beat (ver medidor SC a la derecha)"),
                bounds, juce::Justification::centred, true);
}

//==============================================================================
// Editor
//==============================================================================
JMBVoxFitAudioProcessorEditor::JMBVoxFitAudioProcessorEditor (JMBVoxFitAudioProcessor& p)
    : AudioProcessorEditor (&p),
      processor (p),
      urbanoBtn ("URBANO"),
      popBtn ("POP"),
      hipHopBtn ("HIP-HOP"),
      offBtn ("OFF"),
      collisionMeter (p),
      attenDisplay (p),
      scLevelMeter (p),
      sidechainWarning (p)
{
    setLookAndFeel (&lookAndFeel);
    setSize (580, 500);

    titleLabel.setText ("JMB VoxFit", juce::dontSendNotification);
    titleLabel.setFont (juce::Font (juce::FontOptions (28.0f).withStyle ("Bold")));
    titleLabel.setColour (juce::Label::textColourId, JMBColors::gold);
    addAndMakeVisible (titleLabel);

    subtitleLabel.setText (u8 ("Beat-aware vocal shaper"), juce::dontSendNotification);
    subtitleLabel.setFont (juce::Font (juce::FontOptions (13.0f)));
    subtitleLabel.setColour (juce::Label::textColourId, JMBColors::textMuted);
    addAndMakeVisible (subtitleLabel);

    versionLabel.setText ("v0.3.0", juce::dontSendNotification);
    versionLabel.setFont (juce::Font (juce::FontOptions (11.0f).withStyle ("Bold")));
    versionLabel.setColour (juce::Label::textColourId, JMBColors::textMuted);
    versionLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (versionLabel);

    genreTitleLabel.setText (u8 ("GÉNERO DEL BEAT"), juce::dontSendNotification);
    genreTitleLabel.setFont (juce::Font (juce::FontOptions (11.0f).withStyle ("Bold")));
    genreTitleLabel.setColour (juce::Label::textColourId, JMBColors::textMuted);
    addAndMakeVisible (genreTitleLabel);

    for (auto* b : { static_cast<juce::Button*> (&urbanoBtn),
                     static_cast<juce::Button*> (&popBtn),
                     static_cast<juce::Button*> (&hipHopBtn),
                     static_cast<juce::Button*> (&offBtn) })
    {
        addAndMakeVisible (b);
    }

    urbanoBtn.onClick = [this] { setGenreFromButton (0); };
    popBtn   .onClick = [this] { setGenreFromButton (1); };
    hipHopBtn.onClick = [this] { setGenreFromButton (2); };
    offBtn   .onClick = [this] { setGenreFromButton (3); };

    fitKnob.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    fitKnob.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    fitKnob.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f,
                                 juce::MathConstants<float>::pi * 2.8f,
                                 true);
    addAndMakeVisible (fitKnob);

    fitLabel.setText ("FIT AMOUNT", juce::dontSendNotification);
    fitLabel.setFont (juce::Font (juce::FontOptions (12.0f).withStyle ("Bold")));
    fitLabel.setColour (juce::Label::textColourId, JMBColors::textMuted);
    fitLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (fitLabel);

    fitValueLabel.setFont (juce::Font (juce::FontOptions (32.0f).withStyle ("Bold")));
    fitValueLabel.setColour (juce::Label::textColourId, JMBColors::text);
    fitValueLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (fitValueLabel);

    fitAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        processor.apvts, "fitAmount", fitKnob);

    fitKnob.onValueChange = [this]
    {
        fitValueLabel.setText (juce::String (static_cast<int> (fitKnob.getValue())) + "%",
                               juce::dontSendNotification);
    };
    fitValueLabel.setText (juce::String (static_cast<int> (fitKnob.getValue())) + "%",
                           juce::dontSendNotification);

    collisionLabel.setText (u8 ("COLISIÓN (voz vs beat)"), juce::dontSendNotification);
    collisionLabel.setFont (juce::Font (juce::FontOptions (11.0f).withStyle ("Bold")));
    collisionLabel.setColour (juce::Label::textColourId, JMBColors::textMuted);
    addAndMakeVisible (collisionLabel);
    addAndMakeVisible (collisionMeter);
    addAndMakeVisible (attenDisplay);

    scLevelLabel.setText ("SC", juce::dontSendNotification);
    scLevelLabel.setFont (juce::Font (juce::FontOptions (10.0f).withStyle ("Bold")));
    scLevelLabel.setColour (juce::Label::textColourId, JMBColors::textMuted);
    scLevelLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (scLevelLabel);
    addAndMakeVisible (scLevelMeter);

    addAndMakeVisible (sidechainWarning);

    bypassBtn.setClickingTogglesState (true);
    addAndMakeVisible (bypassBtn);
    bypassAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        processor.apvts, "bypass", bypassBtn);

    testBtn.setClickingTogglesState (true);
    testBtn.setColour (juce::TextButton::buttonOnColourId, JMBColors::testOrange);
    addAndMakeVisible (testBtn);
    testAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        processor.apvts, "testMode", testBtn);

    footerLabel.setText (u8 ("TEST aplica -20dB fijos (debug) · juanmaonthebeats.com.ar"), juce::dontSendNotification);
    footerLabel.setFont (juce::Font (juce::FontOptions (10.0f)));
    footerLabel.setColour (juce::Label::textColourId, JMBColors::textMuted);
    footerLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (footerLabel);

    processor.apvts.addParameterListener ("genre", this);

    const int currentGenre = static_cast<int> (processor.apvts.getRawParameterValue ("genre")->load());
    updateGenreButtons (currentGenre);
}

JMBVoxFitAudioProcessorEditor::~JMBVoxFitAudioProcessorEditor()
{
    processor.apvts.removeParameterListener ("genre", this);
    setLookAndFeel (nullptr);
}

void JMBVoxFitAudioProcessorEditor::parameterChanged (const juce::String& parameterID, float newValue)
{
    if (parameterID == "genre")
    {
        const int idx = static_cast<int> (newValue);
        juce::MessageManager::callAsync ([safeThis = juce::Component::SafePointer (this), idx]
        {
            if (safeThis == nullptr) return;
            safeThis->updateGenreButtons (idx);
        });
    }
}

void JMBVoxFitAudioProcessorEditor::setGenreFromButton (int idx)
{
    if (auto* param = processor.apvts.getParameter ("genre"))
    {
        const float normalized = static_cast<float> (idx) / 3.0f;
        param->beginChangeGesture();
        param->setValueNotifyingHost (normalized);
        param->endChangeGesture();
    }
    updateGenreButtons (idx);
}

void JMBVoxFitAudioProcessorEditor::updateGenreButtons (int selectedIdx)
{
    urbanoBtn.setToggleState (selectedIdx == 0, juce::dontSendNotification);
    popBtn   .setToggleState (selectedIdx == 1, juce::dontSendNotification);
    hipHopBtn.setToggleState (selectedIdx == 2, juce::dontSendNotification);
    offBtn   .setToggleState (selectedIdx == 3, juce::dontSendNotification);
}

//==============================================================================
void JMBVoxFitAudioProcessorEditor::paint (juce::Graphics& g)
{
    juce::ColourGradient bgGrad (JMBColors::bg, 0.0f, 0.0f,
                                 JMBColors::bgLight, 0.0f, (float) getHeight(), false);
    g.setGradientFill (bgGrad);
    g.fillAll();

    g.setColour (JMBColors::border);
    g.drawHorizontalLine (72, 20.0f, (float) getWidth() - 20.0f);
    g.drawHorizontalLine (getHeight() - 48, 20.0f, (float) getWidth() - 20.0f);
}

void JMBVoxFitAudioProcessorEditor::resized()
{
    auto bounds = getLocalBounds().reduced (20, 16);

    // Header
    auto header = bounds.removeFromTop (56);
    {
        auto right = header.removeFromRight (80);
        versionLabel.setBounds (right.removeFromTop (28));
    }
    titleLabel.setBounds (header.removeFromTop (34));
    subtitleLabel.setBounds (header);

    bounds.removeFromTop (12);

    // Genero
    genreTitleLabel.setBounds (bounds.removeFromTop (16));
    bounds.removeFromTop (6);

    auto genreRow = bounds.removeFromTop (38);
    const int gap = 8;
    const int totalGap = gap * 3;
    const int btnWidth = (genreRow.getWidth() - totalGap) / 4;
    urbanoBtn.setBounds (genreRow.removeFromLeft (btnWidth));
    genreRow.removeFromLeft (gap);
    popBtn.setBounds (genreRow.removeFromLeft (btnWidth));
    genreRow.removeFromLeft (gap);
    hipHopBtn.setBounds (genreRow.removeFromLeft (btnWidth));
    genreRow.removeFromLeft (gap);
    offBtn.setBounds (genreRow);

    bounds.removeFromTop (18);

    // Sidechain warning
    sidechainWarning.setBounds (bounds.removeFromTop (28));
    bounds.removeFromTop (6);

    // Zona del knob + SC meter a la derecha
    auto knobArea = bounds.removeFromTop (180);

    auto scArea = knobArea.removeFromRight (50);
    scLevelLabel.setBounds (scArea.removeFromTop (14));
    scArea.removeFromTop (4);
    scArea.removeFromBottom (18);
    scLevelMeter.setBounds (scArea.reduced (10, 0));

    const int knobSize = 150;
    auto knobBounds = juce::Rectangle<int> (0, 0, knobSize, knobSize)
                        .withCentre ({ knobArea.getCentreX(), knobArea.getCentreY() - 15 });
    fitKnob.setBounds (knobBounds);
    fitValueLabel.setBounds (knobBounds.reduced (28).withTrimmedBottom (knobSize / 4));
    fitLabel.setBounds (knobBounds.getX(), knobBounds.getBottom() + 4, knobBounds.getWidth(), 18);

    // AttenDbDisplay a la izquierda del knob (dentro del knobArea)
    auto attnArea = juce::Rectangle<int> (knobArea.getX() + 10, knobBounds.getCentreY() - 20, 70, 40);
    attenDisplay.setBounds (attnArea);

    bounds.removeFromTop (8);

    // Collision meter (horizontal abajo)
    collisionLabel.setBounds (bounds.removeFromTop (16));
    bounds.removeFromTop (4);
    collisionMeter.setBounds (bounds.removeFromTop (16));

    // Footer con BYPASS + TEST + info
    auto footer = getLocalBounds().removeFromBottom (36).reduced (20, 8);
    bypassBtn.setBounds (footer.removeFromLeft (85));
    footer.removeFromLeft (6);
    testBtn.setBounds (footer.removeFromLeft (70));
    footerLabel.setBounds (footer);
}
