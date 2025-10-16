#pragma once

#include <JuceHeader.h>
class LPCMethod
{
public:
    LPCMethod();
    ~LPCMethod();

    std::vector<float> compAutoCorr(const float* signal, int samplesPerBlock, int order);
    void processDataCross(const float* modDataL, const float* modDataR,
        const float* carDataL, const float* carDataR,
        float* outDataL, float* outDataR,
        float sampleRate, int samplesPerBlock, int numOfChannels, int order);

    void processDataInterpolation(const float* modDataL, const float* modDataR,
        const float* carDataL, const float* carDataR,
        float* outDataL, float* outDataR,
        float sampleRate, int samplesPerBlock, int numOfChannels, int order, float ratio);

private:
    std::vector<std::vector<float>> ovaPrevBuffer;
    std::vector<std::vector<float>> lpcFilterState;
    int prevNumChannels = -1;
    int prevOverlapSize = -1;
};
