#include "PluginEditor.h"
#include "Ui/Theme.h"
#include "Ui/WindowPlacement.h"
#include "Ui/WindowRecovery.h"

namespace {
constexpr int kEditorWidth = 1520;
constexpr int kEditorHeight = 1100;
constexpr int kEditorMinWidth = 1280;
constexpr int kEditorMinHeight = 980;
constexpr int kEditorMaxWidth = 2200;
constexpr int kEditorMaxHeight = 1480;
constexpr int kMixerHeight = 252;
constexpr int kFxHeight = 228;
constexpr int kPadsHeight = 168;
constexpr int kMixerMinHeight = 100;
constexpr int kFxMinHeight = 128;
constexpr int kGridMinHeight = 56;
constexpr int kSectionGap = 8;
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

    drumminator::WorkArea workAreas[16];
    const int displayCount = drumminator::collectDisplayWorkAreas (workAreas, 16);
    const auto fitted = drumminator::fitContentToWorkAreas (kEditorWidth, kEditorHeight,
                                                           kEditorMinWidth, kEditorMinHeight,
                                                           kEditorMaxWidth, kEditorMaxHeight,
                                                           workAreas, displayCount, 0, 28);
    setSize (fitted.width, fitted.height);
    setResizable (true, true);
    setResizeLimits (fitted.minWidth, fitted.minHeight, kEditorMaxWidth, kEditorMaxHeight);
    startTimerHz (20);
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

