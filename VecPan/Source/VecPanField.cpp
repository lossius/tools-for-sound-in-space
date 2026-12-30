// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file VecPanField.cpp
    @brief The speaker pairs and links of VecPan's pad. */

#include "VecPanField.h"
#include "tlos/LookAndFeel.h"

#include <cmath>
#include <numbers>

VecPanField::VecPanField (VecPanAudioProcessor& p)
    : FieldComponent (p), vbapProcessor (p)
{
    refresh(); // the base class could not call updateOverlay() while it was being constructed
}

void VecPanField::updateOverlay (const tlos::IncludedSpeakers& speakers, const std::vector<tlos::VirtualSpeaker>&)
{
    includedSpeakers = speakers;
    layout = vecpan::Layout (speakers.positions);
}

double VecPanField::overlayStateKey() const
{
    return vbapProcessor.getSettings().centreRadius;
}

void VecPanField::paintBackdrop (juce::Graphics& g)
{
    // The centre radius: inside it a source is blended towards an even share over all speakers, fully at the middle and not at all at the edge,
    // so a disc that is a little lighter at the middle and fades out shows where it reaches.
    if (const double centreRadius = vbapProcessor.getSettings().centreRadius; centreRadius > 0.0)
    {
        const auto centre = toView (0.0, 0.0);
        const float r = std::abs (toView (centreRadius, 0.0).x - centre.x);
        juce::ColourGradient fade (tlos::colours::muted.withAlpha (0.13f), centre, tlos::colours::muted.withAlpha (0.0f), centre.translated (r, 0.0f), true);
        g.setGradientFill (fade);
        g.fillEllipse (centre.x - r, centre.y - r, 2.0f * r, 2.0f * r);
    }

    // The reference circle, where the level of a source starts to fall off (only if the speakers surround an area, as the falloff needs).
    if (layout.hull().hasArea())
        paintFalloffCircle (g, layout.referenceRadius());
}

void VecPanField::paintOverlay (juce::Graphics& g)
{
    const auto& entries = layout.entries();
    const auto& pairs = layout.pairs();

    // Thin lines, as TriPan's triangulation. A single speaker has no pair; a wide gap (180 degrees or more)
    // has no vector base, so it gets no line.
    g.setColour (tlos::colours::geometry);
    if (entries.size() < 2)
        return;

    for (size_t i = 0; i < entries.size(); ++i)
    {
        if (pairs[i].wide)
            continue;

        const auto& a = includedSpeakers.positions[(size_t) entries[i].speaker];
        const auto& b = includedSpeakers.positions[(size_t) entries[(i + 1) % entries.size()].speaker];
        const auto p = toView (a.x, a.y), q = toView (b.x, b.y);
        g.drawLine (p.x, p.y, q.x, q.y, 1.0f);
    }
}

std::optional<VecPanField::PerceivedMarker> VecPanField::getPerceivedMarker (tlos::Vec2 position, double spread) const
{
    const double distance = std::hypot (position.x, position.y);
    const double weight = vecpan::directionalWeight (distance, vbapProcessor.getSettings().centreRadius);
    const double radius = layout.referenceRadius();

    if (! (weight > 0.0) || ! (radius > 0.0))
        return std::nullopt;

    const double azimuth = vecpan::azimuthOf (position);
    const auto onCircle = [this, radius] (double a) { return toView (-radius * std::sin (a), radius * std::cos (a)); };

    const auto heard = vecpan::perceivedAzimuth (layout, azimuth);
    if (! heard)
        return std::nullopt;

    PerceivedMarker marker;
    marker.position = onCircle (*heard);
    marker.strength = (float) weight;

    // The spread is an angular width (see vecpan::computeGains); each direction in it is heard where the speakers put it.
    if (spread > 0.0)
    {
        const double width = std::atan2 (spread, distance);
        const int steps = std::max (2, (int) std::ceil (2.0 * width / (2.0 * std::numbers::pi / 180.0)));
        for (int i = 0; i <= steps; ++i)
            if (const auto a = vecpan::perceivedAzimuth (layout, azimuth - width + 2.0 * width * i / steps))
                marker.arc.push_back (onCircle (*a));
    }

    return marker;
}

void VecPanField::paintSourceFocus (juce::Graphics& g, tlos::Vec2 position, double spread, juce::Colour colour) const
{
    const auto marker = getPerceivedMarker (position, spread);
    if (! marker)
        return;

    const float alpha = marker->strength;

    if (marker->arc.size() > 1)
    {
        juce::Path arc;
        arc.startNewSubPath (marker->arc.front());
        for (size_t i = 1; i < marker->arc.size(); ++i)
            arc.lineTo (marker->arc[i]);
        g.setColour (colour.withAlpha (0.55f * alpha));
        g.strokePath (arc, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    constexpr float kRing = 5.0f; // radius of the ring, pad pixels

    const auto from = toView (position.x, position.y);
    if (from.getDistanceFrom (marker->position) > kRing)
    {
        const float dashes[] { 4.0f, 4.0f };
        g.setColour (colour.withAlpha (0.9f * alpha));
        g.drawDashedLine ({ from, marker->position }, dashes, 2, 1.2f);
    }

    g.setColour (colour.withAlpha (alpha));
    g.drawEllipse (juce::Rectangle<float> (2.0f * kRing, 2.0f * kRing).withCentre (marker->position), 1.6f);
}

tlos::SourceGains VecPanField::getLinkGains (int, tlos::Vec2 position, double spread) const
{
    const auto gains = vecpan::computeGains (layout, position, spread, vbapProcessor.getSettings());

    tlos::SourceGains shown;
    for (int i = 0; i < gains.count; ++i)
    {
        shown.speaker[(size_t) shown.count] = includedSpeakers.channelOf[(size_t) gains.speaker[(size_t) i]]; // output channel
        shown.gain[(size_t) shown.count] = gains.gain[(size_t) i];
        ++shown.count;
    }

    return shown;
}
