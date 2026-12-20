#pragma once

#include "PluginProcessor.h"
#include "Ui/OutputLegend.h"

#include <functional>
#include <vector>

class OutputLegendOverlay : public juce::Component
{
public:
    explicit OutputLegendOverlay (DrumminatorProcessor& processor);

    void refresh();
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;

    std::function<void()> onDismiss;

    juce::Rectangle<int> panelBounds() const { return panel; }

private:
    void drawJack (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& label, bool lit) const;
    void drawRow (juce::Graphics& g, juce::Rectangle<float> r, const drumminator::OutputLegendRow& row) const;

    DrumminatorProcessor& processor;
    juce::TextButton closeButton { "Close" };
    juce::Rectangle<int> panel;
    std::vector<drumminator::OutputLegendRow> rows;
};
