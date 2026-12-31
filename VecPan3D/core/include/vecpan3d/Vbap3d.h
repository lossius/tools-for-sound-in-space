// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file Vbap3d.h
    @brief Three-dimensional vector base amplitude panning (VBAP) around the listener (JUCE-free). */

#pragma once

#include "tlos/SourceGains.h"

#include <optional>
#include <span>
#include <vector>

namespace vecpan3d
{
/** A point or direction in space, in metres. +x is right, +y front, +z up; the listener's ears are at the origin. */
struct Vec3
{
    double x = 0.0; ///< Right.
    double y = 0.0; ///< Front.
    double z = 0.0; ///< Up.
};

/** @return The length of `v`. */
double length (Vec3 v) noexcept;

/** @return The unit vector of an azimuth (radians counter-clockwise from the front) and an elevation (radians, positive up). */
Vec3 directionOf (double azimuth, double elevation) noexcept;

/** The speakers as 3D VBAP sees them: a triangulation of their directions from the listener. Built once when the layout changes
    (off the audio thread) and never changed afterwards, so that the audio thread can share it.

    The triangles are the faces of the convex hull of the unit direction vectors. Only the direction of a speaker matters, not its
    distance. A speaker at the listener, or with a non-finite position, takes no part; speakers in the same direction count as one
    (the one with the lowest number takes the sound). Two kinds of virtual points are added:
    - a **face centre** on every flat face with four or more corners (a cube's sides, the top square of a dome), whose power is
      shared equally by the corners, so that no arbitrary diagonal decides the panning;
    - **fold points** where the speakers do not surround the listener (below a dome, above and below a ring), whose gain is thrown
      away, which folds the source vertically onto the speakers. */
class Layout
{
public:
    /** What a point of the triangulation is. */
    enum class Kind
    {
        Speaker,     ///< A real speaker.
        FaceCentre,  ///< A virtual speaker in the middle of a flat face.
        Fold         ///< A virtual point whose gain is thrown away.
    };

    /** One point of the triangulation. */
    struct Node
    {
        Vec3 direction;              ///< Unit vector from the listener.
        Kind kind = Kind::Speaker;   ///< What it is.
        int speaker = -1;            ///< Index into the speakers the layout was built from (Speaker only).
        std::vector<int> shares;     ///< The speaker nodes that take its power (FaceCentre: the corners; Fold: the neighbours).
    };

    /** One triangle of the triangulation. */
    struct Triangle
    {
        int node[3] {};          ///< Indices into nodes().
        double inverse[9] {};    ///< Inverse of the matrix whose columns are the three directions (row-major).
    };

    /** An empty layout: no speakers. */
    Layout() = default;

    /** Builds the layout. @param speakers  The speakers in use, in metres. Entry i of the gains belongs to speakers[i]; at most
        tlos::kMaxGainEntries are used. */
    explicit Layout (std::span<const Vec3> speakers);

    /** @return How many speakers take part in the panning. */
    int size() const noexcept { return speakerCount; }

    /** @return Whether the level falls off outside the reference sphere: only if the speakers span more than a line (three or more
        directions that do not all lie on one axis pair). */
    bool surrounds() const noexcept { return area; }

    /** @return The reference radius in metres: the distance of the farthest speaker from the listener (0 if none). */
    double referenceRadius() const noexcept { return radius; }

    /** @return All points: the speakers first, then the virtual ones. */
    const std::vector<Node>& nodes() const noexcept { return points; }

    /** @return The triangles. */
    const std::vector<Triangle>& triangles() const noexcept { return faces; }

private:
    std::vector<Node> points;      ///< Speakers, then face centres and fold points.
    std::vector<Triangle> faces;   ///< The triangulation.
    int speakerCount = 0;          ///< Speakers that take part.
    double radius = 0.0;           ///< Distance of the farthest speaker.
    bool area = false;             ///< See surrounds().
};

/** The settings of the panning law. */
struct VbapSettings
{
    /** Level drop in dB for each doubling of (1 + the distance beyond the reference sphere in metres), see tlos::outsideFactor().
        0 = the level stays constant outside the sphere. */
    double outsideRolloffDb = 0.0;

    /** Radius in metres of the sphere around the listener inside which the sound is blended towards an even share over all
        speakers. 0 = no blend. */
    double centreRadius = 0.0;
};

/** How much of a source is panned by its direction, the rest being shared evenly (see VbapSettings::centreRadius).
    @param distance      The source's distance from the listener in metres.
    @param centreRadius  The centre radius in metres (0 = no blend).
    @return              0 at the listener, 1 from the centre radius outwards, smoothstep in between. */
double directionalWeight (double distance, double centreRadius) noexcept;

/** The direction from which a point source in the direction `direction` is heard: that of the sum of the speaker directions, each
    weighted with the speaker's gain. Within the speakers this is the source direction itself (or close to it).
    @param layout     The speakers.
    @param direction  The source direction (any length).
    @return           The perceived direction (unit length), or nothing if there are no speakers or the directions cancel. */
std::optional<Vec3> perceivedDirection (const Layout& layout, Vec3 direction) noexcept;

/** Computes the speaker gains of a source with 3D VBAP.

    The source direction lies in one triangle of the layout; the three gains are those of Pulkki's vector base, scaled to a sum of
    squares of 1 (constant power), after the virtual points have handed their power on (see Layout). A source at the listener is
    shared equally by all speakers. A spread (metres) widens the source into a cone of half-angle atan(spread / distance), whose
    squared gains are averaged. Within VbapSettings::centreRadius the powers blend into an even share, and beyond the reference
    sphere the level falls off. Real-time safe: no allocation, no locks.

    @param layout    The speakers.
    @param source    The source position in metres.
    @param spread    The source's spread radius in metres (0 = a point source).
    @param settings  The centre radius and the outside rolloff.
    @return          Entries for the speakers with a non-zero gain (speaker = index into the layout's speakers), or count == 0 if the
                     position is not finite or no speaker takes part. */
tlos::SourceGains computeGains (const Layout& layout, Vec3 source, double spread, const VbapSettings& settings = {}) noexcept;
}
