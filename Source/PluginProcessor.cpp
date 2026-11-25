#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

namespace
{
constexpr int oversamplingStages = 2;   // 2^2 = 4x: los armónicos no producen aliasing

float envCoef (double seconds, double rate)
{
    return (float) (1.0 - std::exp (-1.0 / (seconds * rate)));
}

// Generador de armónicos pares (2º, 4º...) por rectificación de onda completa.
// Es proporcional a la entrada (no depende del volumen ni se dispara en los
// ataques) y no contiene la fundamental, así que no cancela nada de la voz.
// Para un tono puro, el 2º armónico sale a -7.5 dB; exciteHP quita el resto
// (continua y graves).
inline float harmonicsOf (float x)
{
    return std::abs (x);
}
} // namespace

//==============================================================================
void VoicedAudioProcessor::AirBand::prepare (double sampleRate, int numChannels)
{
    dsp::ProcessSpec spec { sampleRate, 512u, (uint32) numChannels };

    auto coefs = dsp::IIR::Coefficients<float>::makeHighShelf (sampleRate, bandFreq, 0.6f,
                                                               Decibels::decibelsToGain (shelfDb));
    shelf.resize ((size_t) numChannels);
    for (auto& f : shelf)
    {
        f.coefficients = coefs;
        f.reset();
    }

    for (auto* f : { &detectHP, &sourceHP, &exciteHP, &exciteHP2 })
    {
        f->setType (dsp::StateVariableTPTFilterType::highpass);
        f->setResonance (1.0f / MathConstants<float>::sqrt2);
        f->prepare (spec);
    }
    detectHP.setCutoffFrequency (bandFreq);
    sourceHP.setCutoffFrequency (sourceFreq);
    exciteHP.setCutoffFrequency (bandFreq);
    exciteHP2.setCutoffFrequency (bandFreq);

    bandEnv.assign ((size_t) numChannels, 0.0f);
}

void VoicedAudioProcessor::AirBand::reset()
{
    for (auto& f : shelf) f.reset();
    detectHP.reset();
    sourceHP.reset();
    exciteHP.reset();
    exciteHP2.reset();
    std::fill (bandEnv.begin(), bandEnv.end(), 0.0f);
}

float VoicedAudioProcessor::AirBand::process (int ch, float x, float full, float amount,
                                              float att, float rel, float& activity)
{
    const float b = shelf[(size_t) ch].processSample (x) - x;   // lo que el shelf añade
    const float d = detectHP.processSample (ch, x);
    const float s = sourceHP.processSample (ch, x);

    // Excitador: armónicos suaves a partir de una banda algo más grave
    const float harmonics = harmonicsOf (s);
    // Filtro de 4º orden: solo pasan los armónicos nuevos, por encima de la banda
    const float e = exciteHP2.processSample (ch, exciteHP.processSample (ch, harmonics));

    // Parte dinámica: si la banda ya domina la señal (sibilancia), frena.
    auto& be = bandEnv[(size_t) ch];
    const float ad = std::abs (d);
    be += (ad > be ? att : rel) * (ad - be);
    const float ratio = be / (full + 1.0e-6f) / dynThreshold;
    const float dyn = 1.0f / (1.0f + ratio * ratio * ratio);

    const float shelfGain  = std::pow (amount, 1.3f);
    const float exciteGain = maxExcite * amount;
    const float added = dyn * (shelfGain * b + exciteGain * e);

    activity = jmax (activity, std::abs (added));
    return added;
}

//==============================================================================
VoicedAudioProcessor::VoicedAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  AudioChannelSet::stereo(), true)
                          .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createParameterLayout())
{
    pMid  = apvts.getRawParameterValue ("mid");
    pHigh = apvts.getRawParameterValue ("high");
    pTrim = apvts.getRawParameterValue ("trim");

    midBand.bandFreq = 3500.0f;   midBand.sourceFreq = 1700.0f;
    midBand.dynThreshold = 0.45f; midBand.shelfDb = 7.0f;   midBand.maxExcite = 0.45f;

    highBand.bandFreq = 11000.0f;  highBand.sourceFreq = 5000.0f;
    highBand.dynThreshold = 0.35f; highBand.shelfDb = 10.0f; highBand.maxExcite = 0.4f;
}

