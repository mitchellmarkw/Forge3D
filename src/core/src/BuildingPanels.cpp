// SPDX-License-Identifier: GPL-3.0-or-later
#include "forge/core/BuildingPanels.h"

#include "forge/core/Building.h"
#include "forge/core/CommandStack.h"
#include "forge/core/Commands.h"
#include "forge/core/Hinge.h"
#include "forge/core/MeshKernel.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace forge::building {

namespace {

using P2 = std::array<double, 2>;
using Ring = std::vector<P2>;

double thicknessOf(const BuildingSpec& s)
{
    return s.material == WallMaterial::Logs ? s.unitHeight : s.wallThickness;
}

double area(const Ring& r)
{
    double a = 0;
    for (std::size_t i = 0; i < r.size(); ++i) {
        const P2& p = r[i];
        const P2& q = r[(i + 1) % r.size()];
        a += p[0] * q[1] - q[0] * p[1];
    }
    return a / 2;
}

// Its surface as shared-corner triangles (closed, so it can be a solid again).
Mesh meshOf(const MeshSolid& m)
{
    Mesh out;
    meshkernel::triangles(m, out.positions, out.indices);
    return out;
}

MeshSolid prism(Ring r, double z0, double z1)
{
    if (area(r) < 0)
        std::reverse(r.begin(), r.end());
    return meshkernel::extruded({r}, z0, z1);
}

// Turns a point so `out` (level, unit) faces up: about the level line across it.
Vec3 turned(const Vec3& p, const P2& out)
{
    // The way along the wall (out turned a quarter clockwise, seen from above) stays; out
    // goes to +Z and +Z to +Y.
    const double ax = -out[1], ay = out[0];  // along
    const double a = p[0] * ax + p[1] * ay;        // along it
    const double o = p[0] * out[0] + p[1] * out[1];  // out of it
    return {a, p[2], o};
}

}  // namespace

std::string panelProblem(const BuildingSpec& s)
{
    if (s.material == WallMaterial::Logs)
        return "Log walls cross at their corners, so they can't come apart as flat panels.";
    if (s.shape == BuildingShape::Drawn)
        for (const OutlinePoint& p : s.outline)
            if (std::abs(p.bulge) > 1e-9)
                return "Curved walls can't be laid flat as panels (only straight ones).";
    if (outlines(s).empty())
        return "It has no walls.";
    if (jettied(s))
        return "A jettied building's storeys stand out over each other, so its walls can't be laid flat as panels.";
    return "";
}

Panels panels(const BuildingSpec& s, const MeshSolid& all)
{
    if (const std::string why = panelProblem(s); !why.empty())
        throw std::invalid_argument(why);
    const double k = 1.0 / s.scale;
    const double T = thicknessOf(s) * k;
    // (Out past anything standing proud: frames, sills; machicolations' and hoardings' depth.)
    const double mOut = std::max({3.0, 500.0 * k, s.gallery == Gallery::Hoardings ? 1400.0 * k : s.gallery == Gallery::Machicolations ? 700.0 * k : 0.0}),
                 mIn = 0.3;
    if (meshkernel::isEmpty(all))
        throw std::invalid_argument("The building has no walls to lay flat.");
    const Bounds wb = meshkernel::bounds(all);
    const double zLo = wb.min[2], zHi = wb.max[2];

    // The towers' ground (a little round them), kept out of every panel.
    std::vector<MeshSolid> towers;
    for (const BuildingTower& t : s.towers) {
        const double r = t.size * k / 2 + 0.5;
        Ring ring;
        if (t.shape == TowerShape::Round)
            for (int i = 0; i < 48; ++i)
                ring.push_back({t.x * k + r * std::cos(i * 2 * M_PI / 48), t.y * k + r * std::sin(i * 2 * M_PI / 48)});
        else
            for (const auto& p : building::towerRing(t.x * k, t.y * k, r, building::sidesOf(t.shape)))
                ring.push_back({p[0], p[1]});
        towers.push_back(prism(ring, zLo - 1, zHi + 1));
    }

    Panels out;
    std::vector<MeshSolid> taken;
    int wall = 0;
    for (const Ring& raw : outlines(s)) {
        Ring r = raw;
        for (P2& p : r)
            p = {p[0] * k, p[1] * k};
        const std::size_t n = r.size();
        const auto outOf = [&](std::size_t i) {  // wall i's (from r[i] to r[i+1]) way out
            const P2 a = r[i % n], b = r[(i + 1) % n];
            const double l = std::hypot(b[0] - a[0], b[1] - a[1]);
            return l > 0 ? P2{(b[1] - a[1]) / l, -(b[0] - a[0]) / l} : P2{0, 0};
        };
        // A corner's mitre: from its outside point in to where the walls' insides meet.
        const auto inner = [&](std::size_t i) {  // corner i, between wall i-1 and wall i
            const P2 n1 = outOf((i + n - 1) % n), n2 = outOf(i);
            const double d = 1.0 + n1[0] * n2[0] + n1[1] * n2[1];
            const P2 v = r[i];
            if (d < 1e-6)
                return P2{v[0] - T * n2[0], v[1] - T * n2[1]};
            return P2{v[0] - T * (n1[0] + n2[0]) / d, v[1] - T * (n1[1] + n2[1]) / d};
        };
        for (std::size_t i = 0; i < n; ++i, ++wall) {
            const P2 o = outOf(i);
            const P2 A = r[i], B = r[(i + 1) % n], Ai = inner(i), Bi = inner((i + 1) % n);
            // Each mitre carried on past the faces: out as far as anything stands proud, in a hair.
            const auto past = [&](const P2& v, const P2& vi, double reach) {
                const P2 d{v[0] - vi[0], v[1] - vi[1]};
                const double across = d[0] * o[0] + d[1] * o[1];  // its part out of the wall
                const double f = across > 1e-9 ? reach / across : 0.0;
                return std::array<P2, 2>{P2{v[0] + d[0] * f, v[1] + d[1] * f}, P2{vi[0] - d[0] * f * (mIn / reach), vi[1] - d[1] * f * (mIn / reach)}};
            };
            const auto [Ao, Ain] = past(A, Ai, mOut);
            const auto [Bo, Bin] = past(B, Bi, mOut);
            MeshSolid region = prism({Ain, Bin, Bo, Ao}, zLo - 1, zHi + 1);
            if (!towers.empty())
                region = meshkernel::subtracted(region, towers);
            MeshSolid piece = meshkernel::intersected({all, region});
            if (meshkernel::isEmpty(piece) || meshkernel::volume(piece) < 1e-3)
                continue;  // (a playset's open wall)
            taken.push_back(region);
            Mesh m = meshOf(piece);
            // Flat: turned so its outside faces up, its inside down at Z = 0.
            double lo = 1e300;
            for (std::size_t j = 0; j + 2 < m.positions.size(); j += 3) {
                const Vec3 p = turned({m.positions[j], m.positions[j + 1], m.positions[j + 2]}, o);
                m.positions[j] = float(p[0]), m.positions[j + 1] = float(p[1]), m.positions[j + 2] = float(p[2]);
                lo = std::min(lo, p[2]);
            }
            for (std::size_t j = 2; j < m.positions.size(); j += 3)
                m.positions[j] = float(m.positions[j] - lo);
            out.panels.push_back({std::move(m), wallName(s, wall) + " wall"});
        }
    }
    if (out.panels.empty())
        throw std::invalid_argument("The building has no walls to lay flat.");
    // The rest: what no panel took, less specks.
    MeshSolid rest = meshkernel::subtracted(all, taken);
    std::vector<MeshSolid> kept;
    for (const MeshSolid& p : meshkernel::pieces(rest))
        if (meshkernel::volume(p) > 1.0)
            kept.push_back(p);
    if (!kept.empty())
        out.rest = meshOf(kept.size() == 1 ? kept[0] : meshkernel::together(kept));
    return out;
}

