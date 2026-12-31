#pragma once

#include "PluginProcessor.h"
#include "Ui/DrumPads.h"
#include "Ui/FxRack.h"
#include "Ui/MetalLookAndFeel.h"
#include "Ui/MixerStrip.h"
#include "Ui/OutputLegendOverlay.h"
#include "Ui/PatternGrid.h"

class DrumminatorEditor : public juce::AudioProcessorEditor,
                          public juce::DragAndDropContainer,
                          private juce::ChangeListener,
                          private juce::Timer
{
public:
    explicit DrumminatorEditor (DrumminatorProcessor&);
    ~DrumminatorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void parentHierarchyChanged() override;
    void visibilityChanged() override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    class DragMidiButton;

    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;
    void buildControls();
    void refresh();
    void showAbout();
    void showOutputLegend();
    void hideOutputLegend();
    void scheduleWindowRecovery();
    void recoverWindowIfNeeded();

    DrumminatorProcessor& processor;
    drumminator::MetalLookAndFeel laf;

    juce::Label title, version, bpmReadout, status, sourceLabel;
    juce::TextButton playButton { "Play" }, stopButton { "Stop" }, muteButton { "MUTE" }, outsButton { "OUTS" }, aboutButton { "About" };
    juce::TextButton autoModeButton { "AUTO" }, midiModeButton { "MIDI" }, patModeButton { "PAT" };
    juce::ComboBox genreBox, sectionBox, presetBox, barsBox, turnaroundBox, fillBox, fillStyleBox, kitBox, octaveBox;
    juce::Slider bpmSlider;
    std::unique_ptr<DragMidiButton> dragPattern, dragLoop, dragFill;
    juce::TextButton saveMidi { "Save .mid..." };
    std::unique_ptr<juce::FileChooser> chooser;

    std::unique_ptr<PatternGrid> grid;
    std::unique_ptr<DrumPads> pads;
    std::unique_ptr<MixerStrip> mixer;
    std::unique_ptr<FxRack> fx;
    std::unique_ptr<OutputLegendOverlay> outputLegend;

    bool recoveryScheduled = false;
    bool recoveringWindow = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DrumminatorEditor)
};
