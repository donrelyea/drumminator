#include "Engine/FxChain.h"
#include "Engine/Kit.h"
#include "Engine/MidiExport.h"
#include "Engine/Pattern.h"
#include "Engine/Sampler.h"
#include "PluginEditor.h"
#include "PluginProcessor.h"
#include "Ui/FxRack.h"
#include "Ui/MixerStrip.h"
#include "Ui/OutputLegend.h"

#include <cmath>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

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

juce::Component* findDescendantWithID (juce::Component& root, const juce::String& id)
{
    if (root.getComponentID() == id)
        return &root;
    for (int i = 0; i < root.getNumChildComponents(); ++i)
        if (auto* found = findDescendantWithID (*root.getChildComponent (i), id))
            return found;
    return nullptr;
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
    incoming.addEvent (juce::MidiMessage::noteOn (10, 48, (juce::uint8) 120), 0);
    processor.processBlock (audio, incoming);
    expect (processor.getMidiInActive(), "incoming MIDI takes priority over internal play");
    expect (countNoteOns (incoming) == 0, "incoming MIDI suppresses internal pattern notes");

    processor.setPlayHead (nullptr);
}

float peakOfChannels (const juce::AudioBuffer<float>& buffer, int startChan, int numChans)
{
    float peak = 0.f;
    const int end = juce::jmin (buffer.getNumChannels(), startChan + numChans);
    for (int c = startChan; c < end; ++c)
        peak = juce::jmax (peak, buffer.getMagnitude (c, 0, buffer.getNumSamples()));
    return peak;
}

void enableOutputBuses (DrumminatorProcessor& processor, const std::vector<int>& auxIndices, bool monoAux)
{
    auto layout = processor.getBusesLayout();
    for (int i = 1; i < layout.outputBuses.size(); ++i)
        layout.outputBuses.getReference (i) = juce::AudioChannelSet::disabled();
    for (int aux : auxIndices)
        layout.outputBuses.getReference (aux + 1) = monoAux ? juce::AudioChannelSet::mono()
                                                            : juce::AudioChannelSet::stereo();
    expect (processor.setBusesLayout (layout), "requested aux layout is accepted");
}

void processUntilSilent (DrumminatorProcessor& processor, juce::AudioBuffer<float>& audio, int blocks)
{
    juce::MidiBuffer midi;
    for (int i = 0; i < blocks; ++i)
    {
        audio.clear();
        midi.clear();
        processor.processBlock (audio, midi);
    }
}

void testMasterMuteParameterAndSilence()
{
    DrumminatorProcessor processor;
    processor.prepareToPlay (44100.0, 512);

    expect (! processor.getParameters().isEmpty(), "plugin exposes automatable parameters");
    auto* first = processor.getParameters().getFirst();
    expect (first != nullptr, "first parameter exists");
    expect (first->getName (64) == "Master Mute", "Master Mute is the first automatable parameter");
    auto* muteParam = processor.getMasterMuteParameter();
    expect (muteParam != nullptr, "Master Mute parameter is registered");
    expect (muteParam->paramID == "masterMute", "Master Mute parameter ID is masterMute");
    expect (! processor.getMasterMute(), "Master Mute defaults off");
    expect (dynamic_cast<juce::AudioParameterBool*> (first) == muteParam, "first parameter is the Master Mute bool");

    enableOutputBuses (processor, { (int) drumminator::Piece::Kick, (int) drumminator::Piece::Snare }, false);
    processor.prepareToPlay (44100.0, 512);
    expect (processor.getTotalNumOutputChannels() == 6, "main + kick + snare aux make 6 channels");

    juce::AudioBuffer<float> audio (processor.getTotalNumOutputChannels(), 512);
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::noteOn (10, 48, (juce::uint8) 120), 0);
    processor.processBlock (audio, midi);
    expect (peakOfChannels (audio, 0, 2) > 0.01f, "unmuted kick reaches Main Out");
    expect (peakOfChannels (audio, 2, 2) > 0.01f, "unmuted kick reaches Kick aux");

    processor.setMasterMute (true);
    expect (processor.getMasterMute(), "setMasterMute enables the parameter");
    processUntilSilent (processor, audio, 4);
    midi.clear();
    midi.addEvent (juce::MidiMessage::noteOn (10, 48, (juce::uint8) 120), 0);
    audio.clear();
    processor.processBlock (audio, midi);
    expect (peakOf (audio) < 0.0001f, "Master Mute silences Main Out and aux outputs");

    processor.play();
    juce::MidiBuffer patternMidi;
    audio.clear();
    processor.processBlock (audio, patternMidi);
    expect (countNoteOns (patternMidi) == 0, "Master Mute suppresses internal pattern notes");
    processor.stop();

    juce::MemoryBlock state;
    processor.getStateInformation (state);
    DrumminatorProcessor restored;
    restored.setStateInformation (state.getData(), (int) state.getSize());
    expect (restored.getMasterMute(), "Master Mute persists in plugin state");

    processor.setMasterMute (false);
    processor.getStateInformation (state);
    restored.setStateInformation (state.getData(), (int) state.getSize());
    expect (! restored.getMasterMute(), "cleared Master Mute persists in plugin state");
}

