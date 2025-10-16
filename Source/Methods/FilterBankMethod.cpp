#include "FilterBankMethod.h"
#include <cmath>

FilterBankMethod::FilterBankMethod() {}

FilterBankMethod::~FilterBankMethod() = default;

float FilterBankMethod::computeRMS(const std::vector<float>& signal, int numSamples) {
    float sumSquares = 0.0f;
    for (int s = 0; s < numSamples; ++s)
        sumSquares += signal[s] * signal[s];
    return std::sqrt(sumSquares / static_cast<float>(numSamples));
}

float FilterBankMethod::compRMS(const std::vector<float>& signal, int numSamples, LPCoeffs coeffs) {
    std::vector<float> sig(numSamples, 0.0f);
    std::vector<float> filtered(numSamples, 0.0f);

    float x1 = 0.0f, x2 = 0.0f;
    float y1 = 0.0f, y2 = 0.0f;

    for (int s = 0; s < numSamples;++s)
        sig[s] = std::pow(signal[s],2);

    for (int s = 0; s < numSamples; ++s) {
        float x0 = sig[s];
        float y0 = coeffs.b0 * x0 + coeffs.b1 * x1 + coeffs.b2 * x2
            - coeffs.a1 * y1 - coeffs.a2 * y2;
        filtered[s] = y0;

        x2 = x1;
        x1 = x0;
        y2 = y1;
        y1 = y0;
    }

    return std::sqrt(std::max(filtered.back(), 0.0f));
}

void FilterBankMethod::processDataInterpolation(const float* modDataL, const float* modDataR,
    const float* carDataL, const float* carDataR,
    float* outDataL, float* outDataR,
    float minFreq, float maxFreq, float sampleRate,
    int samplesPerBlock, int numOfBands, int numOfChannels, int ms,
    float interpolationAlpha)
{
    static int prevNumChannels = -1;
    static int prevOverlapSize = -1;

    const int blockSize = samplesPerBlock;
    const int overlapSize = blockSize / 2;

    for (int s = 0; s < blockSize; ++s) {
        outDataL[s] = 0.0f;
        outDataR[s] = 0.0f;
    }

    static int prevNumOfBands = -1;

    if (prevNumChannels != numOfChannels || prevOverlapSize != overlapSize || prevNumOfBands != numOfBands) {
        x1Mod.assign(numOfChannels * numOfBands, 0.0f);
        x2Mod.assign(numOfChannels * numOfBands, 0.0f);
        y1Mod.assign(numOfChannels * numOfBands, 0.0f);
        y2Mod.assign(numOfChannels * numOfBands, 0.0f);

        x1Car.assign(numOfChannels * numOfBands, 0.0f);
        x2Car.assign(numOfChannels * numOfBands, 0.0f);
        y1Car.assign(numOfChannels * numOfBands, 0.0f);
        y2Car.assign(numOfChannels * numOfBands, 0.0f);

        ovaPrevBuffer.assign(numOfChannels, std::vector<float>(overlapSize, 0.0f));
        ova.assign(numOfChannels, std::vector<float>(overlapSize, 0.0f));

        prevNumChannels = numOfChannels;
        prevOverlapSize = overlapSize;
        prevNumOfBands = numOfBands;
    }

    bpCoeffs = computeBPCoeffs(numOfChannels, numOfBands, sampleRate, minFreq, maxFreq);
    LPCoeffs lpCoeffs = createLPfilter(sampleRate);

    for (int ch = 0; ch < numOfChannels; ++ch) {
        std::vector<float> allBandsCombined(blockSize, 0.0f);
        for (int band = 0; band < numOfBands; ++band) {

            int idx = ch * numOfBands + band;

            std::vector<float> filteredMod(blockSize, 0.0f);
            std::vector<float> filteredCar(blockSize, 0.0f);

            for (int s = 0; s < blockSize; ++s) {
                float x0Mod = (ch == 0) ? modDataL[s] : modDataR[s];
                float y0Mod = bpCoeffs[ch][band].b0 * x0Mod
                    + bpCoeffs[ch][band].b1 * x1Mod[idx]
                    + bpCoeffs[ch][band].b2 * x2Mod[idx]
                    - bpCoeffs[ch][band].a1 * y1Mod[idx]
                    - bpCoeffs[ch][band].a2 * y2Mod[idx];

                x2Mod[idx] = x1Mod[idx];
                x1Mod[idx] = x0Mod;
                y2Mod[idx] = y1Mod[idx];
                y1Mod[idx] = y0Mod;

                filteredMod[s] = y0Mod;
            }

            for (int s = 0; s < blockSize; ++s) {
                float x0Car = (ch == 0) ? carDataL[s] : carDataR[s];
                float y0Car = bpCoeffs[ch][band].b0 * x0Car
                    + bpCoeffs[ch][band].b1 * x1Car[idx]
                    + bpCoeffs[ch][band].b2 * x2Car[idx]
                    - bpCoeffs[ch][band].a1 * y1Car[idx]
                    - bpCoeffs[ch][band].a2 * y2Car[idx];

                x2Car[idx] = x1Car[idx];
                x1Car[idx] = x0Car;
                y2Car[idx] = y1Car[idx];
                y1Car[idx] = y0Car;

                filteredCar[s] = y0Car;
            }

            float rmsMod = compRMS(filteredMod, blockSize, lpCoeffs);
            float rmsCar = compRMS(filteredCar, blockSize, lpCoeffs);

            float refRms = 0.5f * (rmsMod + rmsCar + 1e-9f);

            if (rmsMod > 0.0f) {
                for (int s = 0; s < blockSize; ++s)
                    filteredMod[s] *= (refRms / rmsMod);
            }
            if (rmsCar > 0.0f) {
                for (int s = 0; s < blockSize; ++s)
                    filteredCar[s] *= (refRms / rmsCar);
            }

            float alpha = std::clamp(interpolationAlpha, 0.0f, 1.0f);
            for (int s = 0; s < blockSize; ++s) {
                allBandsCombined[s] += (1.0f - interpolationAlpha) * filteredMod[s] + interpolationAlpha * filteredCar[s];
            }
        }

        for (int s = 0; s < overlapSize; ++s) {
            outDataL[s] += (ch == 0) ? (ovaPrevBuffer[ch][s] + allBandsCombined[s]) : 0.0f;
            outDataR[s] += (ch == 1) ? (ovaPrevBuffer[ch][s] + allBandsCombined[s]) : 0.0f;
        }
        for (int s = overlapSize; s < blockSize; ++s) {
            outDataL[s] += (ch == 0) ? allBandsCombined[s] : 0.0f;
            outDataR[s] += (ch == 1) ? allBandsCombined[s] : 0.0f;
        }

        for (int s = 0; s < overlapSize; ++s) {
            ovaPrevBuffer[ch][s] = allBandsCombined[overlapSize + s];
        }
    }
}