AudioProcessorValueTreeState::ParameterLayout VoicedAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<RangedAudioParameter>> params;

    auto pct = AudioParameterFloatAttributes()
                   .withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " %"; })
                   .withLabel ("%");
    auto db = AudioParameterFloatAttributes()
                  .withStringFromValueFunction ([] (float v, int) { return (v > 0.0f ? "+" : "") + String (v, 1) + " dB"; })
                  .withLabel ("dB");

    params.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "mid", 1 }, "Mid Air",
                                                             NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f, pct));
    params.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "high", 1 }, "High Air",
                                                             NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f, pct));
    params.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "trim", 1 }, "Trim",
                                                             NormalisableRange<float> (-18.0f, 6.0f, 0.1f), 0.0f, db));

    return { params.begin(), params.end() };
}

bool VoicedAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo())
        return false;
    return out == layouts.getMainInputChannelSet();
}

void VoicedAudioProcessor::updateEnvelopeCoefs (double rate)
{
    attCoef = envCoef (0.0015, rate);   // 1.5 ms
    relCoef = envCoef (0.060, rate);    // 60 ms
}

void VoicedAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const int numCh = jmax (1, getTotalNumOutputChannels());

    oversampler = std::make_unique<dsp::Oversampling<float>> ((size_t) numCh, (size_t) oversamplingStages,
                                                              dsp::Oversampling<float>::filterHalfBandPolyphaseIIR,
                                                              true, true);
    oversampler->initProcessing ((size_t) samplesPerBlock);
    setLatencySamples ((int) std::round (oversampler->getLatencyInSamples()));

    const double osRate = sampleRate * (double) oversampler->getOversamplingFactor();
    midBand.prepare (osRate, numCh);
    highBand.prepare (osRate, numCh);
    fullEnv.assign ((size_t) numCh, 0.0f);
    updateEnvelopeCoefs (osRate);

    for (auto* s : { &midAmount, &highAmount, &trimGain })
        s->reset (osRate, 0.05);
    midAmount.setCurrentAndTargetValue (pMid->load() * 0.01f);
    highAmount.setCurrentAndTargetValue (pHigh->load() * 0.01f);
    trimGain.setCurrentAndTargetValue (Decibels::decibelsToGain (pTrim->load()));

    meterDecay = std::exp (-(float) samplesPerBlock / (float) (0.25 * sampleRate));
    midActivity = highActivity = outPeak = 0.0f;
}

void VoicedAudioProcessor::releaseResources()
{
    if (oversampler != nullptr)
        oversampler->reset();
}

void VoicedAudioProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;

    const int numIn  = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    for (int ch = numIn; ch < numOut; ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    if (oversampler == nullptr || buffer.getNumSamples() == 0)
        return;

    midAmount.setTargetValue (pMid->load() * 0.01f);
    highAmount.setTargetValue (pHigh->load() * 0.01f);
    trimGain.setTargetValue (Decibels::decibelsToGain (pTrim->load()));

    dsp::AudioBlock<float> block (buffer.getArrayOfWritePointers(), (size_t) numOut, (size_t) buffer.getNumSamples());
    auto os = oversampler->processSamplesUp (block);

    const int n = (int) os.getNumSamples();
    const int numCh = (int) os.getNumChannels();
    float midAct = 0.0f, highAct = 0.0f;

    for (int i = 0; i < n; ++i)
    {
        const float mid  = midAmount.getNextValue();
        const float high = highAmount.getNextValue();
        const float trim = trimGain.getNextValue();

        for (int ch = 0; ch < numCh; ++ch)
        {
            float* d = os.getChannelPointer ((size_t) ch);
            const float x = d[i];

            auto& fe = fullEnv[(size_t) ch];
            const float ax = std::abs (x);
            fe += (ax > fe ? attCoef : relCoef) * (ax - fe);

            const float y = x
                          + midBand.process  (ch, x, fe, mid,  attCoef, relCoef, midAct)
                          + highBand.process (ch, x, fe, high, attCoef, relCoef, highAct);
            d[i] = y * trim;
        }
    }

    oversampler->processSamplesDown (block);

    // Medidores para la interfaz
    midActivity  = jmax (midAct,  midActivity  * meterDecay);
    highActivity = jmax (highAct, highActivity * meterDecay);
    float peak = 0.0f;
    for (int ch = 0; ch < numOut; ++ch)
        peak = jmax (peak, buffer.getMagnitude (ch, 0, buffer.getNumSamples()));
    outPeak = jmax (peak, outPeak * meterDecay);

    uiMidActivity.store (midActivity);
    uiHighActivity.store (highActivity);
    uiOutputPeak.store (outPeak);
}

//==============================================================================
AudioProcessorEditor* VoicedAudioProcessor::createEditor()
{
    return new VoicedAudioProcessorEditor (*this);
}

void VoicedAudioProcessor::getStateInformation (MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void VoicedAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VoicedAudioProcessor();
}