    sourceLabel.setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)));
    sourceLabel.setJustificationType (juce::Justification::centred);
    sourceLabel.setComponentID ("sourceLabel");
    add (sourceLabel);

    status.setColour (juce::Label::textColourId, drumminator::theme::textDim());
    status.setFont (juce::Font (juce::FontOptions (11.0f)));
    add (status);

    playButton.onClick = [this] { processor.play(); };
    stopButton.onClick = [this] { processor.stop(); };
    muteButton.setClickingTogglesState (true);
    muteButton.onClick = [this]
    {
        auto* param = processor.getMasterMuteParameter();
        if (param == nullptr)
            return;
        param->beginChangeGesture();
        param->setValueNotifyingHost (muteButton.getToggleState() ? 1.f : 0.f);
        param->endChangeGesture();
        processor.sendChangeMessage();
    };
    aboutButton.onClick = [this] { showAbout(); };
    outsButton.onClick = [this] { showOutputLegend(); };
    playButton.setComponentID ("playButton");
    stopButton.setComponentID ("stopButton");
    muteButton.setComponentID ("muteButton");
    outsButton.setComponentID ("outsButton");
    aboutButton.setComponentID ("aboutButton");
    autoModeButton.setComponentID ("sourceModeAuto");
    midiModeButton.setComponentID ("sourceModeMidi");
    patModeButton.setComponentID ("sourceModePat");
    autoModeButton.setClickingTogglesState (true);
    midiModeButton.setClickingTogglesState (true);
    patModeButton.setClickingTogglesState (true);
    autoModeButton.setRadioGroupId (0x534d);
    midiModeButton.setRadioGroupId (0x534d);
    patModeButton.setRadioGroupId (0x534d);
    autoModeButton.onClick = [this] { processor.setSourceMode (SourceMode::Auto); };
    midiModeButton.onClick = [this] { processor.setSourceMode (SourceMode::Midi); };
    patModeButton.onClick = [this] { processor.setSourceMode (SourceMode::Pattern); };
    add (playButton); add (stopButton); add (muteButton); add (outsButton); add (aboutButton);
    add (autoModeButton); add (midiModeButton); add (patModeButton);

    bpmSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    bpmSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 46, 18);
    bpmSlider.setRange (40.0, 240.0, 1.0);
    bpmSlider.setValue (processor.getBpm(), juce::dontSendNotification);
    bpmSlider.onValueChange = [this] { processor.setBpm ((float) bpmSlider.getValue()); };
    add (bpmSlider);

    genreBox.setComponentID ("genreBox");
    sectionBox.setComponentID ("sectionBox");
    presetBox.setComponentID ("presetBox");
    for (int i = 0; i < static_cast<int> (drumminator::Genre::Count); ++i)
        genreBox.addItem (drumminator::genreName (static_cast<drumminator::Genre> (i)), i + 1);
    for (int i = 0; i < static_cast<int> (drumminator::Section::Count); ++i)
        sectionBox.addItem (drumminator::sectionName (static_cast<drumminator::Section> (i)), i + 1);
    for (int i = 0; i < static_cast<int> (drumminator::KitConfig::Count); ++i)
        kitBox.addItem (drumminator::kitConfigName (static_cast<drumminator::KitConfig> (i)), i + 1);
    for (int i = 0; i < drumminator::kPresetsPerSection; ++i)
        presetBox.addItem (drumminator::presetName (processor.getGenre(), processor.getSection(), i), i + 1);
    for (int i = 0; i < static_cast<int> (drumminator::FillStyle::Count); ++i)
        fillStyleBox.addItem (drumminator::fillStyleName (static_cast<drumminator::FillStyle> (i)), i + 1);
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
    kitBox.onChange = [this] { processor.setKitConfig (static_cast<drumminator::KitConfig> (kitBox.getSelectedId() - 1)); };
    presetBox.onChange = [this] { processor.setPreset (presetBox.getSelectedId() - 1); };
    barsBox.onChange = [this] { processor.setBars (barsBox.getSelectedId()); };
    turnaroundBox.onChange = [this] { processor.setTurnaround (static_cast<drumminator::Turnaround> (turnaroundBox.getSelectedId() - 1)); };
    fillBox.onChange = [this] { processor.setFillChoice (fillBox.getSelectedId()); };
    fillStyleBox.onChange = [this] { processor.setFillStyle (static_cast<drumminator::FillStyle> (fillStyleBox.getSelectedId() - 1)); };

    octaveBox.setComponentID ("octaveBox");
    octaveBox.addItem ("Kick C1", 1);
    octaveBox.addItem ("Kick C2", 2);
    octaveBox.addItem ("Kick C3", 3);
    octaveBox.onChange = [this]
    {
        const int id = octaveBox.getSelectedId();
        processor.setNoteOffset (id == 1 ? 0 : id == 3 ? 24 : drumminator::kReasonNoteOffset);
    };
    add (genreBox); add (sectionBox); add (presetBox); add (kitBox); add (barsBox); add (turnaroundBox); add (fillBox); add (fillStyleBox); add (octaveBox);

    auto makeDrag = [this] (const juce::String& label, drumminator::ExportPart part)
    {
        auto button = std::make_unique<DragMidiButton>();
        button->setButtonText (label);
        button->provider = [this, part] { return processor.writeTempMidiFile (part); };
        addAndMakeVisible (*button);
        return button;
    };
    dragPattern = makeDrag ("Drag Pattern", drumminator::ExportPart::Pattern);
    dragLoop = makeDrag ("Drag Loop", drumminator::ExportPart::Loop);
    dragFill = makeDrag ("Drag Fill", drumminator::ExportPart::Fill);
    saveMidi.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Save MIDI", juce::File(), "*.mid");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc)
                              {
                                  auto file = fc.getResult();
                                  if (file != juce::File())
                                      processor.writeTempMidiFile (drumminator::ExportPart::Loop).copyFileTo (file);
                              });
    };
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
    kitBox.setSelectedId (static_cast<int> (processor.getKitConfig()) + 1, juce::dontSendNotification);
    for (int i = 0; i < drumminator::kPresetsPerSection; ++i)
        presetBox.changeItemText (i + 1, drumminator::presetName (processor.getGenre(), processor.getSection(), i));
    presetBox.setSelectedId (processor.getPreset() + 1, juce::dontSendNotification);
    barsBox.setSelectedId (processor.getBars(), juce::dontSendNotification);
    turnaroundBox.setSelectedId (static_cast<int> (processor.getTurnaround()) + 1, juce::dontSendNotification);
    fillBox.setSelectedId (processor.getFillChoice(), juce::dontSendNotification);
    fillStyleBox.setSelectedId (static_cast<int> (processor.getFillStyle()) + 1, juce::dontSendNotification);
    const int offset = processor.getNoteOffset();
    octaveBox.setSelectedId (offset <= 0 ? 1 : offset >= 24 ? 3 : 2, juce::dontSendNotification);
    bpmSlider.setValue (processor.getBpm(), juce::dontSendNotification);
    playButton.setToggleState (processor.getPlaying(), juce::dontSendNotification);
    muteButton.setToggleState (processor.getMasterMute(), juce::dontSendNotification);
    bpmReadout.setText (processor.isStandalone() ? "BPM"
                                                 : "DAW " + juce::String (juce::roundToInt (processor.getBpm())) + " BPM",
                        juce::dontSendNotification);
    const auto sourceMode = processor.getSourceMode();
    autoModeButton.setToggleState (sourceMode == SourceMode::Auto, juce::dontSendNotification);
    midiModeButton.setToggleState (sourceMode == SourceMode::Midi, juce::dontSendNotification);
    patModeButton.setToggleState (sourceMode == SourceMode::Pattern, juce::dontSendNotification);
    const bool midiIn = sourceMode == SourceMode::Midi
                        || (sourceMode == SourceMode::Auto && processor.getMidiInActive());
    sourceLabel.setText (midiIn ? "MIDI IN" : "PATTERN", juce::dontSendNotification);
    sourceLabel.setColour (juce::Label::textColourId, midiIn ? drumminator::theme::amber()
                                                             : drumminator::theme::textDim());
    status.setText ("Live kit  |  Reason " + juce::String (drumminator::reasonNoteName (drumminator::midiNoteForPiece (drumminator::Piece::Kick, processor.getNoteOffset())))
                        + " kick  |  drag MIDI matches these pad notes  |  Drum samples provided by DrumGizmo.org",
                    juce::dontSendNotification);
    if (grid) grid->refresh();
    if (pads) pads->refresh();
    if (mixer) mixer->refresh();
    if (fx) fx->refresh();
    if (mixer) mixer->resized();
    if (outputLegend != nullptr && outputLegend->isVisible())
        outputLegend->refresh();
    resized();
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
    muteButton.setBounds (header.removeFromLeft (72).reduced (2, 6));
    header.removeFromLeft (8);
    bpmReadout.setBounds (header.removeFromLeft (108).reduced (0, 8));
    bpmSlider.setBounds (header.removeFromLeft (150).reduced (2, 10));
    sourceLabel.setBounds (header.removeFromLeft (78).reduced (2, 8));
    header.removeFromLeft (4);
    autoModeButton.setBounds (header.removeFromLeft (52).reduced (1, 8));
    midiModeButton.setBounds (header.removeFromLeft (50).reduced (1, 8));
    patModeButton.setBounds (header.removeFromLeft (46).reduced (1, 8));
    aboutButton.setBounds (header.removeFromRight (72).reduced (2, 6));
    outsButton.setBounds (header.removeFromRight (68).reduced (2, 6));
    if (outputLegend != nullptr && outputLegend->isVisible())
        outputLegend->setBounds (getLocalBounds());

    auto tools = r.removeFromTop (46).reduced (10, 8);
    genreBox.setBounds (tools.removeFromLeft (148).reduced (2, 0));
    sectionBox.setBounds (tools.removeFromLeft (112).reduced (2, 0));
    presetBox.setBounds (tools.removeFromLeft (176).reduced (2, 0));
    kitBox.setBounds (tools.removeFromLeft (156).reduced (2, 0));
    barsBox.setBounds (tools.removeFromLeft (70).reduced (2, 0));
    turnaroundBox.setBounds (tools.removeFromLeft (104).reduced (2, 0));
    fillBox.setBounds (tools.removeFromLeft (92).reduced (2, 0));
    fillStyleBox.setBounds (tools.removeFromLeft (118).reduced (2, 0));
    octaveBox.setBounds (tools.removeFromLeft (92).reduced (2, 0));
    tools.removeFromLeft (4);
    dragPattern->setBounds (tools.removeFromLeft (96).reduced (2, 0));
    dragLoop->setBounds (tools.removeFromLeft (86).reduced (2, 0));
    dragFill->setBounds (tools.removeFromLeft (82).reduced (2, 0));
    saveMidi.setBounds (tools.removeFromLeft (92).reduced (2, 0));

    auto body = r.reduced (10, 8);
    status.setBounds (body.removeFromBottom (16));

    const auto mode = processor.getUiFocusMode();
    int fxH = kFxHeight;
    int mixerH = kMixerHeight;
    int padsH = kPadsHeight;
    int gridH = 0;

    if (mode == UiFocusMode::NoteLaneMax)
    {
        mixerH = kMixerMinHeight;
        fxH = kFxMinHeight;
        gridH = juce::jmax (kGridMinHeight, body.getHeight() - fxH - mixerH - padsH - kSectionGap * 3);
    }
    else if (mode == UiFocusMode::MixerMax)
    {
        fxH = kFxMinHeight;
        gridH = kGridMinHeight;
        mixerH = juce::jmax (kMixerMinHeight, body.getHeight() - fxH - padsH - gridH - kSectionGap * 3);
    }
    else if (mode == UiFocusMode::FxRackMax)
    {
        mixerH = kMixerMinHeight;
        gridH = kGridMinHeight;
        fxH = juce::jmax (kFxMinHeight, body.getHeight() - mixerH - padsH - gridH - kSectionGap * 3);
    }

    fx->setBounds (body.removeFromBottom (fxH));
    body.removeFromBottom (kSectionGap);
    mixer->setBounds (body.removeFromBottom (mixerH));
    body.removeFromBottom (kSectionGap);
    pads->setBounds (body.removeFromBottom (padsH));
    body.removeFromBottom (kSectionGap);
    if (gridH > 0)
        grid->setBounds (body.removeFromBottom (juce::jmin (gridH, body.getHeight())));
    else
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

