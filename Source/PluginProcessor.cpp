#include "PluginProcessor.h"
#include "PluginEditor.h"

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
    sendChangeMessage();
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
