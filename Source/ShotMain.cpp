#include "PluginEditor.h"
#include "PluginProcessor.h"

#include <iostream>

namespace {

int writePng (juce::AudioProcessorEditor& editor, const juce::File& out, float scale)
{
    const int w = juce::roundToInt ((float) editor.getWidth() * scale);
    const int h = juce::roundToInt ((float) editor.getHeight() * scale);
    juce::Image image (juce::Image::ARGB, w, h, true);
    {
        juce::Graphics graphics (image);
        graphics.addTransform (juce::AffineTransform::scale (scale));
        editor.paintEntireComponent (graphics, true);
    }

    out.getParentDirectory().createDirectory();
    out.deleteFile();
    juce::FileOutputStream stream (out);
    if (! stream.openedOk())
    {
        std::cerr << "could not write " << out.getFullPathName() << "\n";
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

void applyPreset (DrumminatorProcessor& processor, int genre, int section, int preset, int bars)
{
    processor.setGenre (static_cast<drumminator::Genre> (genre));
    processor.setSection (static_cast<drumminator::Section> (section));
    processor.setBars (bars);
    processor.setTurnaround (drumminator::Turnaround::Off);
    processor.setPreset (preset);
    processor.setBpm ((float) drumminator::presetTempo (processor.getGenre(), processor.getSection(), preset));
    processor.setFillStyle (drumminator::FillStyle::Auto);
    processor.applyPreviewMetering();
    processor.setLimiterCeilingDb (-0.3f);
}

int renderWav (const juce::File& out, int genre, int section, int preset, int bars, float seconds)
{
    DrumminatorProcessor processor;
    processor.prepareToPlay (44100.0, 512);
    processor.setSourceMode (SourceMode::Pattern);
    applyPreset (processor, genre, section, preset, bars);
    processor.play();

    const int totalSamples = juce::jmax (1, juce::roundToInt (seconds * 44100.0f));
    juce::AudioBuffer<float> rendered (2, totalSamples);
    rendered.clear();
    juce::AudioBuffer<float> block (2, 512);
    juce::MidiBuffer midi;
    int written = 0;
    while (written < totalSamples)
    {
        const int n = juce::jmin (512, totalSamples - written);
        block.setSize (2, n, false, false, true);
        block.clear();
        midi.clear();
        processor.processBlock (block, midi);
        for (int c = 0; c < 2; ++c)
            rendered.copyFrom (c, written, block, c, 0, n);
        written += n;
    }

    out.getParentDirectory().createDirectory();
    out.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::FileOutputStream> stream (out.createOutputStream());
    if (stream == nullptr)
    {
        std::cerr << "could not write " << out.getFullPathName() << "\n";
        return 1;
    }
    std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (stream.get(), 44100.0, 2, 24, {}, 0));
    if (writer == nullptr)
    {
        std::cerr << "wav writer failed\n";
        return 1;
    }
    stream.release();
    writer->writeFromAudioSampleBuffer (rendered, 0, rendered.getNumSamples());
    std::cout << "wrote " << out.getFullPathName()
              << "  " << drumminator::genreName (processor.getGenre())
              << " / " << drumminator::presetName (processor.getGenre(), processor.getSection(), processor.getPreset())
              << "  " << processor.getBpm() << " BPM\n";
    return 0;
}

} // namespace

int main (int argc, char** argv)
{
    if (argc < 2)
    {
        std::cerr << "usage: DrumminatorShot output.png [scale] [balanced|notelane|mixer|fx]\n"
                     "       DrumminatorShot --preset output.png genre section preset [bars] [scale]\n"
                     "       DrumminatorShot --wav output.wav genre section preset [bars] [seconds]\n";
        return 1;
    }

    juce::ScopedJuceInitialiser_GUI gui;

    const juce::String mode (argv[1]);
    if (mode == "--dump")
    {
        for (int g = 0; g < (int) drumminator::Genre::Count; ++g)
        {
            const auto genre = static_cast<drumminator::Genre> (g);
            for (int s = 0; s < (int) drumminator::Section::Count; ++s)
            {
                const auto section = static_cast<drumminator::Section> (s);
                for (int preset = 0; preset < drumminator::kPresetsPerSection; ++preset)
                {
                    drumminator::GenerateRequest req;
                    req.genre = genre;
                    req.section = section;
                    req.preset = preset;
                    req.bars = genre == drumminator::Genre::Solo ? 8 : 4;
                    req.turnaround = drumminator::Turnaround::Off;
                    const auto pattern = drumminator::generatePattern (req);
                    std::cout << drumminator::genreName (genre) << "\t"
                              << drumminator::sectionName (section) << "\t"
                              << preset << "\t"
                              << drumminator::presetName (genre, section, preset) << "\t"
                              << drumminator::densityName (pattern.density) << "\t"
                              << pattern.suggestedBpm << "\t"
                              << drumminator::countHits (pattern) << "\n";
                }
            }
        }
        return 0;
    }
    if (mode == "--wav")
    {
        if (argc < 6)
            return 1;
        const int bars = argc >= 7 ? juce::String (argv[6]).getIntValue() : 4;
        const float seconds = argc >= 8 ? juce::String (argv[7]).getFloatValue() : 6.0f;
        return renderWav (juce::File (argv[2]),
                          juce::String (argv[3]).getIntValue(),
                          juce::String (argv[4]).getIntValue(),
                          juce::String (argv[5]).getIntValue(),
                          bars, seconds);
    }

    const bool presetShot = mode == "--preset";
    if (presetShot && argc < 6)
        return 1;

    const float scale = presetShot
        ? (argc >= 8 ? juce::String (argv[7]).getFloatValue() : 2.0f)
        : (argc >= 3 ? juce::String (argv[2]).getFloatValue() : 2.0f);
    const juce::String focus = (! presetShot && argc >= 4) ? juce::String (argv[3]) : juce::String();
    const juce::File out (presetShot ? argv[2] : argv[1]);

    DrumminatorProcessor processor;
    processor.prepareToPlay (44100.0, 512);
    if (presetShot)
    {
        const int bars = argc >= 7 ? juce::String (argv[6]).getIntValue() : 4;
        applyPreset (processor, juce::String (argv[3]).getIntValue(),
                     juce::String (argv[4]).getIntValue(),
                     juce::String (argv[5]).getIntValue(), bars);
    }
    else
    {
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
    }

    if (focus == "notelane")
        processor.setUiFocusMode (UiFocusMode::NoteLaneMax);
    else if (focus == "mixer")
        processor.setUiFocusMode (UiFocusMode::MixerMax);
    else if (focus == "fx")
        processor.setUiFocusMode (UiFocusMode::FxRackMax);

    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    editor->setSize (1520, 1100);
    if (presetShot)
    {
        editor->addToDesktop (juce::ComponentPeer::windowAppearsOnTaskbar);
        editor->setVisible (true);
        editor->setTopLeftPosition (0, 0);
        editor->toFront (true);
        if (auto* box = editor->findChildWithID ("presetBox"))
            if (auto* combo = dynamic_cast<juce::ComboBox*> (box))
                combo->showPopup();
        struct StopTimer : juce::Timer
        {
            void timerCallback() override
            {
                stopTimer();
                juce::MessageManager::getInstance()->stopDispatchLoop();
            }
        } stopTimer;
        stopTimer.startTimer (1800);
        juce::MessageManager::getInstance()->runDispatchLoop();
        const int rc = writePng (*editor, out, scale);
        editor->removeFromDesktop();
        return rc;
    }
    return writePng (*editor, out, scale);
}
