// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file Vbap3d.cpp
    @brief The 3D VBAP gain law and the triangulation it works on. */

#include "vecpan3d/Vbap3d.h"

#include "tlos/Hull.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace vecpan3d
{
namespace
{
constexpr double kPi = std::numbers::pi;   ///< Pi.
constexpr double kSameDirection = 1e-6;    ///< Unit vectors closer than this count as one direction.
constexpr double kOnPlane = 2e-3;          ///< A direction this close to a face's plane belongs to the face.
constexpr double kEnclosed = 0.05;         ///< Every face must be at least this far from the listener, else fold points are added.
constexpr double kFoldBlend = 0.1;         ///< Share of the power not thrown away below which a fold blends into an even share.
constexpr int kRingSmall = 6;              ///< Directions on the inner circle of a spread cone.
constexpr int kRingLarge = 12;             ///< Directions on the outer circle of a spread cone.

/** Power per speaker. */
using Powers = std::array<double, (size_t) tlos::kMaxGainEntries>;

Vec3 operator+ (Vec3 a, Vec3 b) noexcept { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
Vec3 operator- (Vec3 a, Vec3 b) noexcept { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
Vec3 operator* (Vec3 a, double f) noexcept { return { a.x * f, a.y * f, a.z * f }; }
double dot (Vec3 a, Vec3 b) noexcept { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec3 cross (Vec3 a, Vec3 b) noexcept { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }

/** A flat face of the hull: its outward normal, its distance from the listener and the points on it. */
struct Face
{
    Vec3 normal;              ///< Unit outward normal.
    double offset = 0.0;      ///< normal . p for the points p on the face.
    std::vector<int> corners; ///< Indices of the points on it.
};

/** The faces of the convex hull of `p` (brute force: every triple of at most some 70 points). */
std::vector<Face> hullFaces (const std::vector<Vec3>& p)
{
    std::vector<Face> faces;
    const int n = (int) p.size();

    for (int i = 0; i < n; ++i)
        for (int j = i + 1; j < n; ++j)
            for (int k = j + 1; k < n; ++k)
            {
                Vec3 normal = cross (p[(size_t) j] - p[(size_t) i], p[(size_t) k] - p[(size_t) i]);
                const double len = length (normal);
                if (len < 1e-9)
                    continue;
                normal = normal * (1.0 / len);
                double offset = dot (normal, p[(size_t) i]);

                bool above = false, below = false;
                for (const auto& q : p)
                {
                    const double d = dot (normal, q) - offset;
                    above = above || d > kOnPlane;
                    below = below || d < -kOnPlane;
                    if (above && below)
                        break;
                }
                if (above && below)
                    continue;
                if (above) // turn the normal away from the other points
                {
                    normal = normal * -1.0;
                    offset = -offset;
                }

                std::vector<int> corners;
                for (int q = 0; q < n; ++q)
                    if (std::abs (dot (normal, p[(size_t) q]) - offset) <= kOnPlane)
                        corners.push_back (q);

                const bool known = std::any_of (faces.begin(), faces.end(), [&] (const Face& f)
                {
                    return dot (f.normal, normal) > 0.999 && std::includes (f.corners.begin(), f.corners.end(), corners.begin(), corners.end());
                });
                if (known)
                    continue;

                // A face found from a nearly flat triple may be part of this larger one.
                faces.erase (std::remove_if (faces.begin(), faces.end(), [&] (const Face& f)
                {
                    return dot (f.normal, normal) > 0.999 && std::includes (corners.begin(), corners.end(), f.corners.begin(), f.corners.end());
                }), faces.end());

                faces.push_back ({ normal, offset, std::move (corners) });
            }

    return faces;
}

/** Sorts the corners of a face in order around its middle. @return The middle. */
Vec3 sortAround (Face& face, const std::vector<Vec3>& p)
{
    Vec3 middle;
    for (const int c : face.corners)
        middle = middle + p[(size_t) c];
    middle = middle * (1.0 / (double) face.corners.size());

    const Vec3 u = (p[(size_t) face.corners.front()] - middle) * (1.0 / std::max (length (p[(size_t) face.corners.front()] - middle), 1e-12));
    const Vec3 v = cross (face.normal, u);
    std::sort (face.corners.begin(), face.corners.end(), [&] (int a, int b)
    {
        const Vec3 da = p[(size_t) a] - middle, db = p[(size_t) b] - middle;
        return std::atan2 (dot (da, v), dot (da, u)) < std::atan2 (dot (db, v), dot (db, u));
    });
    return middle;
}

/** Inverts the matrix with columns a, b, c. @return false if they do not span space. */
bool invert (Vec3 a, Vec3 b, Vec3 c, double (&inverse)[9]) noexcept
{
    const double det = dot (a, cross (b, c));
    if (std::abs (det) < 1e-9)
        return false;
    const Vec3 r0 = cross (b, c) * (1.0 / det), r1 = cross (c, a) * (1.0 / det), r2 = cross (a, b) * (1.0 / det);
    const double values[9] { r0.x, r0.y, r0.z, r1.x, r1.y, r1.z, r2.x, r2.y, r2.z };
    std::copy (std::begin (values), std::end (values), inverse);
    return true;
}

/** Smoothstep of x limited to 0..1. */
double smooth (double x) noexcept
{
    x = std::clamp (x, 0.0, 1.0);
    return x * x * (3.0 - 2.0 * x);
}

/** Adds `weight` times the squared gains of a unit source in direction `d` to `power` (indexed by speaker). */
void addPower (const Layout& layout, Vec3 d, double weight, Powers& power) noexcept
{
    const auto& nodes = layout.nodes();

    // The triangle whose three gains are all positive (or, between two by rounding, the least negative).
    const Layout::Triangle* best = nullptr;
    double bestLowest = -1e300;
    double gains[3] {};

    for (const auto& t : layout.triangles())
    {
        const double g0 = t.inverse[0] * d.x + t.inverse[1] * d.y + t.inverse[2] * d.z;
        const double g1 = t.inverse[3] * d.x + t.inverse[4] * d.y + t.inverse[5] * d.z;
        const double g2 = t.inverse[6] * d.x + t.inverse[7] * d.y + t.inverse[8] * d.z;
        const double lowest = std::min ({ g0, g1, g2 }) / std::max ({ std::abs (g0), std::abs (g1), std::abs (g2), 1e-12 });

        if (lowest > bestLowest)
        {
            bestLowest = lowest;
            best = &t;
            gains[0] = std::max (g0, 0.0);
            gains[1] = std::max (g1, 0.0);
            gains[2] = std::max (g2, 0.0);
            if (lowest >= -1e-9)
                break;
        }
    }

    const double total = best == nullptr ? 0.0 : gains[0] * gains[0] + gains[1] * gains[1] + gains[2] * gains[2];

    if (total <= 0.0) // no triangle (a single speaker or two): share by closeness
    {
        double sum = 0.0;
        for (const auto& node : nodes)
            if (node.kind == Layout::Kind::Speaker)
                sum += std::pow (std::max (1.0 + dot (node.direction, d), 1e-6), 2.0);
        for (const auto& node : nodes)
            if (node.kind == Layout::Kind::Speaker)
                power[(size_t) node.speaker] += weight * std::pow (std::max (1.0 + dot (node.direction, d), 1e-6), 2.0) / sum;
        return;
    }

    Powers own {};
    double kept = 0.0;
    double thrown = 0.0;

    for (int i = 0; i < 3; ++i)
    {
        const double p = gains[i] * gains[i] / total;
        if (p <= 0.0)
            continue;
        const auto& node = nodes[(size_t) best->node[i]];

        if (node.kind == Layout::Kind::Speaker)
        {
            own[(size_t) node.speaker] += p;
            kept += p;
        }
        else if (node.kind == Layout::Kind::FaceCentre)
        {
            for (const int s : node.shares)
                own[(size_t) nodes[(size_t) s].speaker] += p / (double) node.shares.size();
            kept += p;
        }
        else
        {
            thrown += p;
        }
    }

    // Straight towards a fold point what is left says nothing about the direction: blend into an even share over its neighbours.
    const double directional = thrown > 0.0 ? smooth (kept / kFoldBlend) : 1.0;

    for (int s = 0; s < tlos::kMaxGainEntries; ++s)
        if (own[(size_t) s] > 0.0 && kept > 0.0)
            power[(size_t) s] += weight * directional * own[(size_t) s] / kept;

    // Each fold point of the triangle by its part, so that nothing jumps where two of them meet.
    if (directional < 1.0)
        for (int i = 0; i < 3; ++i)
        {
            const auto& node = nodes[(size_t) best->node[i]];
            const double p = gains[i] * gains[i] / total;
            if (node.kind == Layout::Kind::Fold && p > 0.0)
                for (const int s : node.shares)
                    power[(size_t) nodes[(size_t) s].speaker] += weight * (1.0 - directional) * (p / thrown) / (double) node.shares.size();
        }
}

/** Two unit vectors at right angles to `d` and to each other. */
void basisAround (Vec3 d, Vec3& u, Vec3& v) noexcept
{
    const Vec3 helper = std::abs (d.z) < 0.9 ? Vec3 { 0.0, 0.0, 1.0 } : Vec3 { 1.0, 0.0, 0.0 };
    u = cross (helper, d);
    u = u * (1.0 / length (u));
    v = cross (d, u);
}

/** Adds the powers of a cone of half-angle `width` around the unit direction `d`. */
void addCone (const Layout& layout, Vec3 d, double width, double weight, Powers& power) noexcept
{
    if (width <= 0.0)
    {
        addPower (layout, d, weight, power);
        return;
    }

    Vec3 u, v;
    basisAround (d, u, v);
    const double each = weight / (double) (1 + kRingSmall + kRingLarge);
    addPower (layout, d, each, power);

    const auto ring = [&] (int count, double angle)
    {
        for (int i = 0; i < count; ++i)
        {
            const double turn = 2.0 * kPi * ((double) i + 0.25) / (double) count;
            addPower (layout, d * std::cos (angle) + (u * std::cos (turn) + v * std::sin (turn)) * std::sin (angle), each, power);
        }
    };
    ring (kRingSmall, 0.5 * width);
    ring (kRingLarge, width);
}
}

double length (Vec3 v) noexcept
{
    return std::sqrt (dot (v, v));
}

Vec3 directionOf (double azimuth, double elevation) noexcept
{
    return { -std::sin (azimuth) * std::cos (elevation), std::cos (azimuth) * std::cos (elevation), std::sin (elevation) };
}

Layout::Layout (std::span<const Vec3> speakers)
{
    const int m = (int) std::min<size_t> (speakers.size(), (size_t) tlos::kMaxGainEntries);

    for (int i = 0; i < m; ++i)
    {
        const auto& p = speakers[(size_t) i];
        const double distance = length (p);
        if (! std::isfinite (distance))
            continue;

        radius = std::max (radius, distance);
        if (distance < 1e-9)
            continue;

        const Vec3 direction = p * (1.0 / distance);
        if (std::none_of (points.begin(), points.end(), [&] (const Node& n) { return length (n.direction - direction) < kSameDirection; }))
            points.push_back ({ direction, Kind::Speaker, i, {} });
    }

    speakerCount = (int) points.size();

    // Three directions that do not lie on one line through the listener span an area.
    for (int i = 1; i < speakerCount && ! area; ++i)
        for (int j = i + 1; j < speakerCount && ! area; ++j)
            area = length (cross (points[(size_t) i].direction - points[0].direction, points[(size_t) j].direction - points[0].direction)) > 1e-3;

    if (speakerCount == 0)
        return;

    std::vector<Vec3> directions;
    for (const auto& n : points)
        directions.push_back (n.direction);

    const auto addFold = [&] (Vec3 d)
    {
        points.push_back ({ d, Kind::Fold, -1, {} });
        directions.push_back (d);
    };

    const double limit = std::sin (10.0 * kPi / 180.0);
    if (std::none_of (directions.begin(), directions.end(), [&] (Vec3 d) { return d.z < -limit; }))
        addFold ({ 0.0, 0.0, -1.0 });
    if (std::none_of (directions.begin(), directions.end(), [&] (Vec3 d) { return d.z > limit; }))
        addFold ({ 0.0, 0.0, 1.0 });

    auto found = hullFaces (directions);
    const auto enclosed = [&] { return ! found.empty() && std::all_of (found.begin(), found.end(), [] (const Face& f) { return f.offset > kEnclosed; }); };

    if (! enclosed())
    {
        const Vec3 axes[] { { 0.0, -1.0, 0.0 }, { 0.0, 1.0, 0.0 }, { -1.0, 0.0, 0.0 }, { 1.0, 0.0, 0.0 }, { 0.0, 0.0, -1.0 }, { 0.0, 0.0, 1.0 } };
        for (const auto& axis : axes)
            if (std::none_of (directions.begin(), directions.end(), [&] (Vec3 d) { return dot (d, axis) > 0.5; }))
                addFold (axis);
        found = hullFaces (directions);

        if (! enclosed()) // still open somewhere: every axis that is not taken
        {
            for (const auto& axis : axes)
                if (std::none_of (directions.begin(), directions.end(), [&] (Vec3 d) { return dot (d, axis) > 0.99; }))
                    addFold (axis);
            found = hullFaces (directions);
        }
    }

    for (auto& face : found)
    {
        if (face.corners.size() < 3)
            continue;

        const Vec3 middle = sortAround (face, directions);
        std::vector<std::array<int, 3>> triangles;
        const bool allSpeakers = std::all_of (face.corners.begin(), face.corners.end(), [&] (int c) { return points[(size_t) c].kind == Kind::Speaker; });

        if (face.corners.size() == 3)
        {
            triangles.push_back ({ face.corners[0], face.corners[1], face.corners[2] });
        }
        else if (allSpeakers && length (middle) > kEnclosed)
        {
            const int centre = (int) points.size();
            points.push_back ({ middle * (1.0 / length (middle)), Kind::FaceCentre, -1, face.corners });
            for (size_t i = 0; i < face.corners.size(); ++i)
                triangles.push_back ({ face.corners[i], face.corners[(i + 1) % face.corners.size()], centre });
        }
        else
        {
            for (size_t i = 1; i + 1 < face.corners.size(); ++i)
                triangles.push_back ({ face.corners[0], face.corners[i], face.corners[i + 1] });
        }

        for (const auto& t : triangles)
        {
            Triangle triangle;
            std::copy (t.begin(), t.end(), triangle.node);
            if (invert (points[(size_t) t[0]].direction, points[(size_t) t[1]].direction, points[(size_t) t[2]].direction, triangle.inverse))
                faces.push_back (triangle);
        }
    }

    // The speakers next to each fold point, for its blend.
    for (const auto& t : faces)
        for (const int a : t.node)
            if (points[(size_t) a].kind == Kind::Fold)
                for (const int b : t.node)
                    if (points[(size_t) b].kind == Kind::Speaker)
                        points[(size_t) a].shares.push_back (b);

    for (auto& n : points)
        if (n.kind == Kind::Fold)
        {
            std::sort (n.shares.begin(), n.shares.end());
            n.shares.erase (std::unique (n.shares.begin(), n.shares.end()), n.shares.end());
            if (n.shares.empty())
                for (int i = 0; i < speakerCount; ++i)
                    n.shares.push_back (i);
        }
}

double directionalWeight (double distance, double centreRadius) noexcept
{
    const double radius = std::isfinite (centreRadius) ? std::max (centreRadius, 0.0) : 0.0;

    if (distance < 1e-9)
        return 0.0;
    if (distance >= radius)
        return 1.0;

    return smooth (distance / radius);
}

std::optional<Vec3> perceivedDirection (const Layout& layout, Vec3 direction) noexcept
{
    const double len = length (direction);
    if (layout.size() == 0 || ! std::isfinite (len) || len < 1e-9)
        return std::nullopt;

    Powers power {};
    addPower (layout, direction * (1.0 / len), 1.0, power);

    Vec3 sum;
    for (const auto& n : layout.nodes())
        if (n.kind == Layout::Kind::Speaker)
            sum = sum + n.direction * std::sqrt (power[(size_t) n.speaker]);

    const double size = length (sum);
    if (size < 1e-6)
        return std::nullopt;

    return sum * (1.0 / size);
}

tlos::SourceGains computeGains (const Layout& layout, Vec3 source, double spread, const VbapSettings& settings) noexcept
{
    tlos::SourceGains result;
    const double distance = length (source);

    if (! std::isfinite (distance) || layout.size() == 0)
        return result;

    Powers power {};
    const double directional = directionalWeight (distance, settings.centreRadius);

    if (directional > 0.0)
    {
        const double width = std::isfinite (spread) && spread > 0.0 ? std::atan2 (spread, distance) : 0.0;
        addCone (layout, source * (1.0 / distance), width, directional, power);
    }

    // The rest is an even share over all speakers (all of it at the listener).
    if (directional < 1.0)
        for (const auto& n : layout.nodes())
            if (n.kind == Layout::Kind::Speaker)
                power[(size_t) n.speaker] += (1.0 - directional) / (double) layout.size();

    double factor = 1.0;
    if (settings.outsideRolloffDb > 0.0 && layout.surrounds())
        factor = tlos::outsideFactor (std::max (distance - layout.referenceRadius(), 0.0), settings.outsideRolloffDb);

    for (int i = 0; i < tlos::kMaxGainEntries; ++i)
        if (power[(size_t) i] > 1e-12)
        {
            result.speaker[(size_t) result.count] = i;
            result.gain[(size_t) result.count] = (float) (std::sqrt (power[(size_t) i]) * factor);
            ++result.count;
        }

    return result;
}
}
