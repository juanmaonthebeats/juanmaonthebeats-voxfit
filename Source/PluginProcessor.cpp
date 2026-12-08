#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
JMBVoxFitAudioProcessor::JMBVoxFitAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",     juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output",    juce::AudioChannelSet::stereo(), true)
                          .withInput  ("Sidechain", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createParameterLayout())
{
}

JMBVoxFitAudioProcessor::~JMBVoxFitAudioProcessor() = default;

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout JMBVoxFitAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID ("fitAmount", 1),
        "Fit Amount",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f),
        50.0f,
        juce::String(),
        juce::AudioProcessorParameter::genericParameter,
        [] (float v, int) { return juce::String (static_cast<int> (v)) + "%"; },
        nullptr));

    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID ("genre", 1),
        "Genre",
        juce::StringArray { "Urbano", "Pop", "Hip-Hop", "Off" },
        0));

    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID ("bypass", 1),
        "Bypass",
        false));

    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID ("testMode", 1),
        "Test Mode",
        false));

    return { params.begin(), params.end() };
}

//==============================================================================
JMBVoxFitAudioProcessor::GenreBands JMBVoxFitAudioProcessor::getGenreBands (int genreIdx) const noexcept
{
    // Q entre 1.2 y 1.5 para que las bandas sean amplias y audibles
    switch (genreIdx)
    {
        case 0: // Urbano (Trap, Reggaeton, RKT)
            return { 180.0f, 1.2f, 650.0f, 1.2f, 4500.0f, 1.4f };
        case 1: // Pop/Rock
            return { 150.0f, 1.2f, 550.0f, 1.2f, 4000.0f, 1.4f };
        case 2: // Hip-Hop clasico
            return { 160.0f, 1.2f, 800.0f, 1.2f, 5000.0f, 1.4f };
        case 3: // Off
        default:
            return { 180.0f, 1.2f, 650.0f, 1.2f, 4500.0f, 1.4f };
    }
}

//==============================================================================
bool JMBVoxFitAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& mainIn  = layouts.getMainInputChannelSet();
    const auto& mainOut = layouts.getMainOutputChannelSet();

    if (mainIn != mainOut) return false;
    if (mainIn != juce::AudioChannelSet::mono() && mainIn != juce::AudioChannelSet::stereo())
        return false;

    if (layouts.inputBuses.size() > 1)
    {
        const auto& scBus = layouts.inputBuses.getReference (1);
        if (! scBus.isDisabled() &&
            scBus != juce::AudioChannelSet::mono() &&
            scBus != juce::AudioChannelSet::stereo())
            return false;
    }

    return true;
}

//==============================================================================
void JMBVoxFitAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;

    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = static_cast<juce::uint32> (samplesPerBlock);
    spec.numChannels = 2;

    voiceLow.prepare (spec);
    voiceMid.prepare (spec);
    voiceHigh.prepare (spec);

    scLow.prepare (spec);
    scMid.prepare (spec);
    scHigh.prepare (spec);

    scLowBuf.setSize  (2, samplesPerBlock, false, true, true);
    scMidBuf.setSize  (2, samplesPerBlock, false, true, true);
    scHighBuf.setSize (2, samplesPerBlock, false, true, true);

    lastGenre = -1;
    lastTestMode = false;
    collisionAmount.store (0.0f);
    sidechainLevel.store (0.0f);
    currentAttenDb.store (0.0f);
}

void JMBVoxFitAudioProcessor::releaseResources() {}

