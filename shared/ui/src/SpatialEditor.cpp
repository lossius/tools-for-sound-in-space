// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file SpatialEditor.cpp
    @brief Layout, scaling, controls and file dialogs of the plugin window. */

#include "tlos/SpatialEditor.h"
#include "tlos/Parameters.h"

namespace tlos
{

namespace
{
constexpr int kMargin = 24;                       ///< Outer margin of the window.
constexpr int kHeaderHeight = 34;                 ///< Height of the header.
constexpr int kColumnX = kMargin + SpatialEditor::kPadSize + 12;  ///< Left edge of the column of cards.
constexpr int kColumnWidth = SpatialEditor::kBaseWidth - kColumnX - kMargin;  ///< Width of the column.
constexpr int kPadTop = kMargin + kHeaderHeight + 12;     ///< Top edge of the pad and the column.
}

SpatialEditor::SpatialEditor (SpatialProcessor& p, std::unique_ptr<FieldComponent> padComponent, const juce::String& overlayItemName)
    : AudioProcessorEditor (&p), owner (p), field (std::move (padComponent)), overlayName (overlayItemName),
      sourceCount (*p.getValueTreeState().getParameter (params::kNumSourcesId)),
      speakerCount (*p.getValueTreeState().getParameter (params::kNumSpeakersId)),
      selectionPanel (p, *field),
      settingsContent (p)
{
    addAndMakeVisible (content);
    content.onPaint = [this] (juce::Graphics& g) { paintContent (g); };
    content.addAndMakeVisible (*field);

    // What the plugin calls its outputs ("speaker", or for example "microphone").
    const auto noun = owner.getOutputNoun().toLowerCase();

    // The header over the pad.
    showButton.setTooltip ("Choose what the pad shows");
    showButton.onClick = [this]
    {
        auto menu = createShowMenu();
        menu.setLookAndFeel (&getLookAndFeel());
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (showButton),
                            [safe = juce::Component::SafePointer<SpatialEditor> (this)] (int item)
                            {
                                if (safe != nullptr && item > 0)
                                    safe->chooseShowItem (item);
                            });
    };
    content.addAndMakeVisible (showButton);

    coordinates.addItem ("x, y", 1);
    coordinates.addItem ("Polar", 2);
    setHelpTitle (coordinates, "Coordinates");
    coordinates.setTooltip ("How positions are shown and typed: x and y in metres, or azimuth (counter-clockwise from the front) and distance");
    coordinates.onChange = [this]
    {
        owner.setCoordinateMode (coordinates.getSelectedId() == 2 ? SpatialProcessor::CoordinateMode::Polar
                                                                  : SpatialProcessor::CoordinateMode::Cartesian);
        field->refresh();
        syncControls();
    };
    content.addAndMakeVisible (coordinates);

    groupButton.getProperties().set ("flat", true);
    groupButton.setTooltip ("Group the selected sources, so that they move together (G)");
    groupButton.onClick = [this] { field->groupSelection(); syncControls(); };
    content.addAndMakeVisible (groupButton);

    ungroupButton.getProperties().set ("flat", true);
    ungroupButton.setTooltip ("Dissolve the groups of the selected sources (Cmd+Shift+G)");
    ungroupButton.onClick = [this] { field->ungroupSelection(); syncControls(); };
    content.addAndMakeVisible (ungroupButton);

    zoomInButton.setTooltip ("Zoom in on the pad");
    focusButton.setTooltip ("Show the area that contains the speakers");
    focusButton.onClick = [this] { field->focus(); syncControls(); };
    content.addAndMakeVisible (focusButton);
    zoomInButton.onClick = [this] { field->zoomIn(); syncControls(); };
    content.addAndMakeVisible (zoomInButton);

    zoomOutButton.setTooltip ("Zoom out, up to the entire area");
    zoomOutButton.onClick = [this] { field->zoomOut(); syncControls(); };
    content.addAndMakeVisible (zoomOutButton);

    // The bar over the column.
    channelLabel.setFont (uiFont (13.0f));
    channelLabel.setColour (juce::Label::textColourId, colours::muted);
    setHelpTitle (channelLabel, "Track channels");
    channelLabel.setTooltip ("The input and output channels of the track the plug-in is on. The host decides them.");
    content.addAndMakeVisible (channelLabel);

