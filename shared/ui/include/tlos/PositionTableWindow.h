// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file PositionTableWindow.h
    @brief Windows with tables of the source, speaker and virtual speaker positions, which can be edited. */

#pragma once

#include "tlos/Controls.h"
#include "tlos/Help.h"
#include "tlos/SpatialProcessor.h"
#include "tlos/PositionIO.h"

#include <functional>
#include <memory>
#include <optional>

namespace tlos
{

/** A table of positions with a caption and a header that stays visible while the rows scroll.

    Shows one of: the sources in use (x, y, spread, group, trim, mute, solo), the speakers in use (x, y, trim, mute,
    solo, exclude) or the manual virtual speakers (x, y). The number cells can be edited: click one, type a value
    and press Return. Values that are not numbers are rejected, others are limited to the allowed range. The
    mute, solo and exclude cells are check boxes. Edits go through the parameters (with change gestures), so
    hosts record them; exclude is saved with the session instead. Message thread only. */
class PositionTable final : public juce::Component,
                            public HelpProvider,
                            private juce::TableListBoxModel
{
public:
    /** What the rows of the table are. */
    enum class Content
    {
        Sources,          ///< The sources in use: x, y and spread.
        Speakers,         ///< The speakers in use: x and y.
        VirtualSpeakers   ///< The manual virtual speakers: x and y.
    };

    /** Column IDs. The order on screen is: #, X, Y, Spread, the plugin's own columns, Trim, Exclude, Test, Mute, Solo, Group. */
    enum Column
    {
        indexColumn = 1,  ///< Row number (1-based), not editable.
        xColumn,          ///< X position in metres; in polar mode the azimuth in degrees.
        yColumn,          ///< Y position in metres; in polar mode the distance in metres.
        spreadColumn,     ///< Spread in metres (sources only).
        groupColumn,      ///< Group number of the source or speaker, not editable here: groups are made on the pad.
        trimColumn,       ///< Trim in dB (sources and speakers).
        muteColumn,       ///< Mute switch, a check box (sources and speakers).
        soloColumn,       ///< Solo switch, a check box (sources and speakers).
        excludeColumn,    ///< Exclude from panning, a check box (speakers only).
        testColumn,       ///< Test signal on this channel, a button (sources and speakers); usable while the table is locked.
        extraColumn,      ///< The plugin's own per-channel parameters (SpatialProcessor::getSourceColumns() / getSpeakerColumns()): extraColumn + k is the k-th (zero-based).
        labelColumn = 100 ///< The channel label, edited as text (not for virtual speakers). Shown right after the number.
    };

    static constexpr int kRowHeight = 44;       ///< Height of a row in pixels.
    static constexpr int kHeaderHeight = 28;    ///< Height of the header in pixels.
    static constexpr int kCaptionHeight = 22;   ///< Height of the caption above the table in pixels.
    static constexpr int kScrollBarWidth = 12;  ///< Width of the vertical scroll bar in pixels.
    static constexpr int kGroupColumnWidth = 70; ///< Width of the group column in pixels.
    static constexpr int kSwitchColumnWidth = 52; ///< Width of the mute, solo and exclude columns in pixels.

    /** Creates the table. @param processor  The processor whose parameters are shown and edited.
        @param content  Which positions the table shows. */
    PositionTable (SpatialProcessor& processor, Content content);

    /** Detaches the model from the table. */
    ~PositionTable() override;

    /** @return The width in pixels that shows all columns and the scroll bar. */
    int getPreferredWidth() const noexcept;

    /** @return The number of rows: the sources or speakers in use, or the manual virtual speakers. */
    int getRowCount() const;

    /** Sets the label of a row's channel (cut to the longest allowed). @param row  Zero-based. @param text  The label. */
    void setLabelText (int row, const juce::String& text);

    /** @return The value in a cell: metres for xColumn, yColumn and spreadColumn (in polar mode degrees for
        xColumn and metres for yColumn, see SpatialProcessor::getCoordinateMode()), dB for trimColumn, and 0 or 1 for
        the switch columns. @param row  Zero-based row. @param column  The column. Returns 0 for cells that do not exist. */
    double getValue (int row, int column) const;

    /** Sets a cell from text typed by the user.
        @param row     Zero-based row.
        @param column  xColumn, yColumn, spreadColumn or trimColumn. In polar mode xColumn is the azimuth (wrapped to
                       -180..180) and yColumn the distance; the position keeps the other one and is limited to +-100 m
                       on each axis. A source at the origin has no azimuth, so the last one shown is used.
        @param text    The text; it must be a plain number, otherwise the cell is left alone.
        @return        The text to show in the cell afterwards: the new value, limited to the allowed range
                       and rounded to 3 decimals, or the old value if the text was rejected. */
    juce::String setValueFromText (int row, int column, const juce::String& text);

    /// @name Scrubbing (a drag up or down on a number cell; used by the cells and the tests)
    /// @{
    /** Starts a drag on a cell: remembers its value and opens the change gestures of the parameters it writes. @param row  Zero-based row. @param column  The column. */
    void beginScrub (int row, int column);
    /** Moves the value of the cell being dragged. @param pixelsUp  How far up the mouse is from the press (a tenth of a pixel counts per pixel while Shift is held). */
    void scrubTo (double pixelsUp);
    /** Ends the drag and closes the gestures (one undo step for the whole drag). */
    void endScrub();
    /** @return How much a cell's value changes for one pixel of dragging (0.05 m, 1 degree for an azimuth, 0.1 dB, a 200th of the range for the plugin's own columns). @param column  The column. */
    double getScrubStep (int column) const;
    /** @return The kind of dial of a cell: 1 a direction (the yaw, and the azimuth in polar mode), 2 an elevation (the pitch), 0 none; `degrees` receives the angle it shows. @param row  Zero-based row. @param column  The column. @param degrees  The angle. */
    int dialOf (int row, int column, double& degrees) const;
    /** @return The named values of a cell (a pattern: omni, cardioid ...), empty if it has none. @param column  The column. */
    std::vector<SpeakerColumn::Preset> getPresets (int column) const;
    /** Sets a cell to a named value in one undo step. @param row  Zero-based row. @param column  The column. @param value  The value. */
    void setPreset (int row, int column, double value);
    /// @}

    /** @return The explanation of the column under `position` (empty outside the columns). @param position  In this component's coordinates. */
    Help helpAt (juce::Point<int> position) override;

    /** Sets a switch cell (mute, solo, exclude or the test signal) of a row. @param row  Zero-based row. @param column  The column. @param on  The new state. */
    void setSwitch (int row, int column, bool on);

    /** @return The table component, for the tests. */
    juce::TableListBox& getTable() noexcept { return table; }

    /** Updates the rows if any value or the number of rows changed (the owner calls this by timer).
        A cell that is being edited is not touched. */
    void refresh();

    /** Lays out the caption and the table. */
    void resized() override;

private:
    /** @return The plugin's own per-channel columns of this table (none for the virtual speakers). */
    std::vector<SpeakerColumn> extraColumns() const;
    /** @return The column ID of the height (the extra column with the attribute "z") of a plug-in with heights, else 0. In polar mode it shows the elevation. */
    int heightColumnId() const;
    /** @return The position of a row in space. */
    Point3 positionOf3 (int row) const;
    /** @return Whether the column is one of the position, shown as azimuth, elevation or distance in the spherical polar mode. */
    bool isSpherical (int column) const;

    /** @return The Cartesian position of a row (zero-based, in range), read from the parameters or the virtual speaker list. */
    Vec2 positionOf (int row) const;

    /** Sets the header texts of the x and y columns for the current coordinate mode. */
    void updateCoordinateHeaders();

    /** Formats a value in metres for display (3 decimals, no negative zero). */
    static juce::String format (double metres);

    /** Formats the value of a number cell for display: a trim in dB with one decimal, other columns as format(). */
    juce::String formatCell (int column, double value) const;

    /** Writes a number to a cell: limited to the range (an angle is wrapped round), in polar mode the azimuth or the distance of the position.
        @param row  Zero-based row. @param column  The column. @param typed  The value. @param ownGesture  Whether to open and close the change gestures here (a drag holds them open). */
    void writeValue (int row, int column, double typed, bool ownGesture);

    /** @return The parameters that a write to the cell touches (in polar mode both x and y), for the change gestures of a drag. */
    std::vector<juce::RangedAudioParameter*> parametersOf (int row, int column) const;

    /** Shows the menu of named values of a cell. */
    void showPresetMenu (int row, int column, juce::Component& cell);


    /** @return Whether the rows may be changed: not while their kind is set to View. */
    bool isEditable() const;

    /** @return The width in pixels of a column. @param columnId  The column. */
    int widthOf (int columnId) const;

    /** @return A number that changes when any displayed value or the row count changes. */
    size_t signature() const;

    /** @return The number of rows (TableListBoxModel). */
    int getNumRows() override { return getRowCount(); }

    /** Draws the background of a row (alternating shades). */
    void paintRowBackground (juce::Graphics&, int row, int width, int height, bool selected) override;

    /** Draws the row number. */
    void paintCell (juce::Graphics&, int row, int column, int width, int height, bool selected) override;

    /** Supplies the editable component for a value cell. */
    juce::Component* refreshComponentForCell (int row, int column, bool selected, juce::Component* existing) override;

    SpatialProcessor& processor;   ///< The processor whose parameters are shown and edited.
    Content content;                   ///< What the rows are.
    juce::Label caption;               ///< Title above the table.
    juce::TableListBox table;          ///< The table itself.
    size_t lastSignature = 0;          ///< Signature at the last refresh().
    SpatialProcessor::CoordinateMode shownMode = SpatialProcessor::CoordinateMode::Cartesian;   ///< Mode the headers show.
    mutable std::array<double, kMaxChannels> lastAzimuth {};   ///< Last azimuth shown per row, used where a point is at the origin.

    /** The drag in progress. */
    struct Scrub
    {
        int row = -1;                                        ///< Zero-based row (-1 = none).
        int column = 0;                                      ///< The column.
        double start = 0.0;                                  ///< The value at the press.
        std::vector<juce::RangedAudioParameter*> touched;    ///< The parameters whose gestures are open.
    };
    Scrub scrub;                                             ///< The drag in progress, if any.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PositionTable)
};

/** The content of a table window: a row on top (the title, the menu of the number of sources or speakers, for speakers the
    virtual speaker mode, and the coordinate switch), the plugin's action on all speakers if it has one, and the table or tables below.

    The speakers window shows a second table, to the right, with the manual virtual speakers while they
    can be edited by hand (mode Manual and the speakers set to Edit). Message thread only. */
class PositionTableContent final : public juce::Component,
                                   private juce::Timer
{
public:
    static constexpr int kMargin = 12;      ///< Space around the content in pixels.
    static constexpr int kTopBarHeight = 34; ///< Height of the row of controls in pixels.
    static constexpr int kCoordinateSwitchWidth = 120;   ///< Width of the coordinate switch in pixels.
    static constexpr int kActionButtonWidth = 170;    ///< Width of the speaker action button in pixels.
    static constexpr int kMinVisibleRows = 4; ///< The window can not be made smaller than this many rows.
    static constexpr int kHelpHeight = 48;    ///< Height of the row with the Hints switch and the explanation in pixels.

    /** Creates the content and starts a 10 Hz timer that follows the parameters.
        @param processor  The processor whose parameters are shown and edited.
        @param kind       Sources (x, y, spread) or speakers (x, y). */
    PositionTableContent (SpatialProcessor& processor, io::Kind kind);

    /** Stops the timer. */
    ~PositionTableContent() override;

    /** @return The button that tests every channel in turn (Stop while it runs). */
    juce::TextButton& getTestAllButton() noexcept { return testAllButton; }

    /** @return The row with the Hints switch and the explanation. */
    HelpBar& getHelpBar() noexcept { return helpBar; }

    /** Explains what is at a position of a control or table (the mouse does so as it moves; nothing while the switch is off).
        @param component  Something in this window. @param position  In its coordinates. */
    void explain (juce::Component& component, juce::Point<int> position);

    /** A control was entered: explains it. */
    void mouseEnter (const juce::MouseEvent& e) override;
    /** The mouse moved: explains what is there. */
    void mouseMove (const juce::MouseEvent& e) override;

    /** @return The width the controls would need side by side in one row. */
    int oneRowWidth() const;

    /** @return Whether the controls take two rows, because one would be wider than the table. */
    bool hasSecondRow() const;

    /** @return The width in pixels that fits the controls and all tables currently shown. */
    int getPreferredWidth() const;

    /** @return The height in pixels with room for `rows` rows. */
    int getHeightForRows (int rows) const;

    /** @return The smallest sensible height: a few rows. */
    int getMinimumHeight() const { return getHeightForRows (kMinVisibleRows); }

    /** @return The largest sensible height: room for every row, so that nothing needs scrolling. */
    int getMaximumHeight() const { return getHeightForRows (std::max (lastRows, kMinVisibleRows)); }

    /** @return The most rows any shown table has. */
    int getRowCount() const { return lastRows; }

    /** Called when the preferred width or the number of rows changed, so that the window can adapt. */
    std::function<void()> onLayoutChanged;

    /** Opens the setup menu at the given button; set by the editor, which owns the menu. */
    std::function<void (juce::Component&)> onSetupMenu;

    /** @return The setup button in the top row. */
    MenuButton& getSetupButton() noexcept { return setupButton; }

    /// @name Access to the parts (used by the tests)
    /// @{
    PositionTable& getMainTable() noexcept { return *mainTable; }                    ///< The sources or speakers table.
    PositionTable* getVirtualTable() noexcept { return virtualTable.get(); }         ///< The virtual speaker table, or nullptr while it is hidden.
    juce::ComboBox& getCountBox() noexcept { return *countBox; }                     ///< Number of sources or speakers.
    juce::ComboBox& getVirtualModeBox() noexcept { return virtualModeBox; }          ///< Auto / Manual / Off (speakers window).
    juce::TextButton* getActionButton() noexcept { return actionButton.get(); }      ///< The plugin's speaker action (speakers window), or nullptr.
    SegmentedSwitch& getEditSwitch() noexcept { return editSwitch; }                 ///< Edit / View (the same setting as in the main window).
    SegmentedSwitch& getCoordinateSwitch() noexcept { return coordinateSwitch; }     ///< x, y / Polar (the same setting as in the main window).
    /// @}

    /** Brings the controls and tables up to date with the parameters, and adds or removes the virtual
        speaker table. Also called by the timer. */
    void refresh();

    /** Lays out the controls and tables. */
    void resized() override;

    /** Fills the background. */
    void paint (juce::Graphics&) override;

private:
    MenuButton setupButton { "Custom" };   ///< The current setup; opens the menu of setups.
    /** Timer callback. */
    void timerCallback() override { refresh(); }

    /** @return The parameter ID of the count (numSources or numSpeakers). */
    const juce::String& countParameterId() const;

    SpatialProcessor& processor;   ///< The processor whose parameters are shown and edited.
    io::Kind kind;             ///< Sources or speakers.

    juce::Label countLabel;            ///< The title, "Sources" / "Speakers".
    std::unique_ptr<CountMenu> countBox;   ///< How many are in use.
    juce::Label virtualLabel { {}, "Virtual speakers" };   ///< Caption of the virtual speaker menu (speakers window of a plugin that has virtual speakers).
    juce::ComboBox virtualModeBox;     ///< Auto / Manual / Off (speakers window).
    SegmentedSwitch coordinateSwitch { "Coordinates" };   ///< x, y / Polar (SpatialProcessor::getCoordinateMode()).
    SegmentedSwitch editSwitch { "Edit or view" };   ///< Whether this kind can be changed; in View the table is locked.
    std::unique_ptr<juce::TextButton> actionButton;   ///< The plugin's action on all speakers (SpatialProcessor::getSpeakerAction()), speakers window only.

    std::unique_ptr<PositionTable> mainTable;      ///< Sources or speakers.
    std::unique_ptr<PositionTable> virtualTable;   ///< Manual virtual speakers, only while they can be edited.

    HelpBar helpBar;           ///< The window's Hints switch and the explanation.
    juce::TextButton testAllButton { "Test all" };   ///< Sends the test signal to every channel in turn.
    static constexpr int kTestWidth = 80;            ///< Width of that button in pixels.
    int lastRows = 0;          ///< Row count at the last refresh().
    bool syncing = false;      ///< True while the controls are updated from the parameters.
    bool hasVirtualMenu = false;   ///< Whether this window has the virtual speaker menu (the speakers window of a plugin that has virtual speakers).

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PositionTableContent)
};

