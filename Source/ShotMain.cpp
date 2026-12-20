#include "PluginEditor.h"
#include "PluginProcessor.h"

#include <iostream>

int main (int argc, char** argv)
{
    if (argc < 2)
    {
        std::cerr << "usage: DrumminatorShot output.png [scale] [balanced|notelane|mixer|fx]\n";
        return 1;
    }

    const float scale = argc >= 3 ? juce::String (argv[2]).getFloatValue() : 2.0f;
    const juce::String focus = argc >= 4 ? juce::String (argv[3]) : juce::String();

    juce::ScopedJuceInitialiser_GUI gui;
    DrumminatorProcessor processor;
    processor.prepareToPlay (44100.0, 512);
    processor.setGenre (drumminator::Genre::Metalcore);
    processor.setSection (drumminator::Section::Verse);
    processor.setBars (4);
    processor.setTurnaround (drumminator::Turnaround::Auto);
    processor.setFillChoice (4);
    processor.setPreset (0);
    processor.setFillStyle (drumminator::FillStyle::PeartCascade);
    processor.setSelectedPiece (static_cast<int> (drumminator::Piece::Snare));
    processor.setAudienceView (false);
    processor.setEditTool (drumminator::EditTool::Pencil);
    processor.setGridSnap (drumminator::GridSnap::Sixteenth);
    processor.applyPreviewMetering();
    processor.setLimiterCeilingDb (-0.3f);
    if (focus == "notelane")
        processor.setUiFocusMode (UiFocusMode::NoteLaneMax);
    else if (focus == "mixer")
        processor.setUiFocusMode (UiFocusMode::MixerMax);
    else if (focus == "fx")
        processor.setUiFocusMode (UiFocusMode::FxRackMax);

    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    editor->setSize (1520, 1100);

    const int w = juce::roundToInt ((float) editor->getWidth() * scale);
    const int h = juce::roundToInt ((float) editor->getHeight() * scale);
    juce::Image image (juce::Image::ARGB, w, h, true);
    {
        juce::Graphics graphics (image);
        graphics.addTransform (juce::AffineTransform::scale (scale));
        editor->paintEntireComponent (graphics, true);
    }

    juce::File out (argv[1]);
    out.getParentDirectory().createDirectory();
    out.deleteFile();
    juce::FileOutputStream stream (out);
    if (! stream.openedOk())
    {
        std::cerr << "could not write " << argv[1] << "\n";
        return 1;
    }
    juce::PNGImageFormat png;
    if (! png.writeImageToStream (image, stream))
    {
        std::cerr << "png encode failed\n";
        return 1;
    }
    std::cout << "wrote " << out.getFullPathName() << " (" << w << "x" << h << ")\n";
    return 0;
}
