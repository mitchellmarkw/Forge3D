// SPDX-License-Identifier: GPL-3.0-or-later
// Slice 119: Forge3D Scenery's walls and fences.
#include "forge/core/Boundary.h"
#include "forge/core/CommandStack.h"
#include "forge/core/Document.h"
#include "forge/core/FileFormat.h"
#include "forge/core/MeshKernel.h"
#include "forge/core/Transform.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <chrono>
#include <filesystem>
#include <map>

using namespace forge;
using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;

namespace {
double volumeOf(const Mesh& m)
{
    return meshkernel::volume(meshkernel::fromTriangles(m.positions, m.indices));
}
Bounds boundsOf(const Mesh& m)
{
    return m.bounds();
}
Mesh boxMesh(const Vec3& lo, const Vec3& hi)
{
    Mesh m;
    for (int i = 0; i < 8; ++i)
        for (int a = 0; a < 3; ++a)
            m.positions.push_back(float(((i >> a) & 1) ? hi[std::size_t(a)] : lo[std::size_t(a)]));
    const std::uint32_t f[] = {0, 2, 1, 1, 2, 3, 4, 5, 6, 5, 7, 6, 0, 1, 4, 1, 5, 4, 2, 6, 3, 3, 6, 7, 0, 4, 2, 2, 4, 6, 1, 3, 5, 3, 7, 5};
    m.indices.assign(std::begin(f), std::end(f));
    return m;
}
BoundarySpec lShaped(BoundaryKind kind)
{
    BoundarySpec s = boundary::defaults(kind);
    s.points = {{0, 0}, {5000, 0}, {5000, 3000}};
    return s;
}
}  // namespace

TEST_CASE("Walls and fences: every kind along an L", "[boundary]")
{
    for (BoundaryKind kind : {BoundaryKind::Wall, BoundaryKind::Picket, BoundaryKind::PostRail, BoundaryKind::Wattle,
                              BoundaryKind::ChainLink, BoundaryKind::BarbedWire, BoundaryKind::Palisade, BoundaryKind::Ranch,
                              BoundaryKind::IronRailings, BoundaryKind::Hurdles}) {
        INFO(boundary::title(kind));
        const BoundarySpec s = lShaped(kind);
        const double k = 1.0 / s.scale;
        CHECK_THAT(boundary::length(s), WithinRel(8000.0, 1e-9));
        std::vector<std::string> notes;
        const auto start = std::chrono::steady_clock::now();
        const Mesh m = boundary::make(s, false, &notes);
        const double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        INFO("made in " << took << " s, " << m.triangleCount() << " triangles");
        CHECK(took < 30.0);
        CHECK(volumeOf(m) > 0);
        const Bounds b = m.bounds();
        CHECK_THAT(double(b.min[2]), WithinAbs(0.0, 0.01));
        CHECK(double(b.max[2]) >= s.height * k * 0.95);
        CHECK(double(b.max[2]) <= s.height * k * 1.25 + 2.0);
        // It follows the line: from about (0, 0) to (5000, 3000), real.
        CHECK(double(b.max[0]) > 5000 * k - 0.5);
        CHECK(double(b.max[1]) > 3000 * k - 0.5);
        CHECK(double(b.min[0]) < 1.0 + 0.5 * std::max(s.thickness, 500.0) * k);
        CHECK(boundary::make(s, true).triangleCount() > 0);
    }
}

TEST_CASE("Walls: piers, coping, battlements, closed, materials", "[boundary]")
{
    BoundarySpec s = lShaped(BoundaryKind::Wall);
    const double k = 1.0 / s.scale;
    const double withPiers = volumeOf(boundary::make(s, true));
    BoundarySpec plain = s;
    plain.piers = false;
    plain.coping = false;
    CHECK(volumeOf(boundary::make(plain, true)) < withPiers);
    BoundarySpec castle = plain;
    castle.battlements = true;
    castle.thickness = 1200;
    const Bounds cb = boundary::make(castle, true).bounds();
    CHECK_THAT(double(cb.max[2]), WithinAbs((castle.height + castle.parapetHeight) * k, 0.05));
    BoundarySpec loop = s;
    loop.points.push_back({0, 3000});
    loop.closed = true;
    CHECK_THAT(boundary::length(loop), WithinRel(16000.0, 1e-9));
    CHECK_NOTHROW(boundary::make(loop, true));
    for (WallMaterial m : {WallMaterial::Brick, WallMaterial::RoughStone, WallMaterial::Fieldstone}) {
        BoundarySpec other = s;
        other.material = m;
        other.unitLength = m == WallMaterial::Brick ? 215 : 450;
        other.unitHeight = m == WallMaterial::Brick ? 65 : 300;
        CHECK_NOTHROW(boundary::make(other));
    }
    // Checked.
    BoundarySpec one = s;
    one.points = {{0, 0}};
    CHECK_THROWS_AS(boundary::make(one), std::invalid_argument);
    BoundarySpec close = s;
    close.points = {{0, 0}, {50, 0}};
    CHECK_THROWS_AS(boundary::make(close), std::invalid_argument);
}

