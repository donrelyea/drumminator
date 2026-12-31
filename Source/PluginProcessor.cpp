#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <algorithm>
#include <cmath>

DrumminatorProcessor::BusesProperties DrumminatorProcessor::createBuses()
{
    auto buses = BusesProperties().withOutput ("Main Out", juce::AudioChannelSet::stereo(), true);
    for (int i = 0; i < drumminator::kPieceCount; ++i)
        buses = buses.withOutput (drumminator::pieceInfo (i).name,
                                  juce::AudioChannelSet::stereo(), false);
    return buses;
}

namespace {

void copyPieceToBus (juce::AudioBuffer<float>& dest, const juce::AudioBuffer<float>& src, int numSamples)
{
    const int destChans = dest.getNumChannels();
    if (destChans <= 0 || src.getNumSamples() < numSamples)
        return;
    if (destChans == 1)
    {
        dest.clear();
        for (int i = 0; i < numSamples; ++i)
        {
            const float left = src.getSample (0, i);
            const float right = src.getNumChannels() > 1 ? src.getSample (1, i) : left;
            dest.setSample (0, i, 0.5f * (left + right));
        }
        return;
    }
    dest.copyFrom (0, 0, src, 0, 0, numSamples);
    dest.copyFrom (1, 0, src, juce::jmin (1, src.getNumChannels() - 1), 0, numSamples);
    for (int c = 2; c < destChans; ++c)
        dest.clear (c, 0, numSamples);
}
}

DrumminatorProcessor::DrumminatorProcessor()
    : AudioProcessor (createBuses())
{
    masterMuteParam = new juce::AudioParameterBool (juce::ParameterID { "masterMute", 1 },
                                                   "Master Mute", false);
    addParameter (masterMuteParam);
    sourceModeParam = new juce::AudioParameterChoice (juce::ParameterID { "sourceMode", 1 },
                                                     "Source Mode",
                                                     juce::StringArray { "AUTO", "MIDI", "PAT" },
                                                     0);
    addParameter (sourceModeParam);
    applyDefaultPans();
    rebuildPattern();
    loadFactorySamples();
}

void DrumminatorProcessor::loadFactorySamples()
{
    if (sampler.loadFactoryFromBinary())
        return;

    const juce::File candidates[] = {
        juce::File::getCurrentWorkingDirectory().getChildFile ("Samples"),
        juce::File::getSpecialLocation (juce::File::currentExecutableFile).getParentDirectory().getChildFile ("Samples"),
        juce::File::getSpecialLocation (juce::File::currentApplicationFile).getChildFile ("Contents/Resources/Samples")
    };
    for (const auto& folder : candidates)
        if (folder.isDirectory())
        {
            sampler.loadFactoryPack (folder);
            return;
        }
}

void DrumminatorProcessor::prepareToPlay (double sr, int samplesPerBlock)
{
    sampleRate = sr > 0.0 ? sr : 44100.0;
    sampler.prepare (sampleRate, samplesPerBlock);
    fxChain.prepare (sampleRate, samplesPerBlock);
    mixBuffer.setSize (2, samplesPerBlock);
    for (auto& piece : pieceBuffers)
        piece.setSize (2, samplesPerBlock);
    muteGain = getMasterMute() ? 0.f : 1.f;
    midiPlaybackLatch = false;
    lastHostPlaying = false;
    lastHadPpq = false;
    lastHostPpq = 0.0;
    midiHoldSamples = 0;
    midiInActive.store (false);
}

void DrumminatorProcessor::releaseResources()
{
    sampler.allNotesOff();
}

bool DrumminatorProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (! layouts.inputBuses.isEmpty() && ! layouts.getMainInputChannelSet().isDisabled())
        return false;
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
    if (layouts.outputBuses.size() < 1)
        return false;

    for (int i = 1; i < layouts.outputBuses.size(); ++i)
    {
        const auto& set = layouts.outputBuses.getReference (i);
        if (set.isDisabled()
            || set == juce::AudioChannelSet::mono()
            || set == juce::AudioChannelSet::stereo())
            continue;
        return false;
    }
    return true;
}

