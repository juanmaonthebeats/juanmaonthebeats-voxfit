#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
JMBVoxFitAudioProcessor::JMBVoxFitAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",     juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output",    juce::AudioChannelSet::stereo(), true)
                          .withInput  ("Sidechain", juce::AudioChannelSet::stereo(), false)),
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

    return { params.begin(), params.end() };
}

//==============================================================================
JMBVoxFitAudioProcessor::GenreBands JMBVoxFitAudioProcessor::getGenreBands (int genreIdx) const noexcept
{
    // Frecuencias cuidadosamente elegidas segun el tipo de beat del genero
    switch (genreIdx)
    {
        case 0: // Urbano (Trap, Reggaeton, RKT): 808 en lows, snares/synths en mids, hi-hats en highs
            return { 180.0f, 1.0f, 650.0f, 1.0f, 4500.0f, 1.2f };
        case 1: // Pop/Rock: bass en lows, guitars/keys en mids, cymbals en highs
            return { 150.0f, 1.0f, 550.0f, 1.0f, 4000.0f, 1.2f };
        case 2: // Hip-Hop clasico: sub+kick en lows, samples en mids
            return { 160.0f, 1.0f, 800.0f, 1.0f, 5000.0f, 1.2f };
        case 3: // Off (bypass logico)
        default:
            return { 180.0f, 1.0f, 650.0f, 1.0f, 4500.0f, 1.2f };
    }
}

//==============================================================================
bool JMBVoxFitAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& mainIn  = layouts.getMainInputChannelSet();
    const auto& mainOut = layouts.getMainOutputChannelSet();

    // Main debe ser mono o stereo, y coincidir in/out
    if (mainIn != mainOut) return false;
    if (mainIn != juce::AudioChannelSet::mono() && mainIn != juce::AudioChannelSet::stereo())
        return false;

    // Sidechain puede estar desconectado, mono o stereo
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

    lastGenre = -1; // forzar recalculo de coeficientes
    collisionAmount.store (0.0f);
}

void JMBVoxFitAudioProcessor::releaseResources() {}

//==============================================================================
void JMBVoxFitAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const auto totalNumInputChannels  = getTotalNumInputChannels();
    const auto totalNumOutputChannels = getTotalNumOutputChannels();

    // Limpiar canales de salida que no se usan (requerido por Pluginval y DAWs)
    for (auto i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
        buffer.clear (i, 0, buffer.getNumSamples());

    const bool bypassed  = apvts.getRawParameterValue ("bypass")->load() > 0.5f;
    const int  genreIdx  = static_cast<int> (apvts.getRawParameterValue ("genre")->load());
    const float fitAmt   = apvts.getRawParameterValue ("fitAmount")->load() * 0.01f; // 0..1

    auto mainBus = getBusBuffer (buffer, true, 0);
    const int numSamples = mainBus.getNumSamples();

    // Verificar sidechain
    const auto* scBusObj = getBus (true, 1);
    const bool scEnabled = scBusObj != nullptr && scBusObj->isEnabled();
    sidechainConnected.store (scEnabled);

    // Si bypassed, genero Off o sin sidechain -> pasar audio tal cual
    if (bypassed || genreIdx == 3 || ! scEnabled)
    {
        collisionAmount.store (0.0f);
        return;
    }

    auto scBus = getBusBuffer (buffer, true, 1);
    const int scChannels = juce::jmin (2, scBus.getNumChannels());

    if (scChannels == 0)
    {
        collisionAmount.store (0.0f);
        return;
    }

    const auto bands = getGenreBands (genreIdx);

    // Actualizar coeficientes de bandpass del sidechain si cambio el genero
    if (genreIdx != lastGenre)
    {
        *scLow.state  = *Coefficients::makeBandPass (currentSampleRate, bands.lowFreq,  bands.lowQ);
        *scMid.state  = *Coefficients::makeBandPass (currentSampleRate, bands.midFreq,  bands.midQ);
        *scHigh.state = *Coefficients::makeBandPass (currentSampleRate, bands.highFreq, bands.highQ);
        lastGenre = genreIdx;
    }

    // Copiar sidechain a buffers temporales y filtrar por banda
    const int scBufferChannels = juce::jmin (2, scChannels);

    for (int ch = 0; ch < scBufferChannels; ++ch)
    {
        scLowBuf.copyFrom  (ch, 0, scBus, ch, 0, numSamples);
        scMidBuf.copyFrom  (ch, 0, scBus, ch, 0, numSamples);
        scHighBuf.copyFrom (ch, 0, scBus, ch, 0, numSamples);
    }

    auto makeBlock = [scBufferChannels, numSamples] (juce::AudioBuffer<float>& buf)
    {
        return juce::dsp::AudioBlock<float> (buf.getArrayOfWritePointers(),
                                             static_cast<size_t> (scBufferChannels),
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

    // Calcular RMS por banda (promedio de canales)
    auto avgRms = [scBufferChannels, numSamples] (juce::AudioBuffer<float>& buf)
    {
        float sum = 0.0f;
        for (int ch = 0; ch < scBufferChannels; ++ch)
            sum += buf.getRMSLevel (ch, 0, numSamples);
        return sum / juce::jmax (1, scBufferChannels);
    };

    const float lowRms  = avgRms (scLowBuf);
    const float midRms  = avgRms (scMidBuf);
    const float highRms = avgRms (scHighBuf);

    // Mapear RMS -> atenuacion en dB
    // Cuando el beat tiene energia fuerte en una banda, bajamos esa banda en la voz
    // RMS 0.0 -> 0 dB (nada), RMS >= 0.30 -> maximo -6 dB (con fit al 100%)
    auto rmsToAttenDb = [fitAmt] (float rms)
    {
        const float normalized = juce::jlimit (0.0f, 1.0f, rms / 0.30f);
        return -normalized * 6.0f * fitAmt;
    };

    const float lowDb  = rmsToAttenDb (lowRms);
    const float midDb  = rmsToAttenDb (midRms);
    const float highDb = rmsToAttenDb (highRms);

    const float lowGain  = juce::Decibels::decibelsToGain (lowDb);
    const float midGain  = juce::Decibels::decibelsToGain (midDb);
    const float highGain = juce::Decibels::decibelsToGain (highDb);

    // Actualizar peaking filters de la voz con las nuevas atenuaciones
    *voiceLow.state  = *Coefficients::makePeakFilter (currentSampleRate, bands.lowFreq,  bands.lowQ,  lowGain);
    *voiceMid.state  = *Coefficients::makePeakFilter (currentSampleRate, bands.midFreq,  bands.midQ,  midGain);
    *voiceHigh.state = *Coefficients::makePeakFilter (currentSampleRate, bands.highFreq, bands.highQ, highGain);

    // Procesar la voz con los 3 peaking filters
    juce::dsp::AudioBlock<float> mainBlock (mainBus);
    juce::dsp::ProcessContextReplacing<float> mainCtx (mainBlock);

    voiceLow.process  (mainCtx);
    voiceMid.process  (mainCtx);
    voiceHigh.process (mainCtx);

    // Actualizar medidor de colision para la UI (0.0 .. 1.0)
    const float totalAtten = (std::abs (lowDb) + std::abs (midDb) + std::abs (highDb));
    collisionAmount.store (juce::jlimit (0.0f, 1.0f, totalAtten / 18.0f));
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
// Entry point obligatorio: el host llama esto para instanciar el plugin
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new JMBVoxFitAudioProcessor();
}
