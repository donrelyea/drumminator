#include "Engine/Sampler.h"

#include <algorithm>
#include <cmath>

#if __has_include("BinaryData.h")
 #include "BinaryData.h"
 #define DRUMMINATOR_HAS_BINARY 1
#else
 #define DRUMMINATOR_HAS_BINARY 0
#endif

namespace drumminator {

Sampler::Sampler()
{
    formats.registerBasicFormats();
    voices.reserve (64);
}

void Sampler::prepare (double sampleRate, int)
{
    outputRate = sampleRate > 0.0 ? sampleRate : 44100.0;
}

bool Sampler::loadFileInto (SampleVoice& dest, const juce::File& file)
{
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr)
        return false;
    dest.sourceRate = reader->sampleRate;
    dest.buffer.setSize ((int) reader->numChannels, (int) reader->lengthInSamples);
    reader->read (&dest.buffer, 0, (int) reader->lengthInSamples, 0, true, true);
    if (dest.buffer.getNumChannels() == 1)
    {
        dest.buffer.setSize (2, dest.buffer.getNumSamples(), true, true, true);
        dest.buffer.copyFrom (1, 0, dest.buffer, 0, 0, dest.buffer.getNumSamples());
    }
    return dest.buffer.getNumSamples() > 0;
}

bool Sampler::loadMemoryInto (SampleVoice& dest, const void* data, int size)
{
    auto stream = std::make_unique<juce::MemoryInputStream> (data, (size_t) size, false);
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (std::move (stream)));
    if (reader == nullptr)
        return false;
    dest.sourceRate = reader->sampleRate;
    dest.buffer.setSize ((int) reader->numChannels, (int) reader->lengthInSamples);
    reader->read (&dest.buffer, 0, (int) reader->lengthInSamples, 0, true, true);
    if (dest.buffer.getNumChannels() == 1)
    {
        dest.buffer.setSize (2, dest.buffer.getNumSamples(), true, true, true);
        dest.buffer.copyFrom (1, 0, dest.buffer, 0, 0, dest.buffer.getNumSamples());
    }
    return dest.buffer.getNumSamples() > 0;
}

void Sampler::loadFactoryPack (const juce::File& folder)
{
    factoryFolder = folder;
    for (int i = 0; i < kPieceCount; ++i)
    {
        auto& bank = banks[static_cast<size_t> (i)];
        const auto key = juce::String (pieceInfo (i).sampleKey);
        for (int v = 0; v < 3; ++v)
        {
            bank.velocity[static_cast<size_t> (v)].rounds.clear();
            for (int rr = 1; rr <= 2; ++rr)
            {
                SampleVoice voice;
                const auto file = folder.getChildFile (key + "_v" + juce::String (v + 1) + "_rr" + juce::String (rr) + ".flac");
                if (loadFileInto (voice, file))
                    bank.velocity[static_cast<size_t> (v)].rounds.push_back (std::move (voice));
            }
        }
    }

    // Open hat and ghost variants reuse nearby articulations when dedicated files exist.
    juce::ignoreUnused (folder);
}

bool Sampler::loadFactoryFromBinary()
{
#if DRUMMINATOR_HAS_BINARY
    int loaded = 0;
    for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
    {
        const char* name = BinaryData::namedResourceList[i];
        int size = 0;
        const char* data = BinaryData::getNamedResource (name, size);
        juce::String key (BinaryData::namedResourceList[i]);
        juce::ignoreUnused (key);
        juce::String original (BinaryData::getNamedResourceOriginalFilename (name));
        // original like kick_v1_rr1.flac
        auto stem = original.upToLastOccurrenceOf (".", false, false);
        auto parts = juce::StringArray::fromTokens (stem, "_", "");
        if (parts.size() < 3 || data == nullptr)
            continue;
        const auto sampleKey = parts[0];
        const int vel = parts[1].fromFirstOccurrenceOf ("v", false, false).getIntValue();
        int piece = -1;
        for (int p = 0; p < kPieceCount; ++p)
            if (sampleKey == pieceInfo (p).sampleKey)
                piece = p;
        if (sampleKey == "hato")
            piece = static_cast<int> (Piece::HiHat);
        if (sampleKey == "ghost")
            piece = static_cast<int> (Piece::Rim);
        if (piece < 0 || vel < 1 || vel > 3)
            continue;
        SampleVoice voice;
        if (loadMemoryInto (voice, data, size))
        {
            banks[static_cast<size_t> (piece)].velocity[static_cast<size_t> (vel - 1)].rounds.push_back (std::move (voice));
            ++loaded;
        }
    }
    return loaded > 0;
#else
    return false;
#endif
}

