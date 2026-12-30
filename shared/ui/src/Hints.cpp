// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file Hints.cpp
    @brief The Hints field. */

#include "tlos/Hints.h"

namespace tlos
{
juce::String Hint::toText() const
{
    juce::StringArray lines { heading };
    if (group.isNotEmpty())
        lines.add (group);
    if (position.isNotEmpty())
        lines.add (position);

    for (const auto& g : groups)
    {
        lines.add (g.title);
        for (const auto& row : g.rows)
            lines.add (row.keys.joinIntoString ("+") + ": " + row.text);
    }

    return lines.joinIntoString ("\n");
}

void HintsPane::setHint (const Hint& next)
{
    if (next != hint)
    {
        hint = next;
        repaint();
    }
}

namespace
{
constexpr int kPadding = 12;      ///< Space inside the overlay.
constexpr int kOverlayRow = 21;   ///< Height of a gesture row in the overlay.

/** Draws the key caps of a gesture from `area`'s left edge. */
void drawKeys (juce::Graphics& g, juce::Rectangle<int> area, const juce::StringArray& keys, float fontSize, float capHeight)
{
    g.setFont (uiFont (fontSize));
    for (const auto& key : keys)
    {
        const int width = juce::roundToInt (juce::GlyphArrangement::getStringWidth (uiFont (fontSize), key)) + 10;
        const auto cap = area.removeFromLeft (width).toFloat().withSizeKeepingCentre ((float) width, capHeight);
        area.removeFromLeft (3);
        g.setColour (colours::knob);
        g.fillRoundedRectangle (cap, 4.0f);
        g.setColour (colours::text);
        g.drawText (key, cap, juce::Justification::centred);
    }
}
}

void HintsPane::setExpanded (bool shouldBeExpanded)
{
    if (expanded != shouldBeExpanded)
    {
        expanded = shouldBeExpanded;
        repaint();
    }
}

int HintsPane::getPreferredHeight() const
{
    if (! expanded)
        return kToggleRow;

    int height = kPadding + 18 + (hint.group.isNotEmpty() ? 16 : 0);
    for (const auto& group : hint.groups)
        height += 8 + 18 + (int) group.rows.size() * kOverlayRow;
    return height + 8 + kToggleRow;
}

void HintsPane::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    g.setColour (colours::help);
    g.fillRoundedRectangle (bounds, 10.0f);
    g.setColour (colours::helpLine);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 10.0f, 1.0f);

    if (! expanded)
        return;

    // The row of the switch, at the bottom, under a thin line.
    g.drawHorizontalLine (getHeight() - kToggleRow, (float) kPadding, (float) (getWidth() - kPadding));
    auto area = getLocalBounds().withTrimmedBottom (kToggleRow).reduced (kPadding, 0).withTrimmedTop (kPadding);

    // What is under the mouse.
    auto head = area.removeFromTop (18);
    if (! hint.colour.isTransparent())
    {
        g.setColour (hint.colour);
        g.fillEllipse (head.removeFromLeft (10).toFloat().withSizeKeepingCentre (10.0f, 10.0f));
        head.removeFromLeft (6);
    }
    g.setColour (colours::text);
    g.setFont (uiFont (13.0f, true));
    g.drawText (hint.heading, head, juce::Justification::centredLeft);
    g.setColour (colours::helpText);
    g.setFont (uiFont (12.0f));
    g.drawText (hint.position, head, juce::Justification::centredRight);

    if (hint.group.isNotEmpty())
        g.drawText (hint.group, area.removeFromTop (16), juce::Justification::centredLeft);

    constexpr int keyColumn = 148;
    for (const auto& group : hint.groups)
    {
        area.removeFromTop (8);
        g.setColour (colours::helpText);
        g.setFont (uiFont (11.0f));
        g.drawText (group.title, area.removeFromTop (18), juce::Justification::centredLeft);

        for (const auto& row : group.rows)
        {
            if (area.getHeight() < kOverlayRow)
                return;

            auto line = area.removeFromTop (kOverlayRow);
            drawKeys (g, line.removeFromLeft (keyColumn), row.keys, 11.0f, 17.0f);
            g.setColour (colours::text);
            g.setFont (uiFont (12.0f));
            g.drawFittedText (row.text, line, juce::Justification::centredLeft, 2, 0.85f);
        }
    }
}
}
