// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file VecPan3DField.cpp
    @brief The triangles, links and 3D view of VecPan3D's pad. */

#include "VecPan3DField.h"
#include "tlos/Help.h"
#include "tlos/LookAndFeel.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace
{
/** Name of the state property that keeps the view. */
const juce::Identifier kViewProperty { "padView" };
/** Height of the camera when the 3D view is opened or put back, radians. */
constexpr double kDefaultElevation = 0.45;
/** Azimuth of the camera when the 3D view is opened or put back, radians. */
constexpr double kDefaultAzimuth = 0.5;
}

VecPan3DField::VecPan3DField (VecPan3DAudioProcessor& p)
    : FieldComponent (p), vbapProcessor (p)
{
    viewSwitch.addItem ("Top", (int) ViewMode::Top);
    viewSwitch.addItem ("Side", (int) ViewMode::Side);
    viewSwitch.addItem ("Back", (int) ViewMode::Back);
    viewSwitch.addItem ("3D", (int) ViewMode::Space);
    viewSwitch.setTooltip ("What the pad shows: from above (x, y), from the right side (front to the right, height up) or from behind "
                           "(x, height up). A drag moves the two coordinates you see and leaves the third. 3D shows the whole layout; "
                           "drag to turn it, double-click to put it back.");
    tlos::setHelpTitle (viewSwitch, "View");
    viewSwitch.onChange = [this] { setViewMode ((ViewMode) viewSwitch.getSelectedId()); };
    addAndMakeVisible (viewSwitch);

    const int saved = vbapProcessor.getValueTreeState().state.getProperty (kViewProperty, 1);
    setViewMode ((ViewMode) juce::jlimit (1, 4, saved));
    refresh(); // the base class could not call updateOverlay() while it was being constructed
}

void VecPan3DField::setViewMode (ViewMode newMode)
{
    mode = newMode;
    vbapProcessor.getValueTreeState().state.setProperty (kViewProperty, (int) mode, nullptr);
    viewSwitch.setSelectedId ((int) mode, juce::dontSendNotification);
    release();
    setPlane (mode == ViewMode::Side ? Plane::Side : mode == ViewMode::Back ? Plane::Back : Plane::Top);
    setMouseCursor (juce::MouseCursor::NormalCursor);
    repaint();
}

void VecPan3DField::resized()
{
    const auto plane = planeBounds().toNearestInt();
    viewSwitch.setBounds (plane.getX() + 8, plane.getY() + 8, 184, tlos::SegmentedSwitch::kHeight);
}

void VecPan3DField::updateOverlay (const tlos::IncludedSpeakers& speakers, const std::vector<tlos::VirtualSpeaker>&)
{
    std::vector<vecpan3d::Vec3> positions;
    for (size_t i = 0; i < speakers.positions.size(); ++i)
        positions.push_back ({ speakers.positions[i].x, speakers.positions[i].y, vbapProcessor.getHeight (true, speakers.channelOf[i]) });

    speakerPositions = positions;
    speakerChannels = speakers.channelOf;
    layout = vecpan3d::Layout (speakerPositions);
}

double VecPan3DField::overlayStateKey() const
{
    double key = vbapProcessor.getSettings().centreRadius;
    for (int i = 0; i < tlos::kMaxChannels; ++i)
        key = key * 1.000003 + vbapProcessor.getHeight (true, i) * (i + 1) + vbapProcessor.getHeight (false, i) * (i + 101);
    return key;
}

void VecPan3DField::paintBackdrop (juce::Graphics& g)
{
    if (const double centreRadius = vbapProcessor.getSettings().centreRadius; centreRadius > 0.0)
    {
        const auto centre = toView (0.0, 0.0);
        const float r = std::abs (toView (centreRadius, 0.0).x - centre.x);
        juce::ColourGradient fade (tlos::colours::muted.withAlpha (0.13f), centre, tlos::colours::muted.withAlpha (0.0f), centre.translated (r, 0.0f), true);
        g.setGradientFill (fade);
        g.fillEllipse (centre.x - r, centre.y - r, 2.0f * r, 2.0f * r);
    }

    if (layout.surrounds())
        paintFalloffCircle (g, layout.referenceRadius()); // the sphere is a circle in every plane
}

