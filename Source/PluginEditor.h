#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

namespace vc
{
// Paleta de Nazari Software (la misma de GainDuck)
namespace colours
{
    const juce::Colour background  { 0xff12141b };
    const juce::Colour panel       { 0xff1a1d27 };
    const juce::Colour panelLight  { 0xff242836 };
    const juce::Colour outline     { 0xff2e3344 };
    const juce::Colour teal        { 0xff2fa39a };
    const juce::Colour blue        { 0xff3d4f9e };
    const juce::Colour purple      { 0xff8b5cb4 };
    const juce::Colour text        { 0xffe8eaf2 };
    const juce::Colour textDim     { 0xff8a90a6 };
}

class LookAndFeel : public juce::LookAndFeel_V4
{
public:
    LookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
};

//==============================================================================
// Perilla con título y un halo que se ilumina según cuánto aire se está sumando
class Knob : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState&, const juce::String& paramId,
          const juce::String& title, const juce::String& subtitle, bool large);
    void resized() override;
    void paint (juce::Graphics&) override;
    void setActivity (float a);
    juce::Slider slider;
private:
    juce::String title, subtitle;
    bool large;
    float activity = 0.0f;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

class OutputMeter : public juce::Component
{
public:
    void paint (juce::Graphics&) override;
    void setLevel (float linearPeak);
private:
    float level = 0.0f;
};
} // namespace vc

//==============================================================================
class VoicedAudioProcessorEditor : public juce::AudioProcessorEditor,
                                   private juce::Timer
{
public:
    explicit VoicedAudioProcessorEditor (VoicedAudioProcessor&);
    ~VoicedAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    VoicedAudioProcessor& proc;
    vc::LookAndFeel lnf;
    juce::Image logo, titleImage, companyImage;

    vc::Knob midKnob, highKnob, trimKnob;
    vc::OutputMeter meter;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoicedAudioProcessorEditor)
};