void testAuxBusRoutingAndLayouts()
{
    DrumminatorProcessor processor;
    expect (processor.getBusCount (false) == 1 + drumminator::kPieceCount, "main bus plus one aux per piece");
    expect (processor.getBus (false, 0)->getName() == "Main Out", "main bus is named Main Out");
    expect (processor.getBus (false, 1)->getName() == "Kick", "first aux bus is Kick");
    expect (processor.getBus (false, 2)->getName() == "Snare", "second aux bus is Snare");
    expect (processor.getBus (false, 3)->getName() == "Hi-Hat", "third aux bus is Hi-Hat");
    expect (! processor.getBus (false, 1)->isEnabled(), "aux buses default disabled");
    expect (processor.getTotalNumOutputChannels() == 2, "default layout stays stereo");

    auto stereoOnly = processor.getBusesLayout();
    expect (processor.checkBusesLayoutSupported (stereoOnly), "stereo-only layout is supported");

    auto partial = stereoOnly;
    partial.outputBuses.getReference (1) = juce::AudioChannelSet::stereo();
    expect (processor.checkBusesLayoutSupported (partial), "partial aux activation is supported");

    auto full = stereoOnly;
    for (int i = 1; i < full.outputBuses.size(); ++i)
        full.outputBuses.getReference (i) = juce::AudioChannelSet::stereo();
    expect (processor.checkBusesLayoutSupported (full), "full stereo multi-out is supported");

    auto monoAux = stereoOnly;
    monoAux.outputBuses.getReference (1) = juce::AudioChannelSet::mono();
    expect (processor.checkBusesLayoutSupported (monoAux), "mono aux layout is supported");

    auto mainMono = stereoOnly;
    mainMono.outputBuses.getReference (0) = juce::AudioChannelSet::mono();
    expect (! processor.checkBusesLayoutSupported (mainMono), "mono Main Out is rejected");

    processor.prepareToPlay (44100.0, 512);
    enableOutputBuses (processor, { (int) drumminator::Piece::Kick, (int) drumminator::Piece::Snare }, false);
    processor.prepareToPlay (44100.0, 512);

    juce::AudioBuffer<float> audio (processor.getTotalNumOutputChannels(), 512);
    juce::MidiBuffer kick;
    kick.addEvent (juce::MidiMessage::noteOn (10, 48, (juce::uint8) 120), 0);
    processor.processBlock (audio, kick);
    const float mainPeak = peakOfChannels (audio, 0, 2);
    const float kickAuxPeak = peakOfChannels (audio, 2, 2);
    const float snareAuxPeak = peakOfChannels (audio, 4, 2);
    expect (mainPeak > 0.01f, "kick remains on Main Out when Kick aux is patched");
    expect (kickAuxPeak > 0.01f, "kick audio reaches the Kick aux bus");
    expect (snareAuxPeak < 0.0001f, "kick does not leak into the Snare aux bus");

    processor.setChannelMute ((int) drumminator::Piece::Kick, true);
    juce::MidiBuffer mutedKick;
    mutedKick.addEvent (juce::MidiMessage::noteOn (10, 48, (juce::uint8) 120), 0);
    audio.clear();
    processor.processBlock (audio, mutedKick);
    expect (peakOfChannels (audio, 2, 2) < 0.0001f, "channel Mute silences the matching aux bus");
    processor.setChannelMute ((int) drumminator::Piece::Kick, false);

    enableOutputBuses (processor, { (int) drumminator::Piece::Kick }, true);
    processor.prepareToPlay (44100.0, 512);
    expect (processor.getTotalNumOutputChannels() == 3, "mono Kick aux adds one channel");
    juce::AudioBuffer<float> monoAudio (3, 512);
    juce::MidiBuffer monoKick;
    monoKick.addEvent (juce::MidiMessage::noteOn (10, 48, (juce::uint8) 120), 0);
    processor.processBlock (monoAudio, monoKick);
    expect (peakOfChannels (monoAudio, 0, 2) > 0.01f, "mono aux keeps the full Main Out mix");
    expect (peakOfChannels (monoAudio, 2, 1) > 0.01f, "mono Kick aux carries kick audio");
}

void testMixerAndFxSliderLayout()
{
    DrumminatorProcessor processor;
    processor.prepareToPlay (44100.0, 512);

    MixerStrip mixer (processor);
    mixer.setSize (1400, 252);
    mixer.resized();
    expect (mixer.shortestVisibleLevelSliderHeight() >= 95,
            "mixer level faders have generous vertical travel");

    FxRack fx (processor);
    fx.setSize (1400, 228);
    fx.resized();
    expect (fx.shortestEqSliderHeight() >= 90, "EQ faders have comfortable vertical height");
    expect (fx.ceilingSliderHeight() >= 90, "limiter ceiling slider has comfortable vertical height");

    expect (drumminator::levelDbLabel (1.0f) == "0.0", "unity fader reads 0.0 dB");
    expect (drumminator::levelDbLabel (0.0f) == "-inf", "closed fader reads -inf");
    expect (drumminator::panLabel (0.f) == "C", "centre pan label stays C");
    expect (drumminator::panLabel (-35.f) == "L35", "left pan label stays L35");
    expect (drumminator::panLabel (40.f) == "R40", "right pan label stays R40");
    expect (drumminator::signedDbLabel (2.0f) == "+2.0", "positive EQ readout keeps a plus sign");
    expect (drumminator::signedDbLabel (-1.5f) == "-1.5", "negative EQ readout keeps one decimal");
    expect (drumminator::signedDbLabel (-0.3f) == "-0.3", "limiter ceiling readout keeps one decimal");

    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    editor->setSize (1520, 1100);
    editor->resized();
    MixerStrip* editorMixer = nullptr;
    FxRack* editorFx = nullptr;
    for (auto* child : editor->getChildren())
    {
        if (editorMixer == nullptr)
            editorMixer = dynamic_cast<MixerStrip*> (child);
        if (editorFx == nullptr)
            editorFx = dynamic_cast<FxRack*> (child);
    }
    expect (editorMixer != nullptr && editorMixer->getHeight() >= 240, "editor gives the mixer a tall strip");
    expect (editorFx != nullptr && editorFx->getHeight() >= 220, "editor gives the FX rack extra height");
    if (editorMixer != nullptr)
        expect (editorMixer->shortestVisibleLevelSliderHeight() >= 95,
                "editor mixer faders stay tall after layout");
    if (editorFx != nullptr)
    {
        expect (editorFx->shortestEqSliderHeight() >= 90, "editor EQ faders stay tall after layout");
        expect (editorFx->ceilingSliderHeight() >= 90, "editor limiter slider stays tall after layout");
    }
}

bool boundsInside (juce::Rectangle<int> outer, juce::Rectangle<int> inner)
{
    return inner.getWidth() > 0 && inner.getHeight() > 0 && outer.contains (inner);
}

