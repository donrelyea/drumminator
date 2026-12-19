#include "Engine/FxChain.h"
#include "Engine/Kit.h"
#include "Engine/MidiExport.h"
#include "Engine/Pattern.h"
#include "Engine/Sampler.h"
#include "PluginProcessor.h"

#include <cmath>
#include <iostream>
#include <string>

namespace {

int failures = 0;

void expect (bool cond, const std::string& message)
{
    if (! cond)
    {
        std::cerr << "FAIL: " << message << "\n";
        ++failures;
    }
}

bool finiteBuffer (const juce::AudioBuffer<float>& buffer)
{
    for (int c = 0; c < buffer.getNumChannels(); ++c)
        for (int i = 0; i < buffer.getNumSamples(); ++i)
            if (! std::isfinite (buffer.getSample (c, i)))
                return false;
    return true;
}

float peakOf (const juce::AudioBuffer<float>& buffer)
{
    float peak = 0.f;
    for (int c = 0; c < buffer.getNumChannels(); ++c)
        peak = juce::jmax (peak, buffer.getMagnitude (c, 0, buffer.getNumSamples()));
    return peak;
}

int countNoteOns (const juce::MidiBuffer& midi)
{
    int notes = 0;
    for (const auto metadata : midi)
        if (metadata.getMessage().isNoteOn())
            ++notes;
    return notes;
}

class FakePlayHead : public juce::AudioPlayHead
{
public:
    bool playing = false;
    bool providePpq = false;
    bool provideBpm = false;
    bool standaloneLike = false;
    double ppq = 0.0;
    double bpm = 120.0;

    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setIsPlaying (playing);
        if (standaloneLike)
        {
            info.setTimeInSamples (0);
            info.setTimeInSeconds (0.0);
        }
        if (providePpq)
            info.setPpqPosition (ppq);
        if (provideBpm)
            info.setBpm (bpm);
        return info;
    }
};

void testStandalonePatternPlayback()
{
    DrumminatorProcessor processor;
    processor.prepareToPlay (44100.0, 512);
    processor.setBpm (148.f);
    processor.setBars (4);

    expect (processor.getPlayHead() == nullptr, "standalone test has no playhead");
    expect (! processor.getPlaying(), "standalone starts stopped");
    expect (processor.getPlayheadStep() == 0.0, "standalone playhead starts at 0");

    juce::AudioBuffer<float> audio (2, 512);
    juce::MidiBuffer midi;
    processor.processBlock (audio, midi);
    expect (countNoteOns (midi) == 0, "stopped standalone emits no pattern notes");
    expect (processor.getPlayheadStep() == 0.0, "stopped standalone playhead stays put");

    processor.play();
    expect (processor.getPlaying(), "play starts internal transport");

    const auto pattern = processor.getPattern();
    const int patternSteps = juce::jmax (1, pattern.bars * pattern.stepsPerBar);
    const int barSteps = juce::jmax (1, pattern.stepsPerBar);
    int totalNotes = 0;
    bool advanced = false;
    bool crossedBar = false;
    bool wrapped = false;
    double previous = processor.getPlayheadStep();

    const double stepsPerSecond = (148.0 / 60.0) * ((double) pattern.stepsPerBar / (double) juce::jmax (1, pattern.numerator));
    const double samplesPerStep = 44100.0 / juce::jmax (1.0, stepsPerSecond);
    const int blocksToLoop = (int) std::ceil ((patternSteps + 2) * samplesPerStep / 512.0) + 4;

    for (int i = 0; i < blocksToLoop; ++i)
    {
        audio.clear();
        midi.clear();
        processor.processBlock (audio, midi);
        totalNotes += countNoteOns (midi);
        const double head = processor.getPlayheadStep();
        expect (head >= 0.0 && head < (double) patternSteps, "standalone playhead stays inside the pattern");
        if (head > previous + 1.0e-9)
            advanced = true;
        if (head >= (double) barSteps)
            crossedBar = true;
        if (head + 1.0e-6 < previous)
            wrapped = true;
        previous = head;
        expect (finiteBuffer (audio), "standalone playback finite");
    }

    expect (totalNotes > 0, "standalone play triggers pattern notes");
    expect (advanced, "standalone play advances the playhead");
    expect (crossedBar, "standalone playhead crosses the first bar");
    expect (wrapped, "standalone playhead wraps the pattern");
    expect (peakOf (audio) > 0.0001f || totalNotes > 0, "standalone play produces audible pattern output");

    processor.stop();
    expect (! processor.getPlaying(), "stop clears internal transport");
    expect (processor.getPlayheadStep() == 0.0, "stop rewinds the playhead");

    int notesAfterStop = 0;
    for (int i = 0; i < 8; ++i)
    {
        audio.clear();
        midi.clear();
        processor.processBlock (audio, midi);
        notesAfterStop += countNoteOns (midi);
        expect (processor.getPlayheadStep() == 0.0, "stopped playhead remains rewound");
    }
    expect (notesAfterStop == 0, "stop silences pattern notes");
}

