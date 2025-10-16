#pragma once
#include <JuceHeader.h>

struct BPCoeffs {
    float b0, b1, b2;
    float a1, a2;
    float fc;
    float bw;
    float Q;
};

struct LPCoeffs {
    float b0, b1, b2;
    float a1, a2;
};

struct FilterState {
    float x1 = 0.0f, x2 = 0.0f;
    float y1 = 0.0f, y2 = 0.0f;
};

class FilterBankMethod {
public:
    FilterBankMethod();
    ~FilterBankMethod();
    void getFreqBands(int minFreq, int maxFreq, int numOfBands);
    void updateFilters(int numOfChannels, int numOfBands, int minFreq, int maxFreq, double sampleRate);
    void prepareToPlay(float sampleRate, int samplesPerBlock, int numChannels, int numOfBands, int minFreq, int maxFreq);
    std::vector<std::vector<BPCoeffs>> computeBPCoeffs(int numOfChannels, int numOfBands, float sampleRate, float minFreq, float maxFreq);
    LPCoeffs createLPfilter(float sampleRate);
    float computeRMS(const std::vector<float>& signal, int numSamples);
    float compRMS(const std::vector<float>& signal, int numSamples, LPCoeffs coeffs);
    void processDataInterpolation(const float* modDataL, const float* modDataR, const float* carDataL, const float* carDataR, float* outDataL, 
        float* outDataR, float minFreq, float maxFreq, float sampleRate, int samplesPerBlock, int numOfBands, int numOfChannels, int ms, float ratio);
    void processDataCross(const float* modDataL, const float* modDataR, const float* carDataL, const float* carDataR, float* outDataL, float* outDataR,
        float minFreq, float maxFreq, float sampleRate, int samplesPerBlock, int numOfBands, int numOfChannels, int ms);


private:
    std::vector<std::vector<float>> ovaPrevBuffer;
    std::vector<std::vector<float>> ova;
    std::vector<float> filteredMod;
    std::vector<float> filteredCar;
    std::vector<float> allBandsCar;
    std::vector<float> x1Mod, x2Mod, y1Mod, y2Mod;
    std::vector<float> x1Car, x2Car, y1Car, y2Car;
    std::vector<std::vector<BPCoeffs>> bpCoeffs;
    std::vector<LPCoeffs> lpCoeffs;
};
