#pragma once

#include "PluginProcessor.h"

class DrumPads : public juce::Component,
                 public juce::FileDragAndDropTarget
{
public:
    explicit DrumPads (DrumminatorProcessor& processor);

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override;
    void refresh();

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;

private:
    int padIndexAt (juce::Point<int> p) const;
    juce::Rectangle<int> padBounds (int index) const;

    DrumminatorProcessor& processor;
    juce::TextButton loadButton { "Load / Browse" };
    juce::TextButton resetButton { "Reset Default" };
    juce::Label selectedLabel;
    std::unique_ptr<juce::FileChooser> chooser;
    std::vector<drumminator::Piece> visible;
};
