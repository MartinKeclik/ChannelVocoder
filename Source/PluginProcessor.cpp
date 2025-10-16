/*
  ==============================================================================

    This file contains the basic framework code for a JUCE plugin processor.

  ==============================================================================
*/

#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Methods/FilterBankMethod.h"

//==============================================================================
ChannelVocoderAudioProcessor::ChannelVocoderAudioProcessor()
#ifndef JucePlugin_PreferredChannelConfigurations
    : AudioProcessor(BusesProperties()
#if ! JucePlugin_IsMidiEffect
#if ! JucePlugin_IsSynth
        .withInput("EmptyTrack", juce::AudioChannelSet::stereo(),true )
        .withInput("Modulator", juce::AudioChannelSet::discreteChannels(2), true)
        .withInput("Carrier", juce::AudioChannelSet::discreteChannels(2))
#endif
        .withOutput("Output", juce::AudioChannelSet::stereo(), true)
#endif
    ),
    params(*this, nullptr, "PARAMETERS", createParametersLayout())

#endif
{
    filterBankMethod = std::make_unique<FilterBankMethod>();
    lpcMethod = std::make_unique<LPCMethod>();
    cepstrumMethod = std::make_unique<CepstrumMethod>();
}

juce::AudioProcessorValueTreeState::ParameterLayout ChannelVocoderAudioProcessor::createParametersLayout() {
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back(std::make_unique<juce::AudioParameterChoice>("METHOD", "Method", juce::StringArray{ "Mic", "MIDI", "Filter Bank", "LPC", "Cepstrum"}, 1));
    params.push_back(std::make_unique<juce::AudioParameterChoice>("CROSS_OR_INTER", "Cross synthesis or Spectral Interpolation", juce::StringArray{ "Cross Synthesis", "Spectral Interpolation" }, 1));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("RATIO", "Ratio", 0.0f, 1.0f, 0.01f));
    params.push_back(std::make_unique<juce::AudioParameterInt>("NUM_OF_BANDS", "Number of Bands", 1, 100, 1));
    params.push_back(std::make_unique<juce::AudioParameterInt>("MIN_FREQ", "Minimal Frequency", 20, 5000, 1));
    params.push_back(std::make_unique<juce::AudioParameterInt>("MAX_FREQ", "Maximum Frequency", 6000, 20000, 1));
    params.push_back(std::make_unique<juce::AudioParameterInt>("LPC_PRED_COEFF", "LPC Prediction Coefficient", 1, 100, 1));
    params.push_back(std::make_unique<juce::AudioParameterInt>("MS", "Ms Interval", 10, 30, 1));
    params.push_back(std::make_unique<juce::AudioParameterInt>("FFT_ORDER", "FFT Order", 10, 13, 1));

    return { params.begin(), params.end() };
}

ChannelVocoderAudioProcessor::~ChannelVocoderAudioProcessor()
{
}

//==============================================================================
const juce::String ChannelVocoderAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool ChannelVocoderAudioProcessor::acceptsMidi() const
{
   #if JucePlugin_WantsMidiInput
    return true;
   #else
    return false;
   #endif
}

bool ChannelVocoderAudioProcessor::producesMidi() const
{
   #if JucePlugin_ProducesMidiOutput
    return true;
   #else
    return false;
   #endif
}

bool ChannelVocoderAudioProcessor::isMidiEffect() const
{
   #if JucePlugin_IsMidiEffect
    return true;
   #else
    return false;
   #endif
}

double ChannelVocoderAudioProcessor::getTailLengthSeconds() const
{
    return 0.0;
}

int ChannelVocoderAudioProcessor::getNumPrograms()
{
    return 1;   // NB: some hosts don't cope very well if you tell them there are 0 programs,
                // so this should be at least 1, even if you're not really implementing programs.
}

int ChannelVocoderAudioProcessor::getCurrentProgram()
{
    return 0;
}

void ChannelVocoderAudioProcessor::setCurrentProgram (int index)
{
}

const juce::String ChannelVocoderAudioProcessor::getProgramName (int index)
{
    return {};
}

void ChannelVocoderAudioProcessor::changeProgramName (int index, const juce::String& newName)
{
}

//==============================================================================
void ChannelVocoderAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    // Use this method as the place to do any pre-playback
    // initialisation that you need..
}

void ChannelVocoderAudioProcessor::releaseResources()
{
    // When playback stops, you can use this as an opportunity to free up any
    // spare memory, etc.
}





#ifndef JucePlugin_PreferredChannelConfigurations
bool ChannelVocoderAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    if (layouts.getMainInputChannels() != 4 || layouts.getMainInputChannels() != 2)
        return false;
    return true;
}

#endif


void ChannelVocoderAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    
    juce::ScopedNoDenormals noDenormals;
    auto totalNumInputChannels  = getTotalNumInputChannels();
    auto totalNumOutputChannels = getTotalNumOutputChannels();
    int samplesPerBlock = buffer.getNumSamples();
    int numChannels = buffer.getNumChannels();
    float sampleRate = getSampleRate();
    
    juce::AudioBuffer<float>& inBuffer = getBusBuffer(buffer, true, 0);
    inBuffer.clear();
    juce::AudioBuffer<float>& modBuffer = getBusBuffer(buffer, true, 1);
    juce::AudioBuffer<float>& carBuffer = getBusBuffer(buffer, true, 2);
    juce::AudioBuffer<float>& outBuffer = getBusBuffer(buffer, false, 0);
    outBuffer.clear();
    
    const float* inDataL = inBuffer.getReadPointer(0);
    const float* inDataR = inBuffer.getReadPointer(1);
    float* inDataLw = inBuffer.getWritePointer(0);
    float* inDataRw = inBuffer.getWritePointer(1);
    const float* modDataL = modBuffer.getReadPointer(0);
    const float* modDataR = modBuffer.getReadPointer(1);
    const float* carDataL = carBuffer.getReadPointer(0);
    const float* carDataR = carBuffer.getReadPointer(1);
    float* outDataL = outBuffer.getWritePointer(0);
    float* outDataR = outBuffer.getWritePointer(1);

    int method = static_cast<int>(params.getRawParameterValue("METHOD")->load());
    int crossOrInter = static_cast<int>(params.getRawParameterValue("CROSS_OR_INTER")->load());
    float ratio = static_cast<float>(params.getRawParameterValue("RATIO")->load());
    int numOfBands = static_cast<int>(params.getRawParameterValue("NUM_OF_BANDS")->load());
    int minFreq = static_cast<int>(params.getRawParameterValue("MIN_FREQ")->load());
    int maxFreq = static_cast<int>(params.getRawParameterValue("MAX_FREQ")->load());
    int lpcPredCoeff = static_cast<int>(params.getRawParameterValue("LPC_PRED_COEFF")->load());
    int ms = static_cast<int>(params.getRawParameterValue("MS")->load());
    int fftOrder = static_cast<int>(params.getRawParameterValue("FFT_ORDER")->load());

    switch (method) {
    case 0:
        for (int s = 0; s < samplesPerBlock; ++s) {
            inDataLw[s] = modDataL[s];
            inDataRw[s] = modDataR[s];
            outDataL[s] = inDataL[s];
            outDataR[s] = inDataR[s];
        }
        break;
    case 1:
        for (int s = 0; s < samplesPerBlock; ++s) {
            outDataL[s] = carDataL[s];
            outDataR[s] = carDataR[s];
        }
        break;
    case 2:
        if (crossOrInter == 0)
            filterBankMethod->processDataCross(modDataL, modDataR,
                carDataL, carDataR,
                outDataL, outDataR,
                minFreq, maxFreq, sampleRate,
                samplesPerBlock, numOfBands, numChannels, ms);
        else if (crossOrInter == 1)
            filterBankMethod->processDataInterpolation(modDataL, modDataR,
                carDataL, carDataR,
                outDataL, outDataR,
                minFreq, maxFreq, sampleRate,
                samplesPerBlock, numOfBands, numChannels, ms, ratio);
        break;
    case 3:
        if (crossOrInter == 0)
            lpcMethod->processDataCross(modDataL, modDataR, carDataL, carDataR, outDataL, outDataR, sampleRate, samplesPerBlock, numChannels, lpcPredCoeff);
        else if(crossOrInter == 1)
            lpcMethod->processDataInterpolation(modDataL, modDataR, carDataL, carDataR, outDataL, outDataR, sampleRate, samplesPerBlock, numChannels, lpcPredCoeff, ratio);
        break;
    case 4:
        if (crossOrInter == 0)
            cepstrumMethod->processDataCross(modDataL, modDataR,
                carDataL, carDataR,
                outDataL, outDataR,
                sampleRate, samplesPerBlock, numChannels,
                fftOrder);
        else if (crossOrInter == 1)
            cepstrumMethod->processDataInterpolation(modDataL, modDataR,
                carDataL, carDataR,
                outDataL, outDataR,
                sampleRate, samplesPerBlock, numChannels,
                fftOrder, ratio);
        break;
        break;
    default:
        outDataL = 0;
        outDataR = 0;
        break;
    }

    float targetDb = -0.5f;
    float targetLin = std::pow(10.0f, targetDb / 20);

    float max = 0.0f;
    for (int ch = 0; ch < numChannels; ++ch) {
        const float* data = (ch == 0) ? outDataL : outDataR;
        for (int i = 0; i < samplesPerBlock; ++i) {
            float absMax = std::abs(data[i]);
            max = (absMax > max) ? absMax : max;
        }
    }

    float gain = targetLin / max;

    outBuffer.applyGain(gain);
}

//==============================================================================
bool ChannelVocoderAudioProcessor::hasEditor() const
{
    return true; // (change this to false if you choose to not supply an editor)
}

juce::AudioProcessorEditor* ChannelVocoderAudioProcessor::createEditor()
{
    return new ChannelVocoderAudioProcessorEditor (*this);
}

//==============================================================================
void ChannelVocoderAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    // You should use this method to store your parameters in the memory block.
    // You could do that either as raw data, or use the XML or ValueTree classes
    // as intermediaries to make it easy to save and load complex data.
}

void ChannelVocoderAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    // You should use this method to restore your parameters from this memory block,
    // whose contents will have been created by the getStateInformation() call.
}

//==============================================================================
// This creates new instances of the plugin..
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ChannelVocoderAudioProcessor();
}
