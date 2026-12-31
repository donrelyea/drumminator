#pragma once

#include "Engine/FxChain.h"
#include "Engine/Kit.h"
#include "Engine/MidiExport.h"
#include "Engine/Pattern.h"
#include "Engine/Sampler.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <atomic>
#include <vector>

enum class UiFocusMode : int
{
    Balanced = 0,
    NoteLaneMax,
    MixerMax,
    FxRackMax
};

enum class SourceMode : int
{
    Auto = 0,
    Midi = 1,
    Pattern = 2
};

class DrumminatorProcessor : public juce::AudioProcessor,
                             public juce::ChangeBroadcaster
{
public:
    static constexpr int kEqBands = 10;

    struct ChannelState
    {
        float level = 0.82f;
        float pan = 0.f;
        bool mute = false;
        bool solo = false;
        float peakDb = -60.f;
        juce::String sampleName { "MuldjordKit" };
        juce::String customPath;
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
        std::array<float, kEqBands> eq { 0.16f, 0.20f, 0.10f, 0.04f, -0.06f, 0.02f, 0.12f, 0.18f, 0.10f, 0.06f };
        std::array<float, kEqBands> eqPeakDb { -60.f, -60.f, -60.f, -60.f, -60.f, -60.f, -60.f, -60.f, -60.f, -60.f };
        float limiterCeilingDb = -0.3f;
        float limiterGrDb = 0.f;
        bool limiterActive = false;
    };

    DrumminatorProcessor();
    ~DrumminatorProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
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

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    drumminator::Pattern getPattern() const { return pattern; }
    const ChannelState& channel (int index) const;
    ChannelState& channel (int index);
    const FxState& fx() const { return fxState; }
    FxState& fx() { return fxState; }

    drumminator::Genre getGenre() const { return genre; }
    drumminator::Section getSection() const { return section; }
    drumminator::KitConfig getKitConfig() const { return kitConfig; }
    int getPreset() const { return preset; }
    int getBars() const { return bars; }
    drumminator::Turnaround getTurnaround() const { return turnaround; }
    int getFillChoice() const { return fillChoice; }
    drumminator::FillStyle getFillStyle() const { return fillStyle; }
    bool getAudienceView() const { return audienceView; }
    int getSelectedPiece() const { return selectedPiece; }
    bool getPlaying() const { return playing.load(); }
    bool getHostPlaying() const { return hostPlaying.load(); }
    bool getMidiInActive() const { return midiInActive.load(); }
    bool getMasterMute() const { return masterMuteParam != nullptr && masterMuteParam->get(); }
    juce::AudioParameterBool* getMasterMuteParameter() const { return masterMuteParam; }
    SourceMode getSourceMode() const;
    int getNoteOffset() const { return noteOffset; }
    juce::AudioParameterChoice* getSourceModeParameter() const { return sourceModeParam; }
    UiFocusMode getUiFocusMode() const { return uiFocusMode; }
    float getBpm() const { return bpm.load(); }
    double getPlayheadStep() const { return playhead.load(); }
    drumminator::GridSnap getGridSnap() const { return gridSnap; }
    drumminator::EditTool getEditTool() const { return editTool; }
    bool canUndoPattern() const { return ! undoStack.empty(); }
    std::vector<drumminator::Piece> visiblePieces() const { return drumminator::visiblePieces (kitConfig); }

    void setGenre (drumminator::Genre g);
    void setSection (drumminator::Section s);
    void setKitConfig (drumminator::KitConfig config);
    void setPreset (int presetIndex);
    void setBars (int b);
    void setTurnaround (drumminator::Turnaround t);
    void setFillChoice (int beats);
    void setFillStyle (drumminator::FillStyle style);
    void setAudienceView (bool audience);
    void setSelectedPiece (int index);
    void setChannelLevel (int index, float level);
    void setChannelPan (int index, float pan);
    void setChannelMute (int index, bool mute);
    void setChannelSolo (int index, bool solo);
    void audition (int index);
    bool loadSampleFile (int index, const juce::File& file);
    void loadSamplePlaceholder (int index, const juce::String& name);
    void resetSample (int index);
    void play();
    void stop();
    void setBpm (float value);
    void setMasterMute (bool muted);
    void setSourceMode (SourceMode mode);
    void setNoteOffset (int semitones);
    void setUiFocusMode (UiFocusMode mode);
    void toggleUiFocus (UiFocusMode zone);
    bool isStandalone() const;

    void setGridSnap (drumminator::GridSnap snap);
    void setEditTool (drumminator::EditTool tool);
    void beginPatternEdit();
    void drawHit (int laneIndex, int step, int velocity);
    void eraseHit (int laneIndex, int step);
    void setHitVelocity (int laneIndex, int step, int velocity);
    void setStepVelocity (int step, int velocity);
    void clearPattern();
    void undoPattern();
    void resetPattern();
    int laneIndexForPiece (drumminator::Piece piece) const;

    void applyPreviewMetering();
    void setLimiterCeilingDb (float db);
    void setMidiInActiveForTest (bool active) { midiInActive.store (active); }

    juce::File writeTempMidiFile (drumminator::ExportPart part) const;
    juce::File writeTempMidiFile (const juce::String& part) const;

    // Offline render helper for tests.
    void renderTestBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi, bool hostPlaying, double ppq);

