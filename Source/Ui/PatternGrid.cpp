#include "Ui/PatternGrid.h"
#include "Ui/Theme.h"

PatternGrid::PatternGrid (DrumminatorProcessor& p) : processor (p)
{
    for (auto* b : { &pencil, &erase, &velocity })
    {
        b->setClickingTogglesState (true);
        b->setRadioGroupId (42);
        addAndMakeVisible (*b);
    }
    pencil.onClick = [this] { processor.setEditTool (drumminator::EditTool::Pencil); };
    erase.onClick = [this] { processor.setEditTool (drumminator::EditTool::Erase); };
    velocity.onClick = [this] { processor.setEditTool (drumminator::EditTool::Velocity); };
    clearButton.onClick = [this] { processor.clearPattern(); };
    undoButton.onClick = [this] { processor.undoPattern(); };
    resetButton.onClick = [this] { processor.resetPattern(); };
    addAndMakeVisible (clearButton);
    addAndMakeVisible (undoButton);
    addAndMakeVisible (resetButton);

    for (int i = 0; i < static_cast<int> (drumminator::GridSnap::Count); ++i)
        snapBox.addItem (drumminator::gridSnapName (static_cast<drumminator::GridSnap> (i)), i + 1);
    snapBox.onChange = [this]
    {
        processor.setGridSnap (static_cast<drumminator::GridSnap> (snapBox.getSelectedId() - 1));
    };
    addAndMakeVisible (snapBox);
    focusButton.onClick = [this] { processor.toggleUiFocus (UiFocusMode::NoteLaneMax); };
    addAndMakeVisible (focusButton);
    syncTools();
    syncFocusButton();
}

void PatternGrid::syncFocusButton()
{
    const bool maximized = processor.getUiFocusMode() == UiFocusMode::NoteLaneMax;
    focusButton.setButtonText (maximized ? "MIN" : "MAX");
    focusButton.setToggleState (maximized, juce::dontSendNotification);
}

void PatternGrid::syncTools()
{
    const auto tool = processor.getEditTool();
    pencil.setToggleState (tool == drumminator::EditTool::Pencil, juce::dontSendNotification);
    erase.setToggleState (tool == drumminator::EditTool::Erase, juce::dontSendNotification);
    velocity.setToggleState (tool == drumminator::EditTool::Velocity, juce::dontSendNotification);
    snapBox.setSelectedId (static_cast<int> (processor.getGridSnap()) + 1, juce::dontSendNotification);
    undoButton.setEnabled (processor.canUndoPattern());
}

void PatternGrid::refresh()
{
    syncTools();
    syncFocusButton();
    repaint();
}

PatternGrid::Layout PatternGrid::computeLayout() const
{
    Layout layout;
    const auto pattern = processor.getPattern();
    auto area = getLocalBounds().reduced (10, 8);
    layout.header = area.removeFromTop (28);
    if (isCompact())
    {
        layout.velocity = {};
        layout.barLabels = {};
        layout.labels = {};
        layout.grid = {};
        layout.lanes = juce::jmax (1, (int) pattern.lanes.size());
        layout.steps = juce::jmax (1, pattern.bars * pattern.stepsPerBar);
        layout.laneH = 1.f;
        layout.stepW = 1.f;
        return layout;
    }
    layout.velocity = area.removeFromBottom (juce::jlimit (22, 36, area.getHeight() / 6));
    area.removeFromBottom (6);
    layout.barLabels = area.removeFromTop (14);
    layout.labels = area.removeFromLeft (78);
    layout.barLabels.removeFromLeft (78);
    layout.grid = area;
    layout.lanes = juce::jmax (1, (int) pattern.lanes.size());
    layout.steps = juce::jmax (1, pattern.bars * pattern.stepsPerBar);
    layout.laneH = (float) layout.grid.getHeight() / (float) layout.lanes;
    layout.stepW = (float) layout.grid.getWidth() / (float) layout.steps;
    return layout;
}

bool PatternGrid::hitTestGrid (juce::Point<int> p, int& lane, int& step) const
{
    const auto layout = computeLayout();
    if (! layout.grid.contains (p))
        return false;
    lane = juce::jlimit (0, layout.lanes - 1, (int) ((float) (p.y - layout.grid.getY()) / layout.laneH));
    step = juce::jlimit (0, layout.steps - 1, (int) ((float) (p.x - layout.grid.getX()) / layout.stepW));
    return true;
}

bool PatternGrid::hitTestVelocity (juce::Point<int> p, int& step) const
{
    const auto layout = computeLayout();
    auto velGrid = layout.velocity.withTrimmedLeft (62);
    if (! velGrid.contains (p))
        return false;
    step = juce::jlimit (0, layout.steps - 1, (int) ((float) (p.x - velGrid.getX()) / layout.stepW));
    return true;
}

