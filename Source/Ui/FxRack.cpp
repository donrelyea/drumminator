#include "Ui/FxRack.h"
#include "Engine/Kit.h"
#include "Ui/Theme.h"

namespace {
const char* kEqLabels[DrumminatorProcessor::kEqBands] = {
    "31", "63", "125", "250", "500", "1k", "2k", "4k", "8k", "16k"
};
}

FxRack::FxRack (DrumminatorProcessor& p) : processor (p)
{
    auto setupRotary = [] (juce::Slider& s, double min, double max, double value)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s.setRange (min, max, 0.01);
        s.setValue (value, juce::dontSendNotification);
    };

    setupRotary (drive, 0.0, 1.0, processor.fx().drive);
    setupRotary (dist, 0.0, 1.0, processor.fx().dist);
    setupRotary (distMix, 0.0, 1.0, processor.fx().distMix);
    setupRotary (punch, 0.0, 1.0, processor.fx().punch);
    setupRotary (room, 0.0, 1.0, processor.fx().room);

    ceiling.setSliderStyle (juce::Slider::LinearVertical);
    ceiling.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    ceiling.setRange (-12.0, 0.0, 0.1);
    ceiling.setValue (processor.fx().limiterCeilingDb, juce::dontSendNotification);
    ceiling.onValueChange = [this] { processor.setLimiterCeilingDb ((float) ceiling.getValue()); };

    drive.onValueChange = [this] { processor.fx().drive = (float) drive.getValue(); };
    dist.onValueChange = [this] { processor.fx().dist = (float) dist.getValue(); };
    distMix.onValueChange = [this] { processor.fx().distMix = (float) distMix.getValue(); };
    punch.onValueChange = [this] { processor.fx().punch = (float) punch.getValue(); };
    room.onValueChange = [this] { processor.fx().room = (float) room.getValue(); };

    for (auto* b : { &masterBypass, &driveOn, &distOn, &punchOn, &roomOn, &eqOn })
    {
        b->setClickingTogglesState (true);
        addAndMakeVisible (*b);
    }
    masterBypass.onClick = [this] { processor.fx().masterBypass = masterBypass.getToggleState(); refresh(); };
    driveOn.onClick = [this] { processor.fx().driveOn = driveOn.getToggleState(); };
    distOn.onClick = [this] { processor.fx().distOn = distOn.getToggleState(); };
    punchOn.onClick = [this] { processor.fx().punchOn = punchOn.getToggleState(); };
    roomOn.onClick = [this] { processor.fx().roomOn = roomOn.getToggleState(); };
    eqOn.onClick = [this] { processor.fx().eqOn = eqOn.getToggleState(); };

    addAndMakeVisible (drive);
    addAndMakeVisible (dist);
    addAndMakeVisible (distMix);
    addAndMakeVisible (punch);
    addAndMakeVisible (room);
    addAndMakeVisible (ceiling);
    focusButton.onClick = [this] { processor.toggleUiFocus (UiFocusMode::FxRackMax); };
    addAndMakeVisible (focusButton);

    for (int i = 0; i < DrumminatorProcessor::kEqBands; ++i)
    {
        auto* s = eqBands.add (new juce::Slider());
        s->setSliderStyle (juce::Slider::LinearVertical);
        s->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s->setRange (-1.0, 1.0, 0.01);
        s->setValue (processor.fx().eq[static_cast<size_t> (i)], juce::dontSendNotification);
        s->onValueChange = [this, i, s] { processor.fx().eq[static_cast<size_t> (i)] = (float) s->getValue(); };
        addAndMakeVisible (s);
    }

    refresh();
}

void FxRack::syncFocusButton()
{
    const bool maximized = processor.getUiFocusMode() == UiFocusMode::FxRackMax;
    focusButton.setButtonText (maximized ? "MIN" : "MAX");
    focusButton.setToggleState (maximized, juce::dontSendNotification);
}

void FxRack::refresh()
{
    syncFocusButton();
    const auto& fx = processor.fx();
    masterBypass.setToggleState (fx.masterBypass, juce::dontSendNotification);
    driveOn.setToggleState (fx.driveOn, juce::dontSendNotification);
    distOn.setToggleState (fx.distOn, juce::dontSendNotification);
    punchOn.setToggleState (fx.punchOn, juce::dontSendNotification);
    roomOn.setToggleState (fx.roomOn, juce::dontSendNotification);
    eqOn.setToggleState (fx.eqOn, juce::dontSendNotification);
    drive.setValue (fx.drive, juce::dontSendNotification);
    dist.setValue (fx.dist, juce::dontSendNotification);
    distMix.setValue (fx.distMix, juce::dontSendNotification);
    punch.setValue (fx.punch, juce::dontSendNotification);
    room.setValue (fx.room, juce::dontSendNotification);
    ceiling.setValue (fx.limiterCeilingDb, juce::dontSendNotification);
    for (int i = 0; i < eqBands.size(); ++i)
        eqBands[i]->setValue (fx.eq[static_cast<size_t> (i)], juce::dontSendNotification);
    resized();
    repaint();
}

