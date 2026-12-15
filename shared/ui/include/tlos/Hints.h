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

/** The hints overlay: all the gestures for what is under the mouse, drawn over the lower left corner of the pad in a blue-grey tint (so that
    it reads as help and not as a control). The mouse passes through it. */
class HintsPane final : public juce::Component
{
public:
    static constexpr int kWidth = 340;   ///< Width in pixels.

    /** Creates the overlay; the mouse passes through it. */
    HintsPane() { setInterceptsMouseClicks (false, false); }

    /** Shows a hint (repaints only if it differs). @param next  What to show. */
    void setHint (const Hint& next);

    /** @return The hint shown. */
    const Hint& getHint() const noexcept { return hint; }

    /** @return The height the shown hint needs, in pixels. */
    int getPreferredHeight() const;

    /** Draws the overlay and the hint. */
    void paint (juce::Graphics& g) override;

private:
    Hint hint;            ///< What is shown.
};

/** The hint strip along the bottom of the window: one line with what is under the mouse and the first few gestures for it, as many as fit.
    A message (the outcome of an import or export) replaces it for a few seconds. */
class HintStrip final : public juce::Component
{
public:
    /** Shows a hint (repaints only if it differs). @param next  What to show. */
    void setHint (const Hint& next);

    /** @return The hint shown. */
    const Hint& getHint() const noexcept { return hint; }

    /** Shows a message in place of the hint. @param message  The message; empty brings the hint back. */
    void setStatus (const juce::String& message);

    /** @return The message shown, or empty. */
    const juce::String& getStatus() const noexcept { return status; }

    /** @return The number of gestures that fitted in the last drawing (for tests). */
    int getShownRows() const noexcept { return shownRows; }

    /** Draws the line. */
    void paint (juce::Graphics& g) override;

private:
    Hint hint;               ///< What is shown.
    juce::String status;     ///< The message that replaces the hint.
    int shownRows = 0;       ///< How many gestures fitted in the last drawing.
};
}