TEST_CASE("Fences: thin parts thickened, posts and points picked", "[boundary]")
{
    BoundarySpec s = lShaped(BoundaryKind::BarbedWire);
    s.scale = 72;
    std::vector<std::string> notes;
    boundary::make(s, true, &notes);
    CHECK_FALSE(notes.empty());
    const double k = 1.0 / s.scale;
    // A ray straight down onto the corner point picks it.
    const auto p = boundary::pickedPoint(s, {5000 * k + 0.2, 0, 100}, {0, 0, -1});
    REQUIRE(p);
    CHECK(*p == 1);
    const auto spot = boundary::onPlate(s, {10.0, 20.0, 50.0}, {0, 0, -1});
    REQUIRE(spot);
    CHECK_THAT((*spot)[0], WithinAbs(10.0 * s.scale, 1e-6));
    CHECK_FALSE(boundary::pointMarkers(s, 1).indices.empty());
}

TEST_CASE("Walls and fences: added, changed and saved", "[boundary]")
{
    Document doc;
    CommandStack stack(doc);
    BoundarySpec s = lShaped(BoundaryKind::Picket);
    const ObjectId id = boundary::add(stack, doc, s, "Picket fence", 10.0, 20.0);
    REQUIRE(doc.find(id));
    CHECK(doc.find(id)->boundary);
    const auto origin = [&] { return doc.find(id)->placement.x - doc.find(id)->boundary->offset[0]; };
    CHECK_THAT(origin(), WithinAbs(10.0, 1e-6));
    BoundarySpec t = *doc.find(id)->boundary;
    t.points.push_back({0, 3000});
    t.height = 1400;
    boundary::update(stack, doc, id, t);
    CHECK(doc.find(id)->boundary->points.size() == 4);
    CHECK_THAT(origin(), WithinAbs(10.0, 1e-6));
    stack.undo();
    CHECK(doc.find(id)->boundary->points.size() == 3);
    stack.redo();
    const auto path = std::filesystem::temp_directory_path() / "forge_boundary_test.f3d";
    file::save(doc, path, "test");
    Document other;
    other.replaceAll(file::load(path));
    std::filesystem::remove(path);
    CHECK(other.find(id)->boundary == doc.find(id)->boundary);
}

TEST_CASE("Fences: every part right way out", "[boundary]")
{
    // Each kind's quick (unjoined) parts: their volume adds up positive and about the joined one.
    for (BoundaryKind kind : {BoundaryKind::Picket, BoundaryKind::PostRail, BoundaryKind::Wattle, BoundaryKind::ChainLink,
                              BoundaryKind::BarbedWire, BoundaryKind::Palisade, BoundaryKind::Ranch, BoundaryKind::IronRailings,
                              BoundaryKind::Hurdles}) {
        INFO(boundary::title(kind));
        BoundarySpec s = lShaped(kind);
        CHECK(volumeOf(boundary::make(s)) > 0);
        // With a gate in it (slice 164): its parts right way out too (unjoined, they add up to more).
        BoundaryGate g;
        g.style = GateStyle::Gate;
        g.along = 2500;
        g.gate.width = 1200;
        g.gate.height = s.height;
        s.gates = {g};
        const double joined = volumeOf(boundary::make(s));
        CHECK(joined > 0);
        if (kind != BoundaryKind::Wattle && kind != BoundaryKind::Hurdles)  // (their quick rods are coarser)
            CHECK(volumeOf(boundary::make(s, true)) > 0.98 * joined);
    }
}

