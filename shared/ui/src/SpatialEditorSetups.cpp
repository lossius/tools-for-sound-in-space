// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file SpatialEditorSetups.cpp
    @brief The setup menus of the Sources and Speakers cards. */

#include "tlos/SpatialEditor.h"

namespace tlos
{
namespace
{
/** The IDs of the items that are not built-in setups (those have their index in getSetups() plus one). */
enum SetupItem { itemRing = 1000, itemFrontArc, itemLoad, itemSave, itemUserFirst = 2000 };

/** A row of the setup menu: the channel count in the margin, the name, and the channel order at the right. */
class SetupRow final : public juce::PopupMenu::CustomComponent
{
public:
    /** Creates a row. @param countText  The number of channels, or empty within a group. @param setupName  The name.
        @param channelOrder  The labels. @param isCurrent  The setup in use. @param isTooLarge  Needs more channels than the track has. */
    SetupRow (juce::String countText, juce::String setupName, juce::String channelOrder, bool isCurrent, bool isTooLarge)
        : count (std::move (countText)), name (std::move (setupName)), order (std::move (channelOrder)), current (isCurrent), tooLarge (isTooLarge) {}

    /** Reports the room the texts need. @param width  Set to the width. @param height  Set to the height. */
    void getIdealSize (int& width, int& height) override
    {
        width = kMargin + textWidth (nameFont(), name) + (order.isEmpty() ? 0 : kGap + textWidth (orderFont(), order)) + 14;
        height = 23;
    }

    /** Draws the row. @param g  Where to draw. */
    void paint (juce::Graphics& g) override
    {
        auto area = getLocalBounds();
        if (current || isItemHighlighted())
        {
            g.setColour (isItemHighlighted() ? colours::selected : colours::selected.withAlpha (0.55f));
            g.fillRoundedRectangle (area.reduced (4, 1).toFloat(), 5.0f);
        }

        g.setFont (uiFont (12.0f, true));
        g.setColour (colours::muted);
        g.drawText (count, area.removeFromLeft (kMargin - 10), juce::Justification::centredRight);
        area.removeFromLeft (10);
        area.removeFromRight (14);

        g.setFont (orderFont());
        g.setColour (colours::muted.withAlpha (tooLarge ? 0.5f : 1.0f));
        g.drawText (order, area, juce::Justification::centredRight);
        g.setFont (nameFont());
        g.setColour (tooLarge ? colours::muted : colours::text);
        g.drawText (name, area, juce::Justification::centredLeft);
    }

private:
    static constexpr int kMargin = 40;  ///< Width of the column with the channel count.
    static constexpr int kGap = 24;     ///< Least space between the name and the channel order.

    /** @return The font of the name. */
    juce::Font nameFont() const { return uiFont (13.0f, current); }
    /** @return The font of the channel order. */
    static juce::Font orderFont() { return uiFont (11.0f); }
    /** @return The width of `text`. @param font  Its font. @param text  The text. */
    static int textWidth (const juce::Font& font, const juce::String& text) { return juce::roundToInt (juce::GlyphArrangement::getStringWidth (font, text)) + 2; }