void testFocusModes()
{
    DrumminatorProcessor processor;
    processor.prepareToPlay (44100.0, 512);
    expect (processor.getUiFocusMode() == UiFocusMode::Balanced, "focus mode defaults to Balanced");

    processor.toggleUiFocus (UiFocusMode::MixerMax);
    expect (processor.getUiFocusMode() == UiFocusMode::MixerMax, "MAX focuses the mixer");
    processor.toggleUiFocus (UiFocusMode::FxRackMax);
    expect (processor.getUiFocusMode() == UiFocusMode::FxRackMax, "MAX on another zone switches focus");
    processor.toggleUiFocus (UiFocusMode::FxRackMax);
    expect (processor.getUiFocusMode() == UiFocusMode::Balanced, "MIN restores Balanced");

    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    editor->setSize (1520, 1100);

    const UiFocusMode modes[] = {
        UiFocusMode::Balanced, UiFocusMode::NoteLaneMax, UiFocusMode::MixerMax, UiFocusMode::FxRackMax
    };

    for (int kit = 0; kit < (int) drumminator::KitConfig::Count; ++kit)
    {
        processor.setKitConfig (static_cast<drumminator::KitConfig> (kit));
        int balancedGridH = 0, balancedMixerSlider = 0, balancedFxSlider = 0;
        int noteMaxGridH = 0, mixerMaxSlider = 0, fxMaxSlider = 0;

        for (auto mode : modes)
        {
            processor.setUiFocusMode (mode);
            editor->resized();

            PatternGrid* grid = nullptr;
            MixerStrip* mixer = nullptr;
            FxRack* fx = nullptr;
            for (auto* child : editor->getChildren())
            {
                if (grid == nullptr) grid = dynamic_cast<PatternGrid*> (child);
                if (mixer == nullptr) mixer = dynamic_cast<MixerStrip*> (child);
                if (fx == nullptr) fx = dynamic_cast<FxRack*> (child);
            }
            expect (grid != nullptr && mixer != nullptr && fx != nullptr, "editor exposes the three focus zones");
            if (grid == nullptr || mixer == nullptr || fx == nullptr)
                return;

            expect (grid->getHeight() > 0 && mixer->getHeight() > 0 && fx->getHeight() > 0,
                    "focus zones keep positive heights");
            expect (! grid->getBounds().intersects (mixer->getBounds())
                        && ! mixer->getBounds().intersects (fx->getBounds())
                        && ! grid->getBounds().intersects (fx->getBounds()),
                    "focus zones do not overlap");
            expect (boundsInside (grid->getLocalBounds(), grid->focusButtonBounds()), "note lane MAX/MIN stays visible");
            expect (boundsInside (mixer->getLocalBounds(), mixer->focusButtonBounds()), "mixer MAX/MIN stays visible");
            expect (boundsInside (fx->getLocalBounds(), fx->focusButtonBounds()), "FX MAX/MIN stays visible");

            for (auto piece : processor.visiblePieces())
            {
                const int i = static_cast<int> (piece);
                expect (boundsInside (mixer->getLocalBounds(), mixer->channelMuteBounds (i)),
                        "mixer Mute stays visible and clickable");
                expect (boundsInside (mixer->getLocalBounds(), mixer->channelSoloBounds (i)),
                        "mixer Solo stays visible and clickable");
                expect (boundsInside (mixer->getLocalBounds(), mixer->channelLedBounds (i)),
                        "mixer hot/clip LED stays visible");
            }

            juce::ToggleButton* bypasses[] = {
                &fx->bypassButton(), &fx->driveToggle(), &fx->distToggle(),
                &fx->punchToggle(), &fx->roomToggle(), &fx->eqToggle()
            };
            for (auto* toggle : bypasses)
                expect (toggle->isVisible() && boundsInside (fx->getLocalBounds(), toggle->getBounds()),
                        "FX bypass/on-off controls stay visible and clickable");
            for (int band = 0; band < DrumminatorProcessor::kEqBands; ++band)
                expect (boundsInside (fx->getLocalBounds(), fx->eqLedBounds (band)), "EQ hot LED stays visible");
            expect (boundsInside (fx->getLocalBounds(), fx->limiterLedBounds()), "limiter GR LED stays visible");

            if (mode == UiFocusMode::Balanced)
            {
                balancedGridH = grid->getHeight();
                balancedMixerSlider = mixer->shortestVisibleLevelSliderHeight();
                balancedFxSlider = fx->shortestEqSliderHeight();
            }
            if (mode == UiFocusMode::NoteLaneMax)
                noteMaxGridH = grid->getHeight();
            if (mode == UiFocusMode::MixerMax)
                mixerMaxSlider = mixer->shortestVisibleLevelSliderHeight();
            if (mode == UiFocusMode::FxRackMax)
                fxMaxSlider = fx->shortestEqSliderHeight();

            if (mode == UiFocusMode::NoteLaneMax || mode == UiFocusMode::FxRackMax)
                expect (mixer->isCompact(), "mixer collapses when another zone is maximized");
            if (mode == UiFocusMode::NoteLaneMax || mode == UiFocusMode::MixerMax)
                expect (fx->isCompact(), "FX rack collapses when another zone is maximized");
            if (mode == UiFocusMode::MixerMax || mode == UiFocusMode::FxRackMax)
                expect (grid->isCompact(), "note lane collapses when another zone is maximized");
        }

        expect (noteMaxGridH > balancedGridH + 80, "maximized note lane is substantially taller than Balanced");
        expect (mixerMaxSlider >= 160, "maximized mixer faders have generous full-height travel");
        expect (mixerMaxSlider > balancedMixerSlider + 40, "maximized mixer faders are taller than Balanced");
        expect (fxMaxSlider > balancedFxSlider + 40, "maximized FX sliders are taller than Balanced");
        expect (fxMaxSlider >= 160, "maximized FX sliders have generous full-height travel");
    }
}

