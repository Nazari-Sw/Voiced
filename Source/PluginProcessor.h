#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>

// Voiced — realzador dinámico de "aire" para voces.
// (c) 2026 Nazari Software
//
// Dos bandas (Mid Air y High Air). Cada una suma a la señal original:
//   1) un realce de agudos (filtro paso-alto en paralelo, actúa como shelf)
//   2) armónicos generados a partir de una banda algo más grave (excitador)
// La cantidad se reduce automáticamente cuando la banda ya domina la señal
// (sibilancias, platillos), por eso el brillo no se vuelve áspero.
class VoicedAudioProcessor : public juce::AudioProcessor
{
public:
    VoicedAudioProcessor();
    ~VoicedAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Voiced"; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    juce::AudioProcessorValueTreeState apvts;

    // Actividad de cada banda (cuánto se está sumando, 0..1) para la interfaz
    std::atomic<float> uiMidActivity  { 0.0f };
    std::atomic<float> uiHighActivity { 0.0f };
    std::atomic<float> uiOutputPeak   { 0.0f };

private:
    struct AirBand
    {
        // Frecuencias base (Hz)
        float bandFreq = 3000.0f;     // a partir de aquí se realza
        float sourceFreq = 1500.0f;   // banda de la que salen los armónicos
        float dynThreshold = 0.4f;    // relación banda/señal donde empieza a frenar
        float shelfDb = 7.0f;         // realce máximo del shelf (dB) con la perilla al 100 %
        float maxExcite = 0.25f;      // cantidad máxima de armónicos

        // Shelf de agudos fijo (al máximo); la perilla mezcla entre seco y shelf,
        // así el realce nunca resta en ninguna frecuencia.
        std::vector<juce::dsp::IIR::Filter<float>> shelf;
        juce::dsp::StateVariableTPTFilter<float> detectHP, sourceHP, exciteHP, exciteHP2;
        std::vector<float> bandEnv;

        void prepare (double sampleRate, int numChannels);
        void reset();
        float process (int ch, float x, float fullEnv, float amount,
                       float attCoef, float relCoef, float& activityAccum);
    };

    void updateEnvelopeCoefs (double rate);

    std::atomic<float>* pMid  = nullptr;
    std::atomic<float>* pHigh = nullptr;
    std::atomic<float>* pTrim = nullptr;

    juce::SmoothedValue<float> midAmount, highAmount, trimGain;

    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;
    AirBand midBand, highBand;
    std::vector<float> fullEnv;
    float attCoef = 0.0f, relCoef = 0.0f;
    float midActivity = 0.0f, highActivity = 0.0f, outPeak = 0.0f;
    float meterDecay = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoicedAudioProcessor)
};
