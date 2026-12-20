#pragma once

#include "PluginProcessor.h"

#include <vector>

namespace drumminator {

struct OutputLegendRow
{
    int busIndex = 0;
    int leftChannel = 1;
    int rightChannel = 2;
    juce::String pairLabel;
    juce::String busName;
    juce::String instrumentName;
    bool mainMix = false;
    bool activeInKit = true;
    juce::String kitTag;
};

juce::String outputPairLabel (int leftChannel, int rightChannel);
juce::String outputLegendFooter();
std::vector<OutputLegendRow> makeOutputLegend (const DrumminatorProcessor& processor);

} // namespace drumminator
