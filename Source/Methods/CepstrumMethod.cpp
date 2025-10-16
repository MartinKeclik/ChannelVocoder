#include "CepstrumMethod.h"
#include <juce_dsp/juce_dsp.h>

CepstrumMethod::CepstrumMethod() {};
CepstrumMethod::~CepstrumMethod() = default;




void CepstrumMethod::processDataInterpolation(const float* modDataL, const float* modDataR,
    const float* carDataL, const float* carDataR,
    float* outDataL, float* outDataR,
    float sampleRate, int samplesPerBlock, int numOfChannels,
    int fftOrder,
    float ratio)
{
    int fftSize = 1 << fftOrder;
    int halfSize = fftSize / 2;

    if (fftOrder != this->fftOrder) {
        this->fftOrder = fftOrder;
        fft = std::make_unique<juce::dsp::FFT>(fftOrder);
    }

    mod.assign(fftSize * 2, 0.0f);
    car.assign(fftSize * 2, 0.0f);
    env.assign(fftSize * 2, 0.0f);

    if (window.size() != fftSize) {
        window.resize(fftSize);
        for (int i = 0; i < fftSize; ++i)
            window[i] = 0.5f * (1.0f - std::cos(juce::MathConstants<float>::twoPi * i / (fftSize - 1)));
    }

    if (previousPhases.size() != numOfChannels || previousPhases[0].size() != halfSize + 1) {
        previousPhases.assign(numOfChannels, std::vector<float>(halfSize + 1, 0.0f));
    }

    if (overlapBuffer.size() != numOfChannels || overlapBuffer[0].size() != halfSize) {
        overlapBuffer.assign(numOfChannels, std::vector<float>(halfSize, 0.0f));
    }

    float epsilon = 1e-6f;

    for (int ch = 0; ch < numOfChannels; ++ch) {
        for (int s = 0; s < fftSize; ++s) {
            float modSample = (s < samplesPerBlock) ? (ch == 0 ? modDataL[s] : modDataR[s]) : 0.0f;
            float carSample = (s < samplesPerBlock) ? (ch == 0 ? carDataL[s] : carDataR[s]) : 0.0f;

            modSample *= window[s];
            carSample *= window[s];

            mod[2 * s] = modSample;
            mod[2 * s + 1] = 0.0f;

            car[2 * s] = carSample;
            car[2 * s + 1] = 0.0f;
        }

        fft->performRealOnlyForwardTransform(mod.data());
        fft->performRealOnlyForwardTransform(car.data());

        for (int s = 0; s <= halfSize; ++s) {
            float reMod = mod[2 * s];
            float imMod = mod[2 * s + 1];
            float magMod = std::sqrt(reMod * reMod + imMod * imMod) + epsilon;
            env[2 * s] = std::log(magMod);
            env[2 * s + 1] = 0.0f;
        }

        fft->performRealOnlyInverseTransform(env.data());

        int quefrencyCut = 40;
        for (int s = quefrencyCut; s < fftSize - quefrencyCut; ++s) {
            env[2 * s] = 0.0f;
            env[2 * s + 1] = 0.0f;
        }

        fft->performRealOnlyForwardTransform(env.data());

        for (int s = 0; s <= halfSize; ++s) {
            float reMod = mod[2 * s];
            float imMod = mod[2 * s + 1];
            float magModOrig = std::sqrt(reMod * reMod + imMod * imMod) + epsilon;

            float logMagMod = env[2 * s];
            float magModFilt = std::exp(logMagMod);

            mod[2 * s] = (reMod / magModOrig) * magModFilt;
            mod[2 * s + 1] = (imMod / magModOrig) * magModFilt;
        }

        auto energy = [&](const std::vector<float>& spectrum) {
            float sum = 0.0f;
            for (int i = 0; i <= halfSize; ++i) {
                float re = spectrum[2 * i];
                float im = spectrum[2 * i + 1];
                sum += re * re + im * im;
            }
            return sum;
            };

        float energyCar = energy(car);
        float energyMod = energy(mod);
        float normFactor = std::sqrt(energyCar / (energyMod + epsilon));

        for (int s = 0; s <= halfSize; ++s) {
            mod[2 * s] *= normFactor;
            mod[2 * s + 1] *= normFactor;
        }

        for (int s = 0; s <= halfSize; ++s) {
            car[2 * s] = (1.0f - ratio) * car[2 * s] + ratio * mod[2 * s];
            car[2 * s + 1] = (1.0f - ratio) * car[2 * s + 1] + ratio * mod[2 * s + 1];
        }

        for (int s = 0; s <= halfSize; ++s) {
            float re = car[2 * s];
            float im = car[2 * s + 1];
            float currentPhase = std::atan2(im, re);

            float& prevPhase = previousPhases[ch][s];
            float deltaPhase = currentPhase - prevPhase;

            while (deltaPhase > juce::MathConstants<float>::pi)
                deltaPhase -= juce::MathConstants<float>::twoPi;
            while (deltaPhase < -juce::MathConstants<float>::pi)
                deltaPhase += juce::MathConstants<float>::twoPi;

            prevPhase += deltaPhase;

            float mag = std::sqrt(re * re + im * im);
            car[2 * s] = mag * std::cos(prevPhase);
            car[2 * s + 1] = mag * std::sin(prevPhase);
        }

        fft->performRealOnlyInverseTransform(car.data());

        float* outChannel = (ch == 0) ? outDataL : outDataR;

        for (int s = 0; s < fftSize; ++s) {
            float sample = car[2 * s] * window[s];
            if (s < halfSize) {
                sample += overlapBuffer[ch][s];
            }

            if (s < samplesPerBlock) {
                outChannel[s] = sample;
            }

            if (s >= halfSize) {
                overlapBuffer[ch][s - halfSize] = car[2 * s] * window[s];
            }
        }
    }
}