    oscButton.setTooltip ("OSC: the lamp shows whether it is on. Opens its settings.");
    oscButton.onClick = [this]
    {
        showSettingsWindow();
        if (settingsContent.getTabCount() > 0)
            settingsContent.setActiveTab (settingsContent.getTabCount() - 1);   // OSC is the last tab
    };
    content.addAndMakeVisible (oscButton);

    settingsButton.getProperties().set ("flat", true);
    settingsButton.setTooltip ("Open or close the settings window");
    settingsButton.onClick = [this] { toggleSettingsWindow(); };
    content.addAndMakeVisible (settingsButton);

    // The cards of the sources and the speakers: how many are in use, whether they can be moved, and a menu.
    for (auto* menu : { &sourceCount, &speakerCount })
    {
        menu->onCountChanged = [this] { owner.refreshLayout(); syncControls(); };
        content.addAndMakeVisible (menu);
    }
    sourceCount.setTitle ("Number of sources");
    speakerCount.setTitle ("Number of " + noun + "s");
    sourceCount.setTooltip ("How many of the track's input channels are sources. The others stay silent.");
    speakerCount.setTooltip ("How many of the track's output channels are " + noun + "s. The others get no signal.");

    const auto setUpMode = [this] (SegmentedSwitch& choice, const juce::String& what, std::function<void (bool)> apply)
    {
        choice.addItem ("Edit", 1);
        choice.addItem ("View", 2);
        setHelpTitle (choice, what.substring (0, 1).toUpperCase() + what.substring (1) + "s: Edit or View");
        choice.setTooltip ("Edit: the " + what + " positions can be moved in this window. View: they are locked.");
        choice.onChange = [this, &choice, apply]
        {
            apply (choice.getSelectedId() == 1);
            syncControls();
        };
        content.addAndMakeVisible (choice);
    };
    setUpMode (sourcesMode,  "source", [this] (bool e) { owner.setSourcesEditable (e); });
    setUpMode (speakersMode, noun,     [this] (bool e) { owner.setSpeakersEditable (e); });

    for (const auto kind : { io::Kind::Sources, io::Kind::Speakers })
    {
        auto& table = getTableButton (kind);
        table.getProperties().set ("flat", true);
        table.getProperties().set ("latched", true);   // lit while the table window is open
        table.setTooltip ("Open or close the table of the " + (kind == io::Kind::Sources ? juce::String ("sources") : owner.getOutputNoun().toLowerCase() + "s"));
        table.onClick = [this, kind] { toggleTableWindow (kind); };
        content.addAndMakeVisible (table);
    }

    for (const auto kind : { io::Kind::Sources, io::Kind::Speakers })
    {
        auto& button = getSetupButton (kind);
        const auto what = kind == io::Kind::Sources ? juce::String ("sources") : owner.getOutputNoun().toLowerCase() + "s";
        setHelpTitle (button, "Setup of the " + what);
        button.setTooltip ("The layout of the " + what + ". Choose a built-in or saved setup, or load and save your own. \"Custom\" means it has been changed since.");
        button.onClick = [this, kind] { showSetupMenu (kind, getSetupButton (kind)); };
        content.addAndMakeVisible (button);
    }

    // The Panning card. First the room: how far the pad reaches and where dragged sources and speakers stop (same for
    // every plugin).
    roomSlider.setRange (params::kMinRoomHalf, params::kMaxRoomHalf, 0.5);
    roomSlider.setSkewFactorFromMidPoint (20.0);
    roomSlider.textFromValueFunction = [] (double v) { return juce::String (v, 1) + " m"; };
    roomSlider.valueFromTextFunction = [] (const juce::String& text) { return text.getDoubleValue(); };
    roomSlider.setTooltip (owner.getPadSizeTooltip());
    roomSlider.setValue (owner.getRoomHalfExtent(), juce::dontSendNotification);
    roomSlider.onValueChange = [this]
    {
        if (! syncing)
        {
            owner.setRoomHalfExtent (roomSlider.getValue());
            field->refresh();
        }
    };
    addPanningDial (owner.getPadSizeCaption(), roomSlider);

