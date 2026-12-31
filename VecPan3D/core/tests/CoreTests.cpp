// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file CoreTests.cpp
    @brief Minimal dependency-free test runner for VecPan3DCore (no JUCE): the 3D VBAP gain law and its triangulation. */

#include "vecpan3d/Vbap3d.h"

#include <cmath>
#include <cstdio>
#include <limits>
#include <numbers>
#include <random>
#include <vector>

using namespace vecpan3d;

/** Number of failed checks so far; the exit code of main(). */
static int failures = 0;

/** Counts and prints a failed condition, and carries on with the next check. */
#define CHECK(cond)                                                          \
    do {                                                                     \
        if (! (cond)) {                                                      \
            std::printf ("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);     \
            ++failures;                                                      \
        }                                                                    \
    } while (false)

/** True if `a` and `b` differ by at most `tol`. */
static bool isNear (double a, double b, double tol = 1e-5) { return std::abs (a - b) <= tol; }

/** A point at azimuth and elevation in degrees. */
static Vec3 at (double azimuth, double elevation, double distance = 5.0)
{
    const auto d = directionOf (azimuth * std::numbers::pi / 180.0, elevation * std::numbers::pi / 180.0);
    return { d.x * distance, d.y * distance, d.z * distance };
}

/** The gain of speaker `index` (0 if it has none). */
static double gainOf (const tlos::SourceGains& g, int index)
{
    for (int i = 0; i < g.count; ++i)
        if (g.speaker[(size_t) i] == index)
            return g.gain[(size_t) i];
    return 0.0;
}

/** Sum of the squared gains. */
static double power (const tlos::SourceGains& g)
{
    double s = 0.0;
    for (int i = 0; i < g.count; ++i)
        s += (double) g.gain[(size_t) i] * (double) g.gain[(size_t) i];
    return s;
}

/** A cube: four speakers below (0-3: FL, FR, RL, RR at elevation -35) and four above (4-7). */
static std::vector<Vec3> cube()
{
    std::vector<Vec3> s;
    for (const double el : { -35.26439, 35.26439 })
        for (const double az : { 45.0, -45.0, 135.0, -135.0 })
            s.push_back (at (az, el));
    return s;
}

/** A dome: a ring of eight at ear height (0-7, counter-clockwise from the front), four at 45 degrees (8-11) and one on top (12). */
static std::vector<Vec3> dome()
{
    std::vector<Vec3> s;
    for (int i = 0; i < 8; ++i)
        s.push_back (at (45.0 * i, 0.0));
    for (const double az : { 45.0, 135.0, -135.0, -45.0 })
        s.push_back (at (az, 45.0));
    s.push_back (at (0.0, 90.0));
    return s;
}

/** The largest change of any gain between neighbouring directions along many great circles: small if the law is continuous. */
static double largestStep (const Layout& layout, double spread)
{
    std::mt19937 random (7);
    std::uniform_real_distribution<double> value (-1.0, 1.0);
    double largest = 0.0;
    int speakers = 0;
    for (const auto& n : layout.nodes())
        speakers = std::max (speakers, n.speaker + 1);

    for (int circle = 0; circle < 40; ++circle)
    {
        Vec3 a { value (random), value (random), value (random) }, b { value (random), value (random), value (random) };
        if (circle == 0) { a = { 1, 0, 0 }; b = { 0, 0, 1 }; }      // through the nadir and the zenith
        if (circle == 1) { a = { 0, 1, 0 }; b = { 0, 0, 1 }; }
        const auto unit = [] (Vec3 v) { const double l = length (v); return Vec3 { v.x / l, v.y / l, v.z / l }; };
        a = unit (a);
        const double along = a.x * b.x + a.y * b.y + a.z * b.z;
        b = unit ({ b.x - along * a.x, b.y - along * a.y, b.z - along * a.z });

        std::vector<double> previous;
        constexpr int steps = 3600;
        for (int i = 0; i <= steps; ++i)
        {
            const double t = 2.0 * std::numbers::pi * i / steps;
            const Vec3 p { 3.0 * (a.x * std::cos (t) + b.x * std::sin (t)), 3.0 * (a.y * std::cos (t) + b.y * std::sin (t)),
                           3.0 * (a.z * std::cos (t) + b.z * std::sin (t)) };
            const auto g = computeGains (layout, p, spread);
            std::vector<double> now ((size_t) speakers, 0.0);
            for (int k = 0; k < speakers; ++k)
                now[(size_t) k] = gainOf (g, k);
            if (! previous.empty())
                for (int k = 0; k < speakers; ++k)
                    largest = std::max (largest, std::abs (now[(size_t) k] - previous[(size_t) k]));
            previous = now;
        }
    }
    return largest;
}

/** A source on a speaker uses that speaker alone, in every layout. */
static void testOnSpeaker()
{
    for (const auto& speakers : { cube(), dome() })
    {
        const Layout layout (speakers);
        CHECK (layout.size() == (int) speakers.size());
        for (size_t i = 0; i < speakers.size(); ++i)
        {
            const auto g = computeGains (layout, speakers[i], 0.0);
            CHECK (isNear (gainOf (g, (int) i), 1.0) && isNear (power (g), 1.0));
        }
    }
}

/** The centre of a cube face is shared equally by its four corners, not by the two of an arbitrary diagonal. */
static void testSquareFaces()
{
    const Layout layout (cube());
    const auto front = computeGains (layout, at (0.0, 0.0), 0.0);
    CHECK (front.count == 4);
    for (const int s : { 0, 1, 4, 5 })
        CHECK (isNear (gainOf (front, s), 0.5));

    const auto top = computeGains (layout, at (0.0, 90.0), 0.0);
    for (const int s : { 4, 5, 6, 7 })
        CHECK (isNear (gainOf (top, s), 0.5));
}

/** Within the speakers the perceived direction is that of the source. */
static void testDirections()
{
    const Layout layout (dome());
    for (double az = -180.0; az < 180.0; az += 17.0)
        for (double el = 0.0; el <= 80.0; el += 16.0)
        {
            const auto heard = perceivedDirection (layout, at (az, el));
            CHECK (heard.has_value());
            if (! heard)
                continue;
            const Vec3 wanted = at (az, el, 1.0);
            const double cosine = heard->x * wanted.x + heard->y * wanted.y + heard->z * wanted.z;
            CHECK (cosine > std::cos (8.0 * std::numbers::pi / 180.0));
            CHECK (isNear (power (computeGains (layout, at (az, el), 0.0)), 1.0));
        }
}

/** Below a dome a source is panned as on the ring straight above it. */
static void testFold()
{
    const Layout layout (dome());
    for (double az = -170.0; az < 180.0; az += 23.0)
    {
        const auto ring = computeGains (layout, at (az, 0.0), 0.0);
        const auto below = computeGains (layout, at (az, -40.0), 0.0);
        for (int s = 0; s < 13; ++s)
            CHECK (isNear (gainOf (ring, s), gainOf (below, s), 1e-4));
    }

    // Straight below: an even share over the ring.
    const auto nadir = computeGains (layout, at (0.0, -90.0), 0.0);
    for (int s = 0; s < 8; ++s)
        CHECK (isNear (gainOf (nadir, s), std::sqrt (1.0 / 8.0), 1e-4));
}

/** A ring alone behaves as 2D VBAP, also for sources above and below. A stereo pair keeps its level everywhere. */
static void testRingAndStereo()
{
    std::vector<Vec3> ring;
    for (const double az : { 45.0, 135.0, -135.0, -45.0 })
        ring.push_back (at (az, 0.0));
    const Layout quad (ring);

    for (const double el : { 0.0, 30.0, -50.0 })
    {
        const auto g = computeGains (quad, at (0.0, el), 0.0);
        CHECK (isNear (gainOf (g, 0), std::sqrt (0.5), 1e-4) && isNear (gainOf (g, 3), std::sqrt (0.5), 1e-4));
    }

    const std::vector<Vec3> pair { at (30.0, 0.0), at (-30.0, 0.0) };
    const Layout stereo (pair);
    for (double az = -180.0; az < 180.0; az += 15.0)
        CHECK (isNear (power (computeGains (stereo, at (az, 20.0), 0.0)), 1.0));
    const auto left = computeGains (stereo, at (90.0, 0.0), 0.0);
    CHECK (isNear (gainOf (left, 0), 1.0, 1e-3));
}

/** Lower-hemisphere speakers work: nothing above folds down. */
static void testLowerDome()
{
    auto speakers = dome();
    for (auto& s : speakers)
        s.z = -s.z;
    const Layout layout (speakers);
    CHECK (isNear (gainOf (computeGains (layout, at (0.0, -90.0), 0.0), 12), 1.0));
    const auto above = computeGains (layout, at (45.0, 30.0), 0.0);
    CHECK (isNear (gainOf (above, 1), 1.0, 1e-4));
}

/** Gains change steadily as a source moves, with and without spread, also through the folds. */
static void testContinuity()
{
    for (const auto& speakers : { cube(), dome() })
    {
        const Layout layout (speakers);
        CHECK (largestStep (layout, 0.0) < 0.02);
        CHECK (largestStep (layout, 1.0) < 0.02);
    }
    std::vector<Vec3> ring { at (45.0, 0.0), at (135.0, 0.0), at (-135.0, 0.0), at (-45.0, 0.0) };
    CHECK (largestStep (Layout (ring), 0.0) < 0.02);
    std::vector<Vec3> frontal { at (30.0, 0.0), at (-30.0, 0.0), at (30.0, 35.0), at (-30.0, 35.0) };
    CHECK (largestStep (Layout (frontal), 0.0) < 0.03);
}

/** Spread widens into more speakers; constant power; the centre radius and the listener share evenly. */
static void testSpreadAndCentre()
{
    const Layout layout (dome());
    const auto point = computeGains (layout, at (0.0, 0.0), 0.0);
    const auto wide = computeGains (layout, at (0.0, 0.0), 8.0);
    CHECK (point.count == 1 && wide.count > 4 && isNear (power (wide), 1.0));

    const auto centre = computeGains (layout, { 0, 0, 0 }, 0.0);
    for (int s = 0; s < 13; ++s)
        CHECK (isNear (gainOf (centre, s), std::sqrt (1.0 / 13.0), 1e-4));

    const auto near = computeGains (layout, at (0.0, 0.0, 0.5), 0.0, { 0.0, 1.0 });
    CHECK (isNear (power (near), 1.0) && near.count == 13);
    CHECK (computeGains (layout, at (0.0, 0.0, 1.0), 0.0, { 0.0, 1.0 }).count == 1);
}

/** Outside the reference sphere the level falls, inside it does not. */
static void testRolloff()
{
    const Layout layout (dome());
    CHECK (isNear (layout.referenceRadius(), 5.0));
    CHECK (isNear (power (computeGains (layout, at (10.0, 10.0, 5.0), 0.0, { 6.0, 0.0 })), 1.0));
    const auto far = computeGains (layout, at (10.0, 10.0, 6.0), 0.0, { 6.0206, 0.0 });
    CHECK (isNear (power (far), 0.25, 1e-3));
}

/** Degenerate input: no speakers, one, coincident ones, a speaker at the listener, non-finite values, 64 speakers. */
static void testDegenerate()
{
    CHECK (computeGains (Layout(), at (0.0, 0.0), 0.0).count == 0);

    const std::vector<Vec3> one { at (90.0, 20.0) };
    CHECK (isNear (gainOf (computeGains (Layout (one), at (-90.0, -20.0), 0.0), 0), 1.0));

    const std::vector<Vec3> same { at (0.0, 0.0), at (0.0, 0.0), { 0, 0, 0 } };
    const Layout layout (same);
    CHECK (layout.size() == 1);
    CHECK (isNear (gainOf (computeGains (layout, at (40.0, 0.0), 0.0), 0), 1.0));
    CHECK (computeGains (layout, { std::numeric_limits<double>::quiet_NaN(), 0, 0 }, 0.0).count == 0);

    std::mt19937 random (3);
    std::uniform_real_distribution<double> value (-1.0, 1.0);
    std::vector<Vec3> many;
    for (int i = 0; i < 64; ++i)
        many.push_back ({ value (random), value (random), value (random) });
    const Layout big (many);
    CHECK (big.size() == 64);
    for (int i = 0; i < 500; ++i)
        CHECK (isNear (power (computeGains (big, { value (random), value (random), value (random) }, 0.0)), 1.0));
    for (size_t i = 0; i < many.size(); ++i)
        CHECK (gainOf (computeGains (big, many[i], 0.0), (int) i) > 0.99);
}

/** Runs all tests. @return The number of failed checks. */
int main()
{
    testOnSpeaker();
    testSquareFaces();
    testDirections();
    testFold();
    testRingAndStereo();
    testLowerDome();
    testContinuity();
    testSpreadAndCentre();
    testRolloff();
    testDegenerate();

    std::printf (failures == 0 ? "All VecPan3D core tests passed.\n" : "%d check(s) failed.\n", failures);
    return failures;
}
