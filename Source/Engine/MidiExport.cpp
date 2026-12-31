#include "Engine/MidiExport.h"

#include <algorithm>

namespace drumminator {
namespace {

void writeVar (std::vector<uint8_t>& out, uint32_t value)
{
    uint8_t bytes[4];
    int n = 0;
    bytes[n++] = (uint8_t) (value & 0x7f);
    while (value >>= 7)
        bytes[n++] = (uint8_t) ((value & 0x7f) | 0x80);
    while (n--)
        out.push_back (bytes[n]);
}

void writeU16 (std::vector<uint8_t>& out, uint16_t v)
{
    out.push_back ((uint8_t) (v >> 8));
    out.push_back ((uint8_t) (v & 0xff));
}

void writeU32 (std::vector<uint8_t>& out, uint32_t v)
{
    out.push_back ((uint8_t) (v >> 24));
    out.push_back ((uint8_t) (v >> 16));
    out.push_back ((uint8_t) (v >> 8));
    out.push_back ((uint8_t) (v & 0xff));
}

struct Event
{
    int tick = 0;
    uint8_t status = 0;
    uint8_t a = 0;
    uint8_t b = 0;
};

void writeMeta (std::vector<uint8_t>& track, int& last, int tick, uint8_t type,
                const uint8_t* data, int size)
{
    writeVar (track, (uint32_t) juce::jmax (0, tick - last));
    track.push_back (0xff);
    track.push_back (type);
    track.push_back ((uint8_t) size);
    track.insert (track.end(), data, data + size);
    last = tick;
}

} // namespace

std::vector<uint8_t> writePatternMidi (const Pattern& pattern, float bpm, ExportPart part, int noteOffset)
{
    const int tpq = 480;
    const int steps = juce::jmax (1, pattern.bars * pattern.stepsPerBar);
    const int ticksPerStep = juce::jmax (1, (pattern.numerator * tpq * 4 / juce::jmax (1, pattern.denominator)) / juce::jmax (1, pattern.stepsPerBar));
    int startStep = 0;
    int endStep = steps;
    if (part == ExportPart::Fill)
    {
        const int fillSteps = juce::jmax (1, pattern.fillBeats * pattern.stepsPerBar / juce::jmax (1, pattern.numerator));
        startStep = juce::jmax (0, steps - fillSteps);
    }

    const int exportSteps = juce::jmax (1, endStep - startStep);
    const int exportTicks = exportSteps * ticksPerStep;
    const int noteTicks = juce::jmax (20, ticksPerStep / 2);

    std::vector<Event> events;
    for (const auto& lane : pattern.lanes)
    {
        const int note = midiNoteForPiece (lane.piece, noteOffset);
        if (note < 0 || note > 127)
            continue;
        for (const auto& hit : lane.hits)
        {
            if (hit.step < startStep || hit.step >= endStep)
                continue;
            const int tick = (hit.step - startStep) * ticksPerStep;
            const int offTick = juce::jmin (exportTicks - 1, tick + noteTicks);
            // Reason instrument tracks are channel 1. Drumminator maps pads by note number.
            events.push_back ({ tick, 0x90, (uint8_t) note, (uint8_t) juce::jlimit (1, 127, hit.velocity) });
            events.push_back ({ juce::jmax (tick + 1, offTick), 0x80, (uint8_t) note, 0 });
        }
    }
    std::sort (events.begin(), events.end(), [] (const Event& a, const Event& b)
    {
        if (a.tick != b.tick)
            return a.tick < b.tick;
        return a.status < b.status;
    });

    std::vector<uint8_t> track;
    int last = 0;
    const char* trackName = "Drumminator";
    writeMeta (track, last, 0, 0x03, reinterpret_cast<const uint8_t*> (trackName), 11);

    const int uspq = juce::roundToInt (60000000.0 / juce::jmax (1.0f, bpm));
    const uint8_t tempo[3] = {
        (uint8_t) ((uspq >> 16) & 0xff),
        (uint8_t) ((uspq >> 8) & 0xff),
        (uint8_t) (uspq & 0xff)
    };
    writeMeta (track, last, 0, 0x51, tempo, 3);

    const uint8_t signature[4] = {
        (uint8_t) pattern.numerator,
        (uint8_t) (pattern.denominator == 8 ? 3 : (pattern.denominator == 2 ? 1 : 2)),
        24,
        8
    };
    writeMeta (track, last, 0, 0x58, signature, 4);

    for (const auto& e : events)
    {
        writeVar (track, (uint32_t) juce::jmax (0, e.tick - last));
        track.push_back (e.status);
        track.push_back (e.a);
        track.push_back (e.b);
        last = e.tick;
    }

    writeVar (track, (uint32_t) juce::jmax (0, exportTicks - last));
    track.push_back (0xff);
    track.push_back (0x2f);
    track.push_back (0x00);

    std::vector<uint8_t> file;
    file.push_back ('M'); file.push_back ('T'); file.push_back ('h'); file.push_back ('d');
    writeU32 (file, 6);
    writeU16 (file, 1); // Type 1, one named track — Reason's native MIDI-file shape.
    writeU16 (file, 1);
    writeU16 (file, (uint16_t) tpq);
    file.push_back ('M'); file.push_back ('T'); file.push_back ('r'); file.push_back ('k');
    writeU32 (file, (uint32_t) track.size());
    file.insert (file.end(), track.begin(), track.end());
    return file;
}

bool writePatternMidiFile (const Pattern& pattern, float bpm, ExportPart part, const juce::File& file, int noteOffset)
{
    const auto bytes = writePatternMidi (pattern, bpm, part, noteOffset);
    file.getParentDirectory().createDirectory();
    return file.replaceWithData (bytes.data(), bytes.size());
}

} // namespace drumminator
