// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file Hints.h
    @brief What the Hints pane says, and the pane that says it. */

#pragma once

#include "tlos/LookAndFeel.h"

#include <vector>

namespace tlos
{
/** One thing that can be done: the keys and mouse actions of the gesture, and what it does. */
struct HintRow
{
    juce::StringArray keys;   ///< Drawn as key caps, for example {"Option", "Drag"}.
    juce::String text;        ///< The effect, in plain words.
};

/** A few rows that belong together, under a subheading. */
struct HintGroup
{
    juce::String title;           ///< The subheading.
    std::vector<HintRow> rows;    ///< The gestures.
};

/** What the pane shows: what is under the mouse, and what can be done with it. */
struct Hint
{
    juce::String heading;             ///< "Source 3", "Speaker 2" or "Pad".
    juce::String group;               ///< For a source in a group: "Group 1 (3 sources)"; else empty.
    juce::String position;            ///< Where it is; empty for the pad.
    juce::Colour colour;              ///< The colour of a source; transparent otherwise.
    std::vector<HintGroup> groups;    ///< The gestures.

    /** @return Everything as plain text, one line per row ("Option+Drag: Spread wider / narrower"). */
    juce::String toText() const;

    /** @return Whether two hints say the same. @param other  The hint to compare with. */
    bool operator== (const Hint& other) const { return colour == other.colour && toText() == other.toText(); }
    /** @return Whether two hints differ. @param other  The hint to compare with. */
    bool operator!= (const Hint& other) const { return ! (*this == other); }
};

/** The Hints field in the lower left corner of the pad, in a blue-grey tint (so that it reads as help and not as a control). Collapsed it is only the
    surface behind the Hints switch; expanded it grows upwards from there and lists all the gestures for what is under the mouse. The switch
    itself is a button of the editor that lies over the bottom of the field, so it stays in the same place. The mouse passes through the field. */
class HintsPane final : public juce::Component
{
public:
    static constexpr int kWidth = 340;            ///< Width in pixels when expanded.
    static constexpr int kCollapsedWidth = 80;    ///< Width in pixels when collapsed.
    static constexpr int kToggleRow = 32;         ///< Height of the row of the switch, and of the collapsed field.

    /** Creates the field; the mouse passes through it. */
    HintsPane() { setInterceptsMouseClicks (false, false); }

    /** Shows a hint (repaints only if it differs). @param next  What to show. */
    void setHint (const Hint& next);

    /** @return The hint shown. */
    const Hint& getHint() const noexcept { return hint; }

    /** Expands the field (the hints are listed) or collapses it. @param shouldBeExpanded  Whether to expand it. */
    void setExpanded (bool shouldBeExpanded);

    /** @return Whether the hints are listed. */
    bool isExpanded() const noexcept { return expanded; }

    /** @return The height the field needs, in pixels. */
    int getPreferredHeight() const;

    /** Draws the field and, when expanded, the hint. */
    void paint (juce::Graphics& g) override;

private:
    Hint hint;                 ///< What is shown.
    bool expanded = false;     ///< Whether the hints are listed.
};
}
