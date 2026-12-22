#pragma once
#include "PluginProcessor.h"

class HorizonAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                          private juce::Timer
{
public:
    explicit HorizonAudioProcessorEditor (HorizonAudioProcessor&);
    ~HorizonAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    class RetroLookAndFeel final : public juce::LookAndFeel_V4
    {
    public:
        void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                               float sliderPosProportional, float rotaryStartAngle,
                               float rotaryEndAngle, juce::Slider&) override;
    };

    void timerCallback() override;
    void paintMeter (juce::Graphics&) const;

    HorizonAudioProcessor& processor;
    RetroLookAndFeel retroLook;
    juce::Slider excitation;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    float displayPeak = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HorizonAudioProcessorEditor)
};
