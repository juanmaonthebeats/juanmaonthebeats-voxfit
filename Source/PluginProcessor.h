#pragma once

#include <JuceHeader.h>
#include <atomic>

//==============================================================================
/**
    JMB VoxFit — Beat-aware vocal shaper
    v0.3.0
*/
class JMBVoxFitAudioProcessor : public juce::AudioProcessor
{
public:
    //==============================================================================
    JMBVoxFitAudioProcessor();
    ~JMBVoxFitAudioProcessor() override;

    //==============================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    //==============================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    //==============================================================================
    const juce::String getName() const override { return JucePlugin_Name; }

    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    //==============================================================================
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    //==============================================================================
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==============================================================================
    // Public state
    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    // Visual feedback para el editor
    std::atomic<float> collisionAmount { 0.0f };    // 0..1 para el meter
    std::atomic<float> sidechainLevel  { 0.0f };    // 0..1 nivel SC normalizado
    std::atomic<float> currentAttenDb  { 0.0f };    // dB atenuacion total aplicada (debug display)
    std::atomic<bool>  sidechainBusOk  { false };

private:
    //==============================================================================
    using Filter = juce::dsp::IIR::Filter<float>;
    using Coefficients = juce::dsp::IIR::Coefficients<float>;

    juce::dsp::ProcessorDuplicator<Filter, Coefficients> voiceLow, voiceMid, voiceHigh;
    juce::dsp::ProcessorDuplicator<Filter, Coefficients> scLow, scMid, scHigh;

    juce::AudioBuffer<float> scLowBuf, scMidBuf, scHighBuf;

    double currentSampleRate = 44100.0;
    int lastGenre = -1;
    bool lastTestMode = false;

    struct GenreBands
    {
        float lowFreq;  float lowQ;
        float midFreq;  float midQ;
        float highFreq; float highQ;
    };

    GenreBands getGenreBands (int genreIdx) const noexcept;

    //==============================================================================
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (JMBVoxFitAudioProcessor)
};
