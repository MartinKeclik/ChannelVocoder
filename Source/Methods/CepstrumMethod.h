#pragma once
#include <JuceHeader.h>

class CepstrumMethod {
public:
    CepstrumMethod();
    ~CepstrumMethod();

    void processDataCross(const float* modDataL, const float* modDataR,
        const float* carDataL, const float* carDataR,
        float* outDataL, float* outDataR,
        float sampleRate, int samplesPerBlock, int numOfChannels,
        int fftOrder);
    void processDataInterpolation(const float* modDataL, const float* modDataR,
        const float* carDataL, const float* carDataR,
        float* outDataL, float* outDataR,
        float sampleRate, int samplesPerBlock, int numOfChannels,
        int fftOrder,
        float ratio);
private:

    int fftOrder;
    std::unique_ptr<juce::dsp::FFT> fft;
    std::vector<float> prevPhases;
    
    std::vector<std::vector<float>> previousPhases;
    std::vector<std::vector<float>> overlapBuffer;
    std::vector<float> window;



    std::vector<float> mod;
    std::vector<float> car;
    std::vector<float> env;

    std::vector<float> hammWindow;
    std::vector<float> overlapNorm;
    std::vector<std::vector<float>> prevOverlapBuffer;



    std::vector<std::vector<float>> olaPrevBuffer;
    std::vector<float> outBuffer;
};