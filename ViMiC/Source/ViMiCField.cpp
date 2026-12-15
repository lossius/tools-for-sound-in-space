// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file ViMiCField.cpp
    @brief The lobes and links of ViMiC's pad. */

#include "ViMiCField.h"
#include "tlos/LookAndFeel.h"
#include "vimic/Directivity.h"

#include <algorithm>
#include <cmath>
#include <numbers>

ViMiCField::ViMiCField (ViMiCAudioProcessor& p)
    : FieldComponent (p), vimicProcessor (p)
{
    refresh(); // the base class could not call updateOverlay() while it was being constructed
}

void ViMiCField::updateOverlay (const tlos::IncludedSpeakers& speakers, const std::vector<tlos::VirtualSpeaker>&)
{
    includedSpeakers = speakers;
}

/** @return How much of a lobe's length shows in the plan view when its axis is tilted by `pitch` radians (cos, never less than 0.2, so a lobe pointing straight up or down stays visible). */
static float planScale (double pitch) noexcept
{
    return (float) std::max (0.2, std::cos (pitch));
}

juce::Path ViMiCField::lobePath (double ratio, int power, bool restrictPolarity, float radius)
{
    juce::Path path;
    const int steps = 90;

    for (int i = 0; i <= steps; ++i)
    {
        const double angle = 2.0 * std::numbers::pi * i / steps;                       // from the axis, counter-clockwise
        const double size = std::abs (vimic::directivity (ratio, power, std::cos (angle), restrictPolarity));
        const float x = (float) (-std::sin (angle) * size) * radius;                    // the axis points up the screen, counter-clockwise is to the left
        const float y = (float) (-std::cos (angle) * size) * radius;
        if (i == 0)
            path.startNewSubPath (x, y);
        else
            path.lineTo (x, y);
    }

    path.closeSubPath();
    return path;
}

double ViMiCField::overlayStateKey() const
{
    // Everything the lobes and arrows show, so that a change from the Selection card, a table or the host is drawn at once.
    const auto room = vimicProcessor.getRoomSettings();
    const auto settings = vimicProcessor.getPathSettings();
    double key = room.room.width + 1000.0 * room.room.depth + 1.0e6 * (settings.restrictPolarity ? 1.0 : 0.0) + 2.0e6 * settings.micPower + 3.0e6 * settings.sourcePower;
    const auto mix = [&key] (double v) { key = key * 1.000003 + v; };
    for (const auto& mic : vimicProcessor.getMicrophones (includedSpeakers))
    {
        mix (mic.pattern);
        mix (mic.yaw);
        mix (mic.pitch);
    }
    for (int s = 0; s < vimicProcessor.getActiveSources(); ++s)
    {
        const auto source = vimicProcessor.getSource (s);
        mix (source.pattern);
        mix (source.yaw);
        mix (source.pitch);
    }
    return key;
}

void ViMiCField::paintBackdrop (juce::Graphics& g)
{
    // The room, always (it is the room of the reflections and the extent of the scene): the same dashed outline and faint tint as the region without falloff in the other plugins.
    const auto room = vimicProcessor.getRoomSettings();
    {
        const double w = 0.5 * room.room.width, d = 0.5 * room.room.depth;
        const std::vector<tlos::Vec2> corners { { -w, -d }, { w, -d }, { w, d }, { -w, d } };
        paintFalloffRegion (g, tlos::Hull (corners));
    }

    const auto settings = vimicProcessor.getPathSettings();
    const auto mics = vimicProcessor.getMicrophones (includedSpeakers);

    // Neutral, as all speakers are: a faint tint with an outline.
    for (const auto& mic : mics)
    {
        const auto centre = toView (mic.position.x, mic.position.y);
        auto lobe = lobePath (mic.pattern, settings.micPower, settings.restrictPolarity, 34.0f * planScale (mic.pitch));
        lobe.applyTransform (juce::AffineTransform::rotation ((float) -mic.yaw).translated (centre.x, centre.y));
        g.setColour (tlos::colours::muted.withAlpha (0.08f));
        g.fillPath (lobe);
        g.setColour (tlos::colours::muted.withAlpha (0.55f));
        g.strokePath (lobe, juce::PathStrokeType (1.0f));
    }

    // Sources that radiate more in one direction: the lobe of the pattern and an arrow along the yaw, in the source's own colour. Omni sources have no direction.
    const auto groups = vimicProcessor.getSourceGroups();
    for (int s = 0; s < vimicProcessor.getActiveSources(); ++s)
    {
        const auto source = vimicProcessor.getSource (s);
        if (source.pattern > 0.999)
            continue;

        const auto centre = toView (source.position.x, source.position.y);
        const auto colour = sourceColour (s, groups);
        const auto turn = juce::AffineTransform::rotation ((float) -source.yaw).translated (centre.x, centre.y);

        auto lobe = lobePath (source.pattern, settings.sourcePower, true, 40.0f * planScale (source.pitch));
        lobe.applyTransform (turn);
        g.setColour (colour.withAlpha (0.14f));
        g.fillPath (lobe);
        g.setColour (colour.withAlpha (0.7f));
        g.strokePath (lobe, juce::PathStrokeType (1.0f));

        // The arrow starts outside the source's circle and points the way it radiates (up the screen before it is turned).
        juce::Path arrow;
        const float reach = 12.0f + 32.0f * planScale (source.pitch);
        arrow.startNewSubPath (0.0f, -12.0f);
        arrow.lineTo (0.0f, -reach);
        arrow.startNewSubPath (-4.0f, -reach + 5.0f);
        arrow.lineTo (0.0f, -reach - 1.0f);
        arrow.lineTo (4.0f, -reach + 5.0f);
        arrow.applyTransform (turn);
        g.strokePath (arrow, juce::PathStrokeType (1.5f));
    }
}

tlos::SourceGains ViMiCField::getLinkGains (int sourceIndex, tlos::Vec2 position, double) const
{
    auto source = vimicProcessor.getSource (sourceIndex);
    source.position = position;            // the position the pad asks about (a source being dragged)
    const auto settings = vimicProcessor.getPathSettings();
    const auto mics = vimicProcessor.getMicrophones (includedSpeakers);

    std::vector<float> gains (mics.size(), 0.0f);
    float strongest = 0.0f;
    for (size_t i = 0; i < mics.size(); ++i)
    {
        gains[i] = (float) std::abs (vimic::computeDirectPath (source, mics[i], settings).gain);
        strongest = std::max (strongest, gains[i]);
    }

    // Leave out what is more than 20 dB below the strongest, so that the pad stays readable.
    tlos::SourceGains shown;
    for (size_t i = 0; i < mics.size() && shown.count < tlos::kMaxGainEntries; ++i)
        if (gains[i] > 0.0f && gains[i] >= 0.1f * strongest)
        {
            shown.speaker[(size_t) shown.count] = includedSpeakers.channelOf[i];   // output channel
            shown.gain[(size_t) shown.count] = gains[i];
            ++shown.count;
        }

    return shown;
}
