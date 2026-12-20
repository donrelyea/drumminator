#include "Ui/MixerStrip.h"
#include "Ui/Theme.h"

#include <limits>

MixerStrip::MixerStrip (DrumminatorProcessor& p) : processor (p)
{
    for (int i = 0; i < drumminator::kPieceCount; ++i)
    {
        auto* ui = channels.add (new ChannelUi());
        ui->level.setSliderStyle (juce::Slider::LinearVertical);
        ui->level.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        ui->level.setRange (0.0, 1.0, 0.01);
        ui->level.onValueChange = [this, i, ui] { processor.setChannelLevel (i, (float) ui->level.getValue()); };
        addAndMakeVisible (ui->level);

        ui->pan.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        ui->pan.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        ui->pan.setRange (-100.0, 100.0, 1.0);
        ui->pan.onValueChange = [this, i, ui] { processor.setChannelPan (i, (float) ui->pan.getValue()); };
        addAndMakeVisible (ui->pan);

        ui->mute.setClickingTogglesState (true);
        ui->solo.setClickingTogglesState (true);
        ui->mute.onClick = [this, i, ui] { processor.setChannelMute (i, ui->mute.getToggleState()); };
        ui->solo.onClick = [this, i, ui] { processor.setChannelSolo (i, ui->solo.getToggleState()); };
        addAndMakeVisible (ui->mute);
        addAndMakeVisible (ui->solo);
    }

    drummerButton.setClickingTogglesState (true);
    audienceButton.setClickingTogglesState (true);
    drummerButton.onClick = [this]
    {
        processor.setAudienceView (false);
        refresh();
    };
    audienceButton.onClick = [this]
    {
        processor.setAudienceView (true);
        refresh();
    };
    addAndMakeVisible (drummerButton);
    addAndMakeVisible (audienceButton);
    refresh();
}

void MixerStrip::refresh()
{
    const bool audience = processor.getAudienceView();
    drummerButton.setToggleState (! audience, juce::dontSendNotification);
    audienceButton.setToggleState (audience, juce::dontSendNotification);
    for (int i = 0; i < channels.size(); ++i)
    {
        const auto& ch = processor.channel (i);
        const float pan = audience ? -ch.pan : ch.pan;
        channels[i]->level.setValue (ch.level, juce::dontSendNotification);
        channels[i]->pan.setValue (pan, juce::dontSendNotification);
        channels[i]->mute.setToggleState (ch.mute, juce::dontSendNotification);
        channels[i]->solo.setToggleState (ch.solo, juce::dontSendNotification);
    }
    repaint();
}

void MixerStrip::paint (juce::Graphics& g)
{
    drumminator::theme::drawPanel (g, getLocalBounds().toFloat());
    g.setColour (drumminator::theme::amber());
    g.setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)));
    g.drawText ("MIXER", 12, 8, 80, 16, juce::Justification::centredLeft);
    g.setColour (drumminator::theme::textDim());
    g.setFont (juce::Font (juce::FontOptions (11.0f)));
    g.drawText (processor.getAudienceView() ? "Audience perspective  |  stereo flipped"
                                            : "Drummer perspective  |  default L-to-R spread",
                90, 8, 420, 16, juce::Justification::centredLeft);

    auto area = getLocalBounds().reduced (8, 6);
    area.removeFromTop (22);
    area.removeFromRight (118);
    const auto visible = processor.visiblePieces();
    const int count = juce::jmax (1, (int) visible.size());
    const int w = area.getWidth() / count;
    for (int i = 0; i < drumminator::kPieceCount; ++i)
    {
        const bool show = drumminator::pieceVisible (processor.getKitConfig(), static_cast<drumminator::Piece> (i));
        channels[static_cast<size_t> (i)]->level.setVisible (show);
        channels[static_cast<size_t> (i)]->pan.setVisible (show);
        channels[static_cast<size_t> (i)]->mute.setVisible (show);
        channels[static_cast<size_t> (i)]->solo.setVisible (show);
    }
    for (int vi = 0; vi < count; ++vi)
    {
        const int i = static_cast<int> (visible[static_cast<size_t> (vi)]);
        auto col = juce::Rectangle<int> (area.getX() + vi * w, area.getY(), w, area.getHeight());
        const auto& ch = processor.channel (i);
        const float pan = processor.getAudienceView() ? -ch.pan : ch.pan;
        auto labelRow = col.removeFromTop (16);
        drumminator::theme::drawHotLed (g, juce::Rectangle<float> ((float) labelRow.getRight() - 12.f,
                                                                   (float) labelRow.getY() + 3.f, 8.f, 8.f),
                                        ch.peakDb);
        g.setColour (drumminator::theme::text());
        g.setFont (juce::Font (juce::FontOptions (9.0f, juce::Font::bold)));
        g.drawText (drumminator::pieceInfo (i).shortName, labelRow.withTrimmedRight (12), juce::Justification::centred);
        auto dbRow = col.removeFromTop (14);
        g.setColour (drumminator::theme::amber());
        g.setFont (juce::Font (juce::FontOptions (10.0f, juce::Font::bold)));
        g.drawText (drumminator::levelDbLabel (ch.level), dbRow, juce::Justification::centred);
        g.setColour (drumminator::theme::textDim());
        g.setFont (juce::Font (juce::FontOptions (9.5f)));
        g.drawText (drumminator::panLabel (pan), col.getX(), col.getBottom() - 34, col.getWidth(), 12,
                    juce::Justification::centred);
    }
}

void MixerStrip::resized()
{
    auto area = getLocalBounds().reduced (8, 6);
    area.removeFromTop (22);
    auto side = area.removeFromRight (118);
    drummerButton.setBounds (side.removeFromTop (28).reduced (4, 2));
    audienceButton.setBounds (side.removeFromTop (28).reduced (4, 2));

    const auto visible = processor.visiblePieces();
    const int count = juce::jmax (1, (int) visible.size());
    const int w = area.getWidth() / count;
    for (int i = 0; i < channels.size(); ++i)
    {
        const bool show = drumminator::pieceVisible (processor.getKitConfig(), static_cast<drumminator::Piece> (i));
        channels[i]->level.setVisible (show);
        channels[i]->pan.setVisible (show);
        channels[i]->mute.setVisible (show);
        channels[i]->solo.setVisible (show);
        if (! show)
            continue;
        int vi = 0;
        for (int k = 0; k < count; ++k)
            if (static_cast<int> (visible[static_cast<size_t> (k)]) == i)
                vi = k;
        auto col = juce::Rectangle<int> (area.getX() + vi * w, area.getY(), w, area.getHeight()).reduced (2, 0);
        col.removeFromTop (16);
        col.removeFromTop (14);
        auto buttons = col.removeFromBottom (20);
        channels[i]->mute.setBounds (buttons.removeFromLeft (buttons.getWidth() / 2).reduced (1));
        channels[i]->solo.setBounds (buttons.reduced (1));
        col.removeFromBottom (14);
        channels[i]->pan.setBounds (col.removeFromBottom (34));
        channels[i]->level.setBounds (col.reduced (4, 2));
    }
}

int MixerStrip::shortestVisibleLevelSliderHeight() const
{
    int shortest = std::numeric_limits<int>::max();
    for (int i = 0; i < channels.size(); ++i)
        if (channels[i]->level.isVisible())
            shortest = juce::jmin (shortest, channels[i]->level.getHeight());
    return shortest == std::numeric_limits<int>::max() ? 0 : shortest;
}
