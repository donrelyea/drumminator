#pragma once

#include "PluginProcessor.h"

class PatternGrid : public juce::Component
{
public:
    explicit PatternGrid (DrumminatorProcessor& processor);

    void paint (juce::Graphics& g) override;
    void resized() override;
    void refresh();
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    juce::Rectangle<int> focusButtonBounds() const { return focusButton.getBounds(); }
    bool isCompact() const { return getHeight() < 96; }

private:
    void syncFocusButton();
    struct Layout
    {
        juce::Rectangle<int> header;
        juce::Rectangle<int> barLabels;
        juce::Rectangle<int> labels;
        juce::Rectangle<int> grid;
        juce::Rectangle<int> velocity;
        int lanes = 1;
        int steps = 1;
        float laneH = 1.f;
        float stepW = 1.f;
    };

    Layout computeLayout() const;
    bool hitTestGrid (juce::Point<int> p, int& lane, int& step) const;
    bool hitTestVelocity (juce::Point<int> p, int& step) const;
    void applyEdit (const juce::MouseEvent& e, bool starting);
    void syncTools();

    DrumminatorProcessor& processor;
    juce::TextButton pencil { "Pencil" };
    juce::TextButton erase { "Erase" };
    juce::TextButton velocity { "Velocity" };
    juce::TextButton clearButton { "Clear" };
    juce::TextButton undoButton { "Undo" };
    juce::TextButton resetButton { "Reset" };
    juce::ComboBox snapBox;
    juce::TextButton focusButton { "MAX" };
    bool editing = false;
    int lastLane = -1;
    int lastStep = -1;
};