drumminator::FxParams DrumminatorProcessor::currentFxParams() const
{
    drumminator::FxParams p;
    p.masterBypass = fxState.masterBypass;
    p.driveOn = fxState.driveOn;
    p.distOn = fxState.distOn;
    p.punchOn = fxState.punchOn;
    p.roomOn = fxState.roomOn;
    p.eqOn = fxState.eqOn;
    p.drive = fxState.drive;
    p.dist = fxState.dist;
    p.distMix = fxState.distMix;
    p.punch = fxState.punch;
    p.room = fxState.room;
    p.eq = fxState.eq;
    p.limiterCeilingDb = fxState.limiterCeilingDb;
    return p;
}

bool DrumminatorProcessor::anySolo() const
{
    for (const auto& ch : channels)
        if (ch.solo)
            return true;
    return false;
}

void DrumminatorProcessor::triggerPatternRange (double startStep, double endStep, juce::MidiBuffer& midiOut,
                                                int numSamples, double samplesPerStep)
{
    const int steps = juce::jmax (1, pattern.bars * pattern.stepsPerBar);
    auto wrapped = [steps] (double s)
    {
        double x = std::fmod (s, (double) steps);
        if (x < 0.0)
            x += steps;
        return x;
    };

    const double a = wrapped (startStep);
    const double b = wrapped (endStep);
    const bool crossed = endStep - startStep >= (double) steps || b < a;

    for (const auto& lane : pattern.lanes)
    {
        const int piece = static_cast<int> (lane.piece);
        const auto& ch = channel (piece);
        if (ch.mute || (anySolo() && ! ch.solo))
            continue;
        for (const auto& hit : lane.hits)
        {
            const double hs = (double) hit.step;
            const bool inRange = crossed ? (hs >= a || hs < b) : (hs >= a && hs < b);
            if (! inRange)
                continue;
            sampler.trigger (piece, hit.velocity, lane.piece == drumminator::Piece::HiHat && hit.velocity > 100);
            const int sampleOffset = juce::jlimit (0, juce::jmax (0, numSamples - 1),
                                                   (int) std::llround ((hs - a) * samplesPerStep));
            midiOut.addEvent (juce::MidiMessage::noteOn (10, drumminator::midiNoteForPiece (lane.piece, noteOffset),
                                                         (juce::uint8) hit.velocity),
                              sampleOffset);
        }
    }
}

void DrumminatorProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();
    const int numSamples = buffer.getNumSamples();
    if (mixBuffer.getNumSamples() < numSamples)
        mixBuffer.setSize (2, numSamples, false, false, true);
    mixBuffer.clear();

    // JUCE Standalone installs a playhead that reports isPlaying=false and
    // provides neither BPM nor PPQ. DAWs also report stopped while the user
    // auditions with the plugin Play button. Follow the host clock only while
    // the host transport is actually running.
    bool hostIsPlaying = false;
    bool followHostClock = false;
    bool haveHostPpq = false;
    double hostPpq = 0.0;
    double hostStep = internalStep;
    float currentBpm = bpm.load();
    if (auto* head = getPlayHead())
    {
        if (auto pos = head->getPosition())
        {
            hostIsPlaying = pos->getIsPlaying();
            if (hostIsPlaying)
            {
                if (auto hostBpm = pos->getBpm())
                    currentBpm = (float) *hostBpm;
                if (auto ppqPosition = pos->getPpqPosition())
                {
                    followHostClock = true;
                    haveHostPpq = true;
                    hostPpq = *ppqPosition;
                    hostStep = hostPpq * (double) pattern.stepsPerBar
                               / (double) juce::jmax (1, pattern.numerator);
                }
                bpm.store (currentBpm);
            }
        }
    }
    hostPlaying.store (hostIsPlaying);

    const bool transportRunning = hostIsPlaying || playing.load();
    const bool masterMuted = getMasterMute();
    if (! hostIsPlaying && pendingRewind.exchange (false))
    {
        internalStep = 0.0;
        playhead.store (0.0);
    }

    bool incoming = false;
    juce::MidiBuffer outgoing;
    for (const auto metadata : midi)
    {
        const auto msg = metadata.getMessage();
        if (msg.isNoteOn())
        {
            incoming = true;
            const int piece = drumminator::pieceIndexForMidi (msg.getNoteNumber(), noteOffset);
            if (piece >= 0 && ! masterMuted)
            {
                const auto& ch = channel (piece);
                if (! ch.mute && (! anySolo() || ch.solo))
                    sampler.trigger (piece, msg.getVelocity(), msg.getNoteNumber() == 46 + noteOffset);
            }
        }
        else if (msg.isNoteOff())
        {
            incoming = true;
        }
    }

    const bool hostJustStopped = lastHostPlaying && ! hostIsPlaying;
    bool playheadJumped = false;
    if (hostIsPlaying && haveHostPpq && lastHadPpq && lastHostPlaying)
    {
        const double expectedAdvance = ((double) numSamples / juce::jmax (1.0, sampleRate))
                                       * ((double) currentBpm / 60.0);
        if (hostPpq + 1.0e-4 < lastHostPpq)
            playheadJumped = true;
        else if (std::abs (hostPpq - (lastHostPpq + expectedAdvance)) > juce::jmax (0.5, expectedAdvance * 4.0))
            playheadJumped = true;
    }

    if (hostJustStopped || playheadJumped || (! lastHostPlaying && hostIsPlaying))
        midiPlaybackLatch = false;
    if (hostJustStopped)
        midiHoldSamples = 0;

    const int liveHoldSamples = juce::jmax (1, (int) std::llround (1.5 * sampleRate));
    if (incoming)
    {
        midiHoldSamples = liveHoldSamples;
        if (hostIsPlaying)
            midiPlaybackLatch = true;
    }
    else if (! hostIsPlaying && midiHoldSamples > 0)
    {
        midiHoldSamples = juce::jmax (0, midiHoldSamples - numSamples);
    }

    const bool midiFollow = hostIsPlaying ? midiPlaybackLatch
                                          : (incoming || midiHoldSamples > 0);
    midiInActive.store (midiFollow);

    lastHostPlaying = hostIsPlaying;
    lastHadPpq = haveHostPpq;
    if (haveHostPpq)
        lastHostPpq = hostPpq;

    const auto sourceMode = getSourceMode();
    const bool suppressInternal = sourceMode == SourceMode::Midi
                                  || (sourceMode == SourceMode::Auto && midiFollow);

    const double stepsPerSecond = ((double) currentBpm / 60.0) * ((double) pattern.stepsPerBar / (double) juce::jmax (1, pattern.numerator));
    const double samplesPerStep = sampleRate / juce::jmax (1.0, stepsPerSecond);
    const double blockSteps = (double) numSamples / juce::jmax (1.0, samplesPerStep);

    if (transportRunning)
    {
        const double start = followHostClock ? hostStep : internalStep;
        if (! suppressInternal && ! masterMuted)
            triggerPatternRange (start, start + blockSteps, outgoing, numSamples, samplesPerStep);
        const double patternSteps = (double) juce::jmax (1, pattern.bars * pattern.stepsPerBar);
        internalStep = start + blockSteps;
        if (! followHostClock)
            internalStep = std::fmod (internalStep, patternSteps);
        playhead.store (std::fmod (internalStep, patternSteps));
    }

    midi.swapWith (outgoing);

    std::array<float, drumminator::kPieceCount> peaks {};
    std::array<float, drumminator::kPieceCount> levels {};
    std::array<float, drumminator::kPieceCount> pans {};
    std::array<bool, drumminator::kPieceCount> mutes {};
    std::array<bool, drumminator::kPieceCount> solos {};
    for (int p = 0; p < drumminator::kPieceCount; ++p)
    {
        levels[static_cast<size_t> (p)] = channel (p).level;
        pans[static_cast<size_t> (p)] = channel (p).pan;
        mutes[static_cast<size_t> (p)] = channel (p).mute;
        solos[static_cast<size_t> (p)] = channel (p).solo;
    }
    if (mixBuffer.getNumSamples() < numSamples)
        mixBuffer.setSize (2, numSamples, false, false, true);
    for (auto& piece : pieceBuffers)
    {
        if (piece.getNumSamples() < numSamples)
            piece.setSize (2, numSamples, false, false, true);
        piece.clear();
    }

    sampler.renderMixed (mixBuffer, peaks, levels, pans, mutes, solos, audienceView, &pieceBuffers);
    for (int p = 0; p < drumminator::kPieceCount; ++p)
        channel (p).peakDb = drumminator::gainToDb (peaks[static_cast<size_t> (p)]);

    fxChain.process (mixBuffer, currentFxParams());
    fxState.limiterGrDb = fxChain.limiterGainReductionDb();
    fxState.limiterActive = fxChain.limiterActive();
    const auto& bandPeaks = fxChain.eqBandPeaks();
    for (int i = 0; i < kEqBands; ++i)
        fxState.eqPeakDb[static_cast<size_t> (i)] = drumminator::gainToDb (bandPeaks[static_cast<size_t> (i)]);

    auto mainOut = getBusBuffer (buffer, false, 0);
    const int mainChans = juce::jmin (mainOut.getNumChannels(), 2);
    for (int c = 0; c < mainChans; ++c)
        mainOut.copyFrom (c, 0, mixBuffer, juce::jmin (c, 1), 0, numSamples);

    for (int p = 0; p < drumminator::kPieceCount; ++p)
    {
        auto* bus = getBus (false, p + 1);
        if (bus == nullptr || ! bus->isEnabled())
            continue;
        auto aux = getBusBuffer (buffer, false, p + 1);
        copyPieceToBus (aux, pieceBuffers[static_cast<size_t> (p)], numSamples);
    }

    const float muteTarget = masterMuted ? 0.f : 1.f;
    if (muteGain == muteTarget)
    {
        if (muteTarget <= 0.f)
            buffer.clear();
    }
    else
    {
        const float step = 1.f / juce::jmax (1.f, 0.008f * (float) sampleRate);
        for (int i = 0; i < numSamples; ++i)
        {
            if (muteGain < muteTarget)
                muteGain = juce::jmin (muteTarget, muteGain + step);
            else
                muteGain = juce::jmax (muteTarget, muteGain - step);
            for (int c = 0; c < buffer.getNumChannels(); ++c)
                buffer.setSample (c, i, buffer.getSample (c, i) * muteGain);
        }
    }
}

