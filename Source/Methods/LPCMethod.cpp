#include "LPCMethod.h"
#include <JuceHeader.h>


LPCMethod::LPCMethod() {};
LPCMethod::~LPCMethod() = default;

std::vector<float> LPCMethod::compAutoCorr(const float* signal, int samplesPerBlock, int order) {
    std::vector<float> autoCorr(order + 1, 0.0f);

    for (int lag = 0; lag <= order; ++lag) {
        float sum = 0.0f;
        for (int s = 0; s < samplesPerBlock - lag; ++s)
            sum += signal[s] * signal[s + lag];
        autoCorr[lag] = sum;
    }
    return autoCorr;
}


std::vector<float> levinsonDurbin(const std::vector<float>& r, int order, float& predictionError)
{
    std::vector<float> a(order, 0.0f);
    std::vector<float> a_prev(order, 0.0f);

    if (r[0] == 0.0f) {
        predictionError = 0.0f;
        return a;
    }

    predictionError = r[0];
    for (int i = 0; i < order; ++i)
    {
        float lambda = r[i + 1];


        for (int j = 0; j < i; ++j)
            lambda -= a_prev[j] * r[i - j];

        lambda /= predictionError;
        for (int j = 0; j < i; ++j)
            a[j] = a_prev[j] - lambda * a_prev[i - j - 1];

        a[i] = lambda;
        predictionError *= (1.0f - lambda * lambda);

        for (int j = 0; j <= i; ++j)
            a_prev[j] = a[j];
    }
    return a;
}


void computeResiduum(const float* inputSignal, float* residuum, const std::vector<float>& predCoeffs, int samplesPerBlock, int order) {
    for (int n = 0; n < samplesPerBlock; ++n) {
        float predicted = 0.0f;
        for (int k = 1; k <= std::min(n, order); ++k) {
            predicted += predCoeffs[k - 1] * inputSignal[n - k];
        }
        residuum[n] = inputSignal[n] - predicted;
    }
}

void applyLPCFilter(const float* inputSignal, float* outputSignal, const std::vector<float>& predCoeffs, int samplesPerBlock, int order) {
    for (int n = 0; n < samplesPerBlock; ++n) {
        float filteredSample = inputSignal[n];
        for (int k = 1; k <= std::min(n, order); ++k) {
            filteredSample += predCoeffs[k - 1] * outputSignal[n - k];
        }
        outputSignal[n] = filteredSample;
    }
}



void LPCMethod::processDataCross(
    const float* modDataL, const float* modDataR,
    const float* carDataL, const float* carDataR,
    float* outDataL, float* outDataR,
    float sampleRate, int samplesPerBlock, int numOfChannels, int order)
{
    static int prevNumChannels = -1;
    static int prevOverlapSize = -1;

    const int blockSize = samplesPerBlock;
    const int overlapSize = blockSize / 2;

    if (prevNumChannels != numOfChannels || prevOverlapSize != overlapSize) {
        ovaPrevBuffer.assign(numOfChannels, std::vector<float>(overlapSize, 0.0f));
        prevNumChannels = numOfChannels;
        prevOverlapSize = overlapSize;
    }

    for (int s = 0; s < blockSize; ++s) {
        outDataL[s] = 0.0f;
        outDataR[s] = 0.0f;
    }

    const float preEmphasisAlpha = 0.92f;
    std::vector<float> preEmphModL(samplesPerBlock);
    std::vector<float> preEmphModR(samplesPerBlock);

    preEmphModL[0] = modDataL[0];
    preEmphModR[0] = modDataR[0];
    for (int i = 1; i < samplesPerBlock; ++i) {
        preEmphModL[i] = modDataL[i] - preEmphasisAlpha * modDataL[i - 1];
        preEmphModR[i] = modDataR[i] - preEmphasisAlpha * modDataR[i - 1];
    }

    std::vector<float> window(samplesPerBlock);
    for (int n = 0; n < samplesPerBlock; ++n)
        window[n] = 0.54f - 0.46f * std::cos(2.0f * juce::MathConstants<float>::pi * n / (samplesPerBlock - 1));

    std::vector<float> modLcorr = compAutoCorr(preEmphModL.data(), samplesPerBlock, order);
    std::vector<float> modRcorr = compAutoCorr(preEmphModR.data(), samplesPerBlock, order);

    std::vector<float> r(order);
    std::vector<float> predCoeffs(order);
    std::vector<float> residuum(samplesPerBlock);
    std::vector<float> outputBuffer(samplesPerBlock);

    for (int ch = 0; ch < numOfChannels; ++ch) {
        float predError = 0.0f;
        predCoeffs = levinsonDurbin((ch == 0 ? modLcorr : modRcorr), order, predError);
        if (ch == 0) {
            computeResiduum(modDataL, residuum.data(), predCoeffs, samplesPerBlock, order);
            applyLPCFilter(carDataL, outputBuffer.data(), predCoeffs, samplesPerBlock, order);

            for (int s = 0; s < blockSize; ++s)
                outputBuffer[s] *= 0.7;

            for (int s = 0; s < overlapSize; ++s)
                outDataL[s] = ovaPrevBuffer[ch][s] + outputBuffer[s];
            for (int s = overlapSize; s < blockSize; ++s)
                outDataL[s] = outputBuffer[s];

            for (int s = 0; s < overlapSize; ++s)
                ovaPrevBuffer[ch][s] = outputBuffer[overlapSize + s];
        }
        else {
            computeResiduum(modDataR, residuum.data(), predCoeffs, samplesPerBlock, order);
            applyLPCFilter(carDataR, outputBuffer.data(), predCoeffs, samplesPerBlock, order);

            for (int s = 0; s < blockSize; ++s)
                outputBuffer[s] *= 0.7;

            for (int s = 0; s < overlapSize; ++s)
                outDataR[s] = ovaPrevBuffer[ch][s] + outputBuffer[s];
            for (int s = overlapSize; s < blockSize; ++s)
                outDataR[s] = outputBuffer[s];

            for (int s = 0; s < overlapSize; ++s)
                ovaPrevBuffer[ch][s] = outputBuffer[overlapSize + s];
        }
    }
}

