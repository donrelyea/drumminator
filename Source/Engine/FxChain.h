#pragma once

#include <juce_dsp/juce_dsp.h>

#include <array>

namespace drumminator {

struct FxParams
{
    bool masterBypass = false;
    bool driveOn = true;
    bool distOn = true;
    bool punchOn = true;
    bool roomOn = true;
    bool eqOn = true;
    float drive = 0.28f;
    float dist = 0.18f;
    float distMix = 0.35f;
    float punch = 0.46f;
    float room = 0.22f;
    std::array<float, 10> eq {};
    float limiterCeilingDb = -0.3f;
};

class FxChain
{
public:
    void prepare (double sampleRate, int blockSize);
    void process (juce::AudioBuffer<float>& buffer, const FxParams& params);
    float limiterGainReductionDb() const { return grDb; }
    bool limiterActive() const { return grDb > 0.15f; }
    const std::array<float, 10>& eqBandPeaks() const { return bandPeaks; }
    float outputPeak() const { return outPeak; }

private:
    double sampleRate = 44100.0;
    float env = 0.f;
    float grDb = 0.f;
    float outPeak = 0.f;
    std::array<float, 10> bandPeaks {};
    juce::dsp::IIR::Filter<float> eqL[10];
    juce::dsp::IIR::Filter<float> eqR[10];
    juce::AudioBuffer<float> roomBuf;
    int roomPos = 0;
};

float dbToGain (float db);
float gainToDb (float gain);

} // namespace drumminator