void DrumminatorProcessor::renderTestBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi, bool hostPlay, double ppq)
{
    hostPlaying.store (hostPlay);
    playing.store (hostPlay);
    internalStep = ppq;
    playhead.store (ppq);
    pendingRewind.store (false);
    processBlock (buffer, midi);
}

juce::AudioProcessorEditor* DrumminatorProcessor::createEditor()
{
    return new DrumminatorEditor (*this);
}

const DrumminatorProcessor::ChannelState& DrumminatorProcessor::channel (int index) const
{
    return channels[static_cast<size_t> (juce::jlimit (0, drumminator::kPieceCount - 1, index))];
}

DrumminatorProcessor::ChannelState& DrumminatorProcessor::channel (int index)
{
    return channels[static_cast<size_t> (juce::jlimit (0, drumminator::kPieceCount - 1, index))];
}

void DrumminatorProcessor::applyDefaultPans()
{
    for (int i = 0; i < drumminator::kPieceCount; ++i)
    {
        channels[static_cast<size_t> (i)].pan = drumminator::defaultPanFor (kitConfig, static_cast<drumminator::Piece> (i));
        channels[static_cast<size_t> (i)].level = (i == 0 || i == 1) ? 0.88f : 0.76f;
        channels[static_cast<size_t> (i)].sampleName = "MuldjordKit";
        channels[static_cast<size_t> (i)].customSample = false;
        channels[static_cast<size_t> (i)].customPath.clear();
    }
}

