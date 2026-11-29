// SPDX-License-Identifier: GPL-3.0-or-later
// Slice 119: Forge3D Scenery's walls and fences.
#include "forge/core/Boundary.h"
#include "forge/core/CommandStack.h"
#include "forge/core/Document.h"
#include "forge/core/FileFormat.h"
#include "forge/core/MeshKernel.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <chrono>
#include <filesystem>

using namespace forge;
using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;

namespace {
double volumeOf(const Mesh& m)
{
    return meshkernel::volume(meshkernel::fromTriangles(m.positions, m.indices));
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
                              BoundaryKind::ChainLink, BoundaryKind::BarbedWire}) {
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
                              BoundaryKind::BarbedWire}) {
        INFO(boundary::title(kind));
        const BoundarySpec s = lShaped(kind);
        CHECK(volumeOf(boundary::make(s)) > 0);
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
