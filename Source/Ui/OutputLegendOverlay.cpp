#include "Ui/OutputLegendOverlay.h"
#include "Ui/Theme.h"

OutputLegendOverlay::OutputLegendOverlay (DrumminatorProcessor& p)
    : processor (p)
{
    setWantsKeyboardFocus (true);
    setOpaque (false);
    closeButton.onClick = [this]
    {
        if (onDismiss)
            onDismiss();
    };
    addAndMakeVisible (closeButton);
    refresh();
}

void OutputLegendOverlay::refresh()
{
    rows = drumminator::makeOutputLegend (processor);
    repaint();
}

void OutputLegendOverlay::resized()
{
    const int panelW = juce::jmin (860, juce::jmax (640, getWidth() - 80));
    const int panelH = juce::jmin (620, juce::jmax (480, getHeight() - 80));
    panel = juce::Rectangle<int> (panelW, panelH).withCentre (getLocalBounds().getCentre());
    closeButton.setBounds (panel.getRight() - 92, panel.getY() + 16, 72, 28);
}

void OutputLegendOverlay::mouseDown (const juce::MouseEvent& e)
{
    if (! panel.contains (e.getPosition()) && onDismiss)
        onDismiss();
}

bool OutputLegendOverlay::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey)
    {
        if (onDismiss)
            onDismiss();
        return true;
    }
    return false;
}

void OutputLegendOverlay::drawJack (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& label, bool lit) const
{
    g.setColour (juce::Colour (0xff0A0B0E));
    g.fillEllipse (r);
    g.setColour (lit ? drumminator::theme::amber().withAlpha (0.85f) : drumminator::theme::gunmetal());
    g.drawEllipse (r.reduced (0.6f), 1.3f);
    g.setColour (lit ? drumminator::theme::steelRaised() : drumminator::theme::obsidian());
    g.fillEllipse (r.reduced (3.2f));
    g.setColour (lit ? drumminator::theme::amber() : drumminator::theme::textDim().withAlpha (0.7f));
    g.setFont (juce::Font (juce::FontOptions (8.5f, juce::Font::bold)));
    g.drawText (label, r, juce::Justification::centred, false);
}

void OutputLegendOverlay::drawRow (juce::Graphics& g, juce::Rectangle<float> r, const drumminator::OutputLegendRow& row) const
{
    const bool lit = row.mainMix || row.activeInKit;
    auto fill = row.mainMix ? drumminator::theme::steelRaised().brighter (0.08f)
                            : drumminator::theme::steelRaised();
    if (! lit)
        fill = fill.darker (0.18f);

    g.setColour (fill);
    g.fillRoundedRectangle (r, 5.f);
    g.setColour (row.mainMix ? drumminator::theme::amber().withAlpha (0.55f)
                             : drumminator::theme::steelLine());
    g.drawRoundedRectangle (r.reduced (0.5f), 5.f, row.mainMix ? 1.4f : 1.0f);

    auto content = r.reduced (8.f, 6.f);
    auto jacks = content.removeFromLeft (46.f);
    drawJack (g, jacks.removeFromLeft (20.f).withSizeKeepingCentre (18.f, 18.f), "L", lit);
    jacks.removeFromLeft (4.f);
    drawJack (g, jacks.removeFromLeft (20.f).withSizeKeepingCentre (18.f, 18.f), "R", lit);

    content.removeFromLeft (8.f);
    auto pairArea = content.removeFromLeft (78.f);
    g.setColour (lit ? drumminator::theme::amber() : drumminator::theme::textDim());
    g.setFont (juce::Font (juce::FontOptions (13.0f, juce::Font::bold)));
    g.drawText (row.pairLabel, pairArea, juce::Justification::centredLeft, false);

    if (row.kitTag.isNotEmpty())
    {
        auto tag = content.removeFromRight (46.f).reduced (0.f, 6.f);
        g.setColour (drumminator::theme::gunmetal().withAlpha (0.9f));
        g.fillRoundedRectangle (tag, 3.f);
        g.setColour (drumminator::theme::textDim());
        g.setFont (juce::Font (juce::FontOptions (10.0f, juce::Font::bold)));
        g.drawText (row.kitTag, tag, juce::Justification::centred, false);
        content.removeFromRight (6.f);
    }
    else if (row.mainMix)
    {
        auto tag = content.removeFromRight (42.f).reduced (0.f, 6.f);
        g.setColour (drumminator::theme::amber().withAlpha (0.18f));
        g.fillRoundedRectangle (tag, 3.f);
        g.setColour (drumminator::theme::amber());
        g.setFont (juce::Font (juce::FontOptions (10.0f, juce::Font::bold)));
        g.drawText ("MAIN", tag, juce::Justification::centred, false);
        content.removeFromRight (6.f);
    }
    else if (row.activeInKit)
    {
        auto tag = content.removeFromRight (50.f).reduced (0.f, 6.f);
        g.setColour (drumminator::theme::amber().withAlpha (0.12f));
        g.fillRoundedRectangle (tag, 3.f);
        g.setColour (drumminator::theme::amber().withAlpha (0.85f));
        g.setFont (juce::Font (juce::FontOptions (10.0f, juce::Font::bold)));
        g.drawText ("ACTIVE", tag, juce::Justification::centred, false);
        content.removeFromRight (6.f);
    }

    g.setColour (lit ? drumminator::theme::text() : drumminator::theme::textDim().withAlpha (0.75f));
    g.setFont (juce::Font (juce::FontOptions (13.5f, row.mainMix ? juce::Font::bold : juce::Font::plain)));
    g.drawText (row.instrumentName, content, juce::Justification::centredLeft, true);
}

