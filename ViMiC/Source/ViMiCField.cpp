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

static constexpr double kOmni = 0.999; ///< A pattern ratio above this points nowhere.

/** @return How much of a lobe's length shows in the plan view when its axis is tilted by `pitch` radians (cos, never less than 0.2, so a lobe pointing straight up or down stays visible). */
static float planScale (double pitch) noexcept
{
    return (float) std::max (0.2, std::cos (pitch));
}

juce::Colour ViMiCField::patternColour (double pitch)
{
    const float tilt = (float) std::sin (pitch); // -1 straight down .. 1 straight up
    return tilt >= 0.0f ? tlos::colours::pattern.interpolatedWith (juce::Colours::white, 0.65f * tilt)
                        : tlos::colours::pattern.interpolatedWith (juce::Colours::black, -0.45f * tilt); // never so dark that it gets lost
}

juce::Path ViMiCField::lobePath (double ratio, double power, bool restrictPolarity, float radius)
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

// Defined here, beside the drawing of the lobes it shares with the pad.
juce::Path ViMiCAudioProcessor::getPatternOutline (bool forSpeakers, int index) const
{
    if (index < 0 || index >= tlos::kMaxChannels)
        return {};

    const auto& state = apvts;
    const auto valueOf = [&state] (const juce::String& id) { const auto* v = state.getRawParameterValue (id); return v != nullptr ? (double) v->load() : 0.0; };
    namespace p = vimic::params;
    const double ratio = valueOf (forSpeakers ? p::micPatternId (index) : p::srcPatternId (index));
    const double exponent = valueOf (forSpeakers ? p::micExponentId (index) : p::srcExponentId (index));
    const bool restricted = ! forSpeakers || valueOf (p::micPolarityId (index)) >= 0.5;
    const double yaw = valueOf (forSpeakers ? p::micYawId (index) : p::srcYawId (index));

    auto path = ViMiCField::lobePath (ratio, exponent, restricted, 1.0f);
    path.applyTransform (juce::AffineTransform::rotation ((float) -juce::degreesToRadians (yaw)));
    return path;
}

double ViMiCField::overlayStateKey() const
{
    // Everything the lobes and arrows show, so that a change from the Selection card, a table or the host is drawn at once.
    const auto room = vimicProcessor.getRoomSettings();
    double key = room.room.width + 1000.0 * room.room.depth;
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

    // Sources that radiate more in one direction: the lobe of the pattern and an arrow along the yaw, in the source's own colour. Omni sources have no direction.
    const auto groups = vimicProcessor.getSourceGroups();
    for (int s = 0; s < vimicProcessor.getActiveSources(); ++s)
    {
        const auto source = vimicProcessor.getSource (s);
        if (source.pattern > kOmni)
            continue;

        const auto centre = toView (source.position.x, source.position.y);
        const auto colour = sourceColour (s, groups);
        const auto turn = juce::AffineTransform::rotation ((float) -source.yaw).translated (centre.x, centre.y);

        auto lobe = lobePath (source.pattern, source.exponent, true, 40.0f * planScale (source.pitch));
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

void ViMiCField::paintOverlay (juce::Graphics& g)
{
    // A colour of its own, faint: the pattern is not a thing to grab, the square is.
    for (const auto& mic : vimicProcessor.getMicrophones (includedSpeakers))
    {
        const auto centre = toView (mic.position.x, mic.position.y);
        const float radius = 34.0f * planScale (mic.pitch);
        const auto turn = juce::AffineTransform::rotation ((float) -mic.yaw).translated (centre.x, centre.y);
        auto lobe = lobePath (mic.pattern, mic.exponent, mic.restrictPolarity, radius);
        lobe.applyTransform (turn);
        const auto colour = patternColour (mic.pitch);
        g.setColour (colour.withAlpha (0.07f));
        g.fillPath (lobe);
        g.setColour (colour.withAlpha (0.6f));
        g.strokePath (lobe, juce::PathStrokeType (0.8f));

        if (mic.pattern <= kOmni) // where it points: to the front of the lobe, whose gain is 1
        {
            juce::Point<float> end (0.0f, -radius);
            turn.transformPoint (end.x, end.y);
            g.setColour (colour.withAlpha (0.85f));
            g.drawLine ({ centre, end }, 1.0f);
        }
    }
}

std::optional<tlos::PatternPicture> ViMiCField::getPatternPicture (bool ofSpeakers, const std::vector<int>& members) const
{
    if (members.empty())
        return std::nullopt;

    const auto& state = vimicProcessor.getValueTreeState();
    const auto valueOf = [&state] (const juce::String& id) { const auto* v = state.getRawParameterValue (id); return v != nullptr ? (double) v->load() : 0.0; };
    const auto ratioOf = [&] (int m) { return valueOf (ofSpeakers ? vimic::params::micPatternId (m) : vimic::params::srcPatternId (m)); };
    const auto yawOf = [&] (int m) { return valueOf (ofSpeakers ? vimic::params::micYawId (m) : vimic::params::srcYawId (m)); };
    const auto pitchOf = [&] (int m) { return valueOf (ofSpeakers ? vimic::params::micPitchId (m) : vimic::params::srcPitchId (m)); };
    const auto exponentOf = [&] (int m) { return valueOf (ofSpeakers ? vimic::params::micExponentId (m) : vimic::params::srcExponentId (m)); };
    const auto restrictedOf = [&] (int m) { return ! ofSpeakers || valueOf (vimic::params::micPolarityId (m)) >= 0.5; };

    const int first = members.front();
    const double ratio = ratioOf (first), yaw = yawOf (first);
    bool samePitch = true;
    for (const int m : members)
    {
        if (std::abs (ratioOf (m) - ratio) > 0.005 || std::abs (yawOf (m) - yaw) > 0.05
            || std::abs (exponentOf (m) - exponentOf (first)) > 0.005 || restrictedOf (m) != restrictedOf (first))
            return std::nullopt;
        samePitch = samePitch && std::abs (pitchOf (m) - pitchOf (first)) < 0.05;
    }

    const float scale = samePitch ? planScale (juce::degreesToRadians (pitchOf (first))) : 1.0f;
    const auto turn = juce::AffineTransform::rotation ((float) -juce::degreesToRadians (yaw));

    tlos::PatternPicture picture;
    picture.outline = lobePath (ratio, exponentOf (first), restrictedOf (first), scale);
    picture.outline.applyTransform (turn);
    picture.hasAxis = ratio <= kOmni;
    picture.axis = { 0.0f, -scale };
    turn.transformPoint (picture.axis.x, picture.axis.y);
    picture.colour = ofSpeakers ? patternColour (samePitch ? juce::degreesToRadians (pitchOf (first)) : 0.0) : sourceColour (first, vimicProcessor.getSourceGroups());
    return picture;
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
