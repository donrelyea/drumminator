#pragma once

#include "PluginProcessor.h"

class PatternGrid : public juce::Component
{
public:
    explicit PatternGrid (DrumminatorProcessor& processor);

    void paint (juce::Graphics& g) override;
    void refresh();

private:
    DrumminatorProcessor& processor;
};
