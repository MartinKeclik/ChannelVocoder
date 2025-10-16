/*
  ==============================================================================

    This file contains the basic framework code for a JUCE plugin editor.

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"

//==============================================================================
/**
*/
class ChannelVocoderAudioProcessorEditor  : public juce::AudioProcessorEditor
{
public:
    ChannelVocoderAudioProcessorEditor (ChannelVocoderAudioProcessor&);
    ~ChannelVocoderAudioProcessorEditor() override;

    //==============================================================================
    void paint (juce::Graphics&) override;
    void resized() override;

    void inputComboBox(juce::ComboBox* comboBoxChanged);

private:
    // This reference is provided as a quick way for your editor to
    // access the processor object that created it.

    ChannelVocoderAudioProcessor& audioProcessor;

    juce::ComboBox crossOrInter;
    juce::Label crossOrInterLabel;
    
    juce::ComboBox method;
    juce::Label methodLabel;

    juce::Slider ratioSlider;
    juce::Label ratioSliderLabel;


    // Filter Bank
    juce::Slider numOfBandsSlider;
    juce::Label numOfBandsSliderLabel;

    juce::Slider minFreqSlider;
    juce::Label minFreqSliderLabel;

    juce::Slider maxFreqSlider;
    juce::Label maxFreqSliderLabel;


    // Linear Predictive Coding
    juce::Slider lpcPredCoeff;
    juce::Label lpcPredCoeffLabel;


    // Cepstrum
    juce::Slider fftOrderSlider;
    juce::Label fftOrderSliderLabel;

    juce::Slider ms;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> methodAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> crossOrInterAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> numOfBandsSliderAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> minFreqSliderAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> maxFreqSliderAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> lpcPredCoeffAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> ratioAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> fftOrderSliderAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> msAttachment;

    //LPCMethod lpcMethod;


    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChannelVocoderAudioProcessorEditor)
};
