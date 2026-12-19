#pragma once

#include "Engine/Kit.h"
#include "Engine/Pattern.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <atomic>

class DrumminatorProcessor : public juce::AudioProcessor,
                             public juce::ChangeBroadcaster
{
public:
    struct ChannelState
    {
        float level = 0.82f;
        float pan = 0.f;
        bool mute = false;
        bool solo = false;
        juce::String sampleName { "MuldjordKit" };
        bool customSample = false;
    };

    struct FxState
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
        std::array<float, 7> eq { 0.18f, 0.08f, -0.06f, 0.04f, 0.12f, 0.16f, 0.10f };
    };

    DrumminatorProcessor();
    ~DrumminatorProcessor() override = default;

    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Drumminator"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 1.8; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}

    drumminator::Pattern getPattern() const { return pattern; }
    const ChannelState& channel (int index) const;
    ChannelState& channel (int index);
    const FxState& fx() const { return fxState; }
    FxState& fx() { return fxState; }

    drumminator::Genre getGenre() const { return genre; }
    drumminator::Section getSection() const { return section; }
    int getBars() const { return bars; }
    drumminator::Turnaround getTurnaround() const { return turnaround; }
    int getFillChoice() const { return fillChoice; }
    bool getAudienceView() const { return audienceView; }
    int getSelectedPiece() const { return selectedPiece; }
    bool getPlaying() const { return playing.load(); }
    float getBpm() const { return bpm.load(); }
    double getPlayheadStep() const { return playhead.load(); }

    void setGenre (drumminator::Genre g);
    void setSection (drumminator::Section s);
    void setBars (int b);
    void setTurnaround (drumminator::Turnaround t);
    void setFillChoice (int beats);
    void setAudienceView (bool audience);
    void setSelectedPiece (int index);
    void setChannelLevel (int index, float level);
    void setChannelPan (int index, float pan);
    void setChannelMute (int index, bool mute);
    void setChannelSolo (int index, bool solo);
    void audition (int index);
    void loadSamplePlaceholder (int index, const juce::String& name);
    void resetSample (int index);
    void play();
    void stop();
    void setBpm (float value);
    bool isStandalone() const;

    juce::File writeTempMidiFile (const juce::String& part) const;

private:
    void rebuildPattern();
    void applyDefaultPans();

    drumminator::Genre genre = drumminator::Genre::Metalcore;
    drumminator::Section section = drumminator::Section::Verse;
    int bars = 4;
    drumminator::Turnaround turnaround = drumminator::Turnaround::Auto;
    int fillChoice = 4;
    bool audienceView = false;
    int selectedPiece = static_cast<int> (drumminator::Piece::Snare);
    drumminator::Pattern pattern;
    std::array<ChannelState, drumminator::kPieceCount> channels {};
    FxState fxState;
    std::atomic<bool> playing { false };
    std::atomic<float> bpm { 148.f };
    std::atomic<double> playhead { 10.0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DrumminatorProcessor)
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();