    if (owner.usesOutsideRolloff())
    {
        outsideSlider.setTooltip ("Outside rolloff: the level drop in dB for each doubling of (1 + the distance in metres outside the edge of "
                                  "the speaker layout). 6 dB is the free-field value. 0 = the level stays constant outside the layout.");
        addPanningDial ("Outside rolloff", outsideSlider);
        if (auto* parameter = owner.getValueTreeState().getParameter (params::kOutsideRolloffId))
        {
            outsideAttachment = std::make_unique<juce::SliderParameterAttachment> (*parameter, outsideSlider, nullptr);
            outsideSlider.textFromValueFunction = [] (double v) { return juce::String (v, 1) + " dB"; };
            outsideSlider.valueFromTextFunction = [] (const juce::String& text) { return text.getDoubleValue(); };
            outsideSlider.updateText();
        }
    }

    // Virtual (imaginary) speakers: Auto finds them from the speaker layout, Manual lets the user place them
    // (double-click the pad to add or delete, drag to move; speakers must be set to Edit), Off uses the real speakers only.
    virtualModeBox.addItem ("Auto", (int) VirtualMode::Auto);
    virtualModeBox.addItem ("Manual", (int) VirtualMode::Manual);
    virtualModeBox.addItem ("Off", (int) VirtualMode::Off);
    virtualModeBox.setTitle ("Virtual speakers");
    virtualModeBox.setTooltip ("Auto: imaginary speakers are added where the layout needs them (open gaps, ring centre). "
                               "Manual: you place them (double-click the pad to add or delete, drag to move; speakers must be set to Edit). "
                               "Off: real speakers only.");
    virtualModeBox.onChange = [this]
    {
        if (! syncing)
        {
            owner.setVirtualMode ((VirtualMode) virtualModeBox.getSelectedId());
            field->refresh();
        }
    };
    virtualLabel.setFont (uiFont (11.0f));
    virtualLabel.setColour (juce::Label::textColourId, colours::muted);
    virtualLabel.setJustificationType (juce::Justification::centred);
    virtualLabel.setBorderSize ({});
    virtualLabel.setTooltip (virtualModeBox.getTooltip());
    setHelpTitle (virtualLabel, "Virtual speakers");
    content.addAndMakeVisible (virtualModeBox);
    content.addAndMakeVisible (virtualLabel);
    virtualModeBox.setVisible (owner.supportsVirtualSpeakers());
    virtualLabel.setVisible (owner.supportsVirtualSpeakers());

    content.addAndMakeVisible (selectionPanel);
    content.addAndMakeVisible (hints);          // over the pad, so after it

    hintsButton.setTooltip ("Hints for the mouse and the keys on the pad, and explanations of the controls. Click again to switch them off.");
    hintsButton.onClick = [this]
    {
        owner.setShowHints (! owner.getShowHints());
        syncControls();
    };
    content.addAndMakeVisible (hintsButton);

    authorLink.setFont (uiFont (11.0f), false, juce::Justification::centredLeft);
    authorLink.setColour (juce::HyperlinkButton::textColourId, colours::muted);
    content.addAndMakeVisible (authorLink);

    statusLabel.setFont (uiFont (12.0f));
    statusLabel.setColour (juce::Label::textColourId, colours::text);
    statusLabel.setBorderSize ({});
    content.addAndMakeVisible (statusLabel);

    content.addAndMakeVisible (helpOverlay);    // over everything, so last
    content.addMouseListener (&helpListener, true);

    field->onSelectionChanged = [this] { syncControls(); };
    field->onHintChanged = [this] { updateHints(); };

    sendLookAndFeelChange(); // controls that made their parts before they had a parent take the shared look now

    // Scalable GUI: the base size is the minimum, the aspect ratio is fixed.
    setResizable (true, true);
    setResizeLimits (kBaseWidth, kBaseHeight, kBaseWidth * kMaxScale, kBaseHeight * kMaxScale);
    getConstrainer()->setFixedAspectRatio ((double) kBaseWidth / (double) kBaseHeight);

    const int savedWidth = juce::jlimit (kBaseWidth, kBaseWidth * kMaxScale, owner.getEditorWidth() > 0 ? owner.getEditorWidth() : kBaseWidth);
    setSize (savedWidth, juce::roundToInt ((double) savedWidth * kBaseHeight / kBaseWidth));
    sizeIsRestored = true;