    juce::String count;  ///< The number of channels, or empty.
    juce::String name;   ///< The name of the setup.
    juce::String order;  ///< Its channel labels.
    bool current;        ///< Whether it is the setup in use.
    bool tooLarge;       ///< Whether it needs more channels than the track has.
};
}

juce::Array<juce::File> SpatialEditor::userSetups (io::Kind kind) const
{
    auto files = owner.getSetupFolder (kind == io::Kind::Speakers).findChildFiles (juce::File::findFiles, false, "*.xml");
    files.sort();
    return files;
}

juce::PopupMenu SpatialEditor::createSetupMenu (io::Kind kind)
{
    const bool speakers = kind == io::Kind::Speakers;
    const int track = std::min (speakers ? owner.getTotalNumOutputChannels() : owner.getTotalNumInputChannels(), tlos::kMaxChannels);
    const auto current = owner.getSetupName (speakers);
    const auto setups = owner.getSetups (speakers);

    juce::PopupMenu menu;
    menu.setLookAndFeel (&getLookAndFeel());

    // One flat list. The number of channels stands in the margin, once for each group of setups with the same number.
    int shownCount = 0;
    juce::PopupMenu* into = &menu;
    const auto add = [&] (int id, int channels, const juce::String& name, const juce::String& order)
    {
        juce::PopupMenu::Item item (name);
        item.itemID = id;
        item.isTicked = name == current;
        item.customComponent = new SetupRow (channels != shownCount ? juce::String (channels) : juce::String(),
                                             name, order, item.isTicked, channels > track);
        into->addItem (std::move (item));
        shownCount = channels;
    };
    const auto heading = [&] (const juce::String& text)
    {
        menu.addSectionHeader (text);
        shownCount = 0;
    };

    // Not setups of a fixed size: they spread however many sources are in use, so no number stands in the margin.
    if (! speakers)
    {
        const int sources = owner.getActiveSources();
        heading ("Arrange the current " + juce::String (sources) + (sources == 1 ? " source" : " sources"));
        for (const auto& [id, name] : { std::pair<int, const char*> { itemRing, "Ring" }, { itemFrontArc, "Front arc" } })
        {
            juce::PopupMenu::Item item (name);
            item.itemID = id;
            item.isTicked = current == name;
            item.customComponent = new SetupRow ({}, name, {}, item.isTicked, false);
            menu.addItem (std::move (item));
        }
        menu.addSeparator();
        shownCount = 0;
    }

    bool tooLarge = false;
    for (int i = 0; i < (int) setups.size(); ++i)
    {
        const auto& s = setups[(size_t) i];
        if (s.submenu.isNotEmpty())
            continue;
        if (s.channels > track && ! tooLarge)
        {
            tooLarge = true;
            heading ("More than the track's " + juce::String (track) + " channels");
        }
        else if (shownCount != 0 && s.channels != shownCount)
            menu.addSeparator();
        add (i + 1, s.channels, s.name, s.labels.joinIntoString (" "));
    }

    // Large families of layouts have a submenu each.
    juce::StringArray submenus;
    for (const auto& s : setups)
        if (s.submenu.isNotEmpty())
            submenus.addIfNotAlreadyThere (s.submenu);
    submenus.sort (true);
    if (! submenus.isEmpty())
        menu.addSeparator();
    for (const auto& title : submenus)
    {
        juce::PopupMenu group;
        group.setLookAndFeel (&getLookAndFeel());
        into = &group;
        shownCount = 0;
        bool ticked = false;
        for (int i = 0; i < (int) setups.size(); ++i)
            if (const auto& s = setups[(size_t) i]; s.submenu == title)
            {
                add (i + 1, s.channels, s.name, {});
                ticked = ticked || s.name == current;
            }
        into = &menu;
        shownCount = 0;
        menu.addSubMenu (title, group, true, nullptr, ticked);
    }

    const auto files = userSetups (kind);
    if (! files.isEmpty())
    {
        heading ("My setups");
        for (int i = 0; i < files.size(); ++i)
        {
            const auto file = files[i];
            const auto name = file.getFileNameWithoutExtension();
            add (itemUserFirst + i, setups::parse (file.loadFileAsString(), name).channels, name, {});
        }
    }

    menu.addSeparator();
    menu.addItem (itemLoad, juce::String (juce::CharPointer_UTF8 ("Load file\xe2\x80\xa6")));
    menu.addItem (itemSave, juce::String (juce::CharPointer_UTF8 ("Save current setup\xe2\x80\xa6")));
    return menu;
}

void SpatialEditor::showSetupMenu (io::Kind kind, juce::Component& button)
{
    createSetupMenu (kind).showMenuAsync (juce::PopupMenu::Options().withTargetComponent (button).withMaximumNumColumns (1),   // one column that scrolls
                                          [safe = juce::Component::SafePointer<SpatialEditor> (this), kind] (int item)
                                          {
                                              if (safe != nullptr && item != 0)
                                                  safe->chooseSetupItem (kind, item);
                                          });
}

void SpatialEditor::chooseSetupItem (io::Kind kind, int item)
{
    const bool speakers = kind == io::Kind::Speakers;

    if (item == itemLoad)
        chooseFileAndImport (kind);
    else if (item == itemSave)
        chooseFileAndExport (kind);
    else if (item == itemRing)
    {
        owner.applySourceRing();
        showStatus ("Setup: Ring");
    }
    else if (item == itemFrontArc)
    {
        owner.applyFrontArc();
        showStatus ("Setup: Front arc");
    }
    else
    {
        setups::Setup setup;
        if (item >= itemUserFirst)
        {
            const auto files = userSetups (kind);
            if (item - itemUserFirst < files.size())
            {
                const auto file = files[item - itemUserFirst];
                setup = setups::parse (file.loadFileAsString(), file.getFileNameWithoutExtension());
                setup.name = file.getFileNameWithoutExtension();   // the menu shows the file name
            }
        }
        else
        {
            const auto all = owner.getSetups (speakers);
            if (item > 0 && item <= (int) all.size())
                setup = all[(size_t) item - 1];
        }

        if (setup.xml.isEmpty())
            return;

        io::ImportReport report;
        const auto result = owner.applySetup (speakers, setup, report);
        if (result.failed())
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Setup not applied", result.getErrorMessage());
            return;
        }

        auto text = "Setup: " + setup.name;
        const int track = speakers ? owner.getTotalNumOutputChannels() : owner.getTotalNumInputChannels();
        if (setup.channels > track)
            text << " needs " << setup.channels << " channels, the track has " << track
                 << " (" << setup.channels - track << " missing)";
        showStatus (text);
    }

    syncControls();
}
}
