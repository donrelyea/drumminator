#pragma once

#include "PluginProcessor.h"

class MixerStrip : public juce::Component
{
public:
    explicit MixerStrip (DrumminatorProcessor& processor);

    void paint (juce::Graphics& g) override;
    void resized() override;
    void refresh();
    int shortestVisibleLevelSliderHeight() const;

private:
    struct ChannelUi
    {
        juce::Slider level;
        juce::Slider pan;
        juce::TextButton mute { "M" };
        juce::TextButton solo { "S" };
    };

    DrumminatorProcessor& processor;
    juce::OwnedArray<ChannelUi> channels;
    juce::TextButton drummerButton { "Drummer" };
    juce::TextButton audienceButton { "Audience" };
};