    syncControls();
    startTimerHz (10);
}

SpatialEditor::~SpatialEditor()
{
    owner.stopTestSignal();   // nobody would see that it is on
    stopTimer();
    content.removeMouseListener (&helpListener);
    sourcesTableWindow.reset();
    speakersTableWindow.reset();
    settingsWindow.reset();
}

PositionTableWindow* SpatialEditor::getTableWindow (io::Kind kind) noexcept
{
    return (kind == io::Kind::Sources ? sourcesTableWindow : speakersTableWindow).get();
}

void SpatialEditor::toggleTableWindow (io::Kind kind)
{
    if (auto* window = getTableWindow (kind); window != nullptr && window->isVisible())
        window->setVisible (false);
    else
        showTableWindow (kind);
}

PositionTableWindow& SpatialEditor::showTableWindow (io::Kind kind)
{
    auto& window = kind == io::Kind::Sources ? sourcesTableWindow : speakersTableWindow;
    if (window == nullptr)
    {
        window = std::make_unique<PositionTableWindow> (owner, kind);
        window->getContent().onSetupMenu = [this, kind] (juce::Component& button) { showSetupMenu (kind, button); };
    }

    window->show (this);
    return *window;
}

void SpatialEditor::addPanningDial (const juce::String& caption, juce::Slider& slider)
{
    dials.push_back (std::make_unique<Dial> (slider, caption));
    setHelpTitle (slider, caption);
    setHelpTitle (*dials.back(), caption);
    content.addAndMakeVisible (*dials.back());
    layoutContent();
}

void SpatialEditor::addPanningButton (juce::Button& button)
{
    panningButton = &button;
    content.addAndMakeVisible (button);
    layoutContent();
}

void SpatialEditor::addPanningControl (juce::Component& control)
{
    panningButton = &control;
    content.addAndMakeVisible (control);
    layoutContent();
}

juce::PopupMenu SpatialEditor::createShowMenu() const
{
    juce::PopupMenu menu;
    if (overlayName.isNotEmpty())
        menu.addItem (showOverlay, overlayName, true, field->getShowOverlay());
    menu.addItem (showLinks, "Links", true, field->getShowLinks());
    menu.addSeparator();
    menu.addItem (showSourceLevels, "Source levels", true, field->getShowSourceLevels());
    menu.addItem (showSpeakerLevels, owner.getOutputNoun() + " levels", true, field->getShowSpeakerLevels());
    return menu;
}

void SpatialEditor::chooseShowItem (int item)
{
    if (item == showOverlay)
        field->setShowOverlay (! field->getShowOverlay());
    else if (item == showLinks)
        field->setShowLinks (! field->getShowLinks());
    else if (item == showSpeakerLevels)
        field->setShowSpeakerLevels (! field->getShowSpeakerLevels());
    else if (item == showSourceLevels)
        field->setShowSourceLevels (! field->getShowSourceLevels());
}

