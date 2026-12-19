#pragma once

#include "PluginProcessor.h"
#include "Ui/DrumPads.h"
#include "Ui/FxRack.h"
#include "Ui/MetalLookAndFeel.h"
#include "Ui/MixerStrip.h"
#include "Ui/PatternGrid.h"

class DrumminatorEditor : public juce::AudioProcessorEditor,
                          public juce::DragAndDropContainer,
                          private juce::ChangeListener
{
public:
    explicit DrumminatorEditor (DrumminatorProcessor&);
    ~DrumminatorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    class DragMidiButton;

    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void buildControls();
    void refresh();
    void showAbout();

    DrumminatorProcessor& processor;
    drumminator::MetalLookAndFeel laf;

    juce::Label title, version, bpmReadout, status;
    juce::TextButton playButton { "Play" }, stopButton { "Stop" }, aboutButton { "About" };
    juce::ComboBox genreBox, sectionBox, barsBox, turnaroundBox, fillBox;
    juce::Slider bpmSlider;
    std::unique_ptr<DragMidiButton> dragPattern, dragLoop, dragFill;
    juce::TextButton saveMidi { "Save .mid..." };

    std::unique_ptr<PatternGrid> grid;
    std::unique_ptr<DrumPads> pads;
    std::unique_ptr<MixerStrip> mixer;
    std::unique_ptr<FxRack> fx;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DrumminatorEditor)
};