private:
    void rebuildPattern();
    void applyDefaultPans();
    void applySnap();
    drumminator::Lane* laneForIndex (int laneIndex);
    void loadFactorySamples();
    drumminator::FxParams currentFxParams() const;
    void triggerPatternRange (double startStep, double endStep, juce::MidiBuffer& midiOut, int numSamples, double samplesPerStep);
    bool anySolo() const;
    static BusesProperties createBuses();

    drumminator::Genre genre = drumminator::Genre::Metalcore;
    drumminator::Section section = drumminator::Section::Verse;
    drumminator::KitConfig kitConfig = drumminator::KitConfig::FourTom;
    int preset = 0;
    int bars = 4;
    drumminator::Turnaround turnaround = drumminator::Turnaround::Auto;
    int fillChoice = 4;
    drumminator::FillStyle fillStyle = drumminator::FillStyle::Auto;
    bool audienceView = false;
    int selectedPiece = static_cast<int> (drumminator::Piece::Snare);
    drumminator::GridSnap gridSnap = drumminator::GridSnap::Sixteenth;
    drumminator::EditTool editTool = drumminator::EditTool::Pencil;
    drumminator::Pattern pattern;
    std::vector<drumminator::Pattern> undoStack;
    std::array<ChannelState, drumminator::kPieceCount> channels {};
    FxState fxState;
    drumminator::Sampler sampler;
    drumminator::FxChain fxChain;
    juce::AudioBuffer<float> mixBuffer;
    std::array<juce::AudioBuffer<float>, drumminator::kPieceCount> pieceBuffers;
    juce::AudioParameterBool* masterMuteParam = nullptr;
    juce::AudioParameterChoice* sourceModeParam = nullptr;
    int noteOffset = drumminator::kReasonNoteOffset;
    UiFocusMode uiFocusMode = UiFocusMode::Balanced;
    float muteGain = 1.f;
    double sampleRate = 44100.0;
    double internalStep = 0.0;
    std::atomic<bool> playing { false };
    std::atomic<bool> hostPlaying { false };
    std::atomic<bool> midiInActive { false };
    std::atomic<bool> pendingRewind { false };
    std::atomic<float> bpm { 148.f };
    std::atomic<double> playhead { 0.0 };
    bool midiPlaybackLatch = false;
    bool lastHostPlaying = false;
    bool lastHadPpq = false;
    double lastHostPpq = 0.0;
    int midiHoldSamples = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DrumminatorProcessor)
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();