void SpatialEditor::syncControls()
{
    const juce::ScopedValueSetter<bool> guard (syncing, true);

    for (const auto kind : { io::Kind::Sources, io::Kind::Speakers })
    {
        const auto* window = getTableWindow (kind);
        getTableButton (kind).setToggleState (window != nullptr && window->isVisible(), juce::dontSendNotification);
        getSetupButton (kind).setButtonText (owner.getSetupName (kind == io::Kind::Speakers));
    }

    const int channelsIn  = std::min (owner.getTotalNumInputChannels(),  tlos::kMaxChannels);
    const int channelsOut = std::min (owner.getTotalNumOutputChannels(), tlos::kMaxChannels);

    sourceCount.sync (owner.getActiveSources(), channelsIn);
    speakerCount.sync (owner.getActiveSpeakers(), channelsOut);
    channelLabel.setText (juce::String (channelsIn) + " in " + juce::String (juce::CharPointer_UTF8 ("\xc2\xb7")) + " "
                              + juce::String (channelsOut) + " out",
                          juce::dontSendNotification);

    const bool editSources = owner.canEditSources(), editSpeakers = owner.canEditSpeakers();
    sourcesMode.setSelectedId (editSources ? 1 : 2, juce::dontSendNotification);
    speakersMode.setSelectedId (editSpeakers ? 1 : 2, juce::dontSendNotification);
    coordinates.setSelectedId (owner.getCoordinateMode() == SpatialProcessor::CoordinateMode::Polar ? 2 : 1, juce::dontSendNotification);

    if (! juce::approximatelyEqual (roomSlider.getValue(), owner.getRoomHalfExtent()) && ! roomSlider.isMouseButtonDown())
        roomSlider.setValue (owner.getRoomHalfExtent(), juce::dontSendNotification);
    if (virtualModeBox.getSelectedId() != (int) owner.getVirtualMode())
        virtualModeBox.setSelectedId ((int) owner.getVirtualMode(), juce::dontSendNotification);

    const auto osc = owner.getOscSettings();
    oscButton.setLit (osc.receive || osc.send);

    settingsContent.refresh();
    zoomInButton.setEnabled (field->canZoomIn());
    zoomOutButton.setEnabled (field->canZoomOut());
    focusButton.setEnabled (field->canFocus());
    groupButton.setEnabled (field->canGroupSelection());
    ungroupButton.setEnabled (field->canUngroupSelection());

    const bool showingStatus = statusText.isNotEmpty() && juce::Time::getMillisecondCounter() < statusUntil;
    statusLabel.setText (showingStatus ? statusText : juce::String(), juce::dontSendNotification);
    hintsButton.setLit (owner.getShowHints());
    if (! owner.getShowHints())
        helpOverlay.clear();
    selectionPanel.refresh();
    updateHints();
}

void SpatialEditor::updateHints()
{
    const auto hint = field->getHint();
    hints.setHint (hint);
    hints.setExpanded (owner.getShowHints());

    // The field sits in the lower left corner of the pad; the switch stays where it is while the field grows upwards.
    constexpr int left = kMargin + 8, bottom = kPadTop + kPadSize - 8;
    const int height = std::min (hints.getPreferredHeight(), kPadSize - 16);
    hints.setBounds (left, bottom - height, hints.isExpanded() ? HintsPane::kWidth : HintsPane::kCollapsedWidth, height);
    hintsButton.setBounds (left + 4, bottom - HintsPane::kToggleRow + 4, HintsPane::kCollapsedWidth - 8, HintsPane::kToggleRow - 8);
}

void SpatialEditor::explain (juce::Component& component, juce::Point<int> position)
{
    const auto help = findHelp (component, position, &content);
    if (! owner.getShowHints() || help.component == nullptr)
    {
        helpOverlay.clear();
        return;
    }

    // Beside the column of cards: left of it, level with the control. Over the pad's header: under the control.
    const auto control = content.getLocalArea (help.component, help.area);
    constexpr int width = HelpOverlay::kWidth, besideColumn = kColumnX - 12 - width;
    const int height = HelpOverlay::cardHeight (help.text);

    juce::Rectangle<int> card;
    auto arrow = HelpOverlay::Arrow::None;
    if (control.getX() >= kColumnX - 4 && control.getY() >= kPadTop)
    {
        card = { besideColumn, juce::jlimit (kPadTop, kPadTop + kPadSize - height, control.getCentreY() - height / 2), width, height };
        arrow = HelpOverlay::Arrow::Right;
    }
    else if (control.getX() >= kColumnX - 4)
    {
        card = { besideColumn, kPadTop, width, height };     // the bar over the column: nothing under it may be covered
    }
    else
    {
        card = { juce::jlimit (kMargin, kBaseWidth - kMargin - width, control.getCentreX() - width / 2), control.getBottom() + 10, width, height };
        arrow = HelpOverlay::Arrow::Top;
    }

    helpOverlay.show (control, card, arrow, help.title, help.text);
}

void SpatialEditor::hideExplanation()
{
    explanationDue = false;
    helpOverlay.clear();
}

void SpatialEditor::restOn (const juce::MouseEvent& e)
{
    auto* component = e.eventComponent;
    const auto help = component != nullptr ? findHelp (*component, e.getPosition(), &content) : Help();
    if (help.component == nullptr)
    {
        restingOn = nullptr;
        hideExplanation();
        return;
    }

    restingPosition = help.component->getLocalPoint (component, e.getPosition());
    if (help.component == restingOn.getComponent() && help.area == restingArea)
        return;

    hideExplanation();
    restingOn = help.component;
    restingArea = help.area;
    restingSince = juce::Time::getMillisecondCounter();
    explanationDue = true;
}