void CepstrumMethod::processDataCross(const float* modDataL, const float* modDataR,
    const float* carDataL, const float* carDataR,
    float* outDataL, float* outDataR,
    float sampleRate, int samplesPerBlock, int numOfChannels,
    int fftOrder)
{
    int fftSize = 1 << fftOrder;
    int halfSize = fftSize / 2;

    if (fftOrder != this->fftOrder) {
        this->fftOrder = fftOrder;
        fft = std::make_unique<juce::dsp::FFT>(fftOrder);
    }

    if (previousPhases.size() != static_cast<size_t>(numOfChannels) ||
        (previousPhases.size() > 0 && previousPhases[0].size() != static_cast<size_t>(halfSize + 1))) {
        previousPhases.assign(numOfChannels, std::vector<float>(halfSize + 1, 0.0f));
    }

    mod.assign(fftSize * 2, 0.0f);
    car.assign(fftSize * 2, 0.0f);
    env.assign(fftSize * 2, 0.0f);

    float epsilon = 1e-6f;

    for (int ch = 0; ch < numOfChannels; ++ch) {
        for (int s = 0; s < fftSize; ++s) {
            float modSample = (s < samplesPerBlock) ? (ch == 0 ? modDataL[s] : modDataR[s]) : 0.0f;
            float carSample = (s < samplesPerBlock) ? (ch == 0 ? carDataL[s] : carDataR[s]) : 0.0f;

            mod[2 * s] = modSample;
            mod[2 * s + 1] = 0.0f;

            car[2 * s] = carSample;
            car[2 * s + 1] = 0.0f;
        }

        fft->performRealOnlyForwardTransform(mod.data());
        fft->performRealOnlyForwardTransform(car.data());

        for (int s = 0; s <= halfSize; ++s) {
            float reMod = mod[2 * s];
            float imMod = mod[2 * s + 1];
            float magMod = std::sqrt(reMod * reMod + imMod * imMod) + epsilon;
            env[2 * s] = std::log(magMod);
            env[2 * s + 1] = 0.0f;
        }

        fft->performRealOnlyInverseTransform(env.data());

        int quefrencyCut = 40;
        for (int s = quefrencyCut; s < fftSize - quefrencyCut; ++s) {
            env[2 * s] = 0.0f;
            env[2 * s + 1] = 0.0f;
        }

        fft->performRealOnlyForwardTransform(env.data());

        for (int s = 0; s <= halfSize; ++s) {
            float reCar = car[2 * s];
            float imCar = car[2 * s + 1];

            float currentPhase = std::atan2(imCar, reCar);
            float& prevPhase = previousPhases[ch][s];


            float deltaPhase = currentPhase - prevPhase;
            while (deltaPhase > juce::MathConstants<float>::pi)
                deltaPhase -= juce::MathConstants<float>::twoPi;
            while (deltaPhase < -juce::MathConstants<float>::pi)
                deltaPhase += juce::MathConstants<float>::twoPi;

            prevPhase += deltaPhase;

            float magMod = std::exp(env[2 * s]);

            car[2 * s] = magMod * std::cos(prevPhase);
            car[2 * s + 1] = magMod * std::sin(prevPhase);
        }

        fft->performRealOnlyInverseTransform(car.data());

        float* outChannel = (ch == 0) ? outDataL : outDataR;
        for (int s = 0; s < samplesPerBlock; ++s) {
            outChannel[s] = car[2 * s];
        }
    }
}