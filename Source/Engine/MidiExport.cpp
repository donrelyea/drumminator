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

} // namespace

std::vector<uint8_t> writePatternMidi (const Pattern& pattern, float bpm, ExportPart part)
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

    std::vector<Event> events;
    for (const auto& lane : pattern.lanes)
    {
        const int note = pieceInfo (lane.piece).midiNote;
        for (const auto& hit : lane.hits)
        {
            if (hit.step < startStep || hit.step >= endStep)
                continue;
            const int tick = (hit.step - startStep) * ticksPerStep;
            events.push_back ({ tick, 0x99, (uint8_t) note, (uint8_t) juce::jlimit (1, 127, hit.velocity) });
            events.push_back ({ tick + juce::jmax (20, ticksPerStep / 2), 0x89, (uint8_t) note, 0 });
        }
    }
    std::sort (events.begin(), events.end(), [] (const Event& a, const Event& b)
    {
        return a.tick < b.tick || (a.tick == b.tick && a.status < b.status);
    });

    std::vector<uint8_t> track;
    const int uspq = juce::roundToInt (60000000.0 / juce::jmax (1.0f, bpm));
    track.push_back (0x00);
    track.push_back (0xff);
    track.push_back (0x51);
    track.push_back (0x03);
    track.push_back ((uint8_t) ((uspq >> 16) & 0xff));
    track.push_back ((uint8_t) ((uspq >> 8) & 0xff));
    track.push_back ((uint8_t) (uspq & 0xff));
    track.push_back (0x00);
    track.push_back (0xff);
    track.push_back (0x58);
    track.push_back (0x04);
    track.push_back ((uint8_t) pattern.numerator);
    track.push_back ((uint8_t) (pattern.denominator == 8 ? 3 : 2));
    track.push_back (24);
    track.push_back (8);

    int last = 0;
    for (const auto& e : events)
    {
        writeVar (track, (uint32_t) juce::jmax (0, e.tick - last));
        track.push_back (e.status);
        track.push_back (e.a);
        track.push_back (e.b);
        last = e.tick;
    }
    writeVar (track, 0);
    track.push_back (0xff);
    track.push_back (0x2f);
    track.push_back (0x00);

    std::vector<uint8_t> file;
    file.push_back ('M'); file.push_back ('T'); file.push_back ('h'); file.push_back ('d');
    writeU32 (file, 6);
    writeU16 (file, 0);
    writeU16 (file, 1);
    writeU16 (file, (uint16_t) tpq);
    file.push_back ('M'); file.push_back ('T'); file.push_back ('r'); file.push_back ('k');
    writeU32 (file, (uint32_t) track.size());
    file.insert (file.end(), track.begin(), track.end());
    return file;
}

bool writePatternMidiFile (const Pattern& pattern, float bpm, ExportPart part, const juce::File& file)
{
    const auto bytes = writePatternMidi (pattern, bpm, part);
    file.getParentDirectory().createDirectory();
    return file.replaceWithData (bytes.data(), bytes.size());
}

} // namespace drumminator
