// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file VecPan3DField.h
    @brief VecPan3D's pad: the shared pad in three planes, a view switch and a 3D view. */

#pragma once

#include "PluginProcessor.h"
#include "tlos/Controls.h"
#include "tlos/FieldComponent.h"
#include "vecpan3d/Vbap3d.h"

#include <vector>

/** The pad of VecPan3D. It shows one view at a time, chosen with a switch in its top left corner: **Top**, **Side** and **Back**
    are the shared pad in that plane (dragging moves two coordinates and leaves the third), with the triangles that VBAP pans in
    drawn under the sources; **3D** shows the whole layout in perspective-free projection, turned by dragging, and is for looking
    only. The view is kept in the plugin state. */
class VecPan3DField final : public tlos::FieldComponent
{
public:
    /** What the pad shows. The numbers are the items of the view switch and are saved in the state. */
    enum class ViewMode
    {
        Top = 1,     ///< Seen from above.
        Side = 2,    ///< Seen from the right.
        Back = 3,    ///< Seen from behind.
        Space = 4    ///< The 3D view.
    };

    /** Creates the pad for `processor`. */
    explicit VecPan3DField (VecPan3DAudioProcessor& processor);

    /** Shows a view and keeps it in the state. @param mode  The view. */
    void setViewMode (ViewMode mode);
    /** @return The view shown. */
    ViewMode getViewMode() const noexcept { return mode; }

    /** @return The switch that chooses the view. */
    tlos::SegmentedSwitch& getViewSwitch() noexcept { return viewSwitch; }

    /** A point of space in the 3D view. */
    struct Projected
    {
        juce::Point<float> at;    ///< Where it is drawn, in pad coordinates.
        float depth = 0.0f;       ///< Metres towards the viewer: larger is nearer.
    };
    /** @return Where a point is drawn in the 3D view. @param p  The point in metres. */
    Projected project (tlos::Point3 p) const;

    /** Turns the camera of the 3D view. @param azimuth  Radians round the listener (0 = from behind). @param elevation  Radians above the ear plane. */
    void setCamera (double azimuth, double elevation);

    /** Draws the plane or the 3D view. */
    void paint (juce::Graphics& g) override;
    /** Places the view switch. */
    void resized() override;
    /** In the 3D view starts turning the camera; else as the shared pad. */
    void mouseDown (const juce::MouseEvent& e) override;
    /** In the 3D view turns the camera; else as the shared pad. */
    void mouseDrag (const juce::MouseEvent& e) override;
    /** As the shared pad, except in the 3D view. */
    void mouseUp (const juce::MouseEvent& e) override;
    /** In the 3D view puts the camera back; else as the shared pad. */
    void mouseDoubleClick (const juce::MouseEvent& e) override;
    /** As the shared pad, except in the 3D view. */
    void mouseMove (const juce::MouseEvent& e) override;

protected:
    /** Rebuilds the drawn layout when the speakers changed. */
    void updateOverlay (const tlos::IncludedSpeakers& speakers, const std::vector<tlos::VirtualSpeaker>& virtualSpeakers) override;
    /** Draws the reference sphere (where the level starts to fall off) and the centre radius. */
    void paintBackdrop (juce::Graphics& g) override;
    /** @return A number for the centre radius and the speaker heights, so that the pad is repainted when they change. */
    double overlayStateKey() const override;
    /** Draws the edges of the triangles, those behind the listener fainter. */
    void paintOverlay (juce::Graphics& g) override;
    /** The speakers a source feeds according to 3D VBAP, from its position in space (not only in the plane shown). */
    tlos::SourceGains getLinkGains (int source, tlos::Vec2 position, double spread) const override;

private:
    /** Draws the 3D view. */
    void paintSpace (juce::Graphics& g);
    /** @return The gains of a source by output channel. */
    tlos::SourceGains gainsOf (int source) const;

    VecPan3DAudioProcessor& vbapProcessor;          ///< The processor, for the settings.
    std::vector<vecpan3d::Vec3> speakerPositions;   ///< Speakers that take part, as of the last timer tick.
    std::vector<int> speakerChannels;               ///< Their output channels.
    vecpan3d::Layout layout;                        ///< Their triangulation.
    tlos::SegmentedSwitch viewSwitch { "View" };    ///< Top, Side, Back, 3D.
    ViewMode mode = ViewMode::Top;                  ///< The view shown.
    double cameraAzimuth = 0.5;                     ///< 3D camera, radians round the listener.
    double cameraElevation = 0.45;                  ///< 3D camera, radians above the ear plane.
    double dragAzimuth = 0.0;                       ///< Camera azimuth at the press.
    double dragElevation = 0.0;                     ///< Camera elevation at the press.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VecPan3DField)
};
