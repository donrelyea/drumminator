#include "PluginEditor.h"
#include "Ui/Theme.h"

namespace {
constexpr int kEditorWidth = 1520;
constexpr int kEditorHeight = 980;
}

class DrumminatorEditor::DragMidiButton : public juce::TextButton
{
public:
    std::function<juce::File()> provider;

    DragMidiButton() : juce::TextButton ("Drag MIDI") {}

    void mouseDrag (const juce::MouseEvent& e) override
    {
        juce::TextButton::mouseDrag (e);
        if (e.getDistanceFromDragStart() < 6 || provider == nullptr)
            return;
        auto file = provider();
        if (! file.existsAsFile())
            return;
        juce::StringArray files;
        files.add (file.getFullPathName());
        juce::DragAndDropContainer::performExternalDragDropOfFiles (files, false);
    }
};

DrumminatorEditor::DrumminatorEditor (DrumminatorProcessor& p)
    : juce::AudioProcessorEditor (&p), processor (p)
{
    setLookAndFeel (&laf);
    setWantsKeyboardFocus (true);
    buildControls();
    processor.addChangeListener (this);
    refresh();
    setSize (kEditorWidth, kEditorHeight);
    setResizable (true, true);
    setResizeLimits (1280, 860, 2200, 1400);
}

DrumminatorEditor::~DrumminatorEditor()
{
    setLookAndFeel (nullptr);
    processor.removeChangeListener (this);
}

void DrumminatorEditor::buildControls()
{
    auto add = [this] (juce::Component& c) { addAndMakeVisible (c); };

    title.setText ("DRUMMINATOR", juce::dontSendNotification);
    title.setFont (juce::Font (juce::FontOptions (24.0f, juce::Font::bold)));
    title.setColour (juce::Label::textColourId, drumminator::theme::text());
    add (title);

    version.setText ("v1.0.0", juce::dontSendNotification);
    version.setFont (juce::Font (juce::FontOptions (11.0f)));
    version.setColour (juce::Label::textColourId, drumminator::theme::textDim());
    add (version);

    bpmReadout.setColour (juce::Label::textColourId, drumminator::theme::textDim());
    add (bpmReadout);

    status.setColour (juce::Label::textColourId, drumminator::theme::textDim());
    status.setFont (juce::Font (juce::FontOptions (11.0f)));
    add (status);

    playButton.onClick = [this] { processor.play(); };
    stopButton.onClick = [this] { processor.stop(); };
    aboutButton.onClick = [this] { showAbout(); };
    add (playButton); add (stopButton); add (aboutButton);

    bpmSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    bpmSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 46, 18);
    bpmSlider.setRange (40.0, 240.0, 1.0);
    bpmSlider.setValue (processor.getBpm(), juce::dontSendNotification);
    bpmSlider.onValueChange = [this] { processor.setBpm ((float) bpmSlider.getValue()); };
    add (bpmSlider);

    for (int i = 0; i < static_cast<int> (drumminator::Genre::Count); ++i)
        genreBox.addItem (drumminator::genreName (static_cast<drumminator::Genre> (i)), i + 1);
    for (int i = 0; i < static_cast<int> (drumminator::Section::Count); ++i)
        sectionBox.addItem (drumminator::sectionName (static_cast<drumminator::Section> (i)), i + 1);
    barsBox.addItem ("1 Bar", 1);
    barsBox.addItem ("2 Bars", 2);
    barsBox.addItem ("4 Bars", 4);
    barsBox.addItem ("8 Bars", 8);
    for (int i = 0; i < static_cast<int> (drumminator::Turnaround::Count); ++i)
        turnaroundBox.addItem (drumminator::turnaroundName (static_cast<drumminator::Turnaround> (i)), i + 1);
    fillBox.addItem ("1-Beat Fill", 1);
    fillBox.addItem ("2-Beat Fill", 2);
    fillBox.addItem ("1-Bar Fill", 4);
    fillBox.addItem ("2-Bar Fill", 8);

    genreBox.onChange = [this] { processor.setGenre (static_cast<drumminator::Genre> (genreBox.getSelectedId() - 1)); };
    sectionBox.onChange = [this] { processor.setSection (static_cast<drumminator::Section> (sectionBox.getSelectedId() - 1)); };
    barsBox.onChange = [this] { processor.setBars (barsBox.getSelectedId()); };
    turnaroundBox.onChange = [this] { processor.setTurnaround (static_cast<drumminator::Turnaround> (turnaroundBox.getSelectedId() - 1)); };
    fillBox.onChange = [this] { processor.setFillChoice (fillBox.getSelectedId()); };

    add (genreBox); add (sectionBox); add (barsBox); add (turnaroundBox); add (fillBox);

    auto makeDrag = [this] (const juce::String& label, const juce::String& part)
    {
        auto button = std::make_unique<DragMidiButton>();
        button->setButtonText (label);
        button->provider = [this, part] { return processor.writeTempMidiFile (part); };
        addAndMakeVisible (*button);
        return button;
    };
    dragPattern = makeDrag ("Drag Pattern", "pattern");
    dragLoop = makeDrag ("Drag Loop", "loop");
    dragFill = makeDrag ("Drag Fill", "fill");
    saveMidi.onClick = [this] { processor.writeTempMidiFile ("save"); };
    add (saveMidi);

    grid = std::make_unique<PatternGrid> (processor);
    pads = std::make_unique<DrumPads> (processor);
    mixer = std::make_unique<MixerStrip> (processor);
    fx = std::make_unique<FxRack> (processor);
    addAndMakeVisible (*grid);
    addAndMakeVisible (*pads);
    addAndMakeVisible (*mixer);
    addAndMakeVisible (*fx);
}

