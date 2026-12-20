#pragma once

#include "Ui/Theme.h"

namespace drumminator {

class MetalLookAndFeel : public juce::LookAndFeel_V4
{
public:
    MetalLookAndFeel()
    {
        setColour (juce::ResizableWindow::backgroundColourId, theme::steelDeep());
        setColour (juce::TextButton::buttonColourId, theme::steelRaised());
        setColour (juce::TextButton::textColourOffId, theme::text());
        setColour (juce::TextButton::textColourOnId, theme::text());
        setColour (juce::ComboBox::backgroundColourId, theme::steelRaised());
        setColour (juce::ComboBox::textColourId, theme::text());
        setColour (juce::ComboBox::outlineColourId, theme::steelLine());
        setColour (juce::ComboBox::arrowColourId, theme::amber());
        setColour (juce::PopupMenu::backgroundColourId, theme::steelPanel());
        setColour (juce::PopupMenu::textColourId, theme::text());
        setColour (juce::PopupMenu::highlightedBackgroundColourId, theme::crimson().withAlpha (0.35f));
        setColour (juce::Slider::thumbColourId, theme::crimson());
        setColour (juce::Slider::trackColourId, theme::gunmetal());
        setColour (juce::Slider::backgroundColourId, theme::steelLine());
        setColour (juce::Label::textColourId, theme::text());
        setColour (juce::ToggleButton::textColourId, theme::text());
        setColour (juce::ToggleButton::tickColourId, theme::crimson());
        setColour (juce::ToggleButton::tickDisabledColourId, theme::gunmetal());
    }

    juce::Font getTextButtonFont (juce::TextButton&, int) override
    {
        return juce::Font (juce::FontOptions (12.5f, juce::Font::bold));
    }

    juce::Font getLabelFont (juce::Label&) override
    {
        return juce::Font (juce::FontOptions (12.5f));
    }

    juce::Font getComboBoxFont (juce::ComboBox&) override
    {
        return juce::Font (juce::FontOptions (12.5f));
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour&,
                               bool highlighted, bool down) override
    {
        auto r = button.getLocalBounds().toFloat().reduced (0.5f);
        const bool minFocus = button.getButtonText() == "MIN";
        auto fill = minFocus ? theme::amber().darker (0.18f)
                             : (button.getToggleState() ? theme::crimson().darker (0.25f) : theme::steelRaised());
        if (down)
            fill = fill.darker (0.2f);
        else if (highlighted)
            fill = fill.brighter (0.08f);
        g.setColour (fill);
        g.fillRoundedRectangle (r, 4.f);
        g.setColour (minFocus ? theme::amber()
                              : (button.getToggleState() ? theme::crimsonHot() : theme::gunmetal()));
        g.drawRoundedRectangle (r, 4.f, 1.1f);
        if (button.getToggleState() || minFocus)
        {
            g.setColour ((minFocus ? theme::amber() : theme::crimson()).withAlpha (0.25f));
            g.drawRoundedRectangle (r.expanded (1.5f), 5.f, 2.0f);
        }
    }

    void drawComboBox (juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox&) override
    {
        auto r = juce::Rectangle<float> (0, 0, (float) width, (float) height).reduced (0.5f);
        g.setColour (theme::steelRaised());
        g.fillRoundedRectangle (r, 4.f);
        g.setColour (theme::gunmetal());
        g.drawRoundedRectangle (r, 4.f, 1.1f);
        juce::Path p;
        const float cx = (float) width - 14.f;
        const float cy = (float) height * 0.5f;
        p.addTriangle (cx - 4.f, cy - 2.f, cx + 4.f, cy - 2.f, cx, cy + 3.5f);
        g.setColour (theme::amber());
        g.fillPath (p);
    }

    void drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPos, float, float, const juce::Slider::SliderStyle style, juce::Slider&) override
    {
        if (style == juce::Slider::LinearVertical)
        {
            auto track = juce::Rectangle<float> ((float) x + (float) width * 0.5f - 3.f, (float) y, 6.f, (float) height);
            g.setColour (theme::steelLine());
            g.fillRoundedRectangle (track, 3.f);
            auto filled = juce::Rectangle<float> (track.getX(), sliderPos, 6.f, track.getBottom() - sliderPos);
            g.setColour (theme::crimson());
            g.fillRoundedRectangle (filled, 3.f);
            g.setColour (theme::amber());
            g.fillRoundedRectangle (track.getX() - 5.f, sliderPos - 4.f, 16.f, 8.f, 2.f);
            return;
        }

        auto track = juce::Rectangle<float> ((float) x, (float) y + (float) height * 0.5f - 3.f, (float) width, 6.f);
        g.setColour (theme::steelLine());
        g.fillRoundedRectangle (track, 3.f);
        auto filled = track.withWidth (juce::jmax (6.f, sliderPos - (float) x));
        g.setColour (theme::crimson());
        g.fillRoundedRectangle (filled, 3.f);
        g.setColour (theme::amber());
        g.fillEllipse (sliderPos - 7.f, (float) y + (float) height * 0.5f - 7.f, 14.f, 14.f);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPos, float startAngle, float endAngle, juce::Slider&) override
    {
        auto r = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (5.f);
        const float radius = juce::jmin (r.getWidth(), r.getHeight()) * 0.5f;
        const auto c = r.getCentre();
        g.setColour (theme::steelRaised());
        g.fillEllipse (c.x - radius, c.y - radius, radius * 2.f, radius * 2.f);
        g.setColour (theme::gunmetal());
        g.drawEllipse (c.x - radius, c.y - radius, radius * 2.f, radius * 2.f, 1.4f);
        const float angle = startAngle + sliderPos * (endAngle - startAngle);
        juce::Path needle;
        needle.addRoundedRectangle (-1.4f, -radius + 5.f, 2.8f, radius * 0.55f, 1.2f);
        g.setColour (theme::crimsonHot());
        g.fillPath (needle, juce::AffineTransform::rotation (angle).translated (c.x, c.y));
        g.setColour (theme::amber());
        g.fillEllipse (c.x - 3.f, c.y - 3.f, 6.f, 6.f);
    }
};

} // namespace drumminator