TEST_CASE("Hedges: clipped or wild, along the line", "[boundary]")
{
    BoundarySpec s = lShaped(BoundaryKind::Hedge);
    const double k = 1.0 / s.scale;
    for (bool clipped : {true, false}) {
        INFO("clipped " << clipped);
        s.clipped = clipped;
        const auto start = std::chrono::steady_clock::now();
        const Mesh m = boundary::make(s);
        CHECK(std::chrono::steady_clock::now() - start < std::chrono::seconds(30));
        CHECK(volumeOf(m) > 0);
        const Bounds b = m.bounds();
        CHECK_THAT(double(b.min[2]), WithinAbs(0.0, 0.05));
        CHECK_THAT(double(b.max[2]), WithinRel(s.height * k, 0.2));
        CHECK(double(b.max[0]) > 5000 * k);
        CHECK(double(b.max[1]) > 3000 * k);
        // About as much as a block that size along it.
        CHECK_THAT(volumeOf(m), WithinRel(8000 * k * s.thickness * k * s.height * k, 0.35));
    }
    Document doc;
    CommandStack stack(doc);
    const ObjectId id = boundary::add(stack, doc, s, "Hedge", 0, 0);
    const auto path = std::filesystem::temp_directory_path() / "forge_hedge.f3d";
    file::save(doc, path, "test");
    Document other;
    other.replaceAll(file::load(path));
    std::filesystem::remove(path);
    CHECK(other.find(id)->boundary == doc.find(id)->boundary);
}

TEST_CASE("Walls: gateways in them, with their portcullises and drawbridges", "[boundary]")
{
    BoundarySpec s = boundary::defaults(BoundaryKind::Wall);
    s.points = {{0, 0}, {12000, 0}};
    s.height = 3000;
    const double k = 1.0 / s.scale;
    const double plainTop = boundsOf(boundary::make(s, true)).max[2];
    // Placed by a ray down at the wall's middle.
    const auto g = boundary::gateAt(s, {6000 * k, -100, 1500 * k}, {0, 1, 0});
    REQUIRE(g);
    CHECK(g->segment == 0);
    CHECK_THAT(g->along, WithinAbs(6000, 50));
    CHECK(g->gate.kind == OpeningKind::Gateway);
    CHECK_FALSE(boundary::gateAt(s, {6000 * k, -100, 1500 * k}, {1, 0, 0}));  // missing it
    s.gates = {*g};
    // Its block taller than the wall, to fit the arch; the wall's volume less the opening.
    std::vector<std::pair<std::string, Mesh>> pieces;
    const Mesh m = boundary::make(s, true, nullptr, &pieces);
    CHECK(pieces.empty());
    CHECK(boundsOf(m).max[2] > plainTop);
    CHECK(boundary::gateBlockHeight(s, *g) >= g->gate.height + 600);
    CHECK(boundary::pickedGate(s, {6000 * k, -100, 1500 * k}, {0, 1, 0}) == std::optional<std::size_t>(0));
    CHECK_FALSE(boundary::pickedGate(s, {1000 * k, -100, 1500 * k}, {0, 1, 0}));
    // Kept within its run.
    BoundaryGate end = *g;
    end.along = 100;
    CHECK(boundary::keptIn(s, end).along >= boundary::gateBlockWidth(s, end) / 2 - 1e-9);

    // A separate drawbridge: out in front, on the line's right (-Y) or, turned, its left.
    s.gates[0].gate.drawbridge = Drawbridge::Separate;
    s.gates[0].gate.portcullis = Portcullis::Separate;
    pieces.clear();
    boundary::make(s, true, nullptr, &pieces);
    std::map<std::string, Mesh> byRole(pieces.begin(), pieces.end());
    REQUIRE(byRole.count("drawbridge"));
    REQUIRE(byRole.count("portcullis"));
    CHECK(boundsOf(byRole["drawbridge"]).min[1] < -float(0.5 * g->gate.height * k));
    s.gates[0].leftSide = true;
    pieces.clear();
    boundary::make(s, true, nullptr, &pieces);
    byRole = std::map<std::string, Mesh>(pieces.begin(), pieces.end());
    CHECK(boundsOf(byRole["drawbridge"]).max[1] > float(0.5 * g->gate.height * k));

    // Added with its pieces linked; changed; saved and read back.
    Document doc;
    CommandStack stack(doc);
    const ObjectId id = boundary::add(stack, doc, s, "Curtain wall", 0, 0);
    const auto names = [&] {
        std::vector<std::string> out;
        for (ObjectId o : doc.topLevelIds())
            if (doc.find(o)->roofOf == id)
                out.push_back(doc.find(o)->name);
        std::sort(out.begin(), out.end());
        return out;
    };
    CHECK(names() == std::vector<std::string>{"Curtain wall drawbridge", "Curtain wall portcullis"});
    const auto path = std::filesystem::temp_directory_path() / "forge_wall_gates.f3d";
    file::save(doc, path, "test");
    Document other;
    other.replaceAll(file::load(path));
    std::filesystem::remove(path);
    CHECK(other.find(id)->boundary->gates == doc.find(id)->boundary->gates);
    s.gates[0].gate.portcullis = Portcullis::Lowered;
    boundary::update(stack, doc, id, s);
    CHECK(names() == std::vector<std::string>{"Curtain wall drawbridge"});
    s.gates.clear();
    boundary::update(stack, doc, id, s);
    CHECK(names().empty());
    stack.undo();
    CHECK(names() == std::vector<std::string>{"Curtain wall drawbridge"});
}

