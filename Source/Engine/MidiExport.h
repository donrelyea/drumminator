#pragma once

#include "Engine/Kit.h"
#include "Engine/Pattern.h"

#include <cstdint>
#include <vector>

namespace drumminator {

enum class ExportPart
{
    Pattern,
    Loop,
    Fill
};

std::vector<uint8_t> writePatternMidi (const Pattern& pattern, float bpm, ExportPart part, int noteOffset = kReasonNoteOffset);
bool writePatternMidiFile (const Pattern& pattern, float bpm, ExportPart part, const juce::File& file, int noteOffset = kReasonNoteOffset);

} // namespace drumminator