bool Sampler::loadCustomSample (int pieceIndex, const juce::File& file)
{
    pieceIndex = juce::jlimit (0, kPieceCount - 1, pieceIndex);
    SampleVoice voice;
    if (! loadFileInto (voice, file))
        return false;
    auto& bank = banks[static_cast<size_t> (pieceIndex)];
    bank.custom = std::move (voice);
    bank.customLoaded = true;
    bank.customName = file.getFileName();
    return true;
}

void Sampler::resetSample (int pieceIndex)
{
    pieceIndex = juce::jlimit (0, kPieceCount - 1, pieceIndex);
    auto& bank = banks[static_cast<size_t> (pieceIndex)];
    bank.customLoaded = false;
    bank.customName.clear();
    bank.custom.buffer.setSize (0, 0);
}

bool Sampler::hasCustomSample (int pieceIndex) const
{
    return banks[static_cast<size_t> (juce::jlimit (0, kPieceCount - 1, pieceIndex))].customLoaded;
}

juce::String Sampler::sampleName (int pieceIndex) const
{
    const auto& bank = banks[static_cast<size_t> (juce::jlimit (0, kPieceCount - 1, pieceIndex))];
    return bank.customLoaded ? bank.customName : juce::String ("MuldjordKit");
}

const SampleVoice* Sampler::pickSample (int pieceIndex, int velocity, bool openHat)
{
    auto& bank = banks[static_cast<size_t> (pieceIndex)];
    if (bank.customLoaded)
        return &bank.custom;

    juce::ignoreUnused (openHat);
    const int layer = velocity < 50 ? 0 : (velocity < 96 ? 1 : 2);
    auto& rounds = bank.velocity[static_cast<size_t> (layer)].rounds;
    if (rounds.empty())
    {
        for (int v = 2; v >= 0; --v)
            if (! bank.velocity[static_cast<size_t> (v)].rounds.empty())
            {
                auto& fallback = bank.velocity[static_cast<size_t> (v)].rounds;
                bank.rr = (bank.rr + 1) % (int) fallback.size();
                return &fallback[static_cast<size_t> (bank.rr)];
            }
        return nullptr;
    }
    bank.rr = (bank.rr + 1) % (int) rounds.size();
    return &rounds[static_cast<size_t> (bank.rr)];
}

void Sampler::trigger (int pieceIndex, int velocity, bool openHat)
{
    pieceIndex = juce::jlimit (0, kPieceCount - 1, pieceIndex);
    const auto* sample = pickSample (pieceIndex, velocity, openHat);
    if (sample == nullptr)
        return;
    ActiveVoice voice;
    voice.piece = pieceIndex;
    voice.position = 0;
    voice.gain = juce::jlimit (0.05f, 1.0f, (float) velocity / 127.f);
    voice.sample = sample;
    voices.push_back (voice);
    if (voices.size() > 64)
        voices.erase (voices.begin());
}

