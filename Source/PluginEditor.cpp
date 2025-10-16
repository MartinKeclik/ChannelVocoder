/*
  ==============================================================================

    This file contains the basic framework code for a JUCE plugin editor.

  ==============================================================================
*/

#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
ChannelVocoderAudioProcessorEditor::ChannelVocoderAudioProcessorEditor (ChannelVocoderAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    // Make sure that before the constructor has finished, you've set the
    // editor's size to whatever you need it to be.
    setSize (800, 600);

    method.addItemList({ "Mic", "MIDI", "Filter Bank", "LPC", "Cepstrum"}, 1);
    addAndMakeVisible(method);
    methodAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(audioProcessor.params, "METHOD", method);

    crossOrInter.addItemList({ "Cross Synthesis", "Spectral Interpolation" }, 1);
    addAndMakeVisible(crossOrInter);
    crossOrInterAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(audioProcessor.params, "CROSS_OR_INTER", crossOrInter);
    crossOrInterLabel.setText("Cross Synthesis or Spectral Interpolation", juce::dontSendNotification);
    addAndMakeVisible(crossOrInterLabel);


    ratioSlider.setRange(0.0f, 1.0f, 0.01f);
    addAndMakeVisible(ratioSlider);
    ratioAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.params, "RATIO", ratioSlider);
    ratioSliderLabel.setText("Ratio", juce::dontSendNotification);
    addAndMakeVisible(numOfBandsSliderLabel);

    // Filter Bank
    numOfBandsSlider.setRange(1, 100, 1);
    addAndMakeVisible(numOfBandsSlider);
    numOfBandsSliderAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.params, "NUM_OF_BANDS", numOfBandsSlider);
    numOfBandsSliderLabel.setText("Number of Bands", juce::dontSendNotification);
    addAndMakeVisible(numOfBandsSliderLabel);

    minFreqSlider.setRange(20, 5000, 1);
    addAndMakeVisible(minFreqSlider);
    minFreqSliderAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.params, "MIN_FREQ", minFreqSlider);
    minFreqSliderLabel.setText("Min Freq", juce::dontSendNotification);
    addAndMakeVisible(minFreqSliderLabel);
    
    maxFreqSlider.setRange(6000, 20000, 1);
    addAndMakeVisible(maxFreqSlider);
    maxFreqSliderAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.params, "MAX_FREQ", maxFreqSlider);
    maxFreqSliderLabel.setText("Max Freq", juce::dontSendNotification);
    addAndMakeVisible(maxFreqSliderLabel, juce::dontSendNotification);
    

    // Linear Predictive Coding
    lpcPredCoeff.setRange(1, 100, 1);
    addAndMakeVisible(lpcPredCoeff);
    lpcPredCoeffAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.params, "LPC_PRED_COEFF", lpcPredCoeff);
    lpcPredCoeffLabel.setText("LPC Prediction Coefficient", juce::dontSendNotification);
    addAndMakeVisible(lpcPredCoeffLabel);


    // Cepstral Method
    fftOrderSlider.setRange(10, 13, 1);
    addAndMakeVisible(fftOrderSlider);
    fftOrderSliderAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.params, "FFT_ORDER", fftOrderSlider);
    fftOrderSliderLabel.setText("FFT Order", juce::dontSendNotification);
    addAndMakeVisible(fftOrderSliderLabel);

    ms.setRange(10, 30, 1);
    addAndMakeVisible(ms);
    msAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.params, "MS", ms);

}

ChannelVocoderAudioProcessorEditor::~ChannelVocoderAudioProcessorEditor()
{
}

//==============================================================================
void ChannelVocoderAudioProcessorEditor::paint (juce::Graphics& g)
{
    // (Our component is opaque, so we must completely fill the background with a solid colour)
    g.fillAll (getLookAndFeel().findColour (juce::ResizableWindow::backgroundColourId));

    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (15.0f));
    g.drawFittedText ("Hello World!", getLocalBounds(), juce::Justification::centred, 1);
}

void ChannelVocoderAudioProcessorEditor::resized()
{
    method.setBounds(400, 50, 100, 50);
    methodLabel.attachToComponent(&method, true);

    crossOrInter.setBounds(650, 150, 100, 50);
    crossOrInterLabel.attachToComponent(&crossOrInter, true);

    ratioSlider.setBounds(550, 80, 200, 50);
    crossOrInterLabel.attachToComponent(&crossOrInter, true);

    // Filter Bank
    numOfBandsSlider.setBounds(100, 10, 200, 50);
    numOfBandsSliderLabel.attachToComponent(&numOfBandsSlider, true);

    minFreqSlider.setBounds(100, 80, 200, 50);
    minFreqSliderLabel.attachToComponent(&minFreqSlider, true);

    maxFreqSlider.setBounds(100, 140, 200, 50);
    maxFreqSliderLabel.attachToComponent(&maxFreqSlider, true);


    // Linear Predictive Coding
    lpcPredCoeff.setBounds(100, 210, 200, 50);
    lpcPredCoeffLabel.attachToComponent(&lpcPredCoeff, true);


    // Cepstral Method
    fftOrderSlider.setBounds(100, 280, 200, 50);
    fftOrderSliderLabel.attachToComponent(&fftOrderSlider, true);

    ms.setBounds(100, 350, 200, 50);
}

void ChannelVocoderAudioProcessorEditor::inputComboBox(juce::ComboBox* comboBoxChanged) {
    
}