void SpatialEditor::explainWhenRested()
{
    if (explanationDue && restingOn != nullptr && juce::Time::getMillisecondCounter() - restingSince >= (juce::uint32) kHelpDelayMs)
    {
        explanationDue = false;
        explain (*restingOn, restingPosition);
    }
}

void SpatialEditor::HelpListener::mouseExit (const juce::MouseEvent& e)
{
    // Moving between the parts of one control is not leaving it.
    if (auto* resting = editor.restingOn.getComponent(); resting != nullptr && resting->getLocalBounds().contains (e.getEventRelativeTo (resting).getPosition()))
        return;

    editor.restingOn = nullptr;
    editor.hideExplanation();
}

void SpatialEditor::HelpListener::mouseDown (const juce::MouseEvent&)
{
    editor.hideExplanation();
}

SettingsWindow& SpatialEditor::showSettingsWindow()
{
    if (settingsWindow == nullptr)
        settingsWindow = std::make_unique<SettingsWindow> (owner.getName() + " - Settings", settingsContent);

    settingsWindow->show (this);
    return *settingsWindow;
}

void SpatialEditor::toggleSettingsWindow()
{
    if (settingsWindow != nullptr && settingsWindow->isVisible())
        settingsWindow->setVisible (false);
    else
        showSettingsWindow();
}

void SpatialEditor::showStatus (const juce::String& text)
{
    statusText = text;
    statusUntil = juce::Time::getMillisecondCounter() + 5000;
    syncControls();
}

juce::Result SpatialEditor::exportPositionsTo (io::Kind kind, const juce::File& file)
{
    const auto result = io::save (owner, kind, file);
    if (result.wasOk())
    {
        const int n = kind == io::Kind::Sources ? owner.getActiveSources() : owner.getActiveSpeakers();
        showStatus ("Exported " + juce::String (n) + " " + io::describe (kind) + (n == 1 ? " position" : " positions"));
    }
    return result;
}

juce::Result SpatialEditor::importPositionsFrom (io::Kind kind, const juce::File& file)
{
    io::ImportReport report;
    const auto result = io::load (owner, kind, file, report);
    if (result.wasOk())
    {
        auto text = "Imported " + juce::String (report.applied) + " " + io::describe (kind)
                  + (report.applied == 1 ? " position" : " positions");
        if (report.speakersSetTo > 0)
            text << ", Number of Speakers set to " << report.speakersSetTo;
        else if (kind == io::Kind::Speakers)
            text << " (track has " << report.trackOutputs << (report.trackOutputs == 1 ? " output" : " outputs")
                 << "; count unchanged)";
        else if (report.inUse < report.applied)
            text << " (" << report.inUse << " in use)";
        if (report.spreadApplied > 0)
            text << ", spread for " << report.spreadApplied;
        if (report.calibrationApplied > 0)
            text << ", trim/mute/solo/exclude for " << report.calibrationApplied;
        if (report.groupCount > 0)
            text << ", " << report.groupCount << (report.groupCount == 1 ? " group" : " groups");
        if (report.virtualMode && owner.supportsVirtualSpeakers())
        {
            switch (*report.virtualMode)
            {
                case VirtualMode::Auto:   text << ", virtual speakers: auto"; break;
                case VirtualMode::Off:    text << ", virtual speakers: off"; break;
                case VirtualMode::Manual: text << ", " << report.virtualCount << " virtual " << (report.virtualCount == 1 ? "speaker" : "speakers"); break;
            }
        }
        if (report.clamped > 0)
            text << ", " << report.clamped << " clamped";
        if (report.skipped > 0)
            text << ", " << report.skipped << " skipped";
        showStatus (text);
    }
    return result;
}

namespace
{
/** @return Where a file dialog starts: the folder of the user's setups of that kind, else the Documents folder. */
juce::File dialogDirectory (const SpatialProcessor& processor, io::Kind kind)
{
    const auto folder = processor.getSetupFolder (kind == io::Kind::Speakers);
    return folder.isDirectory() ? folder : juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
}
}