void DrumminatorEditor::showOutputLegend()
{
    if (outputLegend == nullptr)
    {
        outputLegend = std::make_unique<OutputLegendOverlay> (processor);
        outputLegend->onDismiss = [this] { hideOutputLegend(); };
        addChildComponent (*outputLegend);
    }
    outputLegend->refresh();
    outputLegend->setBounds (getLocalBounds());
    outputLegend->setVisible (true);
    outputLegend->toFront (true);
    outputLegend->grabKeyboardFocus();
}

void DrumminatorEditor::hideOutputLegend()
{
    if (outputLegend == nullptr)
        return;
    outputLegend->setVisible (false);
    grabKeyboardFocus();
}

bool DrumminatorEditor::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey && outputLegend != nullptr && outputLegend->isVisible())
    {
        hideOutputLegend();
        return true;
    }
    return false;
}

void DrumminatorEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    refresh();
}

void DrumminatorEditor::timerCallback()
{
    const auto sourceMode = processor.getSourceMode();
    autoModeButton.setToggleState (sourceMode == SourceMode::Auto, juce::dontSendNotification);
    midiModeButton.setToggleState (sourceMode == SourceMode::Midi, juce::dontSendNotification);
    patModeButton.setToggleState (sourceMode == SourceMode::Pattern, juce::dontSendNotification);
    const bool midiIn = sourceMode == SourceMode::Midi
                        || (sourceMode == SourceMode::Auto && processor.getMidiInActive());
    sourceLabel.setText (midiIn ? "MIDI IN" : "PATTERN", juce::dontSendNotification);
    sourceLabel.setColour (juce::Label::textColourId, midiIn ? drumminator::theme::amber()
                                                             : drumminator::theme::textDim());
    muteButton.setToggleState (processor.getMasterMute(), juce::dontSendNotification);
    if (grid) grid->refresh();
    if (mixer) mixer->refresh();
    if (fx) fx->refresh();
}

