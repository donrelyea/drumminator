#pragma once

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

std::vector<uint8_t> writePatternMidi (const Pattern& pattern, float bpm, ExportPart part);
bool writePatternMidiFile (const Pattern& pattern, float bpm, ExportPart part, const juce::File& file);

} // namespace drumminator