void OutputLegendOverlay::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black.withAlpha (0.62f));

    auto panelF = panel.toFloat();
    drumminator::theme::drawPanel (g, panelF, true);
    drumminator::theme::drawBolt (g, panelF.getX() + 16.f, panelF.getY() + 16.f, 4.5f);
    drumminator::theme::drawBolt (g, panelF.getRight() - 16.f, panelF.getBottom() - 16.f, 4.5f);

    g.setColour (drumminator::theme::text());
    g.setFont (juce::Font (juce::FontOptions (18.0f, juce::Font::bold)));
    g.drawText ("BACK-PANEL OUTPUTS", panel.getX() + 28, panel.getY() + 14, 320, 24, juce::Justification::centredLeft, false);

    g.setColour (drumminator::theme::textDim());
    g.setFont (juce::Font (juce::FontOptions (12.0f)));
    g.drawText ("Stereo jack pairs on the VST / AU rack, numbered to match Reason.",
                panel.getX() + 28, panel.getY() + 38, panel.getWidth() - 140, 18,
                juce::Justification::centredLeft, false);

    auto grid = panel.reduced (22, 18);
    grid.removeFromTop (52);
    auto footer = grid.removeFromBottom (36);
    grid.removeFromBottom (8);

    const int columns = 2;
    const int count = (int) rows.size();
    const int rowsPerCol = juce::jmax (1, (count + columns - 1) / columns);
    const float gapX = 12.f;
    const float gapY = 6.f;
    const float cellW = ((float) grid.getWidth() - gapX) / (float) columns;
    const float cellH = juce::jmin (42.f, ((float) grid.getHeight() - gapY * (float) (rowsPerCol - 1)) / (float) rowsPerCol);

    for (int i = 0; i < count; ++i)
    {
        const int col = i % columns;
        const int row = i / columns;
        auto cell = juce::Rectangle<float> ((float) grid.getX() + (float) col * (cellW + gapX),
                                            (float) grid.getY() + (float) row * (cellH + gapY),
                                            cellW, cellH);
        drawRow (g, cell, rows[static_cast<size_t> (i)]);
    }

    g.setColour (drumminator::theme::textDim());
    g.setFont (juce::Font (juce::FontOptions (11.5f)));
    g.drawFittedText (drumminator::outputLegendFooter(), footer, juce::Justification::centredLeft, 2);
}