void DrumminatorEditor::parentHierarchyChanged() { scheduleWindowRecovery(); }
void DrumminatorEditor::visibilityChanged()
{
    if (isShowing())
        scheduleWindowRecovery();
}

void DrumminatorEditor::scheduleWindowRecovery()
{
    if (recoveringWindow || recoveryScheduled || ! isShowing() || getPeer() == nullptr)
        return;

    recoveryScheduled = true;
    juce::Component::SafePointer<DrumminatorEditor> safe (this);
    juce::MessageManager::callAsync ([safe]
    {
        if (safe != nullptr)
            safe->recoverWindowIfNeeded();
    });
    juce::Timer::callAfterDelay (250, [safe]
    {
        if (safe != nullptr)
            safe->recoverWindowIfNeeded();
    });
    juce::Timer::callAfterDelay (700, [safe]
    {
        if (safe == nullptr)
            return;
        safe->recoverWindowIfNeeded();
        safe->recoveryScheduled = false;
    });
}

void DrumminatorEditor::recoverWindowIfNeeded()
{
    if (recoveringWindow || ! isShowing() || getPeer() == nullptr)
        return;

    const juce::ScopedValueSetter<bool> guard (recoveringWindow, true);
    drumminator::recoverTopLevelWindow (*this,
                                       { kEditorMinWidth, kEditorMinHeight },
                                       0.f,
                                       [this] (int width, int height, int minWidth, int minHeight)
                                       {
                                           setResizeLimits (minWidth, minHeight, kEditorMaxWidth, kEditorMaxHeight);
                                           setSize (width, height);
                                       });
}

juce::AudioProcessorEditor* createDrumminatorEditor (DrumminatorProcessor& p)
{
    return new DrumminatorEditor (p);
}
