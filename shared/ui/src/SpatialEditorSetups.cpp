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

    juce::PopupMenu menu, larger;

    const auto add = [&current] (juce::PopupMenu& to, int id, const juce::String& name, const juce::String& order)
    {
        juce::PopupMenu::Item item (name);
        item.itemID = id;
        item.isTicked = name == current;
        item.shortcutKeyDescription = order;   // the channel order, at the right
        to.addItem (std::move (item));
    };

    if (! speakers)
    {
        menu.addSectionHeader (juce::String (track) + " channels, computed");
        add (menu, itemRing, "Ring", {});
        add (menu, itemFrontArc, "Front arc", {});
    }

    // Those that fit the track are listed directly (most channels first); only the others go into the submenu.
    int section = 0;
    for (int i = 0; i < (int) setups.size(); ++i)
    {
        const auto& s = setups[(size_t) i];
        auto& to = s.channels > track ? larger : menu;
        if (s.channels <= track && s.channels != section)
        {
            section = s.channels;
            menu.addSectionHeader (juce::String (section) + " channels");
        }
        add (to, i + 1, s.channels > track ? s.name + "  (" + juce::String (s.channels) + ")" : s.name, s.labels.joinIntoString (" "));
    }

    menu.addSeparator();
    if (larger.getNumItems() > 0)
        menu.addSubMenu ("Needs more than " + juce::String (track) + " channels", larger);

    juce::PopupMenu mine;
    const auto files = userSetups (kind);
    for (int i = 0; i < files.size(); ++i)
        add (mine, itemUserFirst + i, files.getReference (i).getFileNameWithoutExtension(), {});
    menu.addSubMenu ("My setups", mine, ! files.isEmpty());
    menu.addItem (itemLoad, juce::String (juce::CharPointer_UTF8 ("Load file\xe2\x80\xa6")));
    menu.addItem (itemSave, juce::String (juce::CharPointer_UTF8 ("Save current setup\xe2\x80\xa6")));
    return menu;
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
