#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <algorithm>

DrumminatorProcessor::DrumminatorProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    applyDefaultPans();
    rebuildPattern();
}

bool DrumminatorProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void DrumminatorProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ignoreUnused (midi);
    buffer.clear();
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
        channels[static_cast<size_t> (i)].pan = drumminator::pieceInfo (i).defaultPan;
        channels[static_cast<size_t> (i)].level = (i == 0 || i == 1) ? 0.88f : 0.76f;
        channels[static_cast<size_t> (i)].sampleName = "MuldjordKit";
        channels[static_cast<size_t> (i)].customSample = false;
    }
}

void DrumminatorProcessor::rebuildPattern()
{
    pattern = drumminator::makePreviewPattern (genre, section, bars, turnaround);
    applySnap();
    undoStack.clear();
    sendChangeMessage();
}

void DrumminatorProcessor::applySnap()
{
    const int steps = drumminator::stepsPerBarForSnap (gridSnap, pattern.numerator, pattern.denominator);
    drumminator::remapPatternSnap (pattern, steps);
}

void DrumminatorProcessor::setGenre (drumminator::Genre g)
{
    genre = g;
    rebuildPattern();
}

void DrumminatorProcessor::setSection (drumminator::Section s)
{
    section = s;
    rebuildPattern();
}

void DrumminatorProcessor::setBars (int b)
{
    bars = juce::jlimit (1, 8, b);
    rebuildPattern();
}

void DrumminatorProcessor::setTurnaround (drumminator::Turnaround t)
{
    turnaround = t;
    rebuildPattern();
}

void DrumminatorProcessor::setFillChoice (int beats)
{
    fillChoice = beats;
    sendChangeMessage();
}

void DrumminatorProcessor::setAudienceView (bool audience)
{
    audienceView = audience;
    sendChangeMessage();
}

void DrumminatorProcessor::setSelectedPiece (int index)
{
    selectedPiece = juce::jlimit (0, drumminator::kPieceCount - 1, index);
    sendChangeMessage();
}

void DrumminatorProcessor::setChannelLevel (int index, float level)
{
    channel (index).level = juce::jlimit (0.f, 1.f, level);
}

void DrumminatorProcessor::setChannelPan (int index, float pan)
{
    channel (index).pan = juce::jlimit (-100.f, 100.f, pan);
}

void DrumminatorProcessor::setChannelMute (int index, bool mute)
{
    channel (index).mute = mute;
    sendChangeMessage();
}

void DrumminatorProcessor::setChannelSolo (int index, bool solo)
{
    channel (index).solo = solo;
    sendChangeMessage();
}

void DrumminatorProcessor::audition (int index)
{
    setSelectedPiece (index);
}

void DrumminatorProcessor::loadSamplePlaceholder (int index, const juce::String& name)
{
    channel (index).sampleName = name;
    channel (index).customSample = true;
    sendChangeMessage();
}

void DrumminatorProcessor::resetSample (int index)
{
    channel (index).sampleName = "MuldjordKit";
    channel (index).customSample = false;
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
    sendChangeMessage();
}

void DrumminatorProcessor::setBpm (float value)
{
    bpm.store (juce::jlimit (40.f, 240.f, value));
}

bool DrumminatorProcessor::isStandalone() const
{
    return wrapperType == wrapperType_Standalone;
}

void DrumminatorProcessor::setGridSnap (drumminator::GridSnap snap)
{
    gridSnap = snap;
    applySnap();
    sendChangeMessage();
}

void DrumminatorProcessor::setEditTool (drumminator::EditTool tool)
{
    editTool = tool;
    sendChangeMessage();
}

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
    {
        if (hit.step == step)
        {
            hit.velocity = velocity;
            hit.ghost = velocity <= 45;
            sendChangeMessage();
            return;
        }
    }
}

void DrumminatorProcessor::setStepVelocity (int step, int velocity)
{
    velocity = juce::jlimit (1, 127, velocity);
    bool changed = false;
    for (auto& lane : pattern.lanes)
    {
        for (auto& hit : lane.hits)
        {
            if (hit.step == step)
            {
                hit.velocity = velocity;
                hit.ghost = velocity <= 45;
                changed = true;
            }
        }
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
    pattern = drumminator::makePreviewPattern (genre, section, bars, turnaround);
    applySnap();
    sendChangeMessage();
}

void DrumminatorProcessor::applyPreviewMetering()
{
    for (auto& ch : channels)
        ch.peakDb = -28.f;
    channel (static_cast<int> (drumminator::Piece::Kick)).peakDb = -2.4f;
    channel (static_cast<int> (drumminator::Piece::Snare)).peakDb = -1.2f;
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

juce::File DrumminatorProcessor::writeTempMidiFile (const juce::String& part) const
{
    auto file = juce::File::getSpecialLocation (juce::File::tempDirectory)
                    .getChildFile ("Drumminator-" + part + ".mid");
    file.replaceWithText ("MIDI");
    return file;
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DrumminatorProcessor();
}
