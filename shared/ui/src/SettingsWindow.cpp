// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file SettingsWindow.cpp
    @brief The settings window and its content. */

#include "tlos/SettingsWindow.h"
#include "tlos/PositionTableWindow.h"

namespace tlos
{
void placeBeside (juce::TopLevelWindow& window, juce::Component* around)
{
    if (around == nullptr)
        return;

    const auto mainBounds = around->getTopLevelComponent()->getScreenBounds();
    juce::Rectangle<int> available = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay() != nullptr
                                         ? juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()->userBounds.toNearestInt()
                                         : juce::Rectangle<int>();
    if (const auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForRect (mainBounds))
        available = display->userBounds.toNearestInt();

    juce::BorderSize<int> frame;
    if (auto* peer = window.getPeer())
        frame = peer->getFrameSize();

    if (const auto position = PositionTableWindow::chooseBesidePosition (mainBounds, available, window.getLocalBounds(), frame, 8))
        window.setTopLeftPosition (*position);
    else
        window.centreAroundComponent (around, window.getWidth(), window.getHeight());
}

//==============================================================================
SettingsContent::SettingsContent (SpatialProcessor& p) : processor (p), oscPanel (p)
{
    for (auto* header : { &layoutHeader, &oscHeader })
    {
        header->setFont (uiFont (14.0f, true));
        addAndMakeVisible (header);
    }

    resetButton.setTooltip ("Place the unlocked sources and speakers in use on rings");
    resetButton.onClick = [this] { processor.resetLayoutToRings (processor.canEditSources(), processor.canEditSpeakers()); };
    addAndMakeVisible (resetButton);

    addAndMakeVisible (oscPanel);
    addMouseListener (this, true);
    showingHelp = processor.getShowHints();

    refresh();
    updateLayoutData();
    startTimerHz (10);
}

SettingsContent::~SettingsContent()
{
    stopTimer();
}

void SettingsContent::addRow (const juce::String& caption, juce::Component& control, int height)
{
    juce::Label* labelPointer = nullptr;
    if (caption.isNotEmpty())
    {
        auto label = std::make_unique<juce::Label> ("", caption);
        addAndMakeVisible (*label);
        labelPointer = label.get();
        if (const auto* client = dynamic_cast<juce::TooltipClient*> (&control))     // the caption explains like its control
        {
            label->setTooltip (dynamic_cast<juce::TooltipClient*> (&control)->getTooltip());
            if (control.getTitle().isEmpty() && client != nullptr)
                setHelpTitle (control, caption);
        }
        pluginCaptions.push_back (std::move (label));
    }

    addAndMakeVisible (control);
    pluginRows.push_back ({ labelPointer, &control, height > 0 ? height : kRowHeight });
    updateLayoutData();
}

void SettingsContent::addSection (const juce::String& title)
{
    auto label = std::make_unique<juce::Label> ("", title);
    label->setFont (uiFont (13.0f, true));
    addAndMakeVisible (*label);
    pluginRows.push_back ({ label.get(), nullptr, kRowHeight });
    pluginCaptions.push_back (std::move (label));
    updateLayoutData();
}

void SettingsContent::addGroup (const juce::String& title)
{
    pluginRows.push_back ({ nullptr, nullptr, 0, title });
    updateLayoutData();
}

bool SettingsContent::hasTabs() const noexcept
{
    for (const auto& row : pluginRows)
        if (row.control == nullptr && row.caption != nullptr)
            return true;

    return false;
}

void SettingsContent::buildTabs()
{
    const bool tabbed = hasTabs();

    // The section headings of the single column are not used with tabs, and the plugin's own headings only name the tabs.
    for (auto* header : { &layoutHeader, &oscHeader })
        header->setVisible (! tabbed);
    for (auto& row : pluginRows)
        if (row.control == nullptr && row.caption != nullptr)
            row.caption->setVisible (false);

    if (! tabbed)
    {
        tabs.clear();
        tabButtons.clear();
        activeTab = 0;
        return;
    }

    const auto oldTitles = [this]
    {
        juce::StringArray titles;
        for (const auto& tab : tabs)
            titles.add (tab.title);
        return titles;
    }();

    tabs.clear();

    // Every section of the plugin is a tab (rows before the first section go to the layout tab at the end).
    std::vector<Tab> sections;
    Tab before;
    for (const auto& row : pluginRows)
    {
        if (row.control == nullptr && row.caption != nullptr)
        {
            Tab tab;
            tab.title = row.caption->getText();
            sections.push_back (std::move (tab));
        }
        else
        {
            Item item { row.caption, row.control, row.height, 0 };
            item.groupTitle = row.groupTitle;
            (sections.empty() ? before : sections.back()).items.push_back (std::move (item));
        }
    }
    for (auto& section : sections)
        tabs.push_back (std::move (section));

    // The last tab: the layout (until there are presets) and OSC.
    Tab osc;
    osc.title = "Layout and OSC";
    osc.items = std::move (before.items);
    Item layoutGroup;
    layoutGroup.groupTitle = "Layout";
    osc.items.push_back (std::move (layoutGroup));
    osc.items.push_back ({ nullptr, &resetButton, kRowHeight, 160 });
    Item oscGroup;
    oscGroup.groupTitle = "OSC";
    osc.items.push_back (std::move (oscGroup));
    osc.items.push_back ({ nullptr, &oscPanel, OscSettingsPanel::kHeight, OscSettingsPanel::kWidth });
    tabs.push_back (std::move (osc));

    for (auto& tab : tabs)
        layoutTab (tab);

    activeTab = std::clamp (activeTab, 0, (int) tabs.size() - 1);

    juce::StringArray titles;
    for (const auto& tab : tabs)
        titles.add (tab.title);

    if (titles != oldTitles || tabButtons.size() != tabs.size())
    {
        tabButtons.clear();
        for (int i = 0; i < (int) tabs.size(); ++i)
        {
            auto button = std::make_unique<juce::TextButton> (tabs[(size_t) i].title);
            button->setClickingTogglesState (true);
            button->setRadioGroupId (4711);
            button->getProperties().set ("segment", true);
            button->onClick = [this, i] { setActiveTab (i); };
            addAndMakeVisible (*button);
            tabButtons.push_back (std::move (button));
        }
    }

    showActiveTab();
}

void SettingsContent::layoutTab (Tab& tab)
{
    const int width = kWidth - 24;
    int y = 0, cardTop = 0;
    bool inCard = false;
    tab.cards.clear();
    tab.cardTitles.clear();

    const auto closeCard = [&]
    {
        if (! inCard)
            return;
        y += kCardBottom;
        tab.cards.push_back ({ 0, cardTop, width, y - cardTop });
        y += kCardGap;
        inCard = false;
    };

    for (auto& item : tab.items)
    {
        if (item.control == nullptr && item.caption == nullptr)     // the start of a group: a new card with its title
        {
            closeCard();
            cardTop = y;
            tab.cardTitles.add (item.groupTitle);
            y += kCardHeader;
            item.bounds = {};
            inCard = true;
        }
        else
        {
            const int pad = inCard ? kCardPad : 0;
            item.bounds = { pad, y, width - 2 * pad, item.height };
            y += item.height;
        }
    }

    closeCard();
    tab.height = std::max (y - (tab.cards.empty() ? 0 : kCardGap), 0);
}

void SettingsContent::showActiveTab()
{
    for (int i = 0; i < (int) tabs.size(); ++i)
        for (const auto& item : tabs[(size_t) i].items)
        {
            if (item.caption != nullptr)
                item.caption->setVisible (i == activeTab);
            if (item.control != nullptr)
                item.control->setVisible (i == activeTab);
        }

    for (int i = 0; i < (int) tabButtons.size(); ++i)
        tabButtons[(size_t) i]->setToggleState (i == activeTab, juce::dontSendNotification);

    repaint();   // the cards of the tab that was showing must not stay behind
}

void SettingsContent::setActiveTab (int index)
{
    if (tabs.empty())
        return;

    activeTab = std::clamp (index, 0, (int) tabs.size() - 1);
    showActiveTab();
    resized();
}

int SettingsContent::tabOf (const juce::Component* component) const noexcept
{
    for (int i = 0; i < (int) tabs.size(); ++i)
        for (const auto& item : tabs[(size_t) i].items)
            if (component != nullptr && (item.control == component || item.caption == component))
                return i;

    return -1;
}

void SettingsContent::updateLayoutData()
{
    buildTabs();

    if (! tabs.empty())
    {
        int tallest = 0;
        for (const auto& tab : tabs)
            tallest = std::max (tallest, tab.height);

        const int height = 12 + kTabBarHeight + 10 + tallest + 12 + (showingHelp ? kHelpHeight : 0);
        if (height != preferredHeight)
        {
            preferredHeight = height;
            if (onSizeChanged)
                onSizeChanged();
        }

        setSize (kWidth, preferredHeight);
        resized();
        return;
    }

    int pluginHeight = 0;
    for (const auto& pluginRow : pluginRows)
        pluginHeight += pluginRow.height;

    const int height = 12 + (kRowHeight + 4 + kRowHeight)                          // Layout: header and the button
                     + (pluginHeight > 0 ? 10 + pluginHeight : 0)                  // the plugin's rows
                     + 10 + (kRowHeight + 4 + OscSettingsPanel::kHeight) + 12      // OSC: header and the panel
                     + (showingHelp ? kHelpHeight : 0);

    if (height != preferredHeight)
    {
        preferredHeight = height;
        if (onSizeChanged)
            onSizeChanged();
    }

    setSize (kWidth, preferredHeight);
}

void SettingsContent::refresh()
{
    resetButton.setEnabled (processor.canEditSources() || processor.canEditSpeakers());

    if (showingHelp != processor.getShowHints())
    {
        showingHelp = processor.getShowHints();
        explainedTitle = explainedText = {};
        updateLayoutData();
        resized();
        repaint();
    }
}

void SettingsContent::showHelp (const Help& help)
{
    if (help.title != explainedTitle || help.text != explainedText)
    {
        explainedTitle = help.title;
        explainedText = help.text;
        repaint();
    }
}

void SettingsContent::explain (juce::Component& component)
{
    if (showingHelp)
        showHelp (findHelp (component, component.getLocalBounds().getCentre(), this));
}

void SettingsContent::mouseEnter (const juce::MouseEvent& e)
{
    if (showingHelp && e.eventComponent != nullptr)
        showHelp (findHelp (*e.eventComponent, e.getPosition(), this));
}

void SettingsContent::mouseMove (const juce::MouseEvent& e)
{
    mouseEnter (e);
}

void SettingsContent::paint (juce::Graphics& g)
{
    g.fillAll (colours::background);

    // The field that explains the setting under the mouse, along the bottom.
    if (showingHelp)
    {
        const auto box = juce::Rectangle<int> (12, getHeight() - 12 - (kHelpHeight - 8), getWidth() - 24, kHelpHeight - 8);
        g.setColour (colours::help.withAlpha (1.0f));
        g.fillRoundedRectangle (box.toFloat(), 10.0f);
        g.setColour (colours::helpLine);
        g.drawRoundedRectangle (box.toFloat().reduced (0.5f), 10.0f, 1.0f);

        auto area = box.reduced (12, 5);
        g.setColour (colours::text);
        g.setFont (uiFont (12.0f, true));
        g.drawText (explainedTitle, area.removeFromTop (14), juce::Justification::centredLeft);
        g.setFont (uiFont (11.5f));
        g.drawFittedText (explainedText, area, juce::Justification::topLeft, 4, 0.85f);
    }

    // The cards behind the groups of the tab that shows (as in the main window's column).
    if (! tabs.empty())
    {
        const auto origin = getLocalBounds().reduced (12, 12).withTrimmedTop (kTabBarHeight + 10).getPosition();
        const auto& tab = tabs[(size_t) activeTab];
        for (int i = 0; i < (int) tab.cards.size(); ++i)
        {
            const auto card = tab.cards[(size_t) i].translated (origin.x, origin.y);
            g.setColour (colours::panel);
            g.fillRoundedRectangle (card.toFloat(), 12.0f);
            g.setColour (colours::muted);
            g.setFont (uiFont (12.0f).withExtraKerningFactor (0.12f));
            g.drawText (tab.cardTitles[i].toUpperCase(), card.reduced (kCardPad, 0).withHeight (kCardHeader + 4), juce::Justification::centredLeft);
        }
    }
}

void SettingsContent::resized()
{
    if (! tabs.empty())
    {
        repaint();   // the cards depend on the tab and on the layout
        auto page = getLocalBounds().reduced (12, 12);

        auto bar = page.removeFromTop (kTabBarHeight);
        const int buttonWidth = bar.getWidth() / std::max ((int) tabButtons.size(), 1);
        for (auto& button : tabButtons)
            button->setBounds (bar.removeFromLeft (buttonWidth).reduced (1, 0));

        page.removeFromTop (10);
        for (const auto& item : tabs[(size_t) activeTab].items)
        {
            if (item.control == nullptr)
                continue;                                                        // the start of a group: drawn in paint()

            auto r = item.bounds.translated (page.getX(), page.getY());
            if (item.caption == nullptr)
            {
                item.control->setBounds (item.controlWidth > 0 ? r.withWidth (item.controlWidth).reduced (0, 1) : r);   // a control that takes the whole row
            }
            else
            {
                item.caption->setBounds (r.removeFromLeft (kLabelWidth));
                item.control->setBounds ((item.controlWidth > 0 ? r.removeFromLeft (item.controlWidth) : r).reduced (0, 2));
            }
        }

        return;
    }

    auto area = getLocalBounds().reduced (12, 12);
    const auto section = [&] (juce::Label& header)
    {
        header.setBounds (area.removeFromTop (kRowHeight));
        area.removeFromTop (4);
    };

    section (layoutHeader);
    resetButton.setBounds (area.removeFromTop (kRowHeight).withWidth (160).reduced (0, 1));
    if (! pluginRows.empty())
        area.removeFromTop (10);

    for (auto& pluginRow : pluginRows)
    {
        auto r = area.removeFromTop (pluginRow.height);
        if (pluginRow.control == nullptr)
        {
            if (pluginRow.caption != nullptr)
                pluginRow.caption->setBounds (r);                                // a heading (a group is not shown in the single column)
        }
        else if (pluginRow.caption == nullptr)
            pluginRow.control->setBounds (r);                                    // a control that takes the whole row
        else
        {
            pluginRow.caption->setBounds (r.removeFromLeft (kLabelWidth));
            pluginRow.control->setBounds (r.reduced (0, 2));
        }
    }
    area.removeFromTop (10);

    section (oscHeader);
    oscPanel.setBounds (area.removeFromTop (OscSettingsPanel::kHeight).withWidth (OscSettingsPanel::kWidth));
}

//==============================================================================
SettingsWindow::SettingsWindow (const juce::String& title, SettingsContent& content)
    : juce::DocumentWindow (title, colours::background, juce::DocumentWindow::closeButton), settings (content)
{
    setUsingNativeTitleBar (true);

    // Plug-in windows are usually floating windows of the host; an ordinary window would open behind them.
    setAlwaysOnTop (true);

    // The content goes in a viewport: with many rows (ViMiC has more than fit on a laptop screen) it scrolls instead of being cut off.
    viewport.setViewedComponent (&content, false);
    viewport.setScrollBarsShown (true, false);
    setContentNonOwned (&viewport, true);
    setResizable (false, false);

    content.onSizeChanged = [this] { fitToContent(); };
    sendLookAndFeelChange(); // the content made its parts before it was in this window
}

void SettingsWindow::fitToContent()
{
    // Leave room for the title bar and the menu bar and dock around the window.
    int maxHeight = 100000;
    if (const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        maxHeight = std::max (300, juce::roundToInt (display->userBounds.getHeight()) - 110);

    const int wanted = settings.getPreferredHeight();
    scrolling = wanted > maxHeight;
    setContentComponentSize (SettingsContent::kWidth + (scrolling ? viewport.getScrollBarThickness() : 0), std::min (wanted, maxHeight));
}

void SettingsWindow::show (juce::Component* around)
{
    if (! isVisible())
    {
        fitToContent();
        placeBeside (*this, around);
    }

    setAlwaysOnTop (true);
    setVisible (true);
    settings.refresh();
    toFront (true);
}
}