void PatternGrid::resized()
{
    auto header = computeLayout().header;
    focusButton.setBounds (header.removeFromRight (52).reduced (2, 2));
    header.removeFromLeft (118);
    pencil.setBounds (header.removeFromLeft (68).reduced (2, 2));
    erase.setBounds (header.removeFromLeft (64).reduced (2, 2));
    velocity.setBounds (header.removeFromLeft (78).reduced (2, 2));
    header.removeFromLeft (6);
    clearButton.setBounds (header.removeFromLeft (58).reduced (2, 2));
    undoButton.setBounds (header.removeFromLeft (58).reduced (2, 2));
    resetButton.setBounds (header.removeFromLeft (62).reduced (2, 2));
    header.removeFromLeft (6);
    snapBox.setBounds (header.removeFromLeft (78).reduced (2, 2));
}

void PatternGrid::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    drumminator::theme::drawPanel (g, bounds);

    const auto pattern = processor.getPattern();
    const auto layout = computeLayout();

    g.setColour (drumminator::theme::amber());
    g.setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)));
    g.drawText ("PATTERN GRID", layout.header.getX(), layout.header.getY(), 112, layout.header.getHeight(),
                juce::Justification::centredLeft);

    g.setColour (drumminator::theme::textDim());
    g.setFont (juce::Font (juce::FontOptions (11.5f)));
    g.drawText (juce::String (pattern.numerator) + "/" + juce::String (pattern.denominator)
                    + "   " + drumminator::genreName (pattern.genre)
                    + "   " + drumminator::sectionName (pattern.section)
                    + "   " + drumminator::presetName (pattern.genre, pattern.section, pattern.preset)
                    + "   " + drumminator::densityName (pattern.density)
                    + "   " + juce::String (pattern.bars) + " bars",
                layout.header.withTrimmedRight (56), juce::Justification::centredRight);

    if (isCompact() || layout.grid.getHeight() <= 0)
        return;

    for (int i = 0; i < layout.lanes; ++i)
    {
        auto laneR = juce::Rectangle<float> ((float) layout.grid.getX(),
                                             (float) layout.grid.getY() + layout.laneH * (float) i,
                                             (float) layout.grid.getWidth(), layout.laneH);
        g.setColour (i % 2 == 0 ? drumminator::theme::laneFill() : drumminator::theme::laneAlt());
        g.fillRect (laneR);

        const auto piece = pattern.lanes[static_cast<size_t> (i)].piece;
        const auto& info = drumminator::pieceInfo (piece);
        g.setColour (drumminator::theme::textDim());
        g.setFont (juce::Font (juce::FontOptions (10.5f, juce::Font::bold)));
        g.drawText (juce::String (info.shortName) + " " + drumminator::padNoteLabel (piece, processor.getNoteOffset()),
                    layout.labels.getX(), (int) laneR.getY(), layout.labels.getWidth() - 4, (int) layout.laneH,
                    juce::Justification::centredRight);
    }

    const int beatDiv = juce::jmax (1, pattern.stepsPerBar / juce::jmax (1, pattern.numerator));
    for (int s = 0; s <= layout.steps; ++s)
    {
        const bool barLine = (s % pattern.stepsPerBar) == 0;
        const bool beatLine = (s % beatDiv) == 0;
        g.setColour (barLine ? drumminator::theme::amber().withAlpha (0.55f)
                             : (beatLine ? drumminator::theme::gunmetal() : drumminator::theme::steelLine().withAlpha (0.7f)));
        const float x = (float) layout.grid.getX() + layout.stepW * (float) s;
        g.drawLine (x, (float) layout.grid.getY(), x, (float) layout.grid.getBottom(), barLine ? 1.4f : 1.0f);
    }

    for (int bar = 0; bar < pattern.bars; ++bar)
    {
        const float x = (float) layout.grid.getX() + layout.stepW * (float) (bar * pattern.stepsPerBar);
        g.setColour (drumminator::theme::textDim());
        g.setFont (juce::Font (juce::FontOptions (10.0f, juce::Font::bold)));
        g.drawText ("BAR " + juce::String (bar + 1), (int) x + 4, layout.barLabels.getY(), 52, layout.barLabels.getHeight(),
                    juce::Justification::centredLeft);
    }

    std::vector<int> peak (static_cast<size_t> (layout.steps), 0);

    for (int i = 0; i < layout.lanes; ++i)
    {
        const auto& lane = pattern.lanes[static_cast<size_t> (i)];
        const auto colour = juce::Colour (drumminator::pieceInfo (lane.piece).colour);
        for (const auto& hit : lane.hits)
        {
            if (hit.step < 0 || hit.step >= layout.steps)
                continue;
            peak[static_cast<size_t> (hit.step)] = juce::jmax (peak[static_cast<size_t> (hit.step)], hit.velocity);
            const float x = (float) layout.grid.getX() + layout.stepW * (float) hit.step + 1.4f;
            const float y = (float) layout.grid.getY() + layout.laneH * (float) i + 3.f;
            const float h = juce::jmax (6.f, layout.laneH - 6.f);
            const float w = juce::jmax (3.f, layout.stepW - 2.6f);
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

    const float playX = (float) layout.grid.getX() + layout.stepW * (float) processor.getPlayheadStep();
    g.setColour (drumminator::theme::crimsonHot());
    g.drawLine (playX, (float) layout.grid.getY(), playX, (float) layout.grid.getBottom(), 1.6f);

    g.setColour (drumminator::theme::steelRaised());
    g.fillRoundedRectangle (layout.velocity.toFloat(), 4.f);
    g.setColour (drumminator::theme::textDim());
    g.setFont (juce::Font (juce::FontOptions (10.0f, juce::Font::bold)));
    g.drawText ("VEL", layout.velocity.getX() + 4, layout.velocity.getY(), 40, layout.velocity.getHeight(),
                juce::Justification::centredLeft);

    auto velGrid = layout.velocity.withTrimmedLeft (62);
    for (int s = 0; s < layout.steps; ++s)
    {
        const int vel = peak[static_cast<size_t> (s)];
        if (vel <= 0)
            continue;
        const float h = juce::jmap ((float) vel, 1.f, 127.f, 4.f, (float) velGrid.getHeight() - 8.f);
        const float x = (float) velGrid.getX() + layout.stepW * (float) s + 1.5f;
        const float w = juce::jmax (2.5f, layout.stepW - 3.f);
        const bool ghost = vel <= 45;
        g.setColour (ghost ? drumminator::theme::amber().withAlpha (0.7f)
                           : drumminator::theme::crimson().withAlpha (0.85f));
        g.fillRoundedRectangle (x, (float) velGrid.getBottom() - 4.f - h, w, h, 1.6f);
    }
}

void PatternGrid::applyEdit (const juce::MouseEvent& e, bool starting)
{
    int lane = -1, step = -1;
    const auto tool = processor.getEditTool();
    const bool eraseGesture = e.mods.isRightButtonDown() || tool == drumminator::EditTool::Erase;

    if (hitTestVelocity (e.getPosition(), step))
    {
        if (starting)
            processor.beginPatternEdit();
        const auto layout = computeLayout();
        auto velGrid = layout.velocity.withTrimmedLeft (62);
        const float norm = 1.f - juce::jlimit (0.f, 1.f, (float) (e.y - velGrid.getY()) / (float) juce::jmax (1, velGrid.getHeight()));
        const int vel = juce::jlimit (1, 127, juce::roundToInt (norm * 127.f));
        processor.setStepVelocity (step, vel);
        lastStep = step;
        return;
    }

    if (! hitTestGrid (e.getPosition(), lane, step))
        return;
    if (! starting && lane == lastLane && step == lastStep)
        return;

    if (starting)
        processor.beginPatternEdit();

    if (eraseGesture)
    {
        processor.eraseHit (lane, step);
    }
    else if (tool == drumminator::EditTool::Velocity)
    {
        const auto layout = computeLayout();
        const float laneTop = (float) layout.grid.getY() + layout.laneH * (float) lane;
        const float norm = 1.f - juce::jlimit (0.f, 1.f, ((float) e.y - laneTop) / juce::jmax (1.f, layout.laneH));
        const int vel = juce::jlimit (1, 127, juce::roundToInt (20.f + norm * 107.f));
        processor.setHitVelocity (lane, step, vel);
    }
    else
    {
        const int vel = e.mods.isShiftDown() ? 36 : 110;
        processor.drawHit (lane, step, vel);
    }

    lastLane = lane;
    lastStep = step;
}

void PatternGrid::mouseDown (const juce::MouseEvent& e)
{
    editing = true;
    lastLane = -1;
    lastStep = -1;
    applyEdit (e, true);
}

void PatternGrid::mouseDrag (const juce::MouseEvent& e)
{
    if (editing)
        applyEdit (e, false);
}

void PatternGrid::mouseUp (const juce::MouseEvent&)
{
    editing = false;
    lastLane = -1;
    lastStep = -1;
}