void VecPan3DField::paintOverlay (juce::Graphics& g)
{
    const auto plane = getPlane();
    const auto project2 = [this, plane] (const vecpan3d::Vec3& v)
    {
        return plane == Plane::Top ? toView (v.x, v.y) : plane == Plane::Side ? toView (v.y, v.z) : toView (v.x, v.z);
    };
    const auto depth = [plane] (const vecpan3d::Vec3& v) { return plane == Plane::Top ? v.z : plane == Plane::Side ? v.x : -v.y; };

    const auto& nodes = layout.nodes();
    const auto pointOf = [this, &nodes] (int n)
    {
        const auto& node = nodes[(size_t) n];
        if (node.kind == vecpan3d::Layout::Kind::Speaker)
            return speakerPositions[(size_t) node.speaker];

        const double r = layout.referenceRadius();
        return vecpan3d::Vec3 { node.direction.x * r, node.direction.y * r, node.direction.z * r };
    };

    // Each edge once. Edges to fold points are not drawn: nothing is there.
    std::vector<std::pair<int, int>> edges;
    for (const auto& t : layout.triangles())
        for (int k = 0; k < 3; ++k)
        {
            int a = t.node[k], b = t.node[(k + 1) % 3];
            if (nodes[(size_t) a].kind == vecpan3d::Layout::Kind::Fold || nodes[(size_t) b].kind == vecpan3d::Layout::Kind::Fold)
                continue;
            if (a > b)
                std::swap (a, b);
            edges.emplace_back (a, b);
        }
    std::sort (edges.begin(), edges.end());
    edges.erase (std::unique (edges.begin(), edges.end()), edges.end());

    for (const auto& [a, b] : edges)
    {
        const auto p = pointOf (a), q = pointOf (b);
        g.setColour (tlos::colours::geometry.withAlpha (depth (p) + depth (q) < -1e-6 ? 0.4f : 1.0f));
        const auto from = project2 (p), to = project2 (q);
        g.drawLine (from.x, from.y, to.x, to.y, 1.0f);
    }
}

tlos::SourceGains VecPan3DField::gainsOf (int source) const
{
    const auto at = position3 ({ true, source });
    const auto gains = vecpan3d::computeGains (layout, { at.x, at.y, at.z }, getSpread (source), vbapProcessor.getSettings());

    tlos::SourceGains shown;
    for (int i = 0; i < gains.count; ++i)
    {
        shown.speaker[(size_t) shown.count] = speakerChannels[(size_t) gains.speaker[(size_t) i]]; // output channel
        shown.gain[(size_t) shown.count] = gains.gain[(size_t) i];
        ++shown.count;
    }
    return shown;
}

tlos::SourceGains VecPan3DField::getLinkGains (int source, tlos::Vec2, double) const
{
    return gainsOf (source);
}

void VecPan3DField::setCamera (double azimuth, double elevation)
{
    cameraAzimuth = azimuth;
    cameraElevation = juce::jlimit (-1.55, 1.55, elevation);
    repaint();
}

VecPan3DField::Projected VecPan3DField::project (tlos::Point3 p) const
{
    const double sa = std::sin (cameraAzimuth), ca = std::cos (cameraAzimuth), se = std::sin (cameraElevation), ce = std::cos (cameraElevation);
    const double right = p.x * ca + p.y * sa;
    const double up = -p.x * sa * se + p.y * ca * se + p.z * ce;
    const double towards = p.x * sa * ce - p.y * ca * ce + p.z * se;

    const auto plane = planeBounds();
    // Larger than the flat views: the layout turns about the middle and needs no room for a grid.
    const float perMetre = 1.45f * plane.getWidth() / (float) (2.0 * getViewHalfExtent());
    return { { plane.getCentreX() + perMetre * (float) right, plane.getCentreY() - perMetre * (float) up }, (float) towards };
}

void VecPan3DField::paint (juce::Graphics& g)
{
    if (mode == ViewMode::Space)
        paintSpace (g);
    else
        FieldComponent::paint (g);
}

