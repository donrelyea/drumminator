#pragma once

#include "PluginProcessor.h"

class FxRack : public juce::Component
{
public:
    explicit FxRack (DrumminatorProcessor& processor);

    void paint (juce::Graphics& g) override;
    void resized() override;
    void refresh();

private:
    DrumminatorProcessor& processor;
    juce::ToggleButton masterBypass { "Master FX Bypass" };
    juce::ToggleButton driveOn { "Drive" };
    juce::ToggleButton distOn { "Distortion" };
    juce::ToggleButton punchOn { "Punch" };
    juce::ToggleButton roomOn { "Room" };
    juce::ToggleButton eqOn { "EQ" };
    juce::Slider drive, dist, distMix, punch, room;
    juce::OwnedArray<juce::Slider> eqBands;
};
