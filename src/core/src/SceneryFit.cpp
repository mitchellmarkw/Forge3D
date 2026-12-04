// SPDX-License-Identifier: GPL-3.0-or-later
#include "forge/core/SceneryFit.h"

#include "forge/core/Boundary.h"
#include "forge/core/Building.h"
#include "forge/core/FairyHouse.h"

#include <algorithm>
#include <cmath>

namespace forge {

namespace {

// Room either side of what's kept whole (plate mm): a frame's edge, a peg's room.
constexpr double kClear = 1.5;

struct Hints {
    const Document& doc;
    ObjectId id;
    Transform world;
    std::array<double, 3> offset;
    FitHints out;

    // The stretch a model-mm box (the shape's own coordinates) covers on the plate.
    void avoidBox(const Vec3& lo, const Vec3& hi)
    {
        Vec3 a{1e300, 1e300, 1e300}, b{-1e300, -1e300, -1e300};
        for (int i = 0; i < 8; ++i) {
            const Vec3 p{(i & 1 ? hi : lo)[0] - offset[0], (i & 2 ? hi : lo)[1] - offset[1], (i & 4 ? hi : lo)[2] - offset[2]};
            const Vec3 w = world.apply(p);
            for (int c = 0; c < 3; ++c) {
                a[c] = std::min(a[c], w[c]);
                b[c] = std::max(b[c], w[c]);
            }
        }
        for (int c = 0; c < 3; ++c)
            out.avoid[std::size_t(c)].push_back({a[c] - kClear, b[c] + kClear});
    }
    void avoidMesh(const Mesh& m)
    {
        if (m.positions.size() < 3)
            return;
        Vec3 lo{1e300, 1e300, 1e300}, hi{-1e300, -1e300, -1e300};
        for (std::size_t i = 0; i + 2 < m.positions.size(); i += 3)
            for (int c = 0; c < 3; ++c) {
                lo[c] = std::min(lo[c], double(m.positions[i + std::size_t(c)]));
                hi[c] = std::max(hi[c], double(m.positions[i + std::size_t(c)]));
            }
        avoidBox(lo, hi);
    }
};

}  // namespace

FitHints sceneryFitHints(const Document& doc, ObjectId id)
{
    const Body* b = doc.find(id);
    if (!b)
        return {};
    Hints h{doc, id, doc.worldTransform(id), {0, 0, 0}, {}};
    try {
        if (b->terrain) {
            h.out.even = true;
        } else if (b->building) {
            const BuildingSpec& s = *b->building;
            h.offset = s.offset;
            for (const BuildingOpening& o : s.openings)
                h.avoidMesh(building::openingMarker(s, o));
        } else if (b->fairy) {
            const FairyHouseSpec& s = *b->fairy;
            h.offset = s.offset;
            for (const FairyOpening& o : s.openings)
                h.avoidMesh(fairy::openingMarker(s, o));
        } else if (b->boundary) {
            const BoundarySpec& s = *b->boundary;
            h.offset = s.offset;
            const double k = 1.0 / s.scale;
            const std::size_t n = s.points.size();
            for (const BoundaryGate& g : s.gates) {
                if (g.segment < 0 || std::size_t(g.segment) >= n)
                    continue;
                const std::array<double, 2> a{s.points[std::size_t(g.segment)][0] * k, s.points[std::size_t(g.segment)][1] * k};
                const std::array<double, 2> e{s.points[(std::size_t(g.segment) + 1) % n][0] * k,
                                              s.points[(std::size_t(g.segment) + 1) % n][1] * k};
                const double L = std::hypot(e[0] - a[0], e[1] - a[1]);
                if (L <= 0)
                    continue;
                const double ux = (e[0] - a[0]) / L, uy = (e[1] - a[1]) / L;
                const double c = g.along * k, half = boundary::gateBlockWidth(s, g) * k / 2;
                const double t = s.thickness * k;
                const Vec3 p0{a[0] + ux * (c - half) - uy * t, a[1] + uy * (c - half) + ux * t, 0};
                const Vec3 p1{a[0] + ux * (c + half) + uy * t, a[1] + uy * (c + half) - ux * t, 0};
                h.avoidBox({std::min(p0[0], p1[0]), std::min(p0[1], p1[1]), 0},
                           {std::max(p0[0], p1[0]), std::max(p0[1], p1[1]), boundary::gateBlockHeight(s, g) * k});
            }
        }
    } catch (const std::exception&) {
        return {};  // (no hints rather than none at all)
    }
    for (auto& stretches : h.out.avoid)
        std::sort(stretches.begin(), stretches.end());
    return h.out;
}

}  // namespace forge