void testHostStoppedInternalPlayAndMidiPriority()
{
    DrumminatorProcessor processor;
    processor.prepareToPlay (44100.0, 512);
    processor.setBpm (148.f);

    FakePlayHead playHead;
    playHead.standaloneLike = true;
    processor.setPlayHead (&playHead);

    juce::AudioBuffer<float> audio (2, 512);
    juce::MidiBuffer midi;
    processor.play();
    processor.processBlock (audio, midi);
    expect (countNoteOns (midi) > 0, "plugin play auditions while host playhead is stopped");
    expect (processor.getPlayheadStep() > 0.0, "plugin play advances while host playhead is stopped");
    expect (! processor.getHostPlaying(), "stopped host playhead is not treated as host transport");

    playHead.playing = true;
    playHead.standaloneLike = false;
    playHead.providePpq = true;
    playHead.provideBpm = true;
    playHead.bpm = 100.0;
    playHead.ppq = 4.0; // start of bar 2 in 4/4
    processor.stop();
    midi.clear();
    processor.processBlock (audio, midi);
    expect (processor.getHostPlaying(), "running host transport is followed");
    expect (std::abs (processor.getBpm() - 100.f) < 0.01f, "running host sets tempo");
    const double expectedHostStep = 4.0 * (double) processor.getPattern().stepsPerBar
                                    / (double) juce::jmax (1, processor.getPattern().numerator);
    expect (processor.getPlayheadStep() > expectedHostStep, "host transport advances from DAW ppq");

    playHead.playing = false;
    processor.play();
    juce::MidiBuffer incoming;
    incoming.addEvent (juce::MidiMessage::noteOn (10, 36, (juce::uint8) 120), 0);
    processor.processBlock (audio, incoming);
    expect (processor.getMidiInActive(), "incoming MIDI takes priority over internal play");
    expect (countNoteOns (incoming) == 0, "incoming MIDI suppresses internal pattern notes");

    processor.setPlayHead (nullptr);
}

} // namespace

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;

    int generated = 0;
    for (int g = 0; g < (int) drumminator::Genre::Count; ++g)
    {
        for (int s = 0; s < (int) drumminator::Section::Count; ++s)
        {
            int previousHits = -1;
            for (int preset = 0; preset < drumminator::kPresetsPerSection; ++preset)
            {
                drumminator::GenerateRequest req;
                req.genre = static_cast<drumminator::Genre> (g);
                req.section = static_cast<drumminator::Section> (s);
                req.preset = preset;
                req.bars = 4;
                auto pattern = drumminator::generatePattern (req);
                expect (drumminator::countHits (pattern) > 8,
                        std::string (drumminator::genreName (req.genre)) + " / "
                            + drumminator::sectionName (req.section) + " / "
                            + drumminator::presetName (req.genre, req.section, preset) + " has hits");
                expect (drumminator::patternHasPiece (pattern, drumminator::Piece::Kick), "kick present");
                expect (drumminator::presetName (req.genre, req.section, preset)[0] != '\0', "preset named");
                if (preset > 0)
                    expect (drumminator::countHits (pattern) != previousHits
                                || drumminator::patternHasPiece (pattern, drumminator::Piece::Bell)
                                || drumminator::patternHasPiece (pattern, drumminator::Piece::China),
                            "preset variation differs");
                previousHits = drumminator::countHits (pattern);
                ++generated;
            }
        }
    }
    expect (generated == 162, "162 genre/section/preset patterns");

    for (int style = 0; style < (int) drumminator::FillStyle::Count; ++style)
    {
        drumminator::GenerateRequest req;
        req.genre = drumminator::Genre::ProgRock;
        req.section = drumminator::Section::Transition;
        req.kit = drumminator::KitConfig::Maximalist;
        req.bars = 4;
        req.fillBeats = 4;
        req.fillStyle = static_cast<drumminator::FillStyle> (style);
        auto pattern = drumminator::generatePattern (req);
        expect (pattern.builtFill, "fill style still builds");
        expect (drumminator::patternHasPiece (pattern, drumminator::Piece::CrashL), "fill resolves on crash");
        if (req.fillStyle == drumminator::FillStyle::OctobanRun)
            expect (drumminator::patternHasPiece (pattern, drumminator::Piece::Octoban)
                        || drumminator::patternHasPiece (pattern, drumminator::Piece::Tom0),
                    "octoban run uses high voices");
        if (req.fillStyle == drumminator::FillStyle::PeartCascade)
            expect (drumminator::patternHasPiece (pattern, drumminator::Piece::Floor2)
                        || drumminator::patternHasPiece (pattern, drumminator::Piece::Tom3),
                    "peart cascade uses toms");
    }

    for (int k = 0; k < (int) drumminator::KitConfig::Count; ++k)
    {
        const auto kit = static_cast<drumminator::KitConfig> (k);
        expect (! drumminator::visiblePieces (kit).empty(), "kit has pieces");
        drumminator::GenerateRequest req;
        req.kit = kit;
        req.section = drumminator::Section::Transition;
        req.bars = 4;
        req.fillBeats = 2;
        auto pattern = drumminator::generatePattern (req);
        expect (pattern.builtFill, "4-bar transition builds into a short fill");
        const auto toms = drumminator::tomPieces (kit);
        bool tomHit = false;
        for (auto tom : toms)
            tomHit = tomHit || drumminator::patternHasPiece (pattern, tom);
        expect (tomHit, "fills use active toms");
        if (kit == drumminator::KitConfig::FourTom)
            expect (! drumminator::pieceVisible (kit, drumminator::Piece::Tom0), "4-tom hides TOM0");
        if (kit == drumminator::KitConfig::ProgSixTom)
            expect (drumminator::pieceVisible (kit, drumminator::Piece::Tom0)
                        && drumminator::pieceVisible (kit, drumminator::Piece::Tom3),
                    "prog kit shows TOM0/TOM3");
        if (kit == drumminator::KitConfig::Maximalist)
            expect (drumminator::pieceVisible (kit, drumminator::Piece::Octoban)
                        && drumminator::pieceVisible (kit, drumminator::Piece::Gong),
                    "maximalist shows aux");
    }

    {
        drumminator::GenerateRequest req;
        req.bars = 2;
        req.section = drumminator::Section::Build;
        req.fillBeats = 1;
        auto pattern = drumminator::generatePattern (req);
        expect (pattern.builtFill, "2-bar build-to-fill");
    }

    {
        drumminator::GenerateRequest req;
        req.section = drumminator::Section::Verse;
        req.turnaround = drumminator::Turnaround::Auto;
        req.bars = 4;
        auto pattern = drumminator::generatePattern (req);
        expect (drumminator::patternHasPiece (pattern, drumminator::Piece::CrashL), "verse turnaround crash");
        req.turnaround = drumminator::Turnaround::Off;
        auto clean = drumminator::generatePattern (req);
        expect (drumminator::countHits (clean) > 0, "turnaround off still plays");
    }

    expect (std::string (drumminator::pieceInfo (drumminator::Piece::Floor1).shortName) == "FL1 TOM", "FL1 TOM label");
    expect (std::string (drumminator::pieceInfo (drumminator::Piece::Floor2).shortName) == "FL2 TOM", "FL2 TOM label");
    expect (drumminator::defaultPanFor (drumminator::KitConfig::FourTom, drumminator::Piece::HiHat) < 0.f, "hat left");
    expect (drumminator::defaultPanFor (drumminator::KitConfig::FourTom, drumminator::Piece::Ride) > 0.f, "ride right");
    expect (drumminator::defaultPanFor (drumminator::KitConfig::ProgSixTom, drumminator::Piece::Tom0) < -40.f, "tom0 far left");

    DrumminatorProcessor processor;
    processor.prepareToPlay (44100.0, 512);
    auto samples = juce::File ("/workspace/Samples");
    if (! samples.isDirectory())
        samples = juce::File::getCurrentWorkingDirectory().getChildFile ("Samples");
    expect (samples.isDirectory(), "Samples folder exists");

    drumminator::Sampler sampler;
    sampler.prepare (44100.0, 512);
    sampler.loadFactoryPack (samples);
    sampler.trigger ((int) drumminator::Piece::Kick, 120);
    juce::AudioBuffer<float> dry (2, 512);
    dry.clear();
    std::array<float, drumminator::kPieceCount> peaks {};
    sampler.render (dry, peaks);
    expect (peakOf (dry) > 0.01f, "factory kick sample plays");

    auto custom = samples.getChildFile ("snare_v3_rr1.flac");
    expect (processor.loadSampleFile ((int) drumminator::Piece::Snare, custom), "custom sample loads");
    expect (processor.channel ((int) drumminator::Piece::Snare).customSample, "custom sample flagged");
    processor.resetSample ((int) drumminator::Piece::Snare);
    expect (! processor.channel ((int) drumminator::Piece::Snare).customSample, "reset restores default");

    juce::MemoryBlock state;
    processor.setChannelPan ((int) drumminator::Piece::CrashL, -55.f);
    processor.getStateInformation (state);
    DrumminatorProcessor restored;
    restored.setStateInformation (state.getData(), (int) state.getSize());
    expect (std::abs (restored.channel ((int) drumminator::Piece::CrashL).pan + 55.f) < 0.1f, "state restores pan");

    processor.setChannelLevel ((int) drumminator::Piece::Kick, 0.5f);
    expect (std::abs (processor.channel ((int) drumminator::Piece::Kick).level - 0.5f) < 0.001f, "level set");

    juce::AudioBuffer<float> audio (2, 512);
    juce::MidiBuffer midi;
    processor.play();
    processor.renderTestBlock (audio, midi, true, 0.0);
    expect (finiteBuffer (audio), "pattern playback finite");
    expect (peakOf (audio) <= drumminator::dbToGain (processor.fx().limiterCeilingDb) + 0.001f, "limiter ceiling");

    juce::MidiBuffer incoming;
    incoming.addEvent (juce::MidiMessage::noteOn (10, 36, (juce::uint8) 120), 0);
    juce::AudioBuffer<float> midiAudio (2, 512);
    processor.renderTestBlock (midiAudio, incoming, true, 0.0);
    expect (processor.getMidiInActive(), "incoming MIDI takes priority");
    expect (finiteBuffer (midiAudio), "MIDI playback finite");

    processor.setMidiInActiveForTest (false);
    juce::AudioBuffer<float> loud (2, 256);
    for (int i = 0; i < 256; ++i)
    {
        loud.setSample (0, i, 1.8f);
        loud.setSample (1, i, -1.7f);
    }
    drumminator::FxChain chain;
    chain.prepare (44100.0, 256);
    drumminator::FxParams params;
    params.masterBypass = true;
    params.limiterCeilingDb = -6.0f;
    chain.process (loud, params);
    expect (peakOf (loud) <= drumminator::dbToGain (-6.0f) + 0.001f, "limiter stays on during master bypass");
    expect (finiteBuffer (loud), "limiter output finite");
    expect (peakOf (loud) <= 1.0f, "never exceeds 0 dB");

    drumminator::FxParams eqParams;
    eqParams.eqOn = true;
    eqParams.driveOn = true;
    eqParams.distOn = true;
    eqParams.punchOn = true;
    eqParams.roomOn = true;
    juce::AudioBuffer<float> fxBuf (2, 512);
    for (int i = 0; i < 512; ++i)
    {
        const float s = 0.4f * std::sin (2.0 * juce::MathConstants<double>::pi * 1000.0 * i / 44100.0);
        fxBuf.setSample (0, i, s);
        fxBuf.setSample (1, i, s);
    }
    chain.process (fxBuf, eqParams);
    expect (finiteBuffer (fxBuf), "FX chain finite");

    auto midiBytes = drumminator::writePatternMidi (processor.getPattern(), 148.f, drumminator::ExportPart::Pattern);
    expect (midiBytes.size() > 20 && midiBytes[0] == 'M' && midiBytes[1] == 'T', "MIDI export writes SMF");

    processor.setKitConfig (drumminator::KitConfig::Maximalist);
    expect (processor.visiblePieces().size() == 20, "maximalist shows 20 pieces");

    testStandalonePatternPlayback();
    testHostStoppedInternalPlayAndMidiPriority();

    if (failures == 0)
        std::cout << "All Drumminator tests passed\n";
    return failures == 0 ? 0 : 1;
}