void testOutputLegendMappingAndHeaderButtons()
{
    DrumminatorProcessor processor;
    expect (processor.getBusCount (false) == drumminator::kPieceCount + 1, "main mix plus one aux bus per piece");
    auto rows = drumminator::makeOutputLegend (processor);
    expect ((int) rows.size() == processor.getBusCount (false), "legend row count matches output buses");
    for (int i = 0; i < processor.getBusCount (false); ++i)
    {
        auto* bus = processor.getBus (false, i);
        expect (bus != nullptr, "output bus exists");
        if (bus == nullptr)
            continue;
        expect (rows[static_cast<size_t> (i)].busIndex == i, "legend bus index");
        expect (rows[static_cast<size_t> (i)].busName == bus->getName(), "legend bus name matches processor");
        expect (rows[static_cast<size_t> (i)].leftChannel == i * 2 + 1, "legend left channel is 1-based pair start");
        expect (rows[static_cast<size_t> (i)].rightChannel == i * 2 + 2, "legend right channel is 1-based pair end");
        expect (rows[static_cast<size_t> (i)].pairLabel == drumminator::outputPairLabel (i * 2 + 1, i * 2 + 2),
                "legend pair label uses 1-2, 3-4 numbering");
    }
    expect (rows.front().mainMix && rows.front().busName == "Main Out" && rows.front().instrumentName == "Main Mix",
            "Out 1-2 is Main Mix from the Main Out bus");
    expect (rows.front().pairLabel == drumminator::outputPairLabel (1, 2), "main pair label");
    expect (rows[1].instrumentName == "Kick" && rows[1].pairLabel == drumminator::outputPairLabel (3, 4),
            "Kick maps to Out 3-4");
    expect (rows[2].instrumentName == "Snare" && rows[2].pairLabel == drumminator::outputPairLabel (5, 6),
            "Snare maps to Out 5-6");
    expect (drumminator::outputLegendFooter().contains ("Aux outputs run in parallel with Out"),
            "legend footer describes parallel aux outs");

    processor.setKitConfig (drumminator::KitConfig::FourTom);
    auto fourTom = drumminator::makeOutputLegend (processor);
    bool sawSixTomTag = false, sawMaxTag = false, kickActive = false;
    for (const auto& row : fourTom)
    {
        if (row.instrumentName == "Kick")
            kickActive = row.activeInKit;
        if (row.instrumentName == "Rack Tom 0")
        {
            expect (! row.activeInKit && row.kitTag == "6-Tom", "4-Tom dims Rack Tom 0 with 6-Tom tag");
            sawSixTomTag = true;
        }
        if (row.instrumentName == "Octoban")
        {
            expect (! row.activeInKit && row.kitTag == "Max", "4-Tom dims Octoban with Max tag");
            sawMaxTag = true;
        }
    }
    expect (kickActive && sawSixTomTag && sawMaxTag, "kit tags appear for inactive aux instruments");

    processor.setKitConfig (drumminator::KitConfig::Maximalist);
    auto maximalist = drumminator::makeOutputLegend (processor);
    for (const auto& row : maximalist)
        if (! row.mainMix)
            expect (row.activeInKit && row.kitTag.isEmpty(), "maximalist marks every aux instrument active");

    processor.prepareToPlay (44100.0, 512);
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    const UiFocusMode modes[] = {
        UiFocusMode::Balanced, UiFocusMode::NoteLaneMax, UiFocusMode::MixerMax, UiFocusMode::FxRackMax
    };
    const int sizes[][2] = { { 1520, 1100 }, { 1280, 980 } };

    for (const auto& size : sizes)
    {
        editor->setSize (size[0], size[1]);
        for (auto mode : modes)
        {
            processor.setUiFocusMode (mode);
            editor->resized();

            auto* play = findDescendantWithID (*editor, "playButton");
            auto* stop = findDescendantWithID (*editor, "stopButton");
            auto* mute = findDescendantWithID (*editor, "muteButton");
            auto* outs = findDescendantWithID (*editor, "outsButton");
            auto* about = findDescendantWithID (*editor, "aboutButton");
            auto* sourceLabel = findDescendantWithID (*editor, "sourceLabel");
            auto* sourceAuto = findDescendantWithID (*editor, "sourceModeAuto");
            auto* sourceMidi = findDescendantWithID (*editor, "sourceModeMidi");
            auto* sourcePat = findDescendantWithID (*editor, "sourceModePat");
            expect (play != nullptr && stop != nullptr && mute != nullptr && outs != nullptr && about != nullptr,
                    "header transport, MUTE, OUTS, and About buttons exist");
            expect (sourceLabel != nullptr && sourceAuto != nullptr && sourceMidi != nullptr && sourcePat != nullptr,
                    "header MIDI/PATTERN pill and AUTO/MIDI/PAT source mode controls exist");
            if (play == nullptr || stop == nullptr || mute == nullptr || outs == nullptr || about == nullptr
                || sourceLabel == nullptr || sourceAuto == nullptr || sourceMidi == nullptr || sourcePat == nullptr)
                continue;

            const auto playBounds = play->getBounds();
            const auto stopBounds = stop->getBounds();
            const auto muteBounds = mute->getBounds();
            const auto outsBounds = outs->getBounds();
            const auto aboutBounds = about->getBounds();
            const auto sourceLabelBounds = sourceLabel->getBounds();
            const auto sourceAutoBounds = sourceAuto->getBounds();
            const auto sourceMidiBounds = sourceMidi->getBounds();
            const auto sourcePatBounds = sourcePat->getBounds();
            expect (outs->isVisible() && about->isVisible() && mute->isVisible(), "OUTS, About, and MUTE are visible");
            expect (sourceAuto->isVisible() && sourceMidi->isVisible() && sourcePat->isVisible(),
                    "AUTO, MIDI, and PAT source mode buttons are visible");
            expect (outsBounds.getWidth() > 0 && outsBounds.getHeight() > 0, "OUTS has valid bounds");
            expect (aboutBounds.getWidth() > 0 && aboutBounds.getHeight() > 0, "About has valid bounds");
            expect (sourceAutoBounds.getWidth() > 0 && sourceAutoBounds.getHeight() > 0, "AUTO has valid bounds");
            expect (sourceMidiBounds.getWidth() > 0 && sourceMidiBounds.getHeight() > 0, "MIDI source button has valid bounds");
            expect (sourcePatBounds.getWidth() > 0 && sourcePatBounds.getHeight() > 0, "PAT has valid bounds");
            expect (editor->getLocalBounds().contains (outsBounds), "OUTS stays inside the editor");
            expect (editor->getLocalBounds().contains (aboutBounds), "About stays inside the editor");
            expect (editor->getLocalBounds().contains (sourceAutoBounds)
                        && editor->getLocalBounds().contains (sourceMidiBounds)
                        && editor->getLocalBounds().contains (sourcePatBounds),
                    "source mode buttons stay inside the editor");
            expect (outsBounds.getBottom() <= 58 && aboutBounds.getBottom() <= 58, "OUTS and About sit in the header");
            expect (sourceAutoBounds.getBottom() <= 58 && sourceMidiBounds.getBottom() <= 58
                        && sourcePatBounds.getBottom() <= 58,
                    "source mode buttons sit in the header");
            expect (! outsBounds.intersects (aboutBounds), "OUTS and About bounds do not overlap");
            expect (! outsBounds.intersects (muteBounds), "OUTS does not overlap MUTE");
            expect (! aboutBounds.intersects (muteBounds), "About does not overlap MUTE");
            expect (! outsBounds.intersects (playBounds) && ! outsBounds.intersects (stopBounds),
                    "OUTS does not overlap Play or Stop");
            expect (! sourceAutoBounds.intersects (muteBounds) && ! sourceMidiBounds.intersects (muteBounds)
                        && ! sourcePatBounds.intersects (muteBounds),
                    "source mode buttons do not overlap MUTE");
            expect (! sourceAutoBounds.intersects (outsBounds) && ! sourceMidiBounds.intersects (outsBounds)
                        && ! sourcePatBounds.intersects (outsBounds),
                    "source mode buttons do not overlap OUTS");
            expect (! sourceAutoBounds.intersects (aboutBounds) && ! sourceMidiBounds.intersects (aboutBounds)
                        && ! sourcePatBounds.intersects (aboutBounds),
                    "source mode buttons do not overlap About");
            expect (! sourceAutoBounds.intersects (sourceMidiBounds) && ! sourceMidiBounds.intersects (sourcePatBounds)
                        && ! sourceAutoBounds.intersects (sourcePatBounds),
                    "source mode buttons do not overlap each other");
            expect (! sourceLabelBounds.intersects (sourceAutoBounds), "source mode sits beside the MIDI/PATTERN pill");
            expect (sourceLabelBounds.getRight() <= sourceAutoBounds.getX(), "AUTO sits immediately right of the status pill");
            expect (sourceAutoBounds.getRight() <= sourceMidiBounds.getX()
                        && sourceMidiBounds.getRight() <= sourcePatBounds.getX(),
                    "AUTO, MIDI, and PAT stay in left-to-right order");
            expect (sourcePatBounds.getRight() <= outsBounds.getX(), "source mode stays left of OUTS");
            expect (outsBounds.getRight() <= aboutBounds.getX(), "OUTS sits immediately left of About");
            expect (aboutBounds.getX() - outsBounds.getRight() <= 12, "OUTS is next to About");
            expect (outsBounds.getWidth() >= 56, "OUTS is wide enough that the label does not clip");
            expect (muteBounds.getRight() < outsBounds.getX(), "MUTE stays left of OUTS");
        }
    }
    editor.reset();
}

void advanceHostPpq (FakePlayHead& playHead, int samples, double sampleRate)
{
    playHead.ppq += ((double) samples / sampleRate) * (playHead.bpm / 60.0);
}

