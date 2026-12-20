#include "Engine/FxChain.h"
#include "Engine/Kit.h"
#include "Engine/MidiExport.h"
#include "Engine/Pattern.h"
#include "Engine/Sampler.h"
#include "PluginEditor.h"
#include "PluginProcessor.h"
#include "Ui/OutputLegend.h"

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

    {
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
        expect (rows.front().mainMix && rows.front().instrumentName == "Main Mix", "Out 1-2 is Main Mix");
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
    }

    {
        DrumminatorProcessor editorProcessor;
        std::unique_ptr<juce::AudioProcessorEditor> editor (editorProcessor.createEditor());
        editor->setSize (1520, 980);
        auto* outs = findDescendantWithID (*editor, "outsButton");
        auto* about = findDescendantWithID (*editor, "aboutButton");
        expect (outs != nullptr && about != nullptr, "OUTS and About buttons exist");
        if (outs != nullptr && about != nullptr)
        {
            const auto outsBounds = outs->getBounds();
            const auto aboutBounds = about->getBounds();
            expect (outs->isVisible() && about->isVisible(), "OUTS and About are visible");
            expect (outsBounds.getWidth() > 0 && outsBounds.getHeight() > 0, "OUTS has valid bounds");
            expect (aboutBounds.getWidth() > 0 && aboutBounds.getHeight() > 0, "About has valid bounds");
            expect (editor->getLocalBounds().contains (outsBounds), "OUTS stays inside the editor");
            expect (editor->getLocalBounds().contains (aboutBounds), "About stays inside the editor");
            expect (outsBounds.getBottom() <= 58 && aboutBounds.getBottom() <= 58, "OUTS and About sit in the header");
            expect (! outsBounds.intersects (aboutBounds), "OUTS and About bounds do not overlap");
            expect (outsBounds.getRight() <= aboutBounds.getX(), "OUTS sits immediately left of About");
            expect (aboutBounds.getX() - outsBounds.getRight() <= 12, "OUTS is next to About");
            expect (outsBounds.getWidth() >= 56, "OUTS is wide enough that the label does not clip");
        }
        editor.reset();
    }

    {
        DrumminatorProcessor auxProcessor;
        expect (auxProcessor.enableAuxOutputsForTest(), "aux buses can be enabled");
        auxProcessor.prepareToPlay (44100.0, 512);
        juce::AudioBuffer<float> auxAudio (auxProcessor.getTotalNumOutputChannels(), 512);
        juce::MidiBuffer kickHit;
        kickHit.addEvent (juce::MidiMessage::noteOn (10, 36, (juce::uint8) 120), 0);
        auxProcessor.renderTestBlock (auxAudio, kickHit, true, 0.0);
        expect (auxAudio.getNumChannels() >= 4, "enabled aux layout exposes extra channels");
        expect (peakOf (auxAudio) > 0.001f, "main mix still plays with aux enabled");
        float kickPeak = 0.f;
        float snarePeak = 0.f;
        for (int i = 0; i < auxAudio.getNumSamples(); ++i)
        {
            kickPeak = juce::jmax (kickPeak, std::abs (auxAudio.getSample (2, i)), std::abs (auxAudio.getSample (3, i)));
            if (auxAudio.getNumChannels() > 5)
                snarePeak = juce::jmax (snarePeak, std::abs (auxAudio.getSample (4, i)), std::abs (auxAudio.getSample (5, i)));
        }
        expect (kickPeak > 0.001f, "Kick aux Out 3-4 carries kick audio");
        expect (snarePeak < kickPeak, "Snare aux stays quieter than Kick on a kick-only hit");
        expect (finiteBuffer (auxAudio), "aux render finite");
    }

    if (failures == 0)
        std::cout << "All Drumminator tests passed\n";
    return failures == 0 ? 0 : 1;
}
