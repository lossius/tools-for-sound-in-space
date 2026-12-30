// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file SettingsWindow.h
    @brief The settings window: reset of the layout, the plugin's own settings and OSC. */

#pragma once

#include "tlos/Help.h"
#include "tlos/LookAndFeel.h"
#include "tlos/OscSettingsPanel.h"
#include "tlos/SpatialProcessor.h"

#include <vector>

namespace tlos
{
/** Moves a window beside the plug-in window if the screen has room (to the right, otherwise to the left),
    and otherwise centres it over it. Does nothing if `around` is null. Used for the table and settings windows
    the first time they are shown.
    @param window  The window to place; it should be showing already so that its frame size is known.
    @param around  The plug-in window or a component in it. */
void placeBeside (juce::TopLevelWindow& window, juce::Component* around);

/** What the settings window shows: what is set once and then left alone, in sections from the top

    - **Layout**: "Reset layout".
    - The rows the plugin adds with addRow(), if any.
    - **OSC**: the OscSettingsPanel.

    A plugin with many settings (ViMiC) divides its own rows into themes with addSection(): the window then shows **tabs** instead of one long column, one for the
    layout, one for each section of the plugin and one for OSC; its height is that of the tallest tab. A plugin that does not add sections gets the single column.

    With Hints on (SpatialProcessor::getShowHints()) a field along the bottom explains the setting under the mouse.

    It follows the edit settings and the Hints switch while it is showing (10 Hz). Message thread only. */
class SettingsContent final : public juce::Component,
                              private juce::Timer
{
public:
    static constexpr int kWidth = OscSettingsPanel::kWidth + 48;  ///< Width of the content in pixels (a card has 12 px on each side of its rows).
    static constexpr int kRowHeight = 30;                         ///< Height of a row of controls in pixels.
    static constexpr int kLabelWidth = 150;                       ///< Width of the captions in pixels.

    /** Creates the content for `processor`. */
    explicit SettingsContent (SpatialProcessor& processor);

    /** Stops the timer. */
    ~SettingsContent() override;

    /** Adds a row of the plugin's own, below the layout section. The control belongs to the caller, which must keep it
        alive as long as the content exists; the content only shows it.
        @param caption  The text to the left of the control; if it is empty the control takes the whole width of the row.
        @param control  The control, for example a slider.
        @param height   The height of the row in pixels (0: kRowHeight). */
    void addRow (const juce::String& caption, juce::Component& control, int height = 0);

    /** Starts a section of the plugin's own: the rows added after it belong to it. The first section turns the window into tabs (see the class description), and each section
        is a tab named `title`. @param title  The name of the section (short: it is on a tab). */
    void addSection (const juce::String& title);

    /** Starts a group of rows inside a section: the rows added after it are drawn together on a card with `title` over them, as in the main window's right-hand column. Rows added
        before the first group of a section stand on their own. Only the tabbed window shows groups. @param title  What the group is for (short, shown in capitals). */
    void addGroup (const juce::String& title);

    /** @return The number of tabs (0 in the single column). */
    int getTabCount() const noexcept { return (int) tabs.size(); }
    /** @return The title of tab `index`. */
    juce::String getTabTitle (int index) const { return tabs[(size_t) index].title; }
    /** @return The tab that is showing (0 in the single column). */
    int getActiveTab() const noexcept { return activeTab; }
    /** Shows a tab. @param index  The tab (limited to the existing ones). */
    void setActiveTab (int index);
    /** @return The tab that holds a control or caption, or -1 if none does (or in the single column). @param component  The control. */
    int tabOf (const juce::Component* component) const noexcept;

    /** @return The height in pixels that shows everything. */
    int getPreferredHeight() const noexcept { return preferredHeight; }

    /** Called when the preferred height changed (a row was added), so that the window can adapt. */
    std::function<void()> onSizeChanged;

    /// @name Access to the controls (used by the tests)
    /// @{
    juce::TextButton& getResetButton() noexcept { return resetButton; }        ///< "Reset layout".
    juce::Label& getLayoutHeader() noexcept { return layoutHeader; }           ///< Heading of the first section.
    OscSettingsPanel& getOscPanel() noexcept { return oscPanel; }              ///< The OSC section.
    /// @}

    /** Brings the controls up to date with the edit settings and the Hints switch (the timer does this at 10 Hz). */
    void refresh();

    /** Explains a control in the field at the bottom (the mouse does so as it moves). @param component  The control. */
    void explain (juce::Component& component);
    /** @return The name of the setting in the field (empty if none). */
    const juce::String& getExplainedTitle() const noexcept { return explainedTitle; }
    /** @return The explanation in the field (empty if none). */
    const juce::String& getExplainedText() const noexcept { return explainedText; }
    /** @return Whether the field is there (Hints is on). */
    bool hasHelpField() const noexcept { return showingHelp; }

    /** A control was entered: explains it. */
    void mouseEnter (const juce::MouseEvent& e) override;
    /** The mouse moved over a control: explains it. */
    void mouseMove (const juce::MouseEvent& e) override;

    /** Lays out the sections. */
    void resized() override;

    /** Fills the background. */
    void paint (juce::Graphics&) override;

private:
    /** A row: a caption and a control. */
    struct Row
    {
        juce::Label* caption;       ///< The caption (or the heading text), or nullptr for a control that takes the whole row (and for a group).
        juce::Component* control;   ///< The control, or nullptr for a heading or a group.
        int height;                 ///< The height of the row in pixels.
        juce::String groupTitle;    ///< For a group (no caption, no control): its title.
    };

    /** What a tab shows in one row. */
    struct Item
    {
        juce::Label* caption = nullptr;        ///< The caption, or nullptr for a control that takes the whole row.
        juce::Component* control = nullptr;    ///< The control.
        int height = 0;                        ///< The height of the row in pixels.
        int controlWidth = 0;                  ///< The width of the control (0: the rest of the row).
        juce::String groupTitle;               ///< For the start of a group (no caption, no control): its title.
        juce::Rectangle<int> bounds;           ///< Where the row is, relative to the page under the tab bar (set by layoutTab()).
    };

    /** A tab: a title and its rows. */
    struct Tab
    {
        juce::String title;                    ///< The name on the tab.
        std::vector<Item> items;               ///< The rows.
        int height = 0;                        ///< The height of the rows and cards in pixels (set by layoutTab()).
        std::vector<juce::Rectangle<int>> cards;   ///< The cards behind the groups, relative to the page (set by layoutTab()).
        juce::StringArray cardTitles;          ///< The title of each card.
    };

    /** Timer callback. */
    void timerCallback() override { if (isShowing()) refresh(); }

    /** Works out the rows and the height (and tells the owner if the height changed). */
    void updateLayoutData();

    /** @return Whether the window has tabs: the plugin has added a section. */
    bool hasTabs() const noexcept;

    /** Divides the rows into tabs (does nothing in the single column), makes the tab buttons and shows the active tab. */
    void buildTabs();

    /** Shows the components of the active tab and hides those of the others. */
    void showActiveTab();

    /** Works out where the rows and the cards of a tab are (relative to the page) and how tall the tab is. @param tab  The tab. */
    static void layoutTab (Tab& tab);

    SpatialProcessor& processor;           ///< The processor whose settings are shown.

    juce::Label layoutHeader { {}, "Layout" };             ///< Header of the Layout section.
    juce::TextButton resetButton { "Reset layout" };       ///< Puts the editable kinds back on rings.
    juce::Label oscHeader { {}, "OSC" };                   ///< Header of the OSC section.
    OscSettingsPanel oscPanel;                             ///< The OSC settings and traffic.

    std::vector<std::unique_ptr<juce::Label>> pluginCaptions;  ///< Captions of the plugin's own rows.
    std::vector<Row> pluginRows;                           ///< The plugin's own rows.
    std::vector<Tab> tabs;                                 ///< The tabs (empty in the single column).
    std::vector<std::unique_ptr<juce::TextButton>> tabButtons;   ///< The buttons of the tab bar.
    int activeTab = 0;                                     ///< The tab that is showing.
    static constexpr int kTabBarHeight = 30;               ///< Height of the tab bar in pixels.
    static constexpr int kCardPad = 12;                    ///< Space between the edge of a card and its rows at the sides in pixels.
    static constexpr int kCardHeader = 26;                 ///< Height of the title row of a card in pixels.
    static constexpr int kCardBottom = 8;                  ///< Space under the last row of a card in pixels.
    static constexpr int kCardGap = 8;                     ///< Space between two cards in pixels.
    int preferredHeight = 0;                               ///< See getPreferredHeight().
    static constexpr int kHelpHeight = 84;                 ///< Height the explanation field adds, with its gap, in pixels.
    bool showingHelp = false;                              ///< Whether the explanation field is there.
    juce::String explainedTitle;                           ///< The name of the setting in the field.
    juce::String explainedText;                            ///< Its explanation.

    /** Puts an explanation in the field. @param help  The explanation; an empty text empties the field. */
    void showHelp (const Help& help);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SettingsContent)
};

/** The settings window: a window of its own (native title bar, floats above ordinary windows so that it is in
    front of the host's plug-in window) that shows a SettingsContent. Closing it only hides it. It has a fixed size. */
class SettingsWindow final : public juce::DocumentWindow
{
public:
    /** Creates the window (hidden) around `content`, which the caller owns and keeps alive longer than the window. */
    SettingsWindow (const juce::String& title, SettingsContent& content);

    /** Hides the window. */
    void closeButtonPressed() override { setVisible (false); }

    /** Shows the window in front of the plug-in window; a window that is not showing yet is placed beside it. */
    void show (juce::Component* around);

    /** Sets the size of the window: as tall as the content needs, or, if that is more than the screen has room for, as tall as fits, with a scroll bar. Called when the
        content's height changes and when the window is shown. */
    void fitToContent();

    /** @return Whether the content is taller than the window, so that it scrolls. */
    bool isScrolling() const noexcept { return scrolling; }

private:
    ScopedLook look { *this };   ///< The shared look.
    SettingsContent& settings;   ///< The content (not owned).
    juce::Viewport viewport;     ///< Shows the content, and scrolls it when it is taller than the screen allows.
    bool scrolling = false;      ///< Whether the window is shorter than the content.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SettingsWindow)
};
}