void testAutoPlaybackLatchedMidiAndSourceModes()
{
    DrumminatorProcessor processor;
    processor.prepareToPlay (44100.0, 256);
    processor.setBpm (120.f);
    expect (processor.getSourceMode() == SourceMode::Auto, "source mode defaults to AUTO");
    auto* sourceParam = processor.getSourceModeParameter();
    expect (sourceParam != nullptr, "Source Mode parameter is registered");
    if (sourceParam != nullptr)
    {
        expect (sourceParam->paramID == "sourceMode", "Source Mode parameter ID is sourceMode");
        expect (sourceParam->getName (64) == "Source Mode", "Source Mode parameter is named Source Mode");
    }
    expect (processor.getParameters().size() >= 2, "Master Mute and Source Mode are automatable");
    expect (processor.getParameters().getFirst()->getName (64) == "Master Mute",
            "Master Mute remains the first automatable parameter");

    FakePlayHead playHead;
    playHead.playing = true;
    playHead.providePpq = true;
    playHead.provideBpm = true;
    playHead.bpm = 120.0;
    playHead.ppq = 0.0;
    processor.setPlayHead (&playHead);

    juce::AudioBuffer<float> audio (2, 256);
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::noteOn (10, 48, (juce::uint8) 120), 0);
    processor.processBlock (audio, midi);
    expect (processor.getMidiInActive(), "AUTO latches MIDI IN when the first host-played note arrives");
    expect (countNoteOns (midi) == 0, "AUTO suppresses internal pattern notes on the MIDI block");

    const int silentBlocks = (int) std::ceil (2.0 * 44100.0 / 256.0);
    expect (silentBlocks > 100, "AUTO silence window covers more than 100 blocks");
    int leakedNotes = 0;
    bool latchHeld = true;
    for (int i = 0; i < silentBlocks; ++i)
    {
        advanceHostPpq (playHead, 256, 44100.0);
        audio.clear();
        midi.clear();
        processor.processBlock (audio, midi);
        leakedNotes += countNoteOns (midi);
        latchHeld = latchHeld && processor.getMidiInActive();
        expect (finiteBuffer (audio), "AUTO latched MIDI playback stays finite");
    }
    expect (latchHeld, "AUTO keeps midiInActive solidly true across 1-2 seconds of silent beats");
    expect (leakedNotes == 0, "AUTO leaks zero internal pattern hits between incoming MIDI notes");

    playHead.ppq = 0.25;
    audio.clear();
    midi.clear();
    processor.processBlock (audio, midi);
    expect (! processor.getMidiInActive(), "backward playhead jump clears the AUTO MIDI latch");

    midi.addEvent (juce::MidiMessage::noteOn (10, 50, (juce::uint8) 110), 0);
    advanceHostPpq (playHead, 256, 44100.0);
    processor.processBlock (audio, midi);
    expect (processor.getMidiInActive(), "AUTO re-latches when MIDI returns after a seek");

    playHead.playing = false;
    audio.clear();
    midi.clear();
    processor.processBlock (audio, midi);
    expect (! processor.getMidiInActive(), "stopping host transport resets the MIDI latch cleanly");
    expect (! processor.getHostPlaying(), "stopped host transport is reported as stopped");

    playHead.playing = true;
    playHead.ppq = 0.0;
    int resumedNotes = 0;
    bool stayedPattern = true;
    for (int i = 0; i < 48; ++i)
    {
        advanceHostPpq (playHead, 256, 44100.0);
        audio.clear();
        midi.clear();
        processor.processBlock (audio, midi);
        resumedNotes += countNoteOns (midi);
        stayedPattern = stayedPattern && ! processor.getMidiInActive();
    }
    expect (stayedPattern, "AUTO stays on PATTERN when playback resumes without MIDI");
    expect (resumedNotes > 0, "internal pattern playback resumes after transport stop without MIDI");

    processor.setSourceMode (SourceMode::Midi);
    expect (processor.getSourceMode() == SourceMode::Midi, "MIDI source mode can be selected");
    playHead.ppq = 0.0;
    int midiModeNotes = 0;
    for (int i = 0; i < silentBlocks; ++i)
    {
        advanceHostPpq (playHead, 256, 44100.0);
        audio.clear();
        midi.clear();
        processor.processBlock (audio, midi);
        midiModeNotes += countNoteOns (midi);
    }
    expect (midiModeNotes == 0, "MIDI mode never triggers internal pattern hits when zero MIDI arrives");

    processor.setMasterMute (true);
    midi.addEvent (juce::MidiMessage::noteOn (10, 48, (juce::uint8) 120), 0);
    audio.clear();
    processor.processBlock (audio, midi);
    expect (peakOf (audio) < 0.0001f, "Master Mute silences MIDI mode output");
    processor.setMasterMute (false);

    processor.setSourceMode (SourceMode::Pattern);
    expect (processor.getSourceMode() == SourceMode::Pattern, "PAT source mode can be selected");
    playHead.ppq = 0.0;
    int patNotes = 0;
    for (int i = 0; i < 48; ++i)
    {
        audio.clear();
        midi.clear();
        processor.processBlock (audio, midi);
        patNotes += countNoteOns (midi);
        expect (! processor.getMidiInActive(), "PAT mode does not treat a silent host pass as MIDI IN");
        advanceHostPpq (playHead, 256, 44100.0);
    }
    expect (patNotes > 0, "PAT mode plays the internal pattern cleanly");

    playHead.ppq = 0.0;
    int patAuditionNotes = 0;
    for (int i = 0; i < 16; ++i)
    {
        audio.clear();
        midi.clear();
        midi.addEvent (juce::MidiMessage::noteOn (10, 48, (juce::uint8) 120), 0);
        processor.processBlock (audio, midi);
        patAuditionNotes += countNoteOns (midi);
        advanceHostPpq (playHead, 256, 44100.0);
    }
    expect (patAuditionNotes > 0, "PAT mode still schedules the internal pattern during live MIDI audition");

    processor.setMasterMute (true);
    playHead.ppq = 0.0;
    int mutedPatNotes = 0;
    for (int i = 0; i < 8; ++i)
    {
        audio.clear();
        midi.clear();
        processor.processBlock (audio, midi);
        mutedPatNotes += countNoteOns (midi);
        advanceHostPpq (playHead, 256, 44100.0);
    }
    expect (mutedPatNotes == 0, "Master Mute suppresses PAT internal pattern notes");
    audio.clear();
    midi.clear();
    processor.processBlock (audio, midi);
    expect (peakOf (audio) < 0.0001f, "Master Mute silences PAT mode output");
    processor.setMasterMute (false);

    processor.setSourceMode (SourceMode::Midi);
    juce::MemoryBlock state;
    processor.getStateInformation (state);
    DrumminatorProcessor restored;
    restored.setStateInformation (state.getData(), (int) state.getSize());
    expect (restored.getSourceMode() == SourceMode::Midi, "MIDI source mode persists in plugin state");

    processor.setSourceMode (SourceMode::Pattern);
    processor.getStateInformation (state);
    restored.setStateInformation (state.getData(), (int) state.getSize());
    expect (restored.getSourceMode() == SourceMode::Pattern, "PAT source mode persists in plugin state");

    processor.setSourceMode (SourceMode::Auto);
    processor.getStateInformation (state);
    restored.setStateInformation (state.getData(), (int) state.getSize());
    expect (restored.getSourceMode() == SourceMode::Auto, "AUTO source mode persists in plugin state");
    expect (restored.getNoteOffset() == drumminator::kReasonNoteOffset, "Reason MIDI octave persists in plugin state");

    processor.setPlayHead (nullptr);
}