void SpatialEditor::chooseFileAndExport (io::Kind kind)
{
    const auto name = io::describe (kind);
    owner.getSetupFolder (kind == io::Kind::Speakers).createDirectory(); // created when something is first saved
    fileChooser = std::make_unique<juce::FileChooser> ("Save " + name + " setup",
                                                       dialogDirectory (owner, kind).getChildFile (owner.getName() + "-" + name + "s.xml"),
                                                       "*.xml", true, false, this);

    const auto flags = juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                     | juce::FileBrowserComponent::warnAboutOverwriting;

    fileChooser->launchAsync (flags, [safe = juce::Component::SafePointer<SpatialEditor> (this), kind] (const juce::FileChooser& chooser)
    {
        auto file = chooser.getResult();
        if (safe == nullptr || file == juce::File())
            return;

        if (! file.hasFileExtension ("xml"))
            file = file.withFileExtension ("xml");

        const auto result = safe->exportPositionsTo (kind, file);
        if (result.failed())
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Save failed", result.getErrorMessage());
    });
}

void SpatialEditor::chooseFileAndImport (io::Kind kind)
{
    const auto name = io::describe (kind);
    fileChooser = std::make_unique<juce::FileChooser> ("Load " + name + " setup", dialogDirectory (owner, kind), "*.xml", true, false, this);

    const auto flags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;

    fileChooser->launchAsync (flags, [safe = juce::Component::SafePointer<SpatialEditor> (this), kind] (const juce::FileChooser& chooser)
    {
        const auto file = chooser.getResult();
        if (safe == nullptr || file == juce::File())
            return;

        const auto result = safe->importPositionsFrom (kind, file);
        if (result.failed())
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Load failed", result.getErrorMessage());
    });
}

void SpatialEditor::paint (juce::Graphics& g)
{
    g.fillAll (colours::background);
}

void SpatialEditor::paintContent (juce::Graphics& g)
{
    g.setColour (colours::text);
    g.setFont (uiFont (22.0f, true));
    g.drawText (owner.getName(), juce::Rectangle<int> (kMargin, kMargin, 200, kHeaderHeight), juce::Justification::centredLeft);

    // The surfaces behind the header groups and the bar over the column.
    g.setColour (colours::inset);
    for (auto area : { showButton.getBounds(), groupButton.getBounds().getUnion (ungroupButton.getBounds()),
                       zoomOutButton.getBounds().getUnion (zoomInButton.getBounds()) })   // the Focus button lies between them
        g.fillRoundedRectangle (area.expanded (2).toFloat(), 8.0f);
    g.fillRoundedRectangle (juce::Rectangle<int> (kColumnX, kMargin, kColumnWidth, kHeaderHeight).toFloat(), 8.0f);

    const auto card = [&] (juce::Rectangle<int> area, const juce::String& title)
    {
        g.setColour (colours::panel);
        g.fillRoundedRectangle (area.toFloat(), 12.0f);
        g.setColour (colours::muted);
        g.setFont (uiFont (12.0f).withExtraKerningFactor (0.12f));
        g.drawText (title.toUpperCase(), area.reduced (12).removeFromTop (18), juce::Justification::centredLeft);
    };
    card (sourcesCard, "Sources");
    card (speakersCard, owner.getOutputNoun() + "s");
    card (panningCard, owner.usesOutsideRolloff() ? juce::String ("Panning") : owner.getDisplaySectionTitle());

    // The setup buttons look like fields that open.
    g.setColour (colours::inset);
    for (auto area : { sourcesSetup.getBounds(), speakersSetup.getBounds() })
        g.fillRoundedRectangle (area.toFloat(), 8.0f);
}

void SpatialEditor::resized()
{
    // Uniform scale; if the host ignores the aspect ratio the content is centred.
    scale = std::min ((float) getWidth() / (float) kBaseWidth, (float) getHeight() / (float) kBaseHeight);
    const float dx = ((float) getWidth()  - (float) kBaseWidth  * scale) * 0.5f;
    const float dy = ((float) getHeight() - (float) kBaseHeight * scale) * 0.5f;

    content.setBounds (0, 0, kBaseWidth, kBaseHeight);
    content.setTransform (juce::AffineTransform::scale (scale).translated (dx, dy));
    layoutContent();

    if (sizeIsRestored) // not while the constructor sets the initial size
        owner.setEditorWidth (getWidth());
}