PanelsMade layFlat(CommandStack& stack, Document& doc, ObjectId id)
{
    const Body* b = doc.find(id);
    if (!b || !b->building)
        throw std::invalid_argument("Pick a building to lay out as panels.");
    if (!doc.isTopLevel(id))
        throw std::invalid_argument("Only a shape on its own can be laid out as panels.");
    const BuildingSpec s = *b->building;
    const std::string name = b->name;
    const std::optional<std::uint32_t> colour = b->colour;
    // Its walls in its own (spec) coordinates.
    const MeshSolid walls =
        meshkernel::transformed(doc.meshSolid(id), Transform::translation({s.offset[0], s.offset[1], s.offset[2]}));
    const Transform world = doc.worldTransform(id);
    const Bounds box = doc.worldBounds(id);
    const Panels made = panels(s, walls);

    PanelsMade result;
    stack.execute(std::make_unique<RemoveBodyCommand>(id));
    double x = box.max[0] + 10.0;  // side by side past where it stood
    for (const Panel& p : made.panels) {
        Mesh m = p.mesh;
        double x0 = 1e300, x1 = -1e300, y0 = 1e300;
        for (std::size_t j = 0; j + 2 < m.positions.size(); j += 3) {
            x0 = std::min(x0, double(m.positions[j]));
            x1 = std::max(x1, double(m.positions[j]));
            y0 = std::min(y0, double(m.positions[j + 1]));
        }
        for (std::size_t j = 0; j + 2 < m.positions.size(); j += 3) {
            m.positions[j] = float(m.positions[j] - x0 + x);
            m.positions[j + 1] = float(m.positions[j + 1] - y0 + box.min[1]);
        }
        x += x1 - x0 + 5.0;
        Body piece = hinge::pieceBody(m, name + " (" + p.name + ")");
        piece.id = doc.allocateId();
        piece.colour = colour;
        result.panels.push_back(piece.id);
        stack.execute(std::make_unique<AddBodyCommand>(std::move(piece)));
    }
    if (!made.rest.indices.empty()) {
        Mesh m = made.rest;
        for (std::size_t j = 0; j + 2 < m.positions.size(); j += 3) {
            const Vec3 p = world.apply({m.positions[j] - s.offset[0], m.positions[j + 1] - s.offset[1], m.positions[j + 2] - s.offset[2]});
            m.positions[j] = float(p[0]), m.positions[j + 1] = float(p[1]), m.positions[j + 2] = float(p[2]);
        }
        Body piece = hinge::pieceBody(m, name + " (inside)");
        piece.id = doc.allocateId();
        piece.colour = colour;
        result.rest = piece.id;
        stack.execute(std::make_unique<AddBodyCommand>(std::move(piece)));
    }
    return result;
}

}  // namespace forge::building