float hostNotePeak (DrumminatorProcessor& processor, int channel, int note)
{
    juce::AudioBuffer<float> audio (2, 2048);
    for (int i = 0; i < 64; ++i)
    {
        juce::MidiBuffer empty;
        audio.clear();
        processor.processBlock (audio, empty);
        if (peakOf (audio) < 0.0005f)
            break;
    }
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::noteOn (channel, note, (juce::uint8) 120), 0);
    audio.clear();
    processor.processBlock (audio, midi);
    return peakOf (audio);
}

void testHostMidiNotesSoundPads()
{
    DrumminatorProcessor processor;
    processor.prepareToPlay (48000.0, 512);
    processor.setSourceMode (SourceMode::Midi);
    const int offset = processor.getNoteOffset();
    expect (offset == drumminator::kReasonNoteOffset, "default MIDI octave puts the kit on Reason C2");
    expect (drumminator::midiNoteForPiece (drumminator::Piece::Kick, offset) == 48, "Reason default kick is MIDI 48");
    expect (std::string (drumminator::reasonNoteName (48)) == "C2", "Reason labels MIDI 48 as C2");

    const int sounding[] = { 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 55, 57, 60, 61 };
    for (int base : sounding)
    {
        const int note = base + offset;
        const float peak = hostNotePeak (processor, 1, note);
        expect (peak > 0.01f, std::string ("host note ") + std::to_string (note) + " "
                              + drumminator::reasonNoteName (note) + " sounds a pad");
        expect (drumminator::pieceIndexForMidi (note, offset) >= 0, "sounding host note maps to a pad");
    }

    expect (hostNotePeak (processor, 1, 48) > 0.01f, "kick sounds on Reason C2");
    expect (hostNotePeak (processor, 10, 48) > 0.01f, "kick sounds on channel 10");
    expect (hostNotePeak (processor, 1, 50) > 0.01f, "snare sounds on Reason D2");
    expect (hostNotePeak (processor, 1, 55) > 0.01f, "floor tom sounds on Reason G2");
    expect (hostNotePeak (processor, 1, 63) > 0.01f, "ride sounds on Reason D#3");
    expect (hostNotePeak (processor, 1, 36) < 0.001f, "old C1 kick note stays silent at the Reason default");

    for (int note : { 0, 24, 36, 47, 66, 68, 70, 71, 74, 84 })
        expect (hostNotePeak (processor, 1, note) < 0.001f,
                std::string ("unmapped host note ") + std::to_string (note) + " stays silent");

    for (auto mode : { SourceMode::Auto, SourceMode::Midi, SourceMode::Pattern })
    {
        processor.setSourceMode (mode);
        expect (hostNotePeak (processor, 1, 48) > 0.01f, "kick sounds in every source mode");
        expect (hostNotePeak (processor, 1, 63) > 0.01f, "ride sounds in every source mode");
    }

    FakePlayHead head;
    head.playing = true;
    head.providePpq = true;
    head.provideBpm = true;
    processor.setPlayHead (&head);
    processor.setSourceMode (SourceMode::Auto);
    expect (hostNotePeak (processor, 1, 48) > 0.01f, "kick sounds while the host is playing");
    expect (hostNotePeak (processor, 1, 50) > 0.01f, "snare sounds while the host is playing");
    processor.setPlayHead (nullptr);

    for (int kit = 0; kit < (int) drumminator::KitConfig::Count; ++kit)
    {
        processor.setKitConfig (static_cast<drumminator::KitConfig> (kit));
        processor.setSourceMode (SourceMode::Midi);
        expect (hostNotePeak (processor, 1, 48) > 0.01f, "kick sounds for every kit config");
        expect (hostNotePeak (processor, 1, 50) > 0.01f, "snare sounds for every kit config");
        expect (hostNotePeak (processor, 1, 55) > 0.01f, "floor tom sounds for every kit config");
    }

    drumminator::GenerateRequest req;
    req.genre = drumminator::Genre::ClassicRock;
    req.section = drumminator::Section::Chorus;
    req.kit = drumminator::KitConfig::FourTom;
    req.preset = 0;
    req.bars = 4;
    const auto pattern = drumminator::generatePattern (req);
    const auto bytes = drumminator::writePatternMidi (pattern, 120.f, drumminator::ExportPart::Pattern,
                                                     processor.getNoteOffset());
    juce::MidiFile midi;
    auto stream = juce::MemoryInputStream (bytes.data(), bytes.size(), false);
    expect (midi.readFrom (stream), "classic rock export parses for host playback");
    processor.setKitConfig (drumminator::KitConfig::FourTom);
    processor.setSourceMode (SourceMode::Midi);
    bool sawKick = false;
    bool sawSnare = false;
    if (midi.getNumTracks() == 1)
    {
        const auto* track = midi.getTrack (0);
        for (int e = 0; e < track->getNumEvents(); ++e)
        {
            const auto& msg = track->getEventPointer (e)->message;
            if (! msg.isNoteOn())
                continue;
            const int note = msg.getNoteNumber();
            sawKick = sawKick || note == 48;
            sawSnare = sawSnare || note == 50;
            expect (hostNotePeak (processor, msg.getChannel(), note) > 0.01f,
                    std::string ("exported classic rock note ") + std::to_string (note) + " plays back");
        }
    }
    expect (sawKick, "classic rock export contains kick on Reason C2");
    expect (sawSnare, "classic rock export contains snare on Reason D2");
}

