#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace drumminator::theme {

inline juce::Colour steelDeep()    { return juce::Colour (0xff101216); }
inline juce::Colour steelPanel()   { return juce::Colour (0xff181B21); }
inline juce::Colour steelRaised()  { return juce::Colour (0xff22262E); }
inline juce::Colour steelLine()    { return juce::Colour (0xff2C313A); }
inline juce::Colour gunmetal()     { return juce::Colour (0xff3A404C); }
inline juce::Colour text()         { return juce::Colour (0xffE8EAED); }
inline juce::Colour textDim()      { return juce::Colour (0xff9AA3B2); }
inline juce::Colour crimson()      { return juce::Colour (0xffE11D48); }
inline juce::Colour crimsonHot()   { return juce::Colour (0xffEF4444); }
inline juce::Colour amber()        { return juce::Colour (0xffF59E0B); }
inline juce::Colour obsidian()     { return juce::Colour (0xff0B0D10); }
inline juce::Colour laneFill()     { return juce::Colour (0xff141820); }
inline juce::Colour laneAlt()      { return juce::Colour (0xff171C26); }

inline void drawBolt (juce::Graphics& g, float cx, float cy, float r)
{
    g.setColour (juce::Colour (0xff0A0B0E));
    g.fillEllipse (cx - r, cy - r, r * 2.f, r * 2.f);
    g.setColour (gunmetal());
    g.drawEllipse (cx - r + 0.6f, cy - r + 0.6f, r * 2.f - 1.2f, r * 2.f - 1.2f, 1.1f);
    g.setColour (juce::Colour (0xff6B7280));
    g.drawLine (cx - r * 0.45f, cy, cx + r * 0.45f, cy, 1.0f);
    g.drawLine (cx, cy - r * 0.45f, cx, cy + r * 0.45f, 1.0f);
}

inline void drawPanel (juce::Graphics& g, juce::Rectangle<float> r, bool raised = false)
{
    g.setColour (raised ? steelRaised() : steelPanel());
    g.fillRoundedRectangle (r, 6.f);
    g.setColour (juce::Colour (0xff2A303A));
    g.drawRoundedRectangle (r.reduced (0.5f), 6.f, 1.2f);
    g.setColour (juce::Colour (0x22FFFFFF));
    g.drawLine (r.getX() + 6.f, r.getY() + 1.2f, r.getRight() - 6.f, r.getY() + 1.2f, 1.0f);
}

} // namespace drumminator::theme