FxRack::ModuleRects FxRack::moduleRects() const
{
    ModuleRects rects;
    auto area = getLocalBounds().reduced (10, 8);
    area.removeFromTop (22);
    const int moduleW = 108;
    rects.drive = area.removeFromLeft (moduleW).reduced (3);
    area.removeFromLeft (3);
    rects.dist = area.removeFromLeft (moduleW + 28).reduced (3);
    area.removeFromLeft (3);
    rects.punch = area.removeFromLeft (moduleW).reduced (3);
    area.removeFromLeft (3);
    rects.room = area.removeFromLeft (moduleW).reduced (3);
    area.removeFromLeft (3);
    rects.limiter = area.removeFromRight (118).reduced (3);
    area.removeFromRight (3);
    rects.eq = area.reduced (3);
    return rects;
}

void FxRack::paint (juce::Graphics& g)
{
    drumminator::theme::drawPanel (g, getLocalBounds().toFloat());
    g.setColour (drumminator::theme::amber());
    g.setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)));
    g.drawText ("MASTER BUS FX", 12, 8, 160, 16, juce::Justification::centredLeft);

    const bool compact = isCompact();
    auto drawModule = [&] (juce::Rectangle<int> r, const juce::String& title, const juce::String& sub)
    {
        drumminator::theme::drawPanel (g, r.toFloat(), true);
        g.setColour (drumminator::theme::text());
        g.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)));
        g.drawText (title, r.removeFromTop (18).reduced (8, 2), juce::Justification::centredLeft);
        if (! compact)
        {
            g.setColour (drumminator::theme::textDim());
            g.setFont (juce::Font (juce::FontOptions (10.0f)));
            g.drawText (sub, r.removeFromBottom (16).reduced (6, 0), juce::Justification::centred);
        }
    };

    const auto rects = moduleRects();
    drawModule (rects.drive, "DRIVE", "warm sat");
    drawModule (rects.dist, "DISTORTION", "grit          mix");
    drawModule (rects.punch, "PUNCH", "bus glue");
    drawModule (rects.room, "ROOM", "studio air");

    drumminator::theme::drawPanel (g, rects.eq.toFloat(), true);
    auto eq = rects.eq;
    g.setColour (drumminator::theme::text());
    g.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)));
    g.drawText ("GRAPHIC EQ", eq.removeFromTop (18).reduced (8, 2), juce::Justification::centredLeft);
    eq.removeFromTop (22);
    auto ledRow = eq.removeFromTop (12);
    juce::Rectangle<int> labels, dbRow;
    if (! compact)
    {
        labels = eq.removeFromBottom (16).reduced (4, 0);
        dbRow = eq.removeFromBottom (14).reduced (4, 0);
    }
    const int bw = juce::jmax (1, (compact ? ledRow.getWidth() : labels.getWidth()) / DrumminatorProcessor::kEqBands);
    g.setFont (juce::Font (juce::FontOptions (9.5f)));
    for (int i = 0; i < DrumminatorProcessor::kEqBands; ++i)
    {
        const float cx = (float) ledRow.getX() + ((float) i + 0.5f) * (float) ledRow.getWidth() / (float) DrumminatorProcessor::kEqBands;
        eqLeds[i] = { (int) cx - 4, ledRow.getY() + 2, 8, 8 };
        drumminator::theme::drawHotLed (g, eqLeds[i].toFloat(), processor.fx().eqPeakDb[static_cast<size_t> (i)]);
        if (! compact)
        {
            g.setColour (drumminator::theme::amber());
            g.setFont (juce::Font (juce::FontOptions (9.5f, juce::Font::bold)));
            g.drawText (drumminator::signedDbLabel (processor.fx().eq[static_cast<size_t> (i)] * 12.f),
                        dbRow.getX() + i * bw, dbRow.getY(), bw, dbRow.getHeight(),
                        juce::Justification::centred);
            g.setColour (drumminator::theme::textDim());
            g.setFont (juce::Font (juce::FontOptions (9.5f)));
            g.drawText (kEqLabels[i], labels.getX() + i * bw, labels.getY(), bw, labels.getHeight(),
                        juce::Justification::centred);
        }
    }

    drumminator::theme::drawPanel (g, rects.limiter.toFloat(), true);
    auto lim = rects.limiter;
    g.setColour (drumminator::theme::text());
    g.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)));
    g.drawText ("HARD LIMITER", lim.removeFromTop (18).reduced (8, 2), juce::Justification::centredLeft);
    if (! compact)
    {
        g.setColour (drumminator::theme::amber());
        g.setFont (juce::Font (juce::FontOptions (10.0f, juce::Font::bold)));
        g.drawText ("ALWAYS ON", lim.removeFromTop (14).reduced (8, 0), juce::Justification::centredLeft);
    }

    auto ledArea = lim.removeFromTop (16).reduced (8, 2);
    limiterLed = { ledArea.getX(), ledArea.getY() + 2, 9, 9 };
    drumminator::theme::drawHotLed (g, limiterLed.toFloat(), processor.fx().limiterActive ? -0.4f : -60.f);
    g.setColour (drumminator::theme::textDim());
    g.setFont (juce::Font (juce::FontOptions (10.0f)));
    g.drawText ("GR", ledArea.withTrimmedLeft (14), juce::Justification::centredLeft);

    if (! compact)
    {
        g.setColour (drumminator::theme::text());
        g.setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)));
        g.drawText (drumminator::signedDbLabel (processor.fx().limiterCeilingDb) + " dB",
                    lim.removeFromBottom (18).reduced (6, 0), juce::Justification::centred);
        g.setColour (drumminator::theme::textDim());
        g.setFont (juce::Font (juce::FontOptions (9.5f)));
        g.drawText ("CEILING", lim.removeFromBottom (12).reduced (6, 0), juce::Justification::centred);
    }
}