TEST_CASE("Walls: a gateway's separate portcullis slides up out of its block", "[boundary]")
{
    for (bool battlements : {false, true}) {
        INFO("battlements " << battlements);
        BoundarySpec s = boundary::defaults(BoundaryKind::Wall);
        s.points = {{0, 0}, {9000, 0}};
        s.height = 3000;
        s.coping = true;
        s.battlements = battlements;
        BoundaryGate g;
        g.along = 4500;
        g.gate.kind = OpeningKind::Gateway;
        g.gate.width = 1800;
        g.gate.height = 2800;
        g.gate.arch = ArchShape::Round;
        g.gate.portcullis = Portcullis::Separate;
        s.gates = {g};
        std::vector<std::pair<std::string, Mesh>> pieces;
        const Mesh walls = boundary::make(s, true, nullptr, &pieces);
        REQUIRE(pieces.size() == 1);
        const MeshSolid w = meshkernel::fromTriangles(walls.positions, walls.indices);
        const MeshSolid p = meshkernel::fromTriangles(pieces[0].second.positions, pieces[0].second.indices);
        const double rise = walls.bounds().max[2] - pieces[0].second.bounds().min[2] + 1.0;
        for (int i = 0; i <= 24; ++i) {
            INFO("raised " << rise * i / 24);
            const MeshSolid at = meshkernel::transformed(p, Transform::translation({0, 0, rise * i / 24}));
            REQUIRE(meshkernel::volume(meshkernel::intersected({w, at})) < 1e-3);
        }
    }
}

TEST_CASE("Walls, fences and hedges: gaps and gates in them", "[boundary]")
{
    // Something solid in a box (model mm) about the opening's middle, above the strip it stands on?
    const auto solidIn = [](const Mesh& m, const Vec3& lo, const Vec3& hi) {
        const MeshSolid probe = meshkernel::fromTriangles(boxMesh(lo, hi).positions, boxMesh(lo, hi).indices);
        return meshkernel::volume(meshkernel::intersected({meshkernel::fromTriangles(m.positions, m.indices), probe}));
    };
    for (BoundaryKind kind : {BoundaryKind::Wall, BoundaryKind::Picket, BoundaryKind::PostRail, BoundaryKind::Wattle,
                              BoundaryKind::ChainLink, BoundaryKind::BarbedWire, BoundaryKind::Palisade, BoundaryKind::Ranch,
                              BoundaryKind::IronRailings, BoundaryKind::Hurdles, BoundaryKind::Hedge}) {
        INFO(boundary::title(kind));
        BoundarySpec s = lShaped(kind);
        const double k = 1.0 / s.scale;
        // Picked on the first run: a wall's a gateway, a fence's a gate, a hedge's a gap.
        const auto picked = boundary::gateAt(s, {2500 * k, -100, 0.5 * s.height * k}, {0, 1, 0});
        REQUIRE(picked);
        CHECK(picked->style == (kind == BoundaryKind::Wall ? GateStyle::Gateway : kind == BoundaryKind::Hedge ? GateStyle::Gap : GateStyle::Gate));
        BoundaryGate g;
        g.along = 2500;
        g.gate.width = 1200;
        g.gate.height = s.height;
        g.style = GateStyle::Gap;
        s.gates = {g};
        const Vec3 lo{2500 * k - 0.3 * 1200 * k, -3.0, 0.3 * s.height * k}, hi{2500 * k + 0.3 * 1200 * k, 3.0, 0.9 * s.height * k};
        const double before = solidIn(boundary::make(lShaped(kind)), lo, hi);
        CHECK(before > 0);
        CHECK(solidIn(boundary::make(s), lo, hi) < 1e-3);  // a gap: nothing there
        s.gates[0].style = GateStyle::Gate;
        CHECK(solidIn(boundary::make(s), lo, hi) > 0);      // a gate hung in it
        // Kept: a gate no higher than the fence; a fence's gateway's a gate.
        BoundaryGate tall = s.gates[0];
        tall.gate.height = 3 * s.height;
        CHECK(boundary::keptIn(s, tall).gate.height <= s.height);
        tall.style = GateStyle::Gateway;
        CHECK(boundary::keptIn(s, tall).style == (kind == BoundaryKind::Wall ? GateStyle::Gateway : GateStyle::Gate));
    }
    // Saved and read back.
    Document doc;
    CommandStack stack(doc);
    BoundarySpec s = lShaped(BoundaryKind::IronRailings);
    BoundaryGate g;
    g.along = 2500;
    g.gate.width = 1200;
    g.gate.height = 1000;
    g.style = GateStyle::Gap;
    s.gates = {g};
    const ObjectId id = boundary::add(stack, doc, s, "Railings", 0, 0);
    const auto path = std::filesystem::temp_directory_path() / "forge_fence_gap.f3d";
    file::save(doc, path, "test");
    Document other;
    other.replaceAll(file::load(path));
    std::filesystem::remove(path);
    REQUIRE(other.find(id)->boundary);
    CHECK(other.find(id)->boundary->kind == BoundaryKind::IronRailings);
    CHECK(other.find(id)->boundary->gates.at(0).style == GateStyle::Gap);
    CHECK(other.find(id)->boundary == doc.find(id)->boundary);
}

