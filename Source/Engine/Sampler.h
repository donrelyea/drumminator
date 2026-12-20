#pragma once

#include "Engine/Kit.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <array>
#include <vector>

namespace drumminator {

struct SampleVoice
{
    juce::AudioBuffer<float> buffer;
    double sourceRate = 44100.0;
};

class Sampler
{
public:
    Sampler();

    void prepare (double sampleRate, int blockSize);
    void loadFactoryPack (const juce::File& folder);
    bool loadFactoryFromBinary();
    bool loadCustomSample (int pieceIndex, const juce::File& file);
    void resetSample (int pieceIndex);
    bool hasCustomSample (int pieceIndex) const;
    juce::String sampleName (int pieceIndex) const;

    void trigger (int pieceIndex, int velocity, bool openHat = false);
    void render (juce::AudioBuffer<float>& mix, std::array<float, kPieceCount>& channelPeak);
    void renderMixed (juce::AudioBuffer<float>& mix,
                      std::array<float, kPieceCount>& channelPeak,
                      const std::array<float, kPieceCount>& level,
                      const std::array<float, kPieceCount>& pan,
                      const std::array<bool, kPieceCount>& mute,
                      const std::array<bool, kPieceCount>& solo,
                      bool audience,
                      std::array<juce::AudioBuffer<float>, kPieceCount>* pieceOutputs = nullptr);
    void allNotesOff();

private:
    struct Layer
    {
        std::vector<SampleVoice> rounds;
    };
    struct PieceBank
    {
        std::array<Layer, 3> velocity;
        SampleVoice custom;
        bool customLoaded = false;
        juce::String customName;
        int rr = 0;
    };
    struct ActiveVoice
    {
        int piece = 0;
        int position = 0;
        float gain = 1.f;
        const SampleVoice* sample = nullptr;
    };

    bool loadFileInto (SampleVoice& dest, const juce::File& file);
    bool loadMemoryInto (SampleVoice& dest, const void* data, int size);
    const SampleVoice* pickSample (int pieceIndex, int velocity, bool openHat);

    juce::AudioFormatManager formats;
    std::array<PieceBank, kPieceCount> banks;
    std::vector<ActiveVoice> voices;
    double outputRate = 44100.0;
    juce::File factoryFolder;
};

} // namespace drumminator