void SpatialEditor::layoutContent()
{
    constexpr int padTop = kPadTop;
    field->setBounds (kMargin, padTop, kPadSize, kPadSize);

    // The header over the pad: groups of buttons that end at the pad's right edge.
    auto header = juce::Rectangle<int> (kMargin, kMargin, kPadSize, kHeaderHeight);
    const auto group = [&] (int width) { auto area = header.removeFromRight (width + 4).reduced (2); header.removeFromRight (12); return area; };
    {
        auto zoom = group (102);
        zoomOutButton.setBounds (zoom.removeFromLeft (34));
        focusButton.setBounds (zoom.removeFromLeft (34));
        zoomInButton.setBounds (zoom);
        auto groups = group (134);
        groupButton.setBounds (groups.removeFromLeft (60));
        ungroupButton.setBounds (groups);
        coordinates.setBounds (header.removeFromRight (120));
        header.removeFromRight (12);
        showButton.setBounds (group (76));
    }

    // The bar over the column.
    auto bar = juce::Rectangle<int> (kColumnX, kMargin, kColumnWidth, kHeaderHeight).reduced (2);
    settingsButton.setBounds (bar.removeFromRight (80));
    oscButton.setBounds (bar.removeFromRight (66));
    channelLabel.setBounds (bar.withTrimmedLeft (6));

    // The cards.
    auto column = juce::Rectangle<int> (kColumnX, padTop, kColumnWidth, kPadSize);
    const auto takeCard = [&] (int height) { auto area = column.removeFromTop (height); column.removeFromTop (8); return area; };
    const auto layoutKind = [] (juce::Rectangle<int> card, juce::Component& table, juce::Component& setup, juce::Component& count, juce::Component& mode)
    {
        auto header = juce::Rectangle<int> (card.getX() + 12, card.getY() + 8, card.getWidth() - 24, 24);   // the Table button at the right
        table.setBounds (header.removeFromRight (50));
        setup.setBounds (card.getX() + 12, card.getY() + 34, card.getWidth() - 24, 26);
        auto row = juce::Rectangle<int> (card.getX() + 12, card.getY() + 66, card.getWidth() - 24, SegmentedSwitch::kHeight);
        count.setBounds (row.removeFromLeft (96));
        mode.setBounds (row.removeFromRight (112));
    };
    sourcesCard = takeCard (106);
    layoutKind (sourcesCard, sourcesTable, sourcesSetup, sourceCount, sourcesMode);
    speakersCard = takeCard (106);
    layoutKind (speakersCard, speakersTable, speakersSetup, speakerCount, speakersMode);

    panningCard = takeCard (12 + 18 + 8 + Dial::kHeight + 12 + (panningButton != nullptr ? 40 : 0));
    auto row = juce::Rectangle<int> (panningCard.getX() + 12, panningCard.getY() + 38, panningCard.getWidth() - 24, Dial::kHeight);
    for (auto& dial : dials)
        dial->setBounds (row.removeFromLeft (Dial::kWidth));
    auto menu = row.removeFromRight (std::min (104, row.getWidth()));
    virtualModeBox.setBounds (menu.withSizeKeepingCentre (menu.getWidth(), 32).translated (0, -12));
    virtualLabel.setBounds (menu.getX(), row.getBottom() - 15, menu.getWidth(), 14);
    if (panningButton != nullptr)
        panningButton->setBounds (panningCard.getX() + 12, row.getBottom() + 8, panningCard.getWidth() - 24, 32);

    selectionPanel.setBounds (column);

    // Under the pad: the author's link, and beside it the messages.
    constexpr int bottom = padTop + kPadSize + 6;
    authorLink.setBounds (kMargin, bottom, 84, 20);
    statusLabel.setBounds (authorLink.getRight() + 16, bottom, kBaseWidth - kMargin - authorLink.getRight() - 16, 20);
    helpOverlay.setBounds (content.getLocalBounds());
    updateHints();
    content.repaint();
}
}