/** A window with the table(s) for sources or speakers.

    The window is as wide as its content needs and follows when the width changes (the virtual speaker
    table appears or disappears). It can be resized vertically between a few rows and every row, and
    never beyond the screen; with more rows than fit, the table scrolls. Closing the window only hides
    it. The window floats above ordinary windows, so it opens in front of the plug-in window (which hosts
    usually show as a floating window). */
class PositionTableWindow final : public juce::DocumentWindow
{
public:
    /** Creates the window (hidden).
        @param processor  The processor whose parameters are shown and edited.
        @param kind       Sources or speakers. */
    PositionTableWindow (SpatialProcessor& processor, io::Kind kind);

    /** Hides the window. */
    void closeButtonPressed() override { setVisible (false); }

    /** Shows the window in front of the plug-in window. A window that is not showing yet is placed beside
        `around` (to the right, otherwise to the left) when the screen has room, so that both can be seen at
        once, and otherwise centred over it. A window that is already showing is only brought to the front.
        @param around  The plug-in window; may be null (then the window stays where it is). */
    void show (juce::Component* around);

    /** Where to put a window of the given size so that it sits beside the main window without covering it.
        Prefers the right side, then the left; its top is level with the main window's, moved up or down as
        far as needed to stay on the screen.
        @param mainWindow  Screen bounds of the main window.
        @param available   Usable screen area (without menu bar and dock).
        @param size        Size of the window to place (without frame).
        @param frame       Size of the window frame (native title bar and borders), around `size`.
        @param gap         Space between the two windows.
        @return            The top-left of the window (its content area), or nothing if it fits on neither side. */
    static std::optional<juce::Point<int>> chooseBesidePosition (juce::Rectangle<int> mainWindow, juce::Rectangle<int> available,
                                                                 juce::Rectangle<int> size, juce::BorderSize<int> frame, int gap);

    /** @return The content, for the tests. */
    PositionTableContent& getContent() noexcept { return *content; }

    /** Sets the size limits from the content: fixed width, height between a few rows and every row (limited to the screen),
        and keeps the current size inside them. The limits include the native title bar. Called when the content's layout changes.
        @param initial  True for the first call, which also picks the starting height. */
    void applyLimits (bool initial = false);

private:
    ScopedLook look { *this };                 ///< The shared look.
    PositionTableContent* content = nullptr;   ///< Owned by the window (set as its content component).

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PositionTableWindow)
};
}