void FxRack::resized()
{
    auto top = getLocalBounds().reduced (10, 8).removeFromTop (22);
    focusButton.setBounds (top.removeFromRight (52).reduced (2, 1));
    masterBypass.setBounds (top.removeFromRight (150).reduced (2, 0));

    const bool compact = isCompact();
    const auto rects = moduleRects();
    auto placeToggleAndKnob = [compact] (juce::Rectangle<int> r, juce::ToggleButton& toggle, juce::Slider& knob)
    {
        r.removeFromTop (18);
        toggle.setBounds (r.removeFromTop (22).reduced (8, 1));
        knob.setBounds (r.reduced (compact ? 22 : 16, compact ? 2 : 4));
        knob.setVisible (r.getHeight() >= 18);
    };

    placeToggleAndKnob (rects.drive, driveOn, drive);

    auto distR = rects.dist;
    distR.removeFromTop (18);
    distOn.setBounds (distR.removeFromTop (22).reduced (8, 1));
    auto distKnobs = distR.reduced (6, compact ? 2 : 4);
    dist.setBounds (distKnobs.removeFromLeft (distKnobs.getWidth() / 2));
    distMix.setBounds (distKnobs);
    dist.setVisible (distKnobs.getHeight() >= 18);
    distMix.setVisible (distKnobs.getHeight() >= 18);

    placeToggleAndKnob (rects.punch, punchOn, punch);
    placeToggleAndKnob (rects.room, roomOn, room);

    auto eq = rects.eq;
    eq.removeFromTop (18);
    eqOn.setBounds (eq.removeFromTop (22).reduced (8, 1));
    auto ledRow = eq.removeFromTop (12);
    if (! compact)
    {
        eq.removeFromBottom (16);
        eq.removeFromBottom (14);
    }
    const int bw = juce::jmax (1, eq.getWidth() / DrumminatorProcessor::kEqBands);
    for (int i = 0; i < eqBands.size(); ++i)
    {
        eqBands[i]->setBounds (eq.getX() + i * bw + 3, eq.getY() + 1, juce::jmax (8, bw - 6), juce::jmax (8, eq.getHeight() - 2));
        const float cx = (float) ledRow.getX() + ((float) i + 0.5f) * (float) ledRow.getWidth() / (float) DrumminatorProcessor::kEqBands;
        eqLeds[i] = { (int) cx - 4, ledRow.getY() + 2, 8, 8 };
    }

    auto lim = rects.limiter;
    lim.removeFromTop (18);
    if (! compact)
        lim.removeFromTop (14);
    auto ledArea = lim.removeFromTop (16).reduced (8, 2);
    limiterLed = { ledArea.getX(), ledArea.getY() + 2, 9, 9 };
    if (! compact)
        lim.removeFromBottom (30);
    ceiling.setBounds (lim.reduced (compact ? 28 : 36, 2));
    ceiling.setVisible (lim.getHeight() >= 12);
}

int FxRack::shortestEqSliderHeight() const
{
    int shortest = 0;
    bool any = false;
    for (auto* band : eqBands)
    {
        if (band == nullptr)
            continue;
        shortest = any ? juce::jmin (shortest, band->getHeight()) : band->getHeight();
        any = true;
    }
    return shortest;
}

int FxRack::ceilingSliderHeight() const
{
    return ceiling.getHeight();
}

juce::Rectangle<int> FxRack::eqLedBounds (int band) const
{
    if (band < 0 || band >= DrumminatorProcessor::kEqBands)
        return {};
    return eqLeds[band];
}

juce::Rectangle<int> FxRack::limiterLedBounds() const
{
    return limiterLed;
}
