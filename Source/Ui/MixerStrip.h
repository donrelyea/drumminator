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
    juce::Rectangle<int> focusButtonBounds() const { return focusButton.getBounds(); }
    juce::Rectangle<int> channelLedBounds (int pieceIndex) const;
    juce::Rectangle<int> channelMuteBounds (int pieceIndex) const;
    juce::Rectangle<int> channelSoloBounds (int pieceIndex) const;
    bool isCompact() const { return getHeight() < 150; }

private:
    struct ChannelUi
    {
        juce::Slider level;
        juce::Slider pan;
        juce::TextButton mute { "M" };
        juce::TextButton solo { "S" };
        juce::Rectangle<int> led;
        juce::Rectangle<int> name;
    };

    void syncFocusButton();
    juce::Rectangle<int> channelColumn (int visibleIndex, int visibleCount) const;

    DrumminatorProcessor& processor;
    juce::OwnedArray<ChannelUi> channels;
    juce::TextButton drummerButton { "Drummer" };
    juce::TextButton audienceButton { "Audience" };
    juce::TextButton focusButton { "MAX" };
};