void DrumminatorProcessor::rebuildPattern()
{
    drumminator::GenerateRequest req;
    req.genre = genre;
    req.section = section;
    req.kit = kitConfig;
    req.preset = preset;
    req.bars = bars;
    req.turnaround = turnaround;
    req.fillBeats = fillChoice;
    req.fillStyle = fillStyle;
    req.snap = gridSnap;
    pattern = drumminator::generatePattern (req);
    undoStack.clear();
    sendChangeMessage();
}

void DrumminatorProcessor::applySnap()
{
    drumminator::remapPatternSnap (pattern, drumminator::stepsPerBarForSnap (gridSnap, pattern.numerator, pattern.denominator));
}

void DrumminatorProcessor::setGenre (drumminator::Genre g)
{
    genre = static_cast<drumminator::Genre> (juce::jlimit (0, (int) drumminator::Genre::Count - 1, (int) g));
    if (genre == drumminator::Genre::Solo)
        bars = 8;
    if (isStandalone())
        setBpm ((float) drumminator::presetTempo (genre, section, preset));
    rebuildPattern();
}
void DrumminatorProcessor::setSection (drumminator::Section s)
{
    section = static_cast<drumminator::Section> (juce::jlimit (0, (int) drumminator::Section::Count - 1, (int) s));
    if (isStandalone())
        setBpm ((float) drumminator::presetTempo (genre, section, preset));
    rebuildPattern();
}
void DrumminatorProcessor::setBars (int b) { bars = juce::jlimit (1, 8, b); rebuildPattern(); }
void DrumminatorProcessor::setTurnaround (drumminator::Turnaround t) { turnaround = t; rebuildPattern(); }
void DrumminatorProcessor::setFillChoice (int beats) { fillChoice = beats; rebuildPattern(); }

void DrumminatorProcessor::setKitConfig (drumminator::KitConfig config)
{
    kitConfig = config;
    applyDefaultPans();
    rebuildPattern();
}

void DrumminatorProcessor::setPreset (int presetIndex)
{
    preset = juce::jlimit (0, drumminator::kPresetsPerSection - 1, presetIndex);
    if (isStandalone())
        setBpm ((float) drumminator::presetTempo (genre, section, preset));
    rebuildPattern();
}

void DrumminatorProcessor::setFillStyle (drumminator::FillStyle style)
{
    fillStyle = style;
    rebuildPattern();
}

void DrumminatorProcessor::setAudienceView (bool audience) { audienceView = audience; sendChangeMessage(); }
void DrumminatorProcessor::setSelectedPiece (int index)
{
    selectedPiece = juce::jlimit (0, drumminator::kPieceCount - 1, index);
    sendChangeMessage();
}
void DrumminatorProcessor::setChannelLevel (int index, float level) { channel (index).level = juce::jlimit (0.f, 1.f, level); }
void DrumminatorProcessor::setChannelPan (int index, float pan) { channel (index).pan = juce::jlimit (-100.f, 100.f, pan); }
void DrumminatorProcessor::setChannelMute (int index, bool mute) { channel (index).mute = mute; sendChangeMessage(); }
void DrumminatorProcessor::setChannelSolo (int index, bool solo) { channel (index).solo = solo; sendChangeMessage(); }

void DrumminatorProcessor::audition (int index)
{
    setSelectedPiece (index);
    sampler.trigger (index, 110, false);
}

bool DrumminatorProcessor::loadSampleFile (int index, const juce::File& file)
{
    if (! sampler.loadCustomSample (index, file))
        return false;
    channel (index).customSample = true;
    channel (index).sampleName = file.getFileName();
    channel (index).customPath = file.getFullPathName();
    sendChangeMessage();
    return true;
}

void DrumminatorProcessor::loadSamplePlaceholder (int index, const juce::String& name)
{
    channel (index).sampleName = name;
    channel (index).customSample = true;
    sendChangeMessage();
}

