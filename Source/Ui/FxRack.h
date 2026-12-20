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
    juce::Rectangle<int> focusButtonBounds() const { return focusButton.getBounds(); }
    juce::Rectangle<int> eqLedBounds (int band) const;
    juce::Rectangle<int> limiterLedBounds() const;
    juce::ToggleButton& bypassButton() { return masterBypass; }
    juce::ToggleButton& driveToggle() { return driveOn; }
    juce::ToggleButton& distToggle() { return distOn; }
    juce::ToggleButton& punchToggle() { return punchOn; }
    juce::ToggleButton& roomToggle() { return roomOn; }
    juce::ToggleButton& eqToggle() { return eqOn; }
    bool isCompact() const { return getHeight() < 160; }

private:
    struct ModuleRects
    {
        juce::Rectangle<int> drive, dist, punch, room, eq, limiter;
    };

    ModuleRects moduleRects() const;
    void syncFocusButton();

    DrumminatorProcessor& processor;
    juce::ToggleButton masterBypass { "Master FX Bypass" };
    juce::ToggleButton driveOn { "Drive" };
    juce::ToggleButton distOn { "Distortion" };
    juce::ToggleButton punchOn { "Punch" };
    juce::ToggleButton roomOn { "Room" };
    juce::ToggleButton eqOn { "EQ" };
    juce::TextButton focusButton { "MAX" };
    juce::Slider drive, dist, distMix, punch, room, ceiling;
    juce::OwnedArray<juce::Slider> eqBands;
    juce::Rectangle<int> eqLeds[DrumminatorProcessor::kEqBands];
    juce::Rectangle<int> limiterLed;
};
