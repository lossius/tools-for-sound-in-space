// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file Setups.h
    @brief The catalogue of built-in setups: position files compiled into the plug-ins, with what a menu needs to know about each. */

#pragma once

#include <juce_core/juce_core.h>

#include <vector>

/** Built-in speaker, microphone and source setups. */
namespace tlos::setups
{
/** One setup: a position file (see PositionIO.h) and what it says about itself. */
struct Setup
{
    juce::String name;          ///< The menu text (root attribute `name`, else the file name).
    int channels = 0;           ///< How many channels it places (its highest index).
    int order = 50;             ///< Place among the setups with the same channel count (root attribute `order`; smaller first).
    bool manualVirtual = false; ///< Whether it brings its own virtual speakers (only offered where those exist).
    bool sourcesOnly = false;   ///< Only for placing sources (root attribute `use="sources"`): a flattened layout with height channels.
    juce::StringArray labels;   ///< The channel labels in channel order; empty if the file has none.
    juce::String xml;           ///< The file's text.
    juce::String submenu;       ///< The submenu of the setup menu it stands in (root attribute `menu`); empty = the list itself.
};

/** @return The setup a file describes, or an empty name if it is not a position file. @param xml  The text. @param fallbackName  Used if the file has no name. */
Setup parse (const juce::String& xml, const juce::String& fallbackName = {});

/** @return Every setup in `texts`, by channel count (fewest first), then `order`, then name. @param texts  File contents. */
std::vector<Setup> parseAll (const juce::StringArray& texts);

/** @return The contents of the speaker layouts compiled into every plug-in. */
juce::StringArray builtInSpeakerLayouts();
}