TEST_CASE("Walls, fences and hedges: curved through their points", "[boundary]")
{
    for (BoundaryKind kind : {BoundaryKind::Wall, BoundaryKind::Picket, BoundaryKind::Palisade, BoundaryKind::Hedge}) {
        INFO(boundary::title(kind));
        BoundarySpec s = boundary::defaults(kind);
        s.points = {{0, 0}, {6000, 0}, {6000, 6000}};
        const double k = 1.0 / s.scale;
        const double straight = boundary::length(s);
        const float straightLow = boundary::make(s).bounds().min[1];
        s.curved = true;
        // Through every point, bowing out past the corner: a little longer.
        const double curved = boundary::length(s);
        CHECK(curved > straight);
        CHECK(curved < 1.15 * straight);
        const Mesh m = boundary::make(s);
        CHECK(volumeOf(m) > 0);
        const auto near = [&](double x, double y) {
            const float r = 0.6f * float(std::max(s.thickness, 300.0) * k);
            for (std::size_t i = 0; i + 2 < m.positions.size(); i += 3)
                if (std::abs(m.positions[i] - float(x * k)) < r && std::abs(m.positions[i + 1] - float(y * k)) < r)
                    return true;
            return false;
        };
        CHECK(near(0, 0));
        CHECK(near(6000, 0));  // through its corner
        CHECK(near(6000, 6000));
        CHECK(m.bounds().min[1] < straightLow - 100.0 * k);  // bowing out below the first run
        // A gate or gateway clicked on the curve goes where it was clicked, in its run.
        const auto g = boundary::gateAt(s, {2000 * k, -100, 0.5 * s.height * k}, {0, 1, 0});
        REQUIRE(g);
        CHECK(g->segment == 0);
        CHECK_THAT(g->along, WithinAbs(2000.0, 300.0));
        s.gates = {*g};
        CHECK(volumeOf(boundary::make(s)) > 0);
        CHECK(boundary::make(s, true).triangleCount() > 0);
    }
    // Saved and read back.
    Document doc;
    CommandStack stack(doc);
    BoundarySpec s = lShaped(BoundaryKind::Ranch);
    s.curved = true;
    const ObjectId id = boundary::add(stack, doc, s, "Ranch", 0, 0);
    const auto path = std::filesystem::temp_directory_path() / "forge_fence_curved.f3d";
    file::save(doc, path, "test");
    Document other;
    other.replaceAll(file::load(path));
    std::filesystem::remove(path);
    CHECK(other.find(id)->boundary->curved);
    CHECK(other.find(id)->boundary == doc.find(id)->boundary);
}

TEST_CASE("Walls: six- and eight-sided towers", "[boundary]")
{
    for (TowerShape shape : {TowerShape::Hexagonal, TowerShape::Octagonal}) {
        BoundarySpec s = lShaped(BoundaryKind::Wall);
        s.towers = true;
        s.towerShape = shape;
        CHECK(volumeOf(boundary::make(s)) > 0);
        Document doc;
        CommandStack stack(doc);
        const ObjectId id = boundary::add(stack, doc, s, "Wall", 0, 0);
        const auto path = std::filesystem::temp_directory_path() / "forge_wall_towers.f3d";
        file::save(doc, path, "test");
        Document other;
        other.replaceAll(file::load(path));
        std::filesystem::remove(path);
        CHECK(other.find(id)->boundary->towerShape == shape);
    }
}