void Sampler::render (juce::AudioBuffer<float>& mix, std::array<float, kPieceCount>& channelPeak)
{
    const int n = mix.getNumSamples();
    for (auto& voice : voices)
    {
        if (voice.sample == nullptr)
            continue;
        const auto& src = voice.sample->buffer;
        const int srcN = src.getNumSamples();
        const int chans = juce::jmin (2, src.getNumChannels());
        float peak = 0.f;
        for (int i = 0; i < n && voice.position < srcN; ++i, ++voice.position)
        {
            for (int c = 0; c < mix.getNumChannels(); ++c)
            {
                const float s = src.getSample (juce::jmin (c, chans - 1), voice.position) * voice.gain;
                mix.addSample (c, i, s);
                peak = juce::jmax (peak, std::abs (s));
            }
        }
        channelPeak[static_cast<size_t> (voice.piece)] = juce::jmax (channelPeak[static_cast<size_t> (voice.piece)], peak);
    }
    voices.erase (std::remove_if (voices.begin(), voices.end(),
                                  [] (const ActiveVoice& v)
                                  {
                                      return v.sample == nullptr || v.position >= v.sample->buffer.getNumSamples();
                                  }),
                  voices.end());
}

void Sampler::renderMixed (juce::AudioBuffer<float>& mix,
                           std::array<float, kPieceCount>& channelPeak,
                           const std::array<float, kPieceCount>& level,
                           const std::array<float, kPieceCount>& pan,
                           const std::array<bool, kPieceCount>& mute,
                           const std::array<bool, kPieceCount>& solo,
                           bool audience,
                           std::array<juce::AudioBuffer<float>, kPieceCount>* pieceOutputs)
{
    bool anySolo = false;
    for (bool s : solo)
        anySolo = anySolo || s;

    const int n = mix.getNumSamples();
    for (auto& voice : voices)
    {
        if (voice.sample == nullptr)
            continue;
        const int piece = voice.piece;
        const bool heard = ! mute[static_cast<size_t> (piece)] && (! anySolo || solo[static_cast<size_t> (piece)]);
        const auto& src = voice.sample->buffer;
        const int srcN = src.getNumSamples();
        const int chans = juce::jmin (2, src.getNumChannels());
        float panv = pan[static_cast<size_t> (piece)] / 100.f;
        if (audience)
            panv = -panv;
        const float angle = (panv + 1.f) * 0.25f * juce::MathConstants<float>::pi;
        const float gL = std::cos (angle) * level[static_cast<size_t> (piece)] * voice.gain;
        const float gR = std::sin (angle) * level[static_cast<size_t> (piece)] * voice.gain;
        juce::AudioBuffer<float>* pieceOut = nullptr;
        if (pieceOutputs != nullptr)
        {
            auto& dest = (*pieceOutputs)[static_cast<size_t> (piece)];
            if (dest.getNumSamples() >= n && dest.getNumChannels() > 0)
                pieceOut = &dest;
        }
        float peak = 0.f;
        for (int i = 0; i < n && voice.position < srcN; ++i, ++voice.position)
        {
            const float sl = src.getSample (0, voice.position);
            const float sr = src.getSample (juce::jmin (1, chans - 1), voice.position);
            if (heard)
            {
                const float outL = sl * gL;
                const float outR = sr * gR;
                mix.addSample (0, i, outL);
                if (mix.getNumChannels() > 1)
                    mix.addSample (1, i, outR);
                if (pieceOut != nullptr)
                {
                    pieceOut->addSample (0, i, outL);
                    if (pieceOut->getNumChannels() > 1)
                        pieceOut->addSample (1, i, outR);
                }
                peak = juce::jmax (peak, std::abs (outL), std::abs (outR));
            }
        }
        if (heard)
            channelPeak[static_cast<size_t> (piece)] = juce::jmax (channelPeak[static_cast<size_t> (piece)], peak);
    }
    voices.erase (std::remove_if (voices.begin(), voices.end(),
                                  [] (const ActiveVoice& v)
                                  {
                                      return v.sample == nullptr || v.position >= v.sample->buffer.getNumSamples();
                                  }),
                  voices.end());
}

void Sampler::allNotesOff()
{
    voices.clear();
}

} // namespace drumminator