void DrumminatorProcessor::resetSample (int index)
{
    sampler.resetSample (index);
    channel (index).sampleName = "MuldjordKit";
    channel (index).customSample = false;
    channel (index).customPath.clear();
    sendChangeMessage();
}

void DrumminatorProcessor::play()
{
    playing.store (true);
    sendChangeMessage();
}

void DrumminatorProcessor::stop()
{
    playing.store (false);
    pendingRewind.store (true);
    playhead.store (0.0);
    sendChangeMessage();
}
void DrumminatorProcessor::setBpm (float value) { bpm.store (juce::jlimit (40.f, 240.f, value)); }
void DrumminatorProcessor::setMasterMute (bool muted)
{
    if (masterMuteParam == nullptr)
        return;
    masterMuteParam->setValueNotifyingHost (muted ? 1.f : 0.f);
    sendChangeMessage();
}

SourceMode DrumminatorProcessor::getSourceMode() const
{
    if (sourceModeParam == nullptr)
        return SourceMode::Auto;
    return static_cast<SourceMode> (juce::jlimit (0, 2, sourceModeParam->getIndex()));
}

void DrumminatorProcessor::setSourceMode (SourceMode mode)
{
    if (sourceModeParam == nullptr)
        return;
    const int index = juce::jlimit (0, 2, static_cast<int> (mode));
    sourceModeParam->setValueNotifyingHost (sourceModeParam->convertTo0to1 ((float) index));
    sendChangeMessage();
}

void DrumminatorProcessor::setNoteOffset (int semitones)
{
    const int next = juce::jlimit (-24, 24, semitones);
    if (noteOffset == next)
        return;
    noteOffset = next;
    sendChangeMessage();
}

void DrumminatorProcessor::setUiFocusMode (UiFocusMode mode)
{
    if (uiFocusMode == mode)
        return;
    uiFocusMode = mode;
    sendChangeMessage();
}

void DrumminatorProcessor::toggleUiFocus (UiFocusMode zone)
{
    setUiFocusMode (uiFocusMode == zone ? UiFocusMode::Balanced : zone);
}
bool DrumminatorProcessor::isStandalone() const { return wrapperType == wrapperType_Standalone; }

void DrumminatorProcessor::setGridSnap (drumminator::GridSnap snap) { gridSnap = snap; applySnap(); sendChangeMessage(); }
void DrumminatorProcessor::setEditTool (drumminator::EditTool tool) { editTool = tool; sendChangeMessage(); }

void DrumminatorProcessor::beginPatternEdit()
{
    undoStack.push_back (pattern);
    if (undoStack.size() > 32)
        undoStack.erase (undoStack.begin());
}

drumminator::Lane* DrumminatorProcessor::laneForIndex (int laneIndex)
{
    if (laneIndex < 0 || laneIndex >= (int) pattern.lanes.size())
        return nullptr;
    return &pattern.lanes[static_cast<size_t> (laneIndex)];
}

int DrumminatorProcessor::laneIndexForPiece (drumminator::Piece piece) const
{
    for (int i = 0; i < (int) pattern.lanes.size(); ++i)
        if (pattern.lanes[static_cast<size_t> (i)].piece == piece)
            return i;
    return -1;
}

void DrumminatorProcessor::drawHit (int laneIndex, int step, int velocity)
{
    auto* lane = laneForIndex (laneIndex);
    if (lane == nullptr)
        return;
    const int steps = juce::jmax (1, pattern.bars * pattern.stepsPerBar);
    step = juce::jlimit (0, steps - 1, step);
    velocity = juce::jlimit (1, 127, velocity);
    for (auto& hit : lane->hits)
    {
        if (hit.step == step)
        {
            hit.velocity = velocity;
            hit.ghost = velocity <= 45;
            sendChangeMessage();
            return;
        }
    }
    lane->hits.push_back ({ step, velocity, velocity <= 45 });
    sendChangeMessage();
}