//==============================================================================
void JMBVoxFitAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const auto totalNumInputChannels  = getTotalNumInputChannels();
    const auto totalNumOutputChannels = getTotalNumOutputChannels();

    for (auto i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
        buffer.clear (i, 0, buffer.getNumSamples());

    const bool bypassed  = apvts.getRawParameterValue ("bypass")->load() > 0.5f;
    const bool testMode  = apvts.getRawParameterValue ("testMode")->load() > 0.5f;
    const int  genreIdx  = static_cast<int> (apvts.getRawParameterValue ("genre")->load());
    const float fitAmt   = apvts.getRawParameterValue ("fitAmount")->load() * 0.01f;

    auto mainBus = getBusBuffer (buffer, true, 0);

    // ========================================================
    // MODO TEST: aplica -20 dB fijos en 200/1000/5000 Hz
    // Sirve para VERIFICAR que el DSP procesa el audio del plugin.
    // Si al activarlo escuchas una diferencia FUERTE -> el DSP funciona.
    // Si no escuchas nada -> hay problema de routing del output.
    // ========================================================
    if (testMode && ! bypassed)
    {
        if (! lastTestMode)
        {
            const float gainMinus20 = juce::Decibels::decibelsToGain (-20.0f);
            *voiceLow.state  = *Coefficients::makePeakFilter (currentSampleRate, 200.0f,  1.2f, gainMinus20);
            *voiceMid.state  = *Coefficients::makePeakFilter (currentSampleRate, 1000.0f, 1.2f, gainMinus20);
            *voiceHigh.state = *Coefficients::makePeakFilter (currentSampleRate, 5000.0f, 1.4f, gainMinus20);
            lastTestMode = true;
            lastGenre = -1; // forzar recalculo al salir del test mode
        }

        juce::dsp::AudioBlock<float> mainBlock (mainBus);
        juce::dsp::ProcessContextReplacing<float> mainCtx (mainBlock);
        voiceLow.process  (mainCtx);
        voiceMid.process  (mainCtx);
        voiceHigh.process (mainCtx);

        collisionAmount.store (1.0f);
        currentAttenDb.store (-60.0f); // 3 x -20
        sidechainLevel.store (0.0f);
        return;
    }

    lastTestMode = false;

    const int numSamples = mainBus.getNumSamples();

    const auto* scBusObj = getBus (true, 1);
    const bool scBusEnabled = scBusObj != nullptr && scBusObj->isEnabled();
    sidechainBusOk.store (scBusEnabled);

    if (bypassed || genreIdx == 3 || ! scBusEnabled)
    {
        collisionAmount.store (0.0f);
        sidechainLevel.store (0.0f);
        currentAttenDb.store (0.0f);
        return;
    }

    auto scBus = getBusBuffer (buffer, true, 1);
    const int scChannels = juce::jmin (2, scBus.getNumChannels());

    if (scChannels == 0)
    {
        collisionAmount.store (0.0f);
        sidechainLevel.store (0.0f);
        currentAttenDb.store (0.0f);
        return;
    }

    float scRmsTotal = 0.0f;
    for (int ch = 0; ch < scChannels; ++ch)
        scRmsTotal += scBus.getRMSLevel (ch, 0, numSamples);
    scRmsTotal /= juce::jmax (1, scChannels);
    sidechainLevel.store (juce::jlimit (0.0f, 1.0f, scRmsTotal / 0.3f));

    const auto bands = getGenreBands (genreIdx);

    if (genreIdx != lastGenre)
    {
        *scLow.state  = *Coefficients::makeBandPass (currentSampleRate, bands.lowFreq,  bands.lowQ);
        *scMid.state  = *Coefficients::makeBandPass (currentSampleRate, bands.midFreq,  bands.midQ);
        *scHigh.state = *Coefficients::makeBandPass (currentSampleRate, bands.highFreq, bands.highQ);
        lastGenre = genreIdx;
    }

    for (int ch = 0; ch < scChannels; ++ch)
    {
        scLowBuf.copyFrom  (ch, 0, scBus, ch, 0, numSamples);
        scMidBuf.copyFrom  (ch, 0, scBus, ch, 0, numSamples);
        scHighBuf.copyFrom (ch, 0, scBus, ch, 0, numSamples);
    }

    auto makeBlock = [scChannels, numSamples] (juce::AudioBuffer<float>& buf)
    {
        return juce::dsp::AudioBlock<float> (buf.getArrayOfWritePointers(),
                                             static_cast<size_t> (scChannels),
                                             static_cast<size_t> (numSamples));
    };

    auto scLowBlock  = makeBlock (scLowBuf);
    auto scMidBlock  = makeBlock (scMidBuf);
    auto scHighBlock = makeBlock (scHighBuf);

    juce::dsp::ProcessContextReplacing<float> scLowCtx  (scLowBlock);
    juce::dsp::ProcessContextReplacing<float> scMidCtx  (scMidBlock);
    juce::dsp::ProcessContextReplacing<float> scHighCtx (scHighBlock);

    scLow.process  (scLowCtx);
    scMid.process  (scMidCtx);
    scHigh.process (scHighCtx);

    auto avgRms = [scChannels, numSamples] (juce::AudioBuffer<float>& buf)
    {
        float sum = 0.0f;
        for (int ch = 0; ch < scChannels; ++ch)
            sum += buf.getRMSLevel (ch, 0, numSamples);
        return sum / juce::jmax (1, scChannels);
    };

    const float lowRms  = avgRms (scLowBuf);
    const float midRms  = avgRms (scMidBuf);
    const float highRms = avgRms (scHighBuf);

    // v0.3: DSP ULTRA sensible y agresivo
    // RMS 0.0 -> 0 dB, RMS >= 0.03 -> -18 dB (con fit al 100%)
    auto rmsToAttenDb = [fitAmt] (float rms)
    {
        const float normalized = juce::jlimit (0.0f, 1.0f, rms / 0.03f);
        return -normalized * 18.0f * fitAmt;
    };

    const float lowDb  = rmsToAttenDb (lowRms);
    const float midDb  = rmsToAttenDb (midRms);
    const float highDb = rmsToAttenDb (highRms);

    const float lowGain  = juce::Decibels::decibelsToGain (lowDb);
    const float midGain  = juce::Decibels::decibelsToGain (midDb);
    const float highGain = juce::Decibels::decibelsToGain (highDb);

    *voiceLow.state  = *Coefficients::makePeakFilter (currentSampleRate, bands.lowFreq,  bands.lowQ,  lowGain);
    *voiceMid.state  = *Coefficients::makePeakFilter (currentSampleRate, bands.midFreq,  bands.midQ,  midGain);
    *voiceHigh.state = *Coefficients::makePeakFilter (currentSampleRate, bands.highFreq, bands.highQ, highGain);

    juce::dsp::AudioBlock<float> mainBlock (mainBus);
    juce::dsp::ProcessContextReplacing<float> mainCtx (mainBlock);

    voiceLow.process  (mainCtx);
    voiceMid.process  (mainCtx);
    voiceHigh.process (mainCtx);

    const float totalAtten = std::abs (lowDb) + std::abs (midDb) + std::abs (highDb);
    collisionAmount.store (juce::jlimit (0.0f, 1.0f, totalAtten / 54.0f));
    currentAttenDb.store (-totalAtten);
}

//==============================================================================
juce::AudioProcessorEditor* JMBVoxFitAudioProcessor::createEditor()
{
    return new JMBVoxFitAudioProcessorEditor (*this);
}

//==============================================================================
void JMBVoxFitAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void JMBVoxFitAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xmlState = getXmlFromBinary (data, sizeInBytes))
        if (xmlState->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xmlState));
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new JMBVoxFitAudioProcessor();
}
