// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file IconButton.h
    @brief A button that shows a drawn icon instead of text, so that it looks the same on every platform. */

#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace tlos
{
/** A push button with an icon that is drawn as vector graphics (not a font glyph), so that it looks the same on
    macOS and Windows and needs no font. The background is the look and feel's button, so it matches the text buttons.
    The icon uses the text colour of the button and is dimmed while the button is disabled. */
class IconButton final : public juce::TextButton
{
public:
    /** Which icon to draw. */
    enum class Icon
    {
        ZoomIn,    ///< A magnifying glass with a plus.
        ZoomOut,   ///< A magnifying glass with a minus.
        More,      ///< Three dots in a row: a menu with more.
        Focus      ///< Four corners round a dot: show what matters.
    };

    /** Creates the button.
        @param icon   The icon to draw.
        @param title  The name of the button for screen readers (it has no text). */
    IconButton (Icon icon, const juce::String& title) : iconToDraw (icon)
    {
        setTitle (title);
        setName (title);
        getProperties().set ("flat", true);
    }

    /** @return The icon of the button. */
    Icon getIcon() const noexcept { return iconToDraw; }

    /** Draws the button's background and then the icon. */
    void paintButton (juce::Graphics& g, bool isMouseOver, bool isButtonDown) override
    {
        getLookAndFeel().drawButtonBackground (g, *this, findColour (buttonColourId), isMouseOver, isButtonDown);

        const auto colour = findColour (textColourOffId).withMultipliedAlpha (isEnabled() ? 1.0f : 0.4f);
        const auto bounds = getLocalBounds().toFloat();
        g.setColour (colour);

        if (iconToDraw == Icon::More)
        {
            for (int i = -1; i <= 1; ++i)
                g.fillEllipse (juce::Rectangle<float> (3.0f, 3.0f).withCentre (bounds.getCentre().translated (6.0f * (float) i, 0.0f)));
            return;
        }

        if (iconToDraw == Icon::Focus)
        {
            const float half = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.27f, arm = half * 0.6f;
            const auto c = bounds.getCentre();
            juce::Path corners;
            for (const float x : { -1.0f, 1.0f })
                for (const float y : { -1.0f, 1.0f })
                {
                    corners.startNewSubPath (c.x + x * half, c.y + y * (half - arm));
                    corners.lineTo (c.x + x * half, c.y + y * half);
                    corners.lineTo (c.x + x * (half - arm), c.y + y * half);
                }
            g.strokePath (corners, juce::PathStrokeType (1.5f));
            g.fillEllipse (juce::Rectangle<float> (4.0f, 4.0f).withCentre (c));
            return;
        }

        const float size = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.55f;
        const auto box = juce::Rectangle<float> (size, size).withCentre (bounds.getCentre());

        // The lens: a circle in the upper left of the box; the handle: a short thick line to the lower right.
        const float radius = size * 0.36f;
        const auto centre = juce::Point<float> (box.getX() + radius + 0.5f, box.getY() + radius + 0.5f);
        g.drawEllipse (juce::Rectangle<float> (2.0f * radius, 2.0f * radius).withCentre (centre), 1.5f);
        const auto handleStart = centre + juce::Point<float> (radius, radius) * 0.72f;
        g.drawLine (juce::Line<float> (handleStart, box.getBottomRight()), 2.0f);

        // The sign in the lens.
        const float arm = radius * 0.55f;
        g.drawLine (centre.x - arm, centre.y, centre.x + arm, centre.y, 1.4f);
        if (iconToDraw == Icon::ZoomIn)
            g.drawLine (centre.x, centre.y - arm, centre.x, centre.y + arm, 1.4f);
    }

private:
    Icon iconToDraw;   ///< The icon.
};
}