void testExportedClipMatchesInternalPattern()
{
    constexpr double sampleRate = 44100.0;
    constexpr int blockSize = 512;
    constexpr float bpm = 120.f;

    for (int kit = 0; kit < (int) drumminator::KitConfig::Count; ++kit)
    {
        DrumminatorProcessor patternProc;
        DrumminatorProcessor clipProc;
        for (auto* proc : { &patternProc, &clipProc })
        {
            proc->prepareToPlay (sampleRate, blockSize);
            proc->setKitConfig (static_cast<drumminator::KitConfig> (kit));
            proc->setGenre (drumminator::Genre::ClassicRock);
            proc->setSection (drumminator::Section::Chorus);
            proc->setPreset (0);
            proc->setBars (1);
            proc->setBpm (bpm);
            proc->fx().masterBypass = true;
        }

        const auto pattern = patternProc.getPattern();
        const auto bytes = drumminator::writePatternMidi (pattern, bpm, drumminator::ExportPart::Pattern,
                                                         patternProc.getNoteOffset());
        juce::MidiFile midiFile;
        auto stream = juce::MemoryInputStream (bytes.data(), bytes.size(), false);
        expect (midiFile.readFrom (stream), "exported clip parses as a standard MIDI file");
        midiFile.convertTimestampTicksToSeconds();

        struct NoteHit { double seconds = 0.0; int note = 0; int velocity = 0; int channel = 1; };
        std::vector<NoteHit> hits;
        if (midiFile.getNumTracks() == 1)
        {
            const auto* track = midiFile.getTrack (0);
            for (int e = 0; e < track->getNumEvents(); ++e)
            {
                const auto& msg = track->getEventPointer (e)->message;
                if (! msg.isNoteOn())
                    continue;
                const int piece = drumminator::pieceIndexForMidi (msg.getNoteNumber(), patternProc.getNoteOffset());
                expect (piece >= 0, "exported clip note maps to a pad");
                bool matchedLane = false;
                for (const auto& lane : pattern.lanes)
                    if ((int) lane.piece == piece)
                        matchedLane = true;
                expect (matchedLane, "exported clip note belongs to a pattern lane");
                hits.push_back ({ msg.getTimeStamp(), msg.getNoteNumber(), msg.getVelocity(), msg.getChannel() });
            }
        }
        expect (! hits.empty(), "exported clip contains notes");

        const int steps = juce::jmax (1, pattern.bars * pattern.stepsPerBar);
        const double stepsPerSecond = ((double) bpm / 60.0) * ((double) pattern.stepsPerBar / (double) pattern.numerator);
        const int totalSamples = juce::jmax (blockSize, (int) std::floor ((double) steps / stepsPerSecond * sampleRate) - 8);

        auto render = [&] (DrumminatorProcessor& proc, bool feedClip)
        {
            proc.setSourceMode (feedClip ? SourceMode::Midi : SourceMode::Pattern);
            juce::AudioBuffer<float> rendered (2, totalSamples);
            rendered.clear();
            int written = 0;
            size_t nextHit = 0;
            double step = 0.0;
            const double stepsPerSample = stepsPerSecond / sampleRate;
            while (written < totalSamples)
            {
                const int n = juce::jmin (blockSize, totalSamples - written);
                juce::AudioBuffer<float> block (2, n);
                juce::MidiBuffer midi;
                if (feedClip)
                {
                    const double blockStart = (double) written / sampleRate;
                    const double blockEnd = (double) (written + n) / sampleRate;
                    while (nextHit < hits.size() && hits[nextHit].seconds < blockEnd)
                    {
                        if (hits[nextHit].seconds >= blockStart - 1.0e-9)
                        {
                            const int offset = juce::jlimit (0, n - 1,
                                (int) std::llround ((hits[nextHit].seconds - blockStart) * sampleRate));
                            midi.addEvent (juce::MidiMessage::noteOn (hits[nextHit].channel, hits[nextHit].note,
                                                                      (juce::uint8) hits[nextHit].velocity),
                                           offset);
                        }
                        ++nextHit;
                    }
                }
                block.clear();
                proc.renderTestBlock (block, midi, true, step);
                for (int c = 0; c < 2; ++c)
                    rendered.copyFrom (c, written, block, c, 0, n);
                written += n;
                step += (double) n * stepsPerSample;
            }
            return rendered;
        };

        const auto patternAudio = render (patternProc, false);
        const auto clipAudio = render (clipProc, true);
        expect (peakOf (patternAudio) > 0.01f, "internal pattern render is audible");
        expect (peakOf (clipAudio) > 0.01f, "exported clip render is audible");

        float maxDiff = 0.f;
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < totalSamples; ++i)
                maxDiff = juce::jmax (maxDiff, std::abs (patternAudio.getSample (c, i) - clipAudio.getSample (c, i)));
        expect (maxDiff < 0.0001f, "exported clip playback matches the internal pattern");
    }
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
    expect (generated == (int) drumminator::Genre::Count * (int) drumminator::Section::Count * drumminator::kPresetsPerSection,
            "every genre/section/preset pattern is generated");
    expect (drumminator::kPresetsPerSection == 8, "eight presets per section");
    expect ((int) drumminator::Genre::Count == 13, "thirteen factory categories");

    {
        drumminator::GenerateRequest legacy;
        legacy.genre = drumminator::Genre::Metalcore;
        legacy.section = drumminator::Section::Verse;
        legacy.preset = 0;
        legacy.bars = 4;
        legacy.turnaround = drumminator::Turnaround::Off;
        auto original = drumminator::generatePattern (legacy);
        expect (drumminator::patternHasPiece (original, drumminator::Piece::HiHat), "legacy metalcore verse keeps hats");
        expect (drumminator::countHits (original) > 40, "legacy metalcore verse stays the original busy pattern");

        legacy.preset = 3;
        auto space = drumminator::generatePattern (legacy);
        expect (space.density == drumminator::GrooveDensity::Space, "legacy companion is tagged Space");
        expect (drumminator::countHits (space) < drumminator::countHits (original), "space companion is sparser than the original");
        expect (std::string (drumminator::presetName (legacy.genre, legacy.section, 0)) == "Driving 8ths",
                "legacy preset names stay put");
    }

    {
        drumminator::GenerateRequest rock;
        rock.genre = drumminator::Genre::ClassicRock;
        rock.section = drumminator::Section::Verse;
        rock.preset = 1;
        rock.bars = 4;
        rock.turnaround = drumminator::Turnaround::Off;
        auto spaceRock = drumminator::generatePattern (rock);
        rock.preset = 0;
        auto fullRock = drumminator::generatePattern (rock);
        expect (spaceRock.density == drumminator::GrooveDensity::Space, "classic rock space tag");
        expect (fullRock.density == drumminator::GrooveDensity::Full, "classic rock full tag");
        expect (drumminator::countHits (spaceRock) < drumminator::countHits (fullRock), "space rock leaves more room");
        expect (fullRock.suggestedBpm == 118, "classic rock suggested tempo");
    }

    {
        drumminator::GenerateRequest metal;
        metal.genre = drumminator::Genre::StandardMetal;
        metal.section = drumminator::Section::Verse;
        metal.bars = 4;
        metal.turnaround = drumminator::Turnaround::Off;
        metal.preset = 0;
        auto sixteenths = drumminator::generatePattern (metal);
        metal.preset = 2;
        auto gallop = drumminator::generatePattern (metal);
        metal.preset = 1;
        auto spaceMetal = drumminator::generatePattern (metal);
        expect (drumminator::countHits (sixteenths) > drumminator::countHits (spaceMetal), "double 16ths fuller than space metal");
        expect (drumminator::patternHasPiece (gallop, drumminator::Piece::Kick), "gallop has kick");
        expect (sixteenths.suggestedBpm == 172, "double 16ths tempo");
        expect (gallop.suggestedBpm == 156, "gallop tempo");
    }

    {
        drumminator::GenerateRequest solo;
        solo.genre = drumminator::Genre::Solo;
        solo.section = drumminator::Section::Verse;
        solo.preset = 4;
        solo.bars = 8;
        solo.turnaround = drumminator::Turnaround::Auto;
        auto pattern = drumminator::generatePattern (solo);
        expect (pattern.bars == 8, "solo can use 8 bars");
        expect (drumminator::patternHasPiece (pattern, drumminator::Piece::Tom1)
                    || drumminator::patternHasPiece (pattern, drumminator::Piece::Floor1),
                "solo uses toms");
        expect (drumminator::patternHasPiece (pattern, drumminator::Piece::CrashL)
                    || drumminator::patternHasPiece (pattern, drumminator::Piece::CrashR),
                "solo uses crashes");
        expect (! pattern.builtFill, "solo is not overwritten by turnaround fills");
        expect (std::string (drumminator::genreName (drumminator::Genre::Solo)) == "Solo", "solo category name");
    }

    {
        DrumminatorProcessor processor;
        processor.setGenre (drumminator::Genre::HeavyRock);
        processor.setPreset (2);
        processor.setBars (4);
        juce::MemoryBlock state;
        processor.getStateInformation (state);
        DrumminatorProcessor restored;
        restored.setStateInformation (state.getData(), (int) state.getSize());
        expect (restored.getGenre() == drumminator::Genre::HeavyRock, "legacy genre restores");
        expect (restored.getPreset() == 2, "legacy preset index restores");
        expect (drumminator::countHits (restored.getPattern()) > 8, "legacy session still generates hits");
    }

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
    incoming.addEvent (juce::MidiMessage::noteOn (10, 48, (juce::uint8) 120), 0);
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

    auto midiBytes = drumminator::writePatternMidi (processor.getPattern(), 148.f, drumminator::ExportPart::Pattern,
                                                   processor.getNoteOffset());
    expect (midiBytes.size() > 20 && midiBytes[0] == 'M' && midiBytes[1] == 'T', "MIDI export writes SMF");

    for (int i = 0; i < drumminator::kPieceCount; ++i)
    {
        const auto piece = static_cast<drumminator::Piece> (i);
        const int note = drumminator::midiNoteForPiece (piece, processor.getNoteOffset());
        expect (drumminator::pieceIndexForMidi (note, processor.getNoteOffset()) == i,
                std::string (drumminator::pieceInfo (piece).name) + " MIDI note round-trips");
    }
    expect (std::string (drumminator::reasonNoteName (48)) == "C2", "Reason default kick name is C2");
    expect (std::string (drumminator::reasonNoteName (50)) == "D2", "Reason default snare name is D2");
    expect (std::string (drumminator::reasonNoteName (60)) == "C3", "Reason middle C is C3");

    int exportedPatterns = 0;
    for (int kit = 0; kit < (int) drumminator::KitConfig::Count; ++kit)
    {
        for (int g = 0; g < (int) drumminator::Genre::Count; ++g)
        {
            for (int s = 0; s < (int) drumminator::Section::Count; ++s)
            {
                for (int preset = 0; preset < drumminator::kPresetsPerSection; ++preset)
                {
                    drumminator::GenerateRequest req;
                    req.genre = static_cast<drumminator::Genre> (g);
                    req.section = static_cast<drumminator::Section> (s);
                    req.kit = static_cast<drumminator::KitConfig> (kit);
                    req.preset = preset;
                    req.bars = req.genre == drumminator::Genre::Solo ? 8 : 4;
                    req.turnaround = drumminator::Turnaround::Off;
                    const auto pattern = drumminator::generatePattern (req);
                    const auto bytes = drumminator::writePatternMidi (pattern, 120.f, drumminator::ExportPart::Pattern,
                                                                     drumminator::kReasonNoteOffset);
                    juce::MidiFile midi;
                    auto stream = juce::MemoryInputStream (bytes.data(), bytes.size(), false);
                    expect (midi.readFrom (stream), "exported MIDI parses");
                    expect (midi.getNumTracks() == 1, "export is one track");
                    expect (midi.getTimeFormat() == 480, "export PPQ is 480");

                    const int ticksPerStep = juce::jmax (1, (pattern.numerator * 480 * 4 / juce::jmax (1, pattern.denominator))
                                                               / juce::jmax (1, pattern.stepsPerBar));
                    std::vector<std::pair<int, int>> exported;
                    if (midi.getNumTracks() == 1)
                    {
                        const auto* track = midi.getTrack (0);
                        for (int e = 0; e < track->getNumEvents(); ++e)
                        {
                            const auto& msg = track->getEventPointer (e)->message;
                            if (! msg.isNoteOn())
                                continue;
                            expect (msg.getChannel() == 1, "exported notes use Reason channel 1");
                            const int piece = drumminator::pieceIndexForMidi (msg.getNoteNumber(), drumminator::kReasonNoteOffset);
                            expect (piece >= 0, "exported note maps to a Drumminator pad");
                            const int step = (int) std::llround (msg.getTimeStamp() / (double) ticksPerStep);
                            exported.push_back ({ piece, step });
                            bool matched = false;
                            for (const auto& lane : pattern.lanes)
                            {
                                if ((int) lane.piece != piece)
                                    continue;
                                for (const auto& hit : lane.hits)
                                    if (hit.step == step && hit.velocity == msg.getVelocity())
                                        matched = true;
                            }
                            expect (matched, "exported note round-trips to the same pad and step");
                            expect (msg.getVelocity() >= 1 && msg.getVelocity() <= 127, "export velocity in range");
                        }
                    }

                    int expectedHits = 0;
                    for (const auto& lane : pattern.lanes)
                    {
                        const int note = drumminator::midiNoteForPiece (lane.piece, drumminator::kReasonNoteOffset);
                        expect (drumminator::pieceIndexForMidi (note, drumminator::kReasonNoteOffset) == (int) lane.piece,
                                "lane pad has a stable MIDI note");
                        for (const auto& hit : lane.hits)
                        {
                            ++expectedHits;
                            bool found = false;
                            for (const auto& item : exported)
                                if (item.first == (int) lane.piece && item.second == hit.step)
                                    found = true;
                            expect (found, "every pattern hit is exported on its pad note");
                        }
                    }
                    expect ((int) exported.size() == expectedHits, "export note count matches pattern hits");
                    ++exportedPatterns;
                }
            }
        }
    }
    expect (exportedPatterns == (int) drumminator::KitConfig::Count * (int) drumminator::Genre::Count
                                  * (int) drumminator::Section::Count * drumminator::kPresetsPerSection,
            "every kit and factory preset was export-checked");

    processor.setKitConfig (drumminator::KitConfig::Maximalist);
    expect (processor.visiblePieces().size() == 20, "maximalist shows 20 pieces");

    testHostMidiNotesSoundPads();
    testExportedClipMatchesInternalPattern();
    testStandalonePatternPlayback();
    testHostStoppedInternalPlayAndMidiPriority();
    testMasterMuteParameterAndSilence();
    testAuxBusRoutingAndLayouts();
    testMixerAndFxSliderLayout();
    testFocusModes();
    testOutputLegendMappingAndHeaderButtons();
    testAutoPlaybackLatchedMidiAndSourceModes();

    if (failures == 0)
        std::cout << "All Drumminator tests passed\n";
    return failures == 0 ? 0 : 1;
}