void DrumminatorProcessor::eraseHit (int laneIndex, int step)
{
    auto* lane = laneForIndex (laneIndex);
    if (lane == nullptr)
        return;
    lane->hits.erase (std::remove_if (lane->hits.begin(), lane->hits.end(),
                                      [step] (const drumminator::Hit& h) { return h.step == step; }),
                      lane->hits.end());
    sendChangeMessage();
}

void DrumminatorProcessor::setHitVelocity (int laneIndex, int step, int velocity)
{
    auto* lane = laneForIndex (laneIndex);
    if (lane == nullptr)
        return;
    velocity = juce::jlimit (1, 127, velocity);
    for (auto& hit : lane->hits)
        if (hit.step == step)
        {
            hit.velocity = velocity;
            hit.ghost = velocity <= 45;
            sendChangeMessage();
            return;
        }
}

void DrumminatorProcessor::setStepVelocity (int step, int velocity)
{
    velocity = juce::jlimit (1, 127, velocity);
    bool changed = false;
    for (auto& lane : pattern.lanes)
        for (auto& hit : lane.hits)
            if (hit.step == step)
            {
                hit.velocity = velocity;
                hit.ghost = velocity <= 45;
                changed = true;
            }
    if (changed)
        sendChangeMessage();
}

void DrumminatorProcessor::clearPattern()
{
    beginPatternEdit();
    for (auto& lane : pattern.lanes)
        lane.hits.clear();
    sendChangeMessage();
}

void DrumminatorProcessor::undoPattern()
{
    if (undoStack.empty())
        return;
    pattern = undoStack.back();
    undoStack.pop_back();
    sendChangeMessage();
}

void DrumminatorProcessor::resetPattern()
{
    beginPatternEdit();
    rebuildPattern();
}

void DrumminatorProcessor::applyPreviewMetering()
{
    for (auto& ch : channels)
        ch.peakDb = -28.f;
    channel ((int) drumminator::Piece::Kick).peakDb = -2.4f;
    channel ((int) drumminator::Piece::Snare).peakDb = -1.2f;
    fxState.eqPeakDb = { -22.f, -2.1f, -18.f, -24.f, -20.f, -16.f, -1.6f, -19.f, -23.f, -26.f };
    fxState.limiterCeilingDb = -0.3f;
    fxState.limiterGrDb = 1.8f;
    fxState.limiterActive = true;
}

void DrumminatorProcessor::setLimiterCeilingDb (float db)
{
    fxState.limiterCeilingDb = juce::jlimit (-12.f, 0.f, db);
    sendChangeMessage();
}

juce::File DrumminatorProcessor::writeTempMidiFile (drumminator::ExportPart part) const
{
    auto file = juce::File::getSpecialLocation (juce::File::tempDirectory)
                    .getChildFile ("Drumminator-" + juce::String ((int) part) + ".mid");
    float exportBpm = bpm.load();
    if (auto* head = getPlayHead())
        if (auto pos = head->getPosition())
            if (auto hostBpm = pos->getBpm())
                exportBpm = (float) *hostBpm;
    drumminator::writePatternMidiFile (pattern, exportBpm, part, file, noteOffset);
    return file;
}

juce::File DrumminatorProcessor::writeTempMidiFile (const juce::String& part) const
{
    if (part == "loop")
        return writeTempMidiFile (drumminator::ExportPart::Loop);
    if (part == "fill")
        return writeTempMidiFile (drumminator::ExportPart::Fill);
    return writeTempMidiFile (drumminator::ExportPart::Pattern);
}

void DrumminatorProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::ValueTree state ("Drumminator");
    state.setProperty ("genre", (int) genre, nullptr);
    state.setProperty ("section", (int) section, nullptr);
    state.setProperty ("kit", (int) kitConfig, nullptr);
    state.setProperty ("preset", preset, nullptr);
    state.setProperty ("bars", bars, nullptr);
    state.setProperty ("fillStyle", (int) fillStyle, nullptr);
    state.setProperty ("turnaround", (int) turnaround, nullptr);
    state.setProperty ("fill", fillChoice, nullptr);
    state.setProperty ("audience", audienceView, nullptr);
    state.setProperty ("snap", (int) gridSnap, nullptr);
    state.setProperty ("ceiling", fxState.limiterCeilingDb, nullptr);
    state.setProperty ("masterBypass", fxState.masterBypass, nullptr);
    state.setProperty ("masterMute", getMasterMute(), nullptr);
    state.setProperty ("sourceMode", (int) getSourceMode(), nullptr);
    state.setProperty ("noteOffset", noteOffset, nullptr);
    for (int i = 0; i < drumminator::kPieceCount; ++i)
    {
        juce::ValueTree ch ("Channel");
        ch.setProperty ("i", i, nullptr);
        ch.setProperty ("level", channels[static_cast<size_t> (i)].level, nullptr);
        ch.setProperty ("pan", channels[static_cast<size_t> (i)].pan, nullptr);
        ch.setProperty ("mute", channels[static_cast<size_t> (i)].mute, nullptr);
        ch.setProperty ("solo", channels[static_cast<size_t> (i)].solo, nullptr);
        ch.setProperty ("path", channels[static_cast<size_t> (i)].customPath, nullptr);
        state.appendChild (ch, nullptr);
    }
    juce::MemoryOutputStream stream (destData, false);
    state.writeToStream (stream);
}

void DrumminatorProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto tree = juce::ValueTree::readFromData (data, (size_t) sizeInBytes);
    if (! tree.isValid())
        return;
    genre = static_cast<drumminator::Genre> (juce::jlimit (0, (int) drumminator::Genre::Count - 1,
                                                         (int) tree.getProperty ("genre", 0)));
    section = static_cast<drumminator::Section> (juce::jlimit (0, (int) drumminator::Section::Count - 1,
                                                             (int) tree.getProperty ("section", 0)));
    kitConfig = static_cast<drumminator::KitConfig> (juce::jlimit (0, (int) drumminator::KitConfig::Count - 1,
                                                                (int) tree.getProperty ("kit", 0)));
    preset = juce::jlimit (0, drumminator::kPresetsPerSection - 1, (int) tree.getProperty ("preset", 0));
    fillStyle = static_cast<drumminator::FillStyle> ((int) tree.getProperty ("fillStyle", 0));
    bars = (int) tree.getProperty ("bars", 4);
    turnaround = static_cast<drumminator::Turnaround> ((int) tree.getProperty ("turnaround", 3));
    fillChoice = (int) tree.getProperty ("fill", 4);
    audienceView = (bool) tree.getProperty ("audience", false);
    gridSnap = static_cast<drumminator::GridSnap> ((int) tree.getProperty ("snap", 0));
    fxState.limiterCeilingDb = (float) tree.getProperty ("ceiling", -0.3f);
    fxState.masterBypass = (bool) tree.getProperty ("masterBypass", false);
    setMasterMute ((bool) tree.getProperty ("masterMute", false));
    setSourceMode (static_cast<SourceMode> (juce::jlimit (0, 2, (int) tree.getProperty ("sourceMode", 0))));
    setNoteOffset ((int) tree.getProperty ("noteOffset", drumminator::kReasonNoteOffset));
    applyDefaultPans();
    for (int i = 0; i < tree.getNumChildren(); ++i)
    {
        auto ch = tree.getChild (i);
        const int index = (int) ch.getProperty ("i", -1);
        if (index < 0 || index >= drumminator::kPieceCount)
            continue;
        channel (index).level = (float) ch.getProperty ("level", 0.8f);
        channel (index).pan = (float) ch.getProperty ("pan", 0.f);
        channel (index).mute = (bool) ch.getProperty ("mute", false);
        channel (index).solo = (bool) ch.getProperty ("solo", false);
        const auto path = ch.getProperty ("path").toString();
        if (path.isNotEmpty())
            loadSampleFile (index, juce::File (path));
    }
    rebuildPattern();
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DrumminatorProcessor();
}