void LPCMethod::processDataInterpolation(const float* modDataL, const float* modDataR,
    const float* carDataL, const float* carDataR,
    float* outDataL, float* outDataR,
    float sampleRate, int samplesPerBlock, int numOfChannels, int order, float ratio) {

    static int prevNumChannels = -1;
    static int prevOverlapSize = -1;

    const int blockSize = samplesPerBlock;
    const int overlapSize = blockSize / 2;

    if (prevNumChannels != numOfChannels || prevOverlapSize != overlapSize) {
        ovaPrevBuffer.assign(numOfChannels, std::vector<float>(overlapSize, 0.0f));
        prevNumChannels = numOfChannels;
        prevOverlapSize = overlapSize;
    }

    for (int s = 0; s < blockSize; ++s) {
        outDataL[s] = 0.0f;
        outDataR[s] = 0.0f;
    }

    const float preEmphasisAlpha = 0.96f;
    std::vector<float> preEmphModL(samplesPerBlock);
    std::vector<float> preEmphModR(samplesPerBlock);

    preEmphModL[0] = modDataL[0];
    preEmphModR[0] = modDataR[0];
    for (int i = 1; i < samplesPerBlock; ++i) {
        preEmphModL[i] = modDataL[i] - preEmphasisAlpha * modDataL[i - 1];
        preEmphModR[i] = modDataR[i] - preEmphasisAlpha * modDataR[i - 1];
    }

    std::vector<float> modLcorr = compAutoCorr(preEmphModL.data(), samplesPerBlock, order);
    std::vector<float> modRcorr = compAutoCorr(preEmphModR.data(), samplesPerBlock, order);

    std::vector<float> window(samplesPerBlock);
    for (int n = 0; n < samplesPerBlock; ++n)
        window[n] = 0.54f - 0.46f * std::cos(2.0f * juce::MathConstants<float>::pi * n / (samplesPerBlock - 1));

    std::vector<float> residuum(samplesPerBlock);
    std::vector<float> outputBuffer(samplesPerBlock);

    for (int ch = 0; ch < numOfChannels; ++ch) {
        const float* mod = (ch == 0) ? modDataL : modDataR;
        const float* car = (ch == 0) ? carDataL : carDataR;
        const std::vector<float>& modCorr = (ch == 0) ? modLcorr : modRcorr;

        std::vector<float> carCorr = compAutoCorr(car, samplesPerBlock, order);

        float errMod = 0.0f, errCar = 0.0f;
        std::vector<float> aMod = levinsonDurbin(modCorr, order, errMod);
        std::vector<float> aCar = levinsonDurbin(carCorr, order, errCar);
        std::vector<float> aInterp(order);
        for (int i = 0; i < order; ++i)
            aInterp[i] = ratio * aMod[i] + (1.0f - ratio) * aCar[i];

        computeResiduum(mod, residuum.data(), aInterp, samplesPerBlock, order);
        applyLPCFilter(car, outputBuffer.data(), aInterp, samplesPerBlock, order);

        for (int s = 0; s < samplesPerBlock; ++s)
            outputBuffer[s] *= window[s] * 0.8f;

        float* out = (ch == 0) ? outDataL : outDataR;
        for (int s = 0; s < overlapSize; ++s)
            out[s] = ovaPrevBuffer[ch][s] + outputBuffer[s];
        for (int s = overlapSize; s < blockSize; ++s)
            out[s] = outputBuffer[s];

        for (int s = 0; s < overlapSize; ++s)
            ovaPrevBuffer[ch][s] = outputBuffer[overlapSize + s];
    }
}

