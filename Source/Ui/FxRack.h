#pragma once

#include "PluginProcessor.h"

class FxRack : public juce::Component
{
public:
    explicit FxRack (DrumminatorProcessor& processor);

    void paint (juce::Graphics& g) override;
    void resized() override;
    void refresh();
    int shortestEqSliderHeight() const;
    int ceilingSliderHeight() const;

private:
    struct ModuleRects
    {
        juce::Rectangle<int> drive, dist, punch, room, eq, limiter;
    };

    ModuleRects moduleRects() const;

    DrumminatorProcessor& processor;
    juce::ToggleButton masterBypass { "Master FX Bypass" };
    juce::ToggleButton driveOn { "Drive" };
    juce::ToggleButton distOn { "Distortion" };
    juce::ToggleButton punchOn { "Punch" };
    juce::ToggleButton roomOn { "Room" };
    juce::ToggleButton eqOn { "EQ" };
    juce::Slider drive, dist, distMix, punch, room, ceiling;
    juce::OwnedArray<juce::Slider> eqBands;
};