void VecPan3DField::paintSpace (juce::Graphics& g)
{
    const auto plane = planeBounds();
    g.setColour (tlos::colours::panel);
    g.fillRoundedRectangle (plane, 12.0f);

    juce::Graphics::ScopedSaveState saved (g);
    juce::Path clip;
    clip.addRoundedRectangle (plane, 12.0f);
    g.reduceClipRegion (clip);

    const double radius = layout.referenceRadius() > 0.0 ? layout.referenceRadius() : getViewHalfExtent() * 0.5;

    // Three great circles of the reference sphere: the ear plane, and the median and frontal planes, fainter behind.
    for (int circle = 0; circle < 3; ++circle)
        for (int i = 0; i < 96; ++i)
        {
            const auto pointAt = [circle, radius] (int k)
            {
                const double a = 2.0 * std::numbers::pi * k / 96.0;
                const double c = radius * std::cos (a), s = radius * std::sin (a);
                return circle == 0 ? tlos::Point3 { c, s, 0.0 } : circle == 1 ? tlos::Point3 { 0.0, c, s } : tlos::Point3 { c, 0.0, s };
            };
            const auto a = project (pointAt (i)), b = project (pointAt (i + 1));
            const float alpha = (circle == 0 ? 1.0f : 0.6f) * (a.depth < 0.0f ? 0.45f : 1.0f);
            g.setColour (tlos::colours::geometry.withAlpha (alpha));
            g.drawLine ({ a.at, b.at }, circle == 0 ? 1.4f : 1.0f);
        }

    // The listener, with a nose to the front.
    const auto head = project ({});
    g.setColour (tlos::colours::muted);
    g.drawEllipse (juce::Rectangle<float> (14.0f, 14.0f).withCentre (head.at), 1.4f);
    g.drawLine ({ head.at, project ({ 0.0, radius * 0.14, 0.0 }).at }, 1.4f);
    g.setFont (tlos::uiFont (11.0f));
    g.drawText ("FRONT", juce::Rectangle<float> (60.0f, 14.0f).withCentre (project ({ 0.0, radius * 1.12, 0.0 }).at), juce::Justification::centred);

    // The triangles.
    const auto& nodes = layout.nodes();
    const auto pointOf = [this, &nodes, radius] (int n)
    {
        const auto& node = nodes[(size_t) n];
        if (node.kind == vecpan3d::Layout::Kind::Speaker)
        {
            const auto& s = speakerPositions[(size_t) node.speaker];
            return tlos::Point3 { s.x, s.y, s.z };
        }
        return tlos::Point3 { node.direction.x * radius, node.direction.y * radius, node.direction.z * radius };
    };
    if (getShowOverlay())
        for (const auto& t : layout.triangles())
            for (int k = 0; k < 3; ++k)
            {
                const int a = t.node[k], b = t.node[(k + 1) % 3];
                if (nodes[(size_t) a].kind == vecpan3d::Layout::Kind::Fold || nodes[(size_t) b].kind == vecpan3d::Layout::Kind::Fold)
                    continue;
                const auto p = project (pointOf (a)), q = project (pointOf (b));
                g.setColour (tlos::colours::geometry.withAlpha (p.depth + q.depth < 0.0f ? 0.35f : 0.9f));
                g.drawLine ({ p.at, q.at }, 1.0f);
            }

    // Speakers and sources, from far to near.
    struct Item
    {
        float depth;         ///< Towards the viewer.
        bool isSource;       ///< Kind.
        int index;           ///< Channel.
        juce::Point<float> at; ///< Where.
    };
    std::vector<Item> items;
    const auto groups = vbapProcessor.getSourceGroups();
    const auto selected = [this] (bool isSource, int index)
    {
        return selectionHoldsSpeakers() != isSource && std::find (getSelection().begin(), getSelection().end(), index) != getSelection().end();
    };

    for (int i = 0; i < vbapProcessor.getActiveSpeakers(); ++i)
    {
        const auto p = project (position3 ({ false, i }));
        items.push_back ({ p.depth, false, i, p.at });
    }
    for (int i = 0; i < vbapProcessor.getActiveSources(); ++i)
    {
        const auto p = project (position3 ({ true, i }));
        items.push_back ({ p.depth, true, i, p.at });
    }
    std::stable_sort (items.begin(), items.end(), [] (const Item& a, const Item& b) { return a.depth < b.depth; });

    if (getShowLinks())
        for (int s = 0; s < vbapProcessor.getActiveSources(); ++s)
        {
            const auto from = project (position3 ({ true, s })).at;
            const auto gains = gainsOf (s);
            const float strength = selected (true, s) ? 0.9f : getSelection().empty() ? 0.45f : 0.15f;
            for (int i = 0; i < gains.count; ++i)
            {
                const auto to = project (position3 ({ false, gains.speaker[(size_t) i] })).at;
                const auto gain = (float) gains.gain[(size_t) i];
                g.setColour (sourceColour (s, groups).withAlpha (strength * (0.25f + 0.75f * gain)));
                g.drawLine ({ from, to }, 0.6f + 2.4f * gain);
            }
        }

    g.setFont (tlos::uiFont (10.0f));
    for (const auto& item : items)
    {
        const float alpha = item.depth < 0.0f ? 0.6f : 1.0f;
        if (item.isSource)
        {
            const auto at = position3 ({ true, item.index });
            const auto colour = sourceColour (item.index, groups);
            const auto foot = project ({ at.x, at.y, 0.0 }).at;
            g.setColour (colour.withAlpha (0.35f * alpha)); // a plumb line to the ear plane shows the height
            g.drawLine ({ item.at, foot }, 1.0f);
            g.fillEllipse (juce::Rectangle<float> (5.0f, 5.0f).withCentre (foot));
            const auto disc = juce::Rectangle<float> (18.0f, 18.0f).withCentre (item.at);
            g.setColour (colour.withAlpha (alpha));
            g.fillEllipse (disc);
            if (selected (true, item.index))
            {
                g.setColour (tlos::colours::text);
                g.drawEllipse (disc.expanded (3.0f), 1.4f);
            }
            g.setColour (tlos::colours::background);
            g.drawText (juce::String (item.index + 1), disc, juce::Justification::centred);
        }
        else
        {
            const auto box = juce::Rectangle<float> (15.0f, 15.0f).withCentre (item.at);
            const bool included = std::find (speakerChannels.begin(), speakerChannels.end(), item.index) != speakerChannels.end();
            if (included)
            {
                g.setColour (tlos::colours::knob.withAlpha (alpha));
                g.fillRect (box);
            }
            g.setColour ((selected (false, item.index) ? tlos::colours::text : tlos::colours::speakerRim).withAlpha (alpha));
            g.drawRect (box, 1.2f);
            g.setColour (tlos::colours::muted.withAlpha (alpha));
            g.drawText (juce::String (item.index + 1), box.expanded (6.0f, 0.0f), juce::Justification::centred);
        }
    }
}

void VecPan3DField::mouseDown (const juce::MouseEvent& e)
{
    if (mode != ViewMode::Space)
    {
        FieldComponent::mouseDown (e);
        return;
    }
    dragAzimuth = cameraAzimuth;
    dragElevation = cameraElevation;
}

void VecPan3DField::mouseDrag (const juce::MouseEvent& e)
{
    if (mode != ViewMode::Space)
    {
        FieldComponent::mouseDrag (e);
        return;
    }
    setCamera (dragAzimuth - e.getDistanceFromDragStartX() * 0.01, dragElevation + e.getDistanceFromDragStartY() * 0.01);
}

void VecPan3DField::mouseUp (const juce::MouseEvent& e)
{
    if (mode != ViewMode::Space)
        FieldComponent::mouseUp (e);
}

void VecPan3DField::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (mode != ViewMode::Space)
        FieldComponent::mouseDoubleClick (e);
    else
        setCamera (kDefaultAzimuth, kDefaultElevation);
}

void VecPan3DField::mouseMove (const juce::MouseEvent& e)
{
    if (mode != ViewMode::Space)
        FieldComponent::mouseMove (e);
}
