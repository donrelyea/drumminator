#include "Ui/DrumPads.h"
#include "Ui/Theme.h"

DrumPads::DrumPads (DrumminatorProcessor& p) : processor (p)
{
    loadButton.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Load drum sample", juce::File(), "*.wav;*.aif;*.aiff;*.flac");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc)
                              {
                                  auto file = fc.getResult();
                                  if (file.existsAsFile())
                                      processor.loadSampleFile (processor.getSelectedPiece(), file);
                                  refresh();
                              });
    };
    resetButton.onClick = [this]
    {
        processor.resetSample (processor.getSelectedPiece());
        refresh();
    };
    selectedLabel.setColour (juce::Label::textColourId, drumminator::theme::textDim());
    selectedLabel.setFont (juce::Font (juce::FontOptions (11.5f)));
    addAndMakeVisible (loadButton);
    addAndMakeVisible (resetButton);
    addAndMakeVisible (selectedLabel);
}

void DrumPads::refresh()
{
    visible = processor.visiblePieces();
    const auto& info = drumminator::pieceInfo (processor.getSelectedPiece());
    const auto& ch = processor.channel (processor.getSelectedPiece());
    selectedLabel.setText (juce::String (info.name) + "  "
                               + drumminator::padNoteLabel (static_cast<drumminator::Piece> (processor.getSelectedPiece()),
                                                            processor.getNoteOffset())
                               + "  |  " + ch.sampleName
                               + (ch.customSample ? "  (custom)" : "  (default kit)"),
                           juce::dontSendNotification);
    repaint();
}

juce::Rectangle<int> DrumPads::padBounds (int index) const
{
    auto area = getLocalBounds().reduced (10, 8);
    area.removeFromTop (22);
    area.removeFromBottom (30);
    const int count = juce::jmax (1, (int) visible.size());
    const int cols = count > 16 ? 10 : 8;
    const int rows = (count + cols - 1) / cols;
    const int w = area.getWidth() / cols;
    const int h = area.getHeight() / juce::jmax (1, rows);
    const int col = index % cols;
    const int row = index / cols;
    return { area.getX() + col * w + 3, area.getY() + row * h + 3, w - 6, h - 6 };
}

int DrumPads::padIndexAt (juce::Point<int> p) const
{
    for (int i = 0; i < (int) visible.size(); ++i)
        if (padBounds (i).contains (p))
            return static_cast<int> (visible[static_cast<size_t> (i)]);
    return -1;
}

void DrumPads::paint (juce::Graphics& g)
{
    drumminator::theme::drawPanel (g, getLocalBounds().toFloat());
    g.setColour (drumminator::theme::amber());
    g.setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)));
    g.drawText ("DRUM PADS   |   click to audition   |   drop WAV / AIFF / FLAC to swap",
                12, 8, getWidth() - 24, 16, juce::Justification::centredLeft);

    if (visible.empty())
        visible = processor.visiblePieces();
    for (int i = 0; i < (int) visible.size(); ++i)
    {
        const int piece = static_cast<int> (visible[static_cast<size_t> (i)]);
        auto r = padBounds (i).toFloat();
        const bool selected = piece == processor.getSelectedPiece();
        const auto colour = juce::Colour (drumminator::pieceInfo (piece).colour);
        g.setColour (selected ? colour.withAlpha (0.28f) : drumminator::theme::steelRaised());
        g.fillRoundedRectangle (r, 6.f);
        g.setColour (selected ? colour : drumminator::theme::gunmetal());
        g.drawRoundedRectangle (r.reduced (0.6f), 6.f, selected ? 1.8f : 1.1f);

        auto disc = r.reduced (10.f, 8.f).withTrimmedBottom (28.f);
        const float d = juce::jmin (disc.getWidth(), disc.getHeight());
        auto circle = juce::Rectangle<float> (0, 0, d, d).withCentre (disc.getCentre());
        g.setColour (drumminator::theme::obsidian());
        g.fillEllipse (circle);
        g.setColour (colour.withAlpha (selected ? 0.95f : 0.7f));
        g.drawEllipse (circle.reduced (1.2f), 2.0f);
        g.setColour (colour.withAlpha (0.22f));
        g.fillEllipse (circle.reduced (d * 0.28f));

        g.setColour (drumminator::theme::text());
        g.setFont (juce::Font (juce::FontOptions (10.0f, juce::Font::bold)));
        auto nameRow = r.removeFromBottom (16.f);
        g.drawText (drumminator::pieceInfo (piece).shortName, nameRow.toNearestInt(),
                    juce::Justification::centred);
        g.setColour (drumminator::theme::amber());
        g.setFont (juce::Font (juce::FontOptions (9.0f, juce::Font::bold)));
        g.drawText (drumminator::padNoteLabel (static_cast<drumminator::Piece> (piece), processor.getNoteOffset()),
                    r.removeFromBottom (12.f).toNearestInt(), juce::Justification::centred);
    }
}

void DrumPads::resized()
{
    auto row = getLocalBounds().reduced (10, 6).removeFromBottom (26);
    loadButton.setBounds (row.removeFromRight (118).reduced (2, 1));
    resetButton.setBounds (row.removeFromRight (118).reduced (2, 1));
    selectedLabel.setBounds (row);
}

void DrumPads::mouseDown (const juce::MouseEvent& e)
{
    const int index = padIndexAt (e.getPosition());
    if (index >= 0)
    {
        processor.audition (index);
        refresh();
    }
}

bool DrumPads::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (const auto& f : files)
        if (f.endsWithIgnoreCase (".wav") || f.endsWithIgnoreCase (".aif")
            || f.endsWithIgnoreCase (".aiff") || f.endsWithIgnoreCase (".flac"))
            return true;
    return false;
}

void DrumPads::filesDropped (const juce::StringArray& files, int x, int y)
{
    const int index = padIndexAt ({ x, y });
    if (index < 0 || files.isEmpty())
        return;
    processor.setSelectedPiece (index);
    processor.loadSampleFile (index, juce::File (files[0]));
    refresh();
}