void FilterBankMethod::processDataCross(const float* modDataL, const float* modDataR,
    const float* carDataL, const float* carDataR,
    float* outDataL, float* outDataR,
    float minFreq, float maxFreq, float sampleRate,
    int samplesPerBlock, int numOfBands, int numOfChannels, int ms)
{
    static int prevNumChannels = -1;
    static int prevOverlapSize = -1;

    const int blockSize = samplesPerBlock;
    const int overlapSize = blockSize / 2;

    for (int s = 0; s < blockSize; ++s) {
        outDataL[s] = 0.0f;
        outDataR[s] = 0.0f;
    }

    static int prevNumOfBands = -1;

    if (prevNumChannels != numOfChannels || prevOverlapSize != overlapSize || prevNumOfBands != numOfBands) {
        x1Mod.assign(numOfChannels * numOfBands, 0.0f);
        x2Mod.assign(numOfChannels * numOfBands, 0.0f);
        y1Mod.assign(numOfChannels * numOfBands, 0.0f);
        y2Mod.assign(numOfChannels * numOfBands, 0.0f);

        x1Car.assign(numOfChannels * numOfBands, 0.0f);
        x2Car.assign(numOfChannels * numOfBands, 0.0f);
        y1Car.assign(numOfChannels * numOfBands, 0.0f);
        y2Car.assign(numOfChannels * numOfBands, 0.0f);

        ovaPrevBuffer.assign(numOfChannels, std::vector<float>(overlapSize, 0.0f));
        ova.assign(numOfChannels, std::vector<float>(overlapSize, 0.0f));

        prevNumChannels = numOfChannels;
        prevOverlapSize = overlapSize;
        prevNumOfBands = numOfBands;
    }

    bpCoeffs = computeBPCoeffs(numOfChannels, numOfBands, sampleRate, minFreq, maxFreq);
    LPCoeffs lpCoeffs = createLPfilter(sampleRate);

    for (int ch = 0; ch < numOfChannels; ++ch) {

        std::vector<float> allBandsCar(blockSize, 0.0f);

        for (int band = 0; band < numOfBands; ++band) {
            int idx = ch * numOfBands + band;

            std::vector<float> filteredMod(blockSize, 0.0f);
            std::vector<float> filteredCar(blockSize, 0.0f);

            for (int s = 0; s < blockSize; ++s) {
                float x0Mod = (ch == 0) ? modDataL[s] : modDataR[s];
                float y0Mod = bpCoeffs[ch][band].b0 * x0Mod
                    + bpCoeffs[ch][band].b1 * x1Mod[idx]
                    + bpCoeffs[ch][band].b2 * x2Mod[idx]
                    - bpCoeffs[ch][band].a1 * y1Mod[idx]
                    - bpCoeffs[ch][band].a2 * y2Mod[idx];

                x2Mod[idx] = x1Mod[idx];
                x1Mod[idx] = x0Mod;
                y2Mod[idx] = y1Mod[idx];
                y1Mod[idx] = y0Mod;

                filteredMod[s] = y0Mod;
            }

            for (int s = 0; s < blockSize; ++s) {
                float x0Car = (ch == 0) ? carDataL[s] : carDataR[s];
                float y0Car = bpCoeffs[ch][band].b0 * x0Car
                    + bpCoeffs[ch][band].b1 * x1Car[idx]
                    + bpCoeffs[ch][band].b2 * x2Car[idx]
                    - bpCoeffs[ch][band].a1 * y1Car[idx]
                    - bpCoeffs[ch][band].a2 * y2Car[idx];

                x2Car[idx] = x1Car[idx];
                x1Car[idx] = x0Car;
                y2Car[idx] = y1Car[idx];
                y1Car[idx] = y0Car;

                filteredCar[s] = y0Car;
            }

            float rms = computeRMS(filteredMod, blockSize);

            for (int s = 0; s < blockSize; ++s) {
                filteredCar[s] *= rms;
                allBandsCar[s] += filteredCar[s];
            }
        }

        for (int s = 0; s < overlapSize; ++s) {
            outDataL[s] += (ch == 0) ? (ovaPrevBuffer[ch][s] + allBandsCar[s]) : 0.0f;
            outDataR[s] += (ch == 1) ? (ovaPrevBuffer[ch][s] + allBandsCar[s]) : 0.0f;
        }

        for (int s = overlapSize; s < blockSize; ++s) {
            outDataL[s] += (ch == 0) ? allBandsCar[s] : 0.0f;
            outDataR[s] += (ch == 1) ? allBandsCar[s] : 0.0f;
        }

        for (int s = 0; s < overlapSize; ++s) {
            ovaPrevBuffer[ch][s] = allBandsCar[overlapSize + s];
        }
    }
}