void DrumminatorEditor::refresh()
{
    genreBox.setSelectedId (static_cast<int> (processor.getGenre()) + 1, juce::dontSendNotification);
    sectionBox.setSelectedId (static_cast<int> (processor.getSection()) + 1, juce::dontSendNotification);
    barsBox.setSelectedId (processor.getBars(), juce::dontSendNotification);
    turnaroundBox.setSelectedId (static_cast<int> (processor.getTurnaround()) + 1, juce::dontSendNotification);
    fillBox.setSelectedId (processor.getFillChoice(), juce::dontSendNotification);
    bpmSlider.setValue (processor.getBpm(), juce::dontSendNotification);
    playButton.setToggleState (processor.getPlaying(), juce::dontSendNotification);
    bpmReadout.setText (processor.isStandalone() ? "BPM"
                                                 : "DAW " + juce::String (juce::roundToInt (processor.getBpm())) + " BPM",
                        juce::dontSendNotification);
    status.setText ("Live kit  |  GM map  |  Reason drag-and-drop  |  Drum samples provided by DrumGizmo.org",
                    juce::dontSendNotification);
    if (grid) grid->refresh();
    if (pads) pads->refresh();
    if (mixer) mixer->refresh();
    if (fx) fx->refresh();
}

void DrumminatorEditor::paint (juce::Graphics& g)
{
    g.fillAll (drumminator::theme::steelDeep());

    auto header = getLocalBounds().removeFromTop (58).toFloat();
    g.setColour (drumminator::theme::steelPanel());
    g.fillRect (header);
    g.setColour (drumminator::theme::crimson().withAlpha (0.7f));
    g.fillRect (header.removeFromBottom (2.f));

    drumminator::theme::drawBolt (g, 16.f, 16.f, 5.f);
    drumminator::theme::drawBolt (g, (float) getWidth() - 16.f, 16.f, 5.f);

    auto bar = getLocalBounds().withTrimmedTop (58).removeFromTop (46).toFloat();
    g.setColour (drumminator::theme::steelPanel().brighter (0.04f));
    g.fillRect (bar);
}

void DrumminatorEditor::resized()
{
    auto r = getLocalBounds();
    auto header = r.removeFromTop (58).reduced (28, 8);
    auto brand = header.removeFromLeft (188);
    title.setBounds (brand.removeFromTop (26));
    version.setBounds (brand.removeFromTop (14));
    playButton.setBounds (header.removeFromLeft (64).reduced (2, 6));
    stopButton.setBounds (header.removeFromLeft (64).reduced (2, 6));
    header.removeFromLeft (8);
    bpmReadout.setBounds (header.removeFromLeft (108).reduced (0, 8));
    bpmSlider.setBounds (header.removeFromLeft (170).reduced (2, 10));
    aboutButton.setBounds (header.removeFromRight (72).reduced (2, 6));

    auto tools = r.removeFromTop (46).reduced (10, 8);
    genreBox.setBounds (tools.removeFromLeft (196).reduced (2, 0));
    sectionBox.setBounds (tools.removeFromLeft (156).reduced (2, 0));
    barsBox.setBounds (tools.removeFromLeft (88).reduced (2, 0));
    turnaroundBox.setBounds (tools.removeFromLeft (132).reduced (2, 0));
    fillBox.setBounds (tools.removeFromLeft (112).reduced (2, 0));
    tools.removeFromLeft (8);
    dragPattern->setBounds (tools.removeFromLeft (112).reduced (2, 0));
    dragLoop->setBounds (tools.removeFromLeft (100).reduced (2, 0));
    dragFill->setBounds (tools.removeFromLeft (96).reduced (2, 0));
    saveMidi.setBounds (tools.removeFromLeft (108).reduced (2, 0));

    auto body = r.reduced (10, 8);
    status.setBounds (body.removeFromBottom (16));
    fx->setBounds (body.removeFromBottom (188));
    body.removeFromBottom (8);
    mixer->setBounds (body.removeFromBottom (168));
    body.removeFromBottom (8);
    pads->setBounds (body.removeFromBottom (168));
    body.removeFromBottom (8);
    grid->setBounds (body);
}

void DrumminatorEditor::showAbout()
{
    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon,
                                            "Drumminator v1.0.0",
                                            "Live-drumming drum machine for Reason Studios on macOS.\n\n"
                                            "Drum samples provided by DrumGizmo.org\n"
                                            "MuldjordKit by Lars Muldjord, CC BY 4.0.");
}

void DrumminatorEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    refresh();
}

juce::AudioProcessorEditor* createDrumminatorEditor (DrumminatorProcessor& p)
{
    return new DrumminatorEditor (p);
}
