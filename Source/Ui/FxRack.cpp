#include "Ui/FxRack.h"
#include "Ui/Theme.h"

namespace {
const char* kEqLabels[7] = { "60", "150", "400", "1k", "2.5k", "6k", "12k" };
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

    for (int i = 0; i < 7; ++i)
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

void FxRack::refresh()
{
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
    for (int i = 0; i < eqBands.size(); ++i)
        eqBands[i]->setValue (fx.eq[static_cast<size_t> (i)], juce::dontSendNotification);
    repaint();
}

void FxRack::paint (juce::Graphics& g)
{
    drumminator::theme::drawPanel (g, getLocalBounds().toFloat());
    g.setColour (drumminator::theme::amber());
    g.setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)));
    g.drawText ("MASTER BUS FX", 12, 8, 160, 16, juce::Justification::centredLeft);

    auto drawModule = [&] (juce::Rectangle<int> r, const juce::String& title, const juce::String& sub)
    {
        drumminator::theme::drawPanel (g, r.toFloat(), true);
        g.setColour (drumminator::theme::text());
        g.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)));
        g.drawText (title, r.removeFromTop (18).reduced (8, 2), juce::Justification::centredLeft);
        g.setColour (drumminator::theme::textDim());
        g.setFont (juce::Font (juce::FontOptions (10.0f)));
        g.drawText (sub, r.removeFromBottom (16).reduced (6, 0), juce::Justification::centred);
    };

    auto area = getLocalBounds().reduced (10, 8);
    area.removeFromTop (22);
    const int moduleW = 118;
    drawModule (area.removeFromLeft (moduleW).reduced (3), "DRIVE", "warm sat");
    area.removeFromLeft (4);
    drawModule (area.removeFromLeft (moduleW + 36).reduced (3), "DISTORTION", "grit          mix");
    area.removeFromLeft (4);
    drawModule (area.removeFromLeft (moduleW).reduced (3), "PUNCH", "bus glue");
    area.removeFromLeft (4);
    drawModule (area.removeFromLeft (moduleW).reduced (3), "ROOM", "studio air");
    area.removeFromLeft (4);
    auto eq = area.reduced (3);
    drumminator::theme::drawPanel (g, eq.toFloat(), true);
    g.setColour (drumminator::theme::text());
    g.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)));
    g.drawText ("GRAPHIC EQ", eq.removeFromTop (18).reduced (8, 2), juce::Justification::centredLeft);

    auto labels = eq.removeFromBottom (16).reduced (8, 0);
    const int bw = labels.getWidth() / 7;
    g.setColour (drumminator::theme::textDim());
    g.setFont (juce::Font (juce::FontOptions (10.0f)));
    for (int i = 0; i < 7; ++i)
        g.drawText (kEqLabels[i], labels.getX() + i * bw, labels.getY(), bw, labels.getHeight(),
                    juce::Justification::centred);
}

void FxRack::resized()
{
    auto area = getLocalBounds().reduced (10, 8);
    auto top = area.removeFromTop (22);
    masterBypass.setBounds (top.removeFromRight (150));

    const int moduleW = 118;
    auto placeToggleAndKnob = [] (juce::Rectangle<int> r, juce::ToggleButton& toggle, juce::Slider& knob)
    {
        toggle.setBounds (r.removeFromTop (22).reduced (8, 1));
        knob.setBounds (r.reduced (18, 4));
    };

    auto driveR = area.removeFromLeft (moduleW).reduced (3);
    driveR.removeFromTop (18);
    placeToggleAndKnob (driveR, driveOn, drive);
    area.removeFromLeft (4);

    auto distR = area.removeFromLeft (moduleW + 36).reduced (3);
    distR.removeFromTop (18);
    distOn.setBounds (distR.removeFromTop (22).reduced (8, 1));
    auto distKnobs = distR.reduced (6, 4);
    dist.setBounds (distKnobs.removeFromLeft (distKnobs.getWidth() / 2));
    distMix.setBounds (distKnobs);
    area.removeFromLeft (4);

    auto punchR = area.removeFromLeft (moduleW).reduced (3);
    punchR.removeFromTop (18);
    placeToggleAndKnob (punchR, punchOn, punch);
    area.removeFromLeft (4);

    auto roomR = area.removeFromLeft (moduleW).reduced (3);
    roomR.removeFromTop (18);
    placeToggleAndKnob (roomR, roomOn, room);
    area.removeFromLeft (4);

    auto eq = area.reduced (3);
    eqOn.setBounds (eq.removeFromTop (22).reduced (8, 1));
    eq.removeFromBottom (16);
    const int bw = eq.getWidth() / 7;
    for (int i = 0; i < eqBands.size(); ++i)
        eqBands[i]->setBounds (eq.getX() + i * bw + 4, eq.getY() + 2, bw - 8, eq.getHeight() - 4);
}
