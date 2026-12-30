// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file SpatialEditor.h
    @brief The plugin window shared by all plugins: the header, the pad and the column of cards (docs/design/GUI.md). */

#pragma once

#include "tlos/Controls.h"
#include "tlos/FieldComponent.h"
#include "tlos/Help.h"
#include "tlos/Hints.h"
#include "tlos/SelectionPanel.h"
#include "tlos/IconButton.h"
#include "tlos/LookAndFeel.h"
#include "tlos/SettingsWindow.h"
#include "tlos/SpatialProcessor.h"
#include "tlos/PositionIO.h"
#include "tlos/PositionTableWindow.h"

namespace tlos
{

/** The editor window of every plugin in this repository, so that they all look and work alike.

    All controls live in a child component laid out at the base size (kBaseWidth x kBaseHeight) and
    scaled uniformly with the window, which has a fixed aspect ratio. A header runs along the top: the plugin's name and the
    controls of the pad over the pad (Show menu, coordinates, groups, zoom), and over the column the channel count, OSC and
    Settings. Below are the square pad and, in the column, the cards Sources, Speakers, Panning and Selection (the values of what is selected, changed by dragging). The Hints switch, in the lower left corner of the pad, expands a field with the gestures and turns on the cards that explain the controls. Everything that is
    set once and then left alone (reset of the layout, OSC) is in the settings window (SettingsContent).

    A plugin derives from this class and passes its own FieldComponent (which draws what is specific to
    its panning method) and the text of the item of the Show menu that shows or hides that drawing. It adds its own dials to the
    Panning card with addPanningDial(). */
class SpatialEditor : public juce::AudioProcessorEditor,
                      private juce::Timer
{
public:
    /** Creates the editor for `processor` and restores the saved window size.
        @param processor            The processor the editor belongs to.
        @param padComponent         The pad, usually a subclass of FieldComponent; the editor owns it.
        @param overlayName          The item of the Show menu for FieldComponent::setShowOverlay() (for example
                                    "Triangles"), or empty for none. */
    SpatialEditor (SpatialProcessor& processor, std::unique_ptr<FieldComponent> padComponent, const juce::String& overlayName);

    /** Stops the timer and detaches from the parameters. */
    ~SpatialEditor() override;

    /** The GUI is laid out at this size and scaled uniformly (with a fixed aspect ratio) when the
        window is resized. The base size is also the smallest allowed size. */
    static constexpr int kBaseWidth = 1100;  ///< Width in pixels at scale 1.
    static constexpr int kBaseHeight = 800;  ///< Height in pixels at scale 1.
    static constexpr int kMaxScale = 3;      ///< The window can grow to this multiple of the base size.
    static constexpr int kPadSize = 700;     ///< Side of the pad in pixels at scale 1.
    static constexpr int kHelpDelayMs = 600; ///< How long the mouse rests on a control before its card appears.

    /** The items of the Show menu. */
    enum ShowItem
    {
        showOverlay = 1,  ///< The plugin's own overlay.
        showLinks,        ///< The links from sources to speakers.
        showSourceLevels, ///< The level rings of the sources.
        showSpeakerLevels ///< The level rings of the speakers.
    };

    /** Fills the background. */
    void paint (juce::Graphics&) override;

    /** Applies the scale transform to the content and remembers the window width. */
    void resized() override;

    /** Current display scale (1.0 at the base size). */
    float getScale() const noexcept { return scale; }

    /// @name Access to the controls (used by the tests)
    /// @{
    FieldComponent& getField() noexcept { return *field; }                             ///< The pad.
    juce::ComboBox& getSourceCountBox() noexcept { return sourceCount; }               ///< Menu of the number of sources.
    juce::ComboBox& getSpeakerCountBox() noexcept { return speakerCount; }             ///< Menu of the number of speakers.
    SegmentedSwitch& getSourcesModeSwitch() noexcept { return sourcesMode; }           ///< Edit/View for sources.
    SegmentedSwitch& getSpeakersModeSwitch() noexcept { return speakersMode; }         ///< Edit/View for speakers.
    SegmentedSwitch& getCoordinateSwitch() noexcept { return coordinates; }            ///< x, y / Polar.
    MenuButton& getShowButton() noexcept { return showButton; }                        ///< "Show".
    juce::TextButton& getSettingsButton() noexcept { return settingsButton; }          ///< "Settings" (opens the settings window).
    LampButton& getOscButton() noexcept { return oscButton; }                          ///< "OSC", with its lamp.
    SettingsContent& getSettingsContent() noexcept { return settingsContent; }         ///< What the settings window shows.
    juce::ComboBox& getVirtualModeBox() noexcept { return virtualModeBox; }            ///< Auto/Manual/Off menu.
    juce::Slider& getRoomSlider() noexcept { return roomSlider; }                      ///< Room (pad) size dial.
    juce::Slider& getOutsideSlider() noexcept { return outsideSlider; }                ///< Outside rolloff dial.
    juce::TextButton& getResetButton() noexcept { return settingsContent.getResetButton(); }  ///< "Reset layout" (in the settings window).
    juce::TextButton& getZoomInButton() noexcept { return zoomInButton; }              ///< "Zoom In".
    juce::TextButton& getZoomOutButton() noexcept { return zoomOutButton; }            ///< "Zoom Out".
    juce::TextButton& getFocusButton() noexcept { return focusButton; }                ///< "Focus".
    juce::TextButton& getGroupButton() noexcept { return groupButton; }                ///< "Group".
    juce::TextButton& getUngroupButton() noexcept { return ungroupButton; }            ///< "Ungroup".
    juce::TextButton& getTableButton (io::Kind kind) noexcept { return kind == io::Kind::Sources ? sourcesTable : speakersTable; }       ///< "Table" of a card.
    HintsPane& getHintsPane() noexcept { return hints; }                               ///< The Hints field in the pad.
    const HelpOverlay& getHelpOverlay() const noexcept { return helpOverlay; }         ///< The card that explains a control.
    juce::Label& getStatusLabel() noexcept { return statusLabel; }                     ///< The messages under the pad.
    SelectionPanel& getSelectionPanel() noexcept { return selectionPanel; }            ///< The Selection card.
    LampButton& getHintsButton() noexcept { return hintsButton; }                      ///< The switch for the hints overlay.
    juce::HyperlinkButton& getAuthorLink() noexcept { return authorLink; }              ///< The link to the author at the bottom right.
    /// @}

    /** Shows the card that explains what is at `position` in `component`, at once (the mouse does so after a short rest). Nothing is shown with Hints off.
        @param component  A control of the window. @param position  In its coordinates. */
    void explain (juce::Component& component, juce::Point<int> position);
    /** As above, for the middle of the control. @param component  A control of the window. */
    void explain (juce::Component& component) { explain (component, component.getLocalBounds().getCentre()); }

    /** Takes the card away. */
    void hideExplanation();

    /** @return The menu of the Show button, with ticks for what is shown. */
    juce::PopupMenu createShowMenu() const;

    /** Switches an item of the Show menu. @param item  A ShowItem. */
    void chooseShowItem (int item);

    /** @return The menu of the setup button of a card: the built-in setups, the user's own, load and save. @param kind  Which card. */
    juce::PopupMenu createSetupMenu (io::Kind kind);

    /** Does what an item of a setup menu says. @param kind  Which card. @param item  An item ID of createSetupMenu(). */
    void chooseSetupItem (io::Kind kind, int item);

    /** Opens the setup menu at a button (of a card or a table window). @param kind  Sources or speakers. @param button  Where. */
    void showSetupMenu (io::Kind kind, juce::Component& button);

    /** @return The setup button of a card. @param kind  Which card. */
    MenuButton& getSetupButton (io::Kind kind) noexcept { return kind == io::Kind::Sources ? sourcesSetup : speakersSetup; }

    /** Writes / reads a positions file and shows the outcome in the status text. The buttons call
        these after the user has chosen a file; failures are returned, not shown in a dialog. */
    juce::Result exportPositionsTo (io::Kind kind, const juce::File& file);
    /** @copydoc exportPositionsTo() */
    juce::Result importPositionsFrom (io::Kind kind, const juce::File& file);

    /** Opens (or brings to the front) the window with the table of source or speaker positions.
        @return The window, which is owned by the editor and closed with it. */
    PositionTableWindow& showTableWindow (io::Kind kind);

    /** What "Table..." in a card menu does: closes (hides) the window of that kind if it is open, otherwise opens it. */
    void toggleTableWindow (io::Kind kind);

    /** @return The table window of that kind, or nullptr if it has not been opened yet. */
    PositionTableWindow* getTableWindow (io::Kind kind) noexcept;

    /** Re-reads the parameters and channel counts into the controls (also called by a timer). */
    void syncControls();

    /** Opens (or brings to the front) the settings window.
        @return The window, which is owned by the editor and closed with it. */
    SettingsWindow& showSettingsWindow();

    /** What the Settings button does: closes (hides) the window if it is open, otherwise opens it. */
    void toggleSettingsWindow();

    /** @return The settings window, or nullptr if it has not been opened yet. */
    SettingsWindow* getSettingsWindow() noexcept { return settingsWindow.get(); }

protected:
    /** Adds a dial of the plugin's own to the Panning card. The slider belongs to the plugin's editor, which attaches it to its
        parameter and must keep it alive as long as the editor exists.
        @param caption  The name below the dial.
        @param slider   The slider; its style is set here. */
    void addPanningDial (const juce::String& caption, juce::Slider& slider);

    /** Adds a button across the Panning card, below the dials. @param button  The button; it belongs to the plugin's editor. */
    void addPanningButton (juce::Button& button);
    /** Adds a menu or another control of the plugin in a row under the dials of the Panning card (ViMiC: the reflection order). Only one of this and addPanningButton(). */
    void addPanningControl (juce::Component& control);

    /** Adds a row of the plugin's own to the settings window (for example a slider). The control
        belongs to the plugin's editor, which must keep it alive as long as the editor exists.
        @param caption  The text to the left of the control (empty: the control takes the whole row).
        @param control  The control.
        @param height   The height of the row in pixels (0: the usual height). */
    void addSettingsRow (const juce::String& caption, juce::Component& control, int height = 0) { settingsContent.addRow (caption, control, height); }

    /** Starts a group (a card with a title) in the settings tab, for the rows that follow. @param title  What the group is for. */
    void addSettingsGroup (const juce::String& title) { settingsContent.addGroup (title); }

    /** Adds a heading to the settings window, above the rows that follow. @param title  The heading. */
    void addSettingsSection (const juce::String& title) { settingsContent.addSection (title); }

private:
    /** Timer callback: keeps the controls in step with the parameters. */
    void timerCallback() override { syncControls(); explainWhenRested(); }

    /** Shows the pending card once the mouse has rested long enough. */
    void explainWhenRested();

    /** Takes note of what the mouse is over, for explainWhenRested(). @param e  A mouse event of a control. */
    void restOn (const juce::MouseEvent& e);

    /** Passes the mouse events of all controls to the editor. */
    struct HelpListener final : public juce::MouseListener
    {
        /** Creates the listener of `editor`. */
        explicit HelpListener (SpatialEditor& owningEditor) : editor (owningEditor) {}
        /** A control was entered. */
        void mouseEnter (const juce::MouseEvent& e) override { editor.restOn (e); }
        /** The mouse moved over a control. */
        void mouseMove (const juce::MouseEvent& e) override { editor.restOn (e); }
        /** A control was left. */
        void mouseExit (const juce::MouseEvent& e) override;
        /** A control was pressed: its card goes and stays away until the mouse goes elsewhere. */
        void mouseDown (const juce::MouseEvent& e) override;
        SpatialEditor& editor;   ///< The editor.
    };

    /** Positions every control in base-size pixels. */
    void layoutContent();

    /** Asks where to save (async file dialog) and exports. */
    void chooseFileAndExport (io::Kind kind);

    /** Asks which file to open (async file dialog) and imports. */
    void chooseFileAndImport (io::Kind kind);

    /** @return The user's own setup files of a kind, sorted. */
    juce::Array<juce::File> userSetups (io::Kind kind) const;

    /** Shows a message in the status area for a few seconds. */
    void showStatus (const juce::String& message);

    /** Puts the hint for what is under the mouse in the Hints field and sizes the field. */
    void updateHints();

    /** Draws the name of the plugin, the surfaces of the header groups and the cards. */
    void paintContent (juce::Graphics& g);

    /** A component that paints what a function says. */
    struct Canvas final : public juce::Component
    {
        std::function<void (juce::Graphics&)> onPaint;  ///< What to paint.
        /** Calls onPaint. */
        void paint (juce::Graphics& g) override { if (onPaint) onPaint (g); }
    };

    SpatialProcessor& owner; ///< The processor this editor belongs to.

    ScopedLook look { *this };                        ///< The shared look (declared first: it goes last).

    // All controls live in `content`, which is laid out at the base size and scaled by a transform.
    // (Declared before the controls so that it is destroyed after them.)
    Canvas content;                ///< Parent of all controls, laid out at the base size.
    float scale = 1.0f;            ///< Current display scale, see getScale().
    bool sizeIsRestored = false;   ///< True once the saved window size has been applied.

    std::unique_ptr<FieldComponent> field; ///< The XY pad.
    juce::String overlayName;              ///< The overlay's item in the Show menu (empty: none).

    MenuButton showButton { "Show" };                        ///< What the pad shows.
    SegmentedSwitch coordinates { "Coordinates" };           ///< x, y / Polar.
    juce::TextButton groupButton { "Group" };                ///< Groups the selected sources.
    juce::TextButton ungroupButton { "Ungroup" };            ///< Dissolves the groups of the selected sources.
    IconButton zoomOutButton { IconButton::Icon::ZoomOut, "Zoom Out" };  ///< Zooms the pad back out.
    IconButton zoomInButton { IconButton::Icon::ZoomIn, "Zoom In" };     ///< Zooms the pad in.
    IconButton focusButton { IconButton::Icon::Focus, "Focus" };         ///< Shows the area of the speakers.
    juce::Label channelLabel;                                ///< The channels of the track.
    LampButton oscButton { "OSC" };                          ///< Whether OSC is on; opens its settings.
    juce::TextButton settingsButton { "Settings" };          ///< Opens the settings window.

    CountMenu sourceCount;                                   ///< Number of sources in use.
    CountMenu speakerCount;                                  ///< Number of speakers in use.
    SegmentedSwitch sourcesMode { "Sources" };               ///< Edit / View for sources.
    SegmentedSwitch speakersMode { "Speakers" };             ///< Edit / View for speakers.
    juce::TextButton sourcesTable { "Table" };    ///< Opens or closes the table of the sources.
    juce::TextButton speakersTable { "Table" };   ///< Opens or closes the table of the speakers.
    MenuButton sourcesSetup { "Custom" };    ///< The setup of the sources; opens the menu of setups.
    MenuButton speakersSetup { "Custom" };   ///< The setup of the speakers; opens the menu of setups.

    juce::Slider outsideSlider;                              ///< Level drop outside the speakers.
    juce::Slider roomSlider;                                 ///< Half the width of the room in metres.
    juce::ComboBox virtualModeBox;                           ///< Auto / Manual / Off.
    juce::Label virtualLabel { {}, "Virtual speakers" };     ///< Caption of the virtual speaker menu.
    std::unique_ptr<juce::SliderParameterAttachment> outsideAttachment;  ///< Ties the outside dial to its parameter.
    std::vector<std::unique_ptr<Dial>> dials;                ///< The dials of the Panning card, from the left.
    juce::Component* panningButton = nullptr;                ///< The plugin's button or menu in the Panning card, if any.

    HintsPane hints;                                         ///< The Hints field: all the gestures for what is under the mouse.
    LampButton hintsButton { "Hints" };                      ///< Expands or collapses the field, and switches the explanations.
    juce::Label statusLabel;                                 ///< Messages (loading and saving) under the pad.
    SelectionPanel selectionPanel;                           ///< The values of the selected sources or speakers.
    SettingsContent settingsContent;                         ///< What the settings window shows (owned here so that its controls always exist).
    std::unique_ptr<SettingsWindow> settingsWindow;          ///< The settings window, created on first use.
    juce::HyperlinkButton authorLink { "Trond Lossius", juce::URL ("https://trondlossius.no") };  ///< The author's site.

    juce::Rectangle<int> sourcesCard;    ///< Bounds of the Sources card.
    juce::Rectangle<int> speakersCard;   ///< Bounds of the Speakers card.
    juce::Rectangle<int> panningCard;    ///< Bounds of the Panning card.

    std::unique_ptr<PositionTableWindow> sourcesTableWindow;   ///< Table of source positions, created on first use.
    std::unique_ptr<PositionTableWindow> speakersTableWindow;  ///< Table of speaker positions, created on first use.

    HelpOverlay helpOverlay;                                 ///< The card that explains a control, over everything.
    HelpListener helpListener { *this };                     ///< Follows the mouse over the controls.
    juce::Component::SafePointer<juce::Component> restingOn;  ///< The control the mouse is over, if it has an explanation.
    juce::Rectangle<int> restingArea;                        ///< The part of it that is explained.
    juce::Point<int> restingPosition;                        ///< Where the mouse is in it.
    juce::uint32 restingSince = 0;                           ///< Millisecond counter value when the mouse came there.
    bool explanationDue = false;                             ///< Whether a card is still to be shown for it.

    std::unique_ptr<juce::FileChooser> fileChooser; ///< Kept alive while a dialog is open.
    juce::String statusText;                        ///< Message currently shown in the status area.
    juce::uint32 statusUntil = 0;                   ///< Millisecond counter value at which the message expires.

    bool syncing = false;   ///< True while controls are updated from parameters (ignores their callbacks).

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SpatialEditor)
};
}