std::vector<std::vector<BPCoeffs>> FilterBankMethod::computeBPCoeffs(
    int numOfChannels, int numOfBands, float sampleRate, float minFreq, float maxFreq) {

    std::vector<std::vector<BPCoeffs>> coeffs(numOfChannels, std::vector<BPCoeffs>(numOfBands));    
    float ratio = std::pow(maxFreq / minFreq, 1.0f / numOfBands);

    for (int ch = 0; ch < numOfChannels; ++ch) {
        for (int i = 0; i < numOfBands; ++i) {
            float f1 = minFreq * std::pow(ratio, i);
            float f2 = f1 * ratio;
            float fc = std::sqrt(f1 * f2);
            float bw = f2 - f1;
            float Q = std::clamp(fc / bw, 0.1f, 20.0f);

            float K = std::tan(juce::MathConstants<float>::pi * fc / sampleRate);
            float K2 = K * K;
            float den = K2 * Q + K + Q;

            float b0 = K / den;
            float b1 = 0.0f;
            float b2 = -K / den;
            float a1 = (2 * Q * (K2 - 1)) / den;
            float a2 = (K2 * Q - K + Q) / den;

            coeffs[ch][i] = BPCoeffs{ b0, b1, b2, a1, a2, fc, bw, Q };
        }
    }
    return coeffs;
}


LPCoeffs FilterBankMethod::createLPfilter(float sampleRate) {
    int fc = 50;
    float Q = 1 / std::sqrt(2);
    float K = std::tan(juce::MathConstants<float>::pi * fc / sampleRate);
    float K2 = K * K;
    float den = K2 * Q + K + Q;

    float b0 = K2 * Q / den;
    float b1 = 2 * K2 * Q / den;
    float b2 = K2 * Q / den;
    float a1 = (2 * Q * (K2 - 1)) / den;
    float a2 = (K2 * Q - K + Q) / den;

    return LPCoeffs{ b0, b1, b2, a1, a2};
}