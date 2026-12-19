#include "Ui/PatternGrid.h"
#include "Ui/Theme.h"

PatternGrid::PatternGrid (DrumminatorProcessor& p) : processor (p) {}

void PatternGrid::refresh()
{
    repaint();
}

void PatternGrid::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    drumminator::theme::drawPanel (g, bounds);

    const auto pattern = processor.getPattern();
    auto area = getLocalBounds().reduced (10, 8);
    auto header = area.removeFromTop (20);
    g.setColour (drumminator::theme::amber());
    g.setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)));
    g.drawText ("PATTERN GRID", header.removeFromLeft (120), juce::Justification::centredLeft);
    g.setColour (drumminator::theme::textDim());
    g.setFont (juce::Font (juce::FontOptions (11.5f)));
    g.drawText (juce::String (pattern.numerator) + "/" + juce::String (pattern.denominator)
                    + "   " + drumminator::genreName (pattern.genre)
                    + "   " + drumminator::sectionName (pattern.section)
                    + "   " + juce::String (pattern.bars) + " bars",
                header, juce::Justification::centredRight);

    auto velocityArea = area.removeFromBottom (36);
    area.removeFromBottom (6);
    auto barLabels = area.removeFromTop (14);

    const int labelW = 62;
    auto grid = area;
    auto labels = grid.removeFromLeft (labelW);
    barLabels.removeFromLeft (labelW);
    const int lanes = juce::jmax (1, (int) pattern.lanes.size());
    const int steps = juce::jmax (1, pattern.bars * pattern.stepsPerBar);
    const float laneH = (float) grid.getHeight() / (float) lanes;
    const float stepW = (float) grid.getWidth() / (float) steps;

    for (int i = 0; i < lanes; ++i)
    {
        auto laneR = juce::Rectangle<float> ((float) grid.getX(), (float) grid.getY() + laneH * (float) i,
                                             (float) grid.getWidth(), laneH);
        g.setColour (i % 2 == 0 ? drumminator::theme::laneFill() : drumminator::theme::laneAlt());
        g.fillRect (laneR);

        const auto& info = drumminator::pieceInfo (pattern.lanes[static_cast<size_t> (i)].piece);
        g.setColour (drumminator::theme::textDim());
        g.setFont (juce::Font (juce::FontOptions (10.5f, juce::Font::bold)));
        g.drawText (info.shortName,
                    labels.getX(), (int) laneR.getY(), labelW - 6, (int) laneH,
                    juce::Justification::centredRight);
    }

    for (int s = 0; s <= steps; ++s)
    {
        const bool barLine = (s % pattern.stepsPerBar) == 0;
        const bool beatLine = (s % juce::jmax (1, pattern.stepsPerBar / juce::jmax (1, pattern.numerator))) == 0;
        g.setColour (barLine ? drumminator::theme::amber().withAlpha (0.55f)
                             : (beatLine ? drumminator::theme::gunmetal() : drumminator::theme::steelLine().withAlpha (0.7f)));
        const float x = (float) grid.getX() + stepW * (float) s;
        g.drawLine (x, (float) grid.getY(), x, (float) grid.getBottom(), barLine ? 1.4f : 1.0f);
    }

    for (int bar = 0; bar < pattern.bars; ++bar)
    {
        const float x = (float) grid.getX() + stepW * (float) (bar * pattern.stepsPerBar);
        g.setColour (drumminator::theme::textDim());
        g.setFont (juce::Font (juce::FontOptions (10.0f, juce::Font::bold)));
        g.drawText ("BAR " + juce::String (bar + 1), (int) x + 4, barLabels.getY(), 52, barLabels.getHeight(),
                    juce::Justification::centredLeft);
    }

    std::vector<int> peak (static_cast<size_t> (steps), 0);

    for (int i = 0; i < lanes; ++i)
    {
        const auto& lane = pattern.lanes[static_cast<size_t> (i)];
        const auto colour = juce::Colour (drumminator::pieceInfo (lane.piece).colour);
        for (const auto& hit : lane.hits)
        {
            if (hit.step < 0 || hit.step >= steps)
                continue;
            peak[static_cast<size_t> (hit.step)] = juce::jmax (peak[static_cast<size_t> (hit.step)], hit.velocity);
            const float x = (float) grid.getX() + stepW * (float) hit.step + 1.4f;
            const float y = (float) grid.getY() + laneH * (float) i + 3.f;
            const float h = juce::jmax (6.f, laneH - 6.f);
            const float w = juce::jmax (3.f, stepW - 2.6f);
            const float alpha = hit.ghost ? 0.38f : juce::jmap ((float) hit.velocity, 1.f, 127.f, 0.45f, 1.f);
            g.setColour (colour.withAlpha (alpha));
            g.fillRoundedRectangle (x, y, w, h, 2.2f);
            if (! hit.ghost)
            {
                g.setColour (juce::Colours::white.withAlpha (0.18f));
                g.fillRoundedRectangle (x, y, w, 2.2f, 1.f);
            }
        }
    }

    const float playX = (float) grid.getX() + stepW * (float) processor.getPlayheadStep();
    g.setColour (drumminator::theme::crimsonHot());
    g.drawLine (playX, (float) grid.getY(), playX, (float) grid.getBottom(), 1.6f);

    g.setColour (drumminator::theme::steelRaised());
    g.fillRoundedRectangle (velocityArea.toFloat(), 4.f);
    g.setColour (drumminator::theme::textDim());
    g.setFont (juce::Font (juce::FontOptions (10.0f, juce::Font::bold)));
    g.drawText ("VEL", velocityArea.getX() + 4, velocityArea.getY(), 40, velocityArea.getHeight(),
                juce::Justification::centredLeft);

    auto velGrid = velocityArea.withTrimmedLeft (labelW);
    for (int s = 0; s < steps; ++s)
    {
        const int vel = peak[static_cast<size_t> (s)];
        if (vel <= 0)
            continue;
        const float h = juce::jmap ((float) vel, 1.f, 127.f, 4.f, (float) velGrid.getHeight() - 8.f);
        const float x = (float) velGrid.getX() + stepW * (float) s + 1.5f;
        const float w = juce::jmax (2.5f, stepW - 3.f);
        g.setColour (drumminator::theme::crimson().withAlpha (0.85f));
        g.fillRoundedRectangle (x, (float) velGrid.getBottom() - 4.f - h, w, h, 1.6f);
    }
}
