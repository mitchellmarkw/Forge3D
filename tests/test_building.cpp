// SPDX-License-Identifier: GPL-3.0-or-later
// Slice 111: Forge3D Scenery's building designer.
#include "forge/core/Building.h"
#include "forge/core/CommandStack.h"
#include "forge/core/Document.h"
#include "forge/core/FileFormat.h"
#include "forge/core/MeshKernel.h"
#include "forge/core/Transform.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <chrono>
#include <map>
#include <filesystem>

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

}  // namespace

TEST_CASE("Buildings: brick walls to scale, mortar recessed", "[building]")
{
    BuildingSpec s = building::defaults(WallMaterial::Brick);
    s.roof = RoofKind::None;
    s.scale = 35;
    const auto start = std::chrono::steady_clock::now();
    const building::Made made = building::make(s);
    WARN("brick building: " << std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count()
                            << " s, " << made.walls.triangleCount() << " triangles");
    const Bounds b = boundsOf(made.walls);
    // 6 x 4 x 2.8 m at 1:35.
    CHECK_THAT(double(b.size()[0]), WithinAbs(6000.0 / 35, 0.01));
    CHECK_THAT(double(b.size()[1]), WithinAbs(4000.0 / 35, 0.01));
    CHECK_THAT(double(b.size()[2]), WithinAbs(2800.0 / 35, 0.01));
    CHECK_THAT(double(b.min[2]), WithinAbs(0.0, 1e-6));
    // Mortar recessed: less than solid walls, more than the shells inside the recess.
    const double T = 230.0 / 35, W = 6000.0 / 35, D = 4000.0 / 35, H = 80.0;
    const double solid = (W * D - (W - 2 * T) * (D - 2 * T)) * H;
    const double v = volumeOf(made.walls);
    CHECK(v < solid);
    CHECK(v > 0.9 * solid);
    // The joint, 10 mm, is 0.29 mm at 1:35: widened to the printer's 0.4.
    REQUIRE_FALSE(made.notes.empty());
    CHECK(made.notes[0].find("widened") != std::string::npos);
    // A quick preview: plain walls.
    const building::Made quick = building::make(s, true);
    CHECK_THAT(volumeOf(quick.walls), WithinRel(solid, 0.01));
    CHECK(quick.walls.triangleCount() < made.walls.triangleCount() / 10);
}

TEST_CASE("Buildings: every material, every roof", "[building]")
{
    for (WallMaterial m : {WallMaterial::Brick, WallMaterial::Stone, WallMaterial::Logs, WallMaterial::Planks})
        for (RoofKind r : {RoofKind::None, RoofKind::Flat, RoofKind::Gable, RoofKind::Hip}) {
            INFO(building::title(m) << ", " << building::title(r));
            BuildingSpec s = building::defaults(m);
            s.roof = r;
            s.scale = 48;
            const auto start = std::chrono::steady_clock::now();
            const building::Made made = building::make(s);
            const double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
            if (r == RoofKind::Gable)
                WARN(building::title(m) << ": " << took << " s");
            CHECK(volumeOf(made.walls) > 0);
            const Bounds b = boundsOf(made.walls);
            CHECK(b.size()[0] >= 6000.0 / 48 - 0.01);
            if (r == RoofKind::None) {
                CHECK(made.roof.indices.empty());
            } else {
                REQUIRE_FALSE(made.roof.indices.empty());
                const Bounds rb = boundsOf(made.roof);
                CHECK(volumeOf(made.roof) > 0);
                // On the walls' top, past them by the overhang.
                CHECK_THAT(double(rb.min[2]), WithinAbs(double(b.max[2]), 0.6));
                CHECK_THAT(double(rb.size()[0]), WithinAbs((6000.0 + 600.0) / 48, 0.05));
                if (r == RoofKind::Gable || r == RoofKind::Hip)
                    CHECK(rb.size()[2] > 1500.0 / 48);  // 35 degrees over half the depth
            }
        }
    // Roof joined to the walls: one shape.
    BuildingSpec s = building::defaults(WallMaterial::Planks);
    s.roofSeparate = false;
    const building::Made one = building::make(s);
    CHECK(one.roof.indices.empty());
    CHECK(boundsOf(one.walls).size()[2] > 2800.0 / 35 + 10);
}

TEST_CASE("Buildings: doors and windows, placed by a click", "[building]")
{
    BuildingSpec s = building::defaults(WallMaterial::Brick);
    s.roof = RoofKind::None;
    const double k = 1.0 / s.scale;
    // A ray straight at the front wall, 2 m from its left end, 1.5 m up.
    const auto spot = building::spotAt(s, {-3000 * k + 2000 * k, -100.0, 1500 * k}, {0, 1, 0});
    REQUIRE(spot);
    CHECK(spot->wall == 0);
    CHECK_THAT(spot->along, WithinAbs(2000.0, 1.0));
    CHECK_THAT(spot->up, WithinAbs(1500.0, 1.0));
    // From inside, or missing: nothing.
    CHECK_FALSE(building::spotAt(s, {0, 0, 1}, {0, -1, 0}));
    CHECK_FALSE(building::spotAt(s, {0, -100, 500}, {0, 1, 0}));  // over the walls
    // The right wall from outside.
    const auto right = building::spotAt(s, {200, 0, 40}, {-1, 0, 0});
    REQUIRE(right);
    CHECK(right->wall == 1);
    CHECK_THAT(right->along, WithinAbs(2000.0, 1.0));

    const BuildingOpening window = building::openingAt(s, OpeningKind::Window, *spot);
    CHECK(window.wall == 0);
    CHECK_THAT(window.bottom, WithinAbs(1500.0 - 600.0, 1e-6));  // its middle at the click
    const BuildingOpening door = building::openingAt(s, OpeningKind::Door, {0, 200.0, 900.0});
    CHECK(door.bottom == 0.0);
    CHECK(door.along > 200.0);  // kept clear of the corner

    const double plain = volumeOf(building::make(s).walls);
    s.openings = {window, door};
    const building::Made made = building::make(s);
    CHECK(volumeOf(made.walls) < plain);  // the holes outweigh the frames
    // The frames stand out of the front.
    CHECK(boundsOf(made.walls).min[1] < -4000.0 / 2 * k - 0.5);
}

TEST_CASE("Buildings: added, changed and saved", "[building]")
{
    Document doc;
    CommandStack stack(doc);
    BuildingSpec s = building::defaults(WallMaterial::Stone);
    s.scale = 87;
    const ObjectId walls = building::add(stack, doc, s, "Building", 20.0, -10.0);
    REQUIRE(doc.find(walls));
    CHECK(doc.find(walls)->building);
    ObjectId roof = kInvalidId;
    for (ObjectId id : doc.topLevelIds())
        if (doc.find(id)->roofOf == walls)
            roof = id;
    REQUIRE(roof != kInvalidId);
    CHECK(doc.find(roof)->name == "Building roof");
    const Bounds b = doc.worldBounds(walls);
    CHECK_THAT(double(b.center()[0]), WithinAbs(20.0, 0.1));
    CHECK_THAT(double(b.center()[1]), WithinAbs(-10.0, 0.5));
    CHECK(stack.count() == 1);

    // Changed: bigger, the roof joined in; where it was.
    BuildingSpec t = *doc.find(walls)->building;
    t.width = 9000;
    t.roofSeparate = false;
    building::update(stack, doc, walls, t);
    CHECK(doc.find(roof) == nullptr);
    CHECK(doc.find(walls)->building->width == 9000.0);  // its description too
    CHECK_FALSE(doc.find(walls)->building->roofSeparate);
    CHECK_THAT(double(doc.worldBounds(walls).size()[0]), WithinAbs((9000.0 + 600.0) / 87, 0.1));
    CHECK_THAT(double(doc.worldBounds(walls).center()[0]), WithinAbs(20.0, 0.1));
    stack.undo();
    REQUIRE(doc.find(roof));
    CHECK(doc.find(walls)->building->width == 6000.0);

    // Saved and opened: the description comes too.
    const auto path = std::filesystem::temp_directory_path() / "forge_building_test.f3d";
    file::save(doc, path, "test");
    Document other;
    other.replaceAll(file::load(path));
    std::filesystem::remove(path);
    REQUIRE(other.find(walls));
    CHECK(other.find(walls)->building == doc.find(walls)->building);
    CHECK(other.find(roof)->roofOf == walls);

    BuildingSpec bad = s;
    bad.wallThickness = 3000;
    CHECK_THROWS_AS(building::make(bad), std::invalid_argument);
}
TEST_CASE("Buildings: doors and windows kept apart", "[building]")
{
    BuildingSpec s = building::defaults(WallMaterial::Brick);
    BuildingOpening door;
    door.kind = OpeningKind::Door, door.wall = 0, door.along = 2000, door.width = 900, door.height = 2000, door.bottom = 0;
    s.openings = {door};
    BuildingOpening window;
    window.wall = 0, window.along = 2500, window.bottom = 900, window.width = 900, window.height = 1200;
    CHECK(building::clashes(s, window));
    window.along = 4000;
    CHECK_FALSE(building::clashes(s, window));
    window.wall = 1;
    window.along = 2000;
    CHECK_FALSE(building::clashes(s, window));  // another wall
    CHECK_FALSE(building::clashes(s, door, 0));  // itself
}

TEST_CASE("Buildings: L, T, U and courtyard shapes", "[building]")
{
    BuildingSpec base = building::defaults(WallMaterial::Brick);
    base.width = 10000;
    base.depth = 8000;
    base.roof = RoofKind::Flat;
    base.overhang = 0;
    const double k = 1.0 / base.scale;
    const auto plainVolume = [&](BuildingSpec s) {
        s.roof = RoofKind::None;
        return meshkernel::volume(meshkernel::fromTriangles(building::make(s, true).walls.positions,
                                                            building::make(s, true).walls.indices));
    };
    struct Case {
        BuildingShape shape;
        int walls;
        std::size_t wings, corners;
    };
    for (const Case c : {Case{BuildingShape::L, 6, 2, 5}, Case{BuildingShape::T, 8, 2, 6}, Case{BuildingShape::U, 8, 3, 6},
                         Case{BuildingShape::Courtyard, 8, 4, 8}}) {
        INFO(building::title(c.shape));
        const BuildingSpec s = building::withShape(base, c.shape);
        CHECK(building::wallCount(s) == c.walls);
        CHECK(building::wings(s).size() == c.wings);
        CHECK(building::corners(s).size() == c.corners);
        // The footprint's area: the walls' length times their thickness, about.
        double length = 0;
        for (int w = 0; w < c.walls; ++w)
            length += building::face(s, w).length;
        const double t = s.wallThickness * k, h = s.height * k;
        CHECK_THAT(plainVolume(s), WithinRel(length * t * h, 0.12));
        const building::Made made = building::make(s);
        REQUIRE_FALSE(made.walls.indices.empty());
        REQUIRE_FALSE(made.roof.indices.empty());
        const Bounds b = made.walls.bounds();
        CHECK_THAT(double(b.max[0] - b.min[0]), WithinAbs(s.width * k, 0.3));
        CHECK_THAT(double(b.max[1] - b.min[1]), WithinAbs(s.depth * k, 0.3));
        // Every wall takes a window.
        BuildingSpec windows = s;
        for (int w = 0; w < c.walls; ++w) {
            const building::Face f = building::face(s, w);
            if (f.length * s.scale > 2000)
                windows.openings.push_back(building::openingAt(s, OpeningKind::Window, {w, f.length * s.scale / 2, 1500}));
        }
        CHECK(windows.openings.size() >= 4);
        CHECK_NOTHROW(building::make(windows, true));
        // Gable and hip roofs over the wings, joined.
        for (RoofKind r : {RoofKind::Gable, RoofKind::Hip}) {
            BuildingSpec roofed = s;
            roofed.roof = r;
            roofed.overhang = 300;
            CHECK_FALSE(building::make(roofed, true).roof.indices.empty());
        }
        // Logs and planks follow the shape too.
        for (WallMaterial m : {WallMaterial::Logs, WallMaterial::Planks, WallMaterial::Stone}) {
            BuildingSpec other = building::withShape(building::defaults(m, base), c.shape);
            CHECK_NOTHROW(building::make(other));
        }
    }
    // Courtyard: the middle's open (a ray straight down there meets no wall).
    const BuildingSpec court = building::withShape(base, BuildingShape::Courtyard);
    CHECK_FALSE(building::spotAt(court, {0, 0, 50}, {0, 0, -1}));
    CHECK(building::wallName(court, 4).rfind("inner", 0) == 0);
    // Dragging corners: the outside one widens it; the L's inside one sets its wings.
    BuildingSpec l = building::withShape(base, BuildingShape::L);
    BuildingSpec wider = building::movedCorner(l, 1, 6000, -4000);
    CHECK(wider.width == 12000);
    CHECK(wider.wingWidth == l.wingWidth);
    BuildingSpec wings = building::movedCorner(l, 4, -5000 + 2500, -4000 + 3500);
    CHECK(wings.wingWidth == 2500);
    CHECK(wings.wingDepth == 3500);
    // Kept buildable: a wing can't be thinner than 2.5 walls.
    BuildingSpec thin = building::movedCorner(l, 4, -5000 + 100, -4000 + 100);
    CHECK(thin.wingWidth >= 2.5 * thin.wallThickness);
    BuildingSpec bad = l;
    bad.wingWidth = 50;
    CHECK_THROWS_AS(building::make(bad), std::invalid_argument);
    // A post at each corner, found by a ray down it.
    const auto corner = building::corners(l)[4];
    double z = 0;
    const auto picked = building::pickedCorner(l, {corner[0] * k + 0.1, corner[1] * k, 200}, {0, 0, -1}, &z);
    REQUIRE(picked);
    CHECK(*picked == 4);
    CHECK_FALSE(building::cornerMarker(l, 4).indices.empty());
    // Saved and read back.
    const auto path = std::filesystem::temp_directory_path() / "forge_building_shapes.f3d";
    Document doc;
    CommandStack stack(doc);
    BuildingSpec u = building::withShape(base, BuildingShape::U);
    u.openings.push_back(building::openingAt(u, OpeningKind::Door, {6, 2000, 0}));
    const ObjectId id = building::add(stack, doc, u, "U", 0, 0);
    file::save(doc, path, "test");
    Document other;
    other.replaceAll(file::load(path));
    std::filesystem::remove(path);
    CHECK(other.find(id)->building == doc.find(id)->building);
    CHECK(other.find(id)->building->shape == BuildingShape::U);
}

TEST_CASE("Buildings: rough-hewn stone and fieldstone", "[building]")
{
    for (WallMaterial m : {WallMaterial::RoughStone, WallMaterial::Fieldstone}) {
        INFO(building::title(m));
        BuildingSpec s = building::defaults(m);
        s.roof = RoofKind::None;
        const double k = 1.0 / s.scale;
        const auto start = std::chrono::steady_clock::now();
        const building::Made made = building::make(s);
        const double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        INFO("made in " << took << " s, " << made.walls.triangleCount() << " triangles");
        CHECK(took < 30.0);
        const MeshSolid walls = meshkernel::fromTriangles(made.walls.positions, made.walls.indices);
        CHECK(meshkernel::volume(walls) > 0);
        // The stones stand out of the face, a little.
        const Bounds b = made.walls.bounds();
        CHECK(double(b.max[0] - b.min[0]) > s.width * k);
        CHECK(double(b.max[0] - b.min[0]) < s.width * k + 2 * 0.3 * s.wallThickness * k);
        CHECK_THAT(double(b.min[2]), WithinAbs(0.0, 0.01));
        // Another seed, other stones; the quick one plain.
        BuildingSpec other = s;
        other.seed = 9;
        CHECK(std::abs(meshkernel::volume(meshkernel::fromTriangles(building::make(other).walls.positions,
                                                                    building::make(other).walls.indices)) -
                       meshkernel::volume(walls)) > 1e-3);
        CHECK(building::make(s, true).walls.triangleCount() < made.walls.triangleCount() / 10);
        // With a door, an L, and dry-laid.
        BuildingSpec more = building::withShape(s, BuildingShape::L);
        more.openings.push_back(building::openingAt(more, OpeningKind::Door, {0, 2000, 0}));
        more.mortar = false;
        CHECK_NOTHROW(building::make(more));
        // Too small to show: plain, with a note.
        BuildingSpec tiny = s;
        tiny.scale = 220;
        const building::Made plain = building::make(tiny);
        CHECK_FALSE(plain.notes.empty());
    }
}

TEST_CASE("Buildings: battlements and towers", "[building]")
{
    BuildingSpec s = building::defaults(WallMaterial::Stone);
    s.width = 10000;
    s.depth = 8000;
    s.roof = RoofKind::Flat;
    const double k = 1.0 / s.scale;
    const auto volumeOf = [](const Mesh& m) { return meshkernel::volume(meshkernel::fromTriangles(m.positions, m.indices)); };
    const double plain = volumeOf(building::make(s, true).walls);
    // Battlements: the walls up past the roof by the parapet, notched.
    BuildingSpec b = s;
    b.battlements = true;
    const building::Made made = building::make(b, true);
    CHECK_THAT(double(made.walls.bounds().max[2]), WithinAbs((s.height + s.parapetHeight) * k, 0.05));
    const double up = volumeOf(made.walls);
    CHECK(up > plain);
    CHECK(up < plain * (s.height + s.parapetHeight) / s.height);  // less: the crenels
    // The roof inside the parapet, at the walls' old top.
    REQUIRE_FALSE(made.roof.indices.empty());
    const Bounds rb = made.roof.bounds();
    CHECK(double(rb.max[0] - rb.min[0]) < s.width * k - 1.9 * s.wallThickness * k);
    CHECK_THAT(double(rb.min[2]), WithinAbs(s.height * k, 0.05));
    // Towers: snapped to a corner, or onto a wall's middle line.
    const BuildingTower corner = building::tower(b, TowerShape::Round, 4800, 3900);
    CHECK(corner.x == 5000);
    CHECK(corner.y == 4000);
    const BuildingTower onWall = building::tower(b, TowerShape::Square, 0, -3700);
    CHECK_THAT(onWall.y, WithinAbs(-4000 + s.wallThickness / 2, 1e-6));
    CHECK(onWall.height > s.height + s.parapetHeight);
    const auto alone = building::snapTower(b, 3000, 20000, 0);
    CHECK(alone[0] == 20000);
    b.towers = {corner, onWall};
    b.towers[1].top = TowerTop::Roof;
    for (bool quick : {true, false}) {
        INFO("quick " << quick);
        const building::Made withTowers = building::make(b, quick);
        CHECK(double(withTowers.walls.bounds().max[2]) >= (corner.height + s.parapetHeight) * k - 0.1);
        CHECK(double(withTowers.roof.bounds().max[2]) > onWall.height * k + 0.5 * onWall.size * k);  // its pyramid
        CHECK(volumeOf(withTowers.walls) > up);
    }
    // Every material, a round and a square tower.
    for (WallMaterial m : {WallMaterial::Brick, WallMaterial::Logs, WallMaterial::Planks, WallMaterial::RoughStone,
                           WallMaterial::Fieldstone}) {
        BuildingSpec other = building::defaults(m, b);
        other.towers = {building::tower(other, TowerShape::Round, -5000, -4000),
                        building::tower(other, TowerShape::Square, 5000, -4000)};
        CHECK_NOTHROW(building::make(other));
    }
    // Picked by a ray down through it.
    double z = 0;
    const auto picked = building::pickedTower(b, {corner.x * k, corner.y * k, 400}, {0, 0, -1}, &z);
    REQUIRE(picked);
    CHECK(*picked == 0);
    CHECK_FALSE(building::towerMarker(b, 0).indices.empty());
    // Checked; saved and read back.
    BuildingSpec bad = b;
    bad.towers[0].size = 100;
    CHECK_THROWS_AS(building::make(bad), std::invalid_argument);
    Document doc;
    CommandStack stack(doc);
    const ObjectId id = building::add(stack, doc, b, "Keep", 0, 0);
    const auto path = std::filesystem::temp_directory_path() / "forge_building_towers.f3d";
    file::save(doc, path, "test");
    Document other;
    other.replaceAll(file::load(path));
    std::filesystem::remove(path);
    CHECK(other.find(id)->building == doc.find(id)->building);
    CHECK(other.find(id)->building->towers.size() == 2);
}

TEST_CASE("Buildings: towers in their own material", "[building]")
{
    BuildingSpec s = building::defaults(WallMaterial::Brick);
    s.width = 10000;
    s.depth = 8000;
    s.roof = RoofKind::Flat;
    s.battlements = true;
    const auto volumeOf = [](const Mesh& m) { return meshkernel::volume(meshkernel::fromTriangles(m.positions, m.indices)); };
    for (TowerShape shape : {TowerShape::Round, TowerShape::Square}) {
        INFO(building::title(shape));
        BuildingSpec b = s;
        b.towers = {building::tower(b, shape, 5000, 4000)};
        const double asBuilding = volumeOf(building::make(b).walls);
        // Each other material: made, and different.
        for (WallMaterial m : {WallMaterial::Stone, WallMaterial::RoughStone, WallMaterial::Fieldstone, WallMaterial::Logs,
                               WallMaterial::Planks}) {
            INFO(building::title(m));
            BuildingSpec other = b;
            other.towers[0].material = m;
            const auto start = std::chrono::steady_clock::now();
            const double v = volumeOf(building::make(other).walls);
            CHECK(std::chrono::steady_clock::now() - start < std::chrono::seconds(30));
            CHECK(std::abs(v - asBuilding) > 1e-3);
        }
        // The building's own material named: the same as none.
        BuildingSpec same = b;
        same.towers[0].material = WallMaterial::Brick;
        CHECK_THAT(volumeOf(building::make(same).walls), WithinRel(asBuilding, 1e-9));
    }
    // A fieldstone building's round tower is fieldstone too (not blocks): a rough face round it.
    BuildingSpec field = building::defaults(WallMaterial::Fieldstone, s);
    field.towers = {building::tower(field, TowerShape::Round, 5000, 4000)};
    CHECK_NOTHROW(building::make(field));
    // Saved and read back.
    BuildingSpec b = s;
    b.towers = {building::tower(b, TowerShape::Round, 5000, 4000), building::tower(b, TowerShape::Square, -5000, 4000)};
    b.towers[0].material = WallMaterial::Fieldstone;
    Document doc;
    CommandStack stack(doc);
    const ObjectId id = building::add(stack, doc, b, "Keep", 0, 0);
    const auto path = std::filesystem::temp_directory_path() / "forge_building_tower_material.f3d";
    file::save(doc, path, "test");
    Document other;
    other.replaceAll(file::load(path));
    std::filesystem::remove(path);
    CHECK(other.find(id)->building == doc.find(id)->building);
    CHECK(other.find(id)->building->towers[0].material == WallMaterial::Fieldstone);
    CHECK_FALSE(other.find(id)->building->towers[1].material);
}

TEST_CASE("Buildings: the walls' crenels don't cut into towers", "[building]")
{
    for (TowerShape shape : {TowerShape::Round, TowerShape::Square}) {
        INFO(building::title(shape));
        BuildingSpec s = building::defaults(WallMaterial::Stone);
        s.width = 10000;
        s.depth = 8000;
        s.roof = RoofKind::Flat;
        s.battlements = true;
        // A tall tower astride the front wall, flat-topped: nothing should be cut from it.
        s.towers = {building::tower(s, shape, 0, -3800)};
        s.towers[0].top = TowerTop::Flat;
        s.towers[0].height = 9000;
        const double k = 1.0 / s.scale;
        const MeshSolid walls = [&] {
            const auto m = building::make(s, true).walls;
            return meshkernel::fromTriangles(m.positions, m.indices);
        }();
        // The tower's body at the parapet's height, inside its face: all there.
        const auto& t = s.towers[0];
        const double r = t.size * k / 2 * 0.9, z0 = s.height * k + 0.5 * s.parapetHeight * k;
        const MeshSolid probe = meshkernel::fromTriangles(
            {float(t.x * k - r * 0.7), float(t.y * k - r * 0.7), float(z0), float(t.x * k + r * 0.7), float(t.y * k - r * 0.7),
             float(z0), float(t.x * k + r * 0.7), float(t.y * k + r * 0.7), float(z0), float(t.x * k - r * 0.7),
             float(t.y * k + r * 0.7), float(z0), float(t.x * k - r * 0.7), float(t.y * k - r * 0.7), float(z0 + 5),
             float(t.x * k + r * 0.7), float(t.y * k - r * 0.7), float(z0 + 5), float(t.x * k + r * 0.7),
             float(t.y * k + r * 0.7), float(z0 + 5), float(t.x * k - r * 0.7), float(t.y * k + r * 0.7), float(z0 + 5)},
            {0, 2, 1, 0, 3, 2, 4, 5, 6, 4, 6, 7, 0, 1, 5, 0, 5, 4, 1, 2, 6, 1, 6, 5, 2, 3, 7, 2, 7, 6, 3, 0, 4, 3, 4, 7});
        const double inside = meshkernel::volume(meshkernel::intersected({walls, probe}));
        CHECK_THAT(inside, WithinRel(meshkernel::volume(probe), 1e-3));
    }
}

TEST_CASE("Buildings: arched doors and windows, slits and voussoirs", "[building]")
{
    BuildingSpec s = building::defaults(WallMaterial::Stone);
    s.roof = RoofKind::None;
    s.width = 8000;
    s.height = 4000;
    const auto wallsWith = [&](BuildingOpening o) {
        BuildingSpec t = s;
        t.openings = {o};
        return volumeOf(building::make(t, true).walls);
    };
    BuildingOpening win = building::openingAt(s, OpeningKind::Window, {0, 4000, 1800});
    win.width = 1000;
    win.height = 1800;
    win.bottom = 900;
    // The arch leaves the corners above its springing in the wall: less taken out than a flat top.
    std::map<ArchShape, double> v;
    for (ArchShape a : {ArchShape::Flat, ArchShape::Segmental, ArchShape::Round, ArchShape::Pointed}) {
        BuildingOpening o = win;
        o.arch = a;
        INFO(building::title(a));
        v[a] = wallsWith(o);
    }
    CHECK(v[ArchShape::Segmental] > v[ArchShape::Flat]);
    CHECK(v[ArchShape::Round] > v[ArchShape::Segmental]);
    CHECK(v[ArchShape::Pointed] > v[ArchShape::Flat]);
    CHECK_THAT(building::archRise([] { BuildingOpening o; o.width = 1000; o.height = 1800; o.arch = ArchShape::Round; return o; }()), WithinAbs(500, 1e-9));
    // A squat opening's arch is flattened to fit.
    CHECK(building::archRise([] { BuildingOpening o; o.width = 2000; o.height = 600; o.arch = ArchShape::Pointed; return o; }()) <= 450.0 + 1e-9);

    // Voussoirs add stones round it, whatever its top.
    for (ArchShape a : {ArchShape::Flat, ArchShape::Round, ArchShape::Pointed, ArchShape::Segmental}) {
        INFO(building::title(a));
        BuildingOpening o = win;
        o.arch = a;
        const double plain = wallsWith(o);
        o.voussoirs = true;
        CHECK(wallsWith(o) > plain);
        // A door, too.
        BuildingOpening d = building::openingAt(s, OpeningKind::Door, {0, 2000, 0});
        d.arch = a;
        d.voussoirs = true;
        CHECK(volumeOf(building::make([&] { BuildingSpec t = s; t.openings = {d}; return t; }(), true).walls) > 0);
    }
    // ... kept under the walls' top.
    {
        BuildingOpening o = win;
        o.arch = ArchShape::Round;
        o.voussoirs = true;
        o.bottom = 4000;  // as high as it goes
        BuildingSpec t = s;
        t.openings = {o};
        const Bounds b = boundsOf(building::make(t, true).walls);
        CHECK(b.max[2] <= float(s.height / s.scale + 0.01));
    }

    // Slits: narrow outside, splayed inside; a cross slit takes out more.
    const double none = volumeOf(building::make(s, true).walls);
    BuildingOpening arrow = building::openingAt(s, OpeningKind::ArrowSlit, {0, 4000, 2000});
    CHECK(arrow.width == 120);
    CHECK(arrow.height == 1500);
    const double va = wallsWith(arrow);
    CHECK(va < none);
    BuildingOpening cross = arrow;
    cross.kind = OpeningKind::CrossSlit;
    CHECK(wallsWith(cross) < va);
    arrow.arch = ArchShape::Round;
    arrow.voussoirs = true;
    CHECK(wallsWith(arrow) > va);

    // Saved and read back.
    BuildingSpec t = s;
    t.openings = {win, cross, arrow};
    t.openings[0].arch = ArchShape::Pointed;
    t.openings[0].voussoirs = true;
    t.openings[1].arch = ArchShape::Segmental;
    Document doc;
    CommandStack stack(doc);
    const ObjectId id = building::add(stack, doc, t, "Chapel", 0, 0);
    const auto path = std::filesystem::temp_directory_path() / "forge_arches.f3d";
    file::save(doc, path, "test");
    Document other;
    other.replaceAll(file::load(path));
    std::filesystem::remove(path);
    REQUIRE(other.find(id));
    REQUIRE(other.find(id)->building);
    CHECK(other.find(id)->building->openings == doc.find(id)->building->openings);
}

TEST_CASE("Buildings: doors, windows and slits on towers", "[building]")
{
    constexpr double kPi = 3.14159265358979323846;
    BuildingSpec s = building::defaults(WallMaterial::Stone);
    s.roof = RoofKind::None;
    s.width = 8000;
    s.depth = 6000;
    s.height = 4000;
    // A round tower out at one corner, a square one at another.
    s.towers = {building::tower(s, TowerShape::Round, -4000, -3000), building::tower(s, TowerShape::Square, 4000, 3000)};
    s.towers[0].height = s.towers[1].height = 6000;
    const double plain = volumeOf(building::make(s, true).walls);
    const auto with = [&](std::vector<BuildingOpening> os) {
        BuildingSpec t = s;
        t.openings = std::move(os);
        return volumeOf(building::make(t, true).walls);
    };
    // Facing outwards: south-west on the round one (225 degrees round from east).
    BuildingOpening w;
    w.kind = OpeningKind::Window;
    w.wall = building::kTowerWall;
    w.along = 1.25 * kPi * s.towers[0].size / 2;
    w.bottom = 2500;
    w.width = 700;
    w.height = 1400;
    w.arch = ArchShape::Round;
    CHECK(building::onTower(w));
    CHECK(building::placeName(s, w.wall) == "tower 1");
    CHECK(building::placeName(s, 0).find("wall") != std::string::npos);
    const double v = with({w});
    CHECK(v != plain);
    BuildingOpening stoned = w;
    stoned.voussoirs = true;
    CHECK(with({stoned}) > v);
    // Its stones stay on the tower's curve: nothing far out from it.
    {
        BuildingSpec t = s;
        t.openings = {stoned};
        const Bounds b = boundsOf(building::make(t, true).walls);
        const double k = 1.0 / s.scale, R = s.towers[0].size * k / 2;
        CHECK(b.min[0] >= float(s.towers[0].x * k - R - 2.0));
        CHECK(b.min[1] >= float(s.towers[0].y * k - R - 2.0));
    }
    // A slit and a door on the square one; a slit on its back too.
    BuildingOpening slit = w;
    slit.kind = OpeningKind::CrossSlit;
    slit.wall = building::kTowerWall + 1;
    slit.along = s.towers[1].size * 1.5;  // the middle of its right side
    slit.width = 120;
    slit.arch = ArchShape::Pointed;
    BuildingOpening door = slit;
    door.kind = OpeningKind::Door;
    door.width = 900;
    door.height = 2000;
    door.along = s.towers[1].size * 2.5;  // its back
    CHECK(with({slit, door}) < plain);

    // Kept on the tower: round one's place wraps round; within a square one's side.
    BuildingOpening far = w;
    far.along += kPi * s.towers[0].size;
    CHECK_THAT(building::keptIn(s, far).along, WithinAbs(w.along, 1e-6));
    BuildingOpening edge = slit;
    edge.along = s.towers[1].size * 1.0 + 10;  // right at a corner
    CHECK(building::keptIn(s, edge).along > s.towers[1].size * 1.0 + 60);
    BuildingOpening tall = slit;
    tall.height = 9000;
    CHECK(building::keptIn(s, tall).height <= s.towers[1].height - 300 + 1e-9);

    // A ray at the round tower finds its outside, round from east.
    {
        const double k = 1.0 / s.scale;
        const double cx = s.towers[0].x * k, cy = s.towers[0].y * k;
        const auto spot = building::spotAt(s, {cx - 1000, cy, 3000 * k}, {1, 0, 0});
        REQUIRE(spot);
        CHECK(spot->wall == building::kTowerWall);
        CHECK_THAT(spot->along, WithinAbs(kPi * s.towers[0].size / 2, 1.0));  // due west: half way round
        const BuildingOpening placed = building::openingAt(s, OpeningKind::Window, *spot);
        BuildingSpec t = s;
        t.openings = {placed};
        CHECK(building::pickedOpening(t, *spot) == std::optional<std::size_t>(0));
        CHECK_FALSE(building::clashes(t, placed, 0));
        CHECK(building::clashes(t, placed));
        CHECK(building::openingMarker(t, placed).triangleCount() > 0);
    }

    // Removing a tower takes its openings; the later tower's are renumbered.
    {
        BuildingSpec t = s;
        t.openings = {w, slit};
        const BuildingSpec less = building::withoutTower(t, 0);
        REQUIRE(less.towers.size() == 1);
        REQUIRE(less.openings.size() == 1);
        CHECK(less.openings[0].wall == building::kTowerWall);
        CHECK(less.openings[0].kind == OpeningKind::CrossSlit);
        CHECK(building::kept(less).openings.size() == 1);
    }

    // Saved and read back.
    BuildingSpec t = s;
    t.openings = {stoned, slit, door};
    Document doc;
    CommandStack stack(doc);
    const ObjectId id = building::add(stack, doc, t, "Keep", 0, 0);
    const auto path = std::filesystem::temp_directory_path() / "forge_tower_openings.f3d";
    file::save(doc, path, "test");
    Document other;
    other.replaceAll(file::load(path));
    std::filesystem::remove(path);
    REQUIRE(other.find(id));
    REQUIRE(other.find(id)->building);
    CHECK(other.find(id)->building->openings == doc.find(id)->building->openings);
}

TEST_CASE("Buildings: no corner post where a tower stands", "[building]")
{
    BuildingSpec s = building::defaults(WallMaterial::Stone);
    s.roof = RoofKind::Gable;
    const auto c = building::corners(s);
    REQUIRE(c.size() == 4);
    for (std::size_t i = 0; i < c.size(); ++i) {
        CHECK_FALSE(building::cornerUnderTower(s, i));
        CHECK(building::cornerMarker(s, i).triangleCount() > 0);
    }
    s.towers = {building::tower(s, TowerShape::Round, c[2][0], c[2][1])};
    CHECK(building::cornerUnderTower(s, 2));
    CHECK(building::cornerMarker(s, 2).triangleCount() == 0);
    CHECK(building::cornerMarker(s, 0).triangleCount() > 0);
    // Aimed straight down at that corner: no post picked (the tower is, instead).
    const double k = 1.0 / s.scale;
    CHECK_FALSE(building::pickedCorner(s, {c[2][0] * k, c[2][1] * k, 1000}, {0, 0, -1}).has_value());
    CHECK(building::pickedCorner(s, {c[0][0] * k, c[0][1] * k, 1000}, {0, 0, -1}) == std::optional<std::size_t>(0));
}

TEST_CASE("Buildings: gateways, passages, portcullises and the gatehouse", "[building]")
{
    BuildingSpec s = building::defaults(WallMaterial::Stone);
    s.roof = RoofKind::None;
    s.width = 8000;
    s.depth = 6000;
    s.height = 6000;
    int front = 0;
    for (int w = 0; w < 4; ++w)
        if (building::wallName(s, w) == "front")
            front = w;
    const double frontLength = building::face(s, front).length * s.scale;
    BuildingOpening g = building::openingAt(s, OpeningKind::Gateway, {front, frontLength / 2, 1000});
    CHECK(g.kind == OpeningKind::Gateway);
    CHECK(g.bottom == 0);
    CHECK(g.width == 3000);
    CHECK(g.arch == ArchShape::Round);
    CHECK(g.voussoirs);
    CHECK(building::fromFloor(g.kind));
    const auto wallsWith = [&](std::vector<BuildingOpening> os) {
        BuildingSpec t = s;
        t.openings = std::move(os);
        return building::make(t, true);
    };
    const double none = volumeOf(building::make(s, true).walls);
    const double gate = volumeOf(wallsWith({g}).walls);
    CHECK(gate < none);
    // Right through: the passage's walls and vault add more than the far wall's hole takes.
    BuildingOpening through = g;
    through.passage = true;
    const double tunnel = volumeOf(wallsWith({through}).walls);
    CHECK(tunnel > gate);
    // Fixed portcullises add bars; lowered more than raised.
    BuildingOpening down = g, up = g, apart = g;
    down.portcullis = Portcullis::Lowered;
    up.portcullis = Portcullis::Raised;
    apart.portcullis = Portcullis::Separate;
    const double vDown = volumeOf(wallsWith({down}).walls), vUp = volumeOf(wallsWith({up}).walls);
    CHECK(vDown > gate);
    CHECK(vUp > gate);
    CHECK(vDown > vUp);
    CHECK(wallsWith({down}).pieces.empty());
    // Its own piece: in its slot (cut up through the wall's top), apart from the walls.
    const auto made = wallsWith({apart});
    REQUIRE(made.pieces.size() == 1);
    CHECK(made.pieces[0].first == "portcullis");
    CHECK(volumeOf(made.pieces[0].second) > 0);
    CHECK(volumeOf(made.walls) < gate);  // the slot
    {
        const Bounds pb = boundsOf(made.pieces[0].second);
        CHECK(pb.min[2] >= -0.01f);
        CHECK(pb.max[2] <= float(s.height / s.scale + 0.01));
    }
    // A squat building: the gateway kept below its top.
    BuildingSpec low = s;
    low.height = 3000;
    CHECK(building::keptIn(low, g).height <= 3000 - 400 + 1e-9);

    // The gatehouse: a gateway through it, portcullis down, two towers at the front.
    const BuildingSpec gh = building::gatehouse(building::defaults(WallMaterial::Brick));
    CHECK(gh.material == WallMaterial::Stone);
    REQUIRE(gh.openings.size() == 1);
    CHECK(gh.openings[0].kind == OpeningKind::Gateway);
    CHECK(gh.openings[0].passage);
    CHECK(gh.openings[0].portcullis == Portcullis::Lowered);
    CHECK(building::wallName(gh, gh.openings[0].wall) == "front");
    REQUIRE(gh.towers.size() == 2);
    CHECK(gh.towers[0].y < 0);
    CHECK(gh.towers[1].y < 0);
    CHECK(gh.battlements);
    CHECK(volumeOf(building::make(gh, true).walls) > 0);

    // Saved and read back; changed with its portcullis piece kept, then taken away.
    BuildingSpec t = s;
    t.openings = {through};
    t.openings[0].portcullis = Portcullis::Separate;
    Document doc;
    CommandStack stack(doc);
    const ObjectId id = building::add(stack, doc, t, "Gate", 0, 0);
    const auto piecesOf = [&] {
        std::vector<ObjectId> out;
        for (ObjectId o : doc.topLevelIds())
            if (doc.find(o)->roofOf == id)
                out.push_back(o);
        return out;
    };
    REQUIRE(piecesOf().size() == 1);
    const ObjectId portcullis = piecesOf()[0];
    CHECK(doc.find(portcullis)->name == "Gate portcullis");
    const auto path = std::filesystem::temp_directory_path() / "forge_gateway.f3d";
    file::save(doc, path, "test");
    Document other;
    other.replaceAll(file::load(path));
    std::filesystem::remove(path);
    REQUIRE(other.find(id));
    CHECK(other.find(id)->building->openings == doc.find(id)->building->openings);
    CHECK(other.find(portcullis)->roofOf == id);
    t.openings[0].width = 2500;
    building::update(stack, doc, id, t);
    REQUIRE(piecesOf().size() == 1);
    CHECK(piecesOf()[0] == portcullis);  // the same piece, changed
    t.openings[0].portcullis = Portcullis::Lowered;
    building::update(stack, doc, id, t);
    CHECK(piecesOf().empty());
    stack.undo();
    CHECK(piecesOf().size() == 1);
}

TEST_CASE("Buildings: a passage through rough stone leaves its far end clear", "[building]")
{
    for (WallMaterial m : {WallMaterial::RoughStone, WallMaterial::Fieldstone}) {
        INFO(building::title(m));
        BuildingSpec s = building::defaults(m);
        s.roof = RoofKind::None;
        s.width = 6000;
        s.depth = 5000;
        s.height = 4500;
        int front = 0;
        for (int w = 0; w < 4; ++w)
            if (building::wallName(s, w) == "front")
                front = w;
        BuildingOpening g = building::openingAt(s, OpeningKind::Gateway, {front, building::face(s, front).length * s.scale / 2, 0});
        g.passage = true;
        g.voussoirs = false;
        s.openings = {g};
        const auto made = building::make(s, false);
        const MeshSolid walls = meshkernel::fromTriangles(made.walls.positions, made.walls.indices);
        const double k = 1.0 / s.scale, T = s.wallThickness * k;
        // Within the gateway, just outside each end (the front's face is at -depth/2, the back's at +depth/2):
        // nothing left standing in it.
        const double hw = 0.4 * g.width * k, z0 = 0.1 * g.height * k, z1 = 0.6 * g.height * k;
        for (double y : {s.depth / 2 * k, -s.depth / 2 * k}) {
            const double y0 = y > 0 ? y - 0.2 * T : y - 0.5 * T, y1 = y > 0 ? y + 0.5 * T : y + 0.2 * T;
            const std::vector<float> v{float(-hw), float(y0), float(z0), float(hw), float(y0), float(z0), float(hw), float(y1), float(z0),
                                       float(-hw), float(y1), float(z0), float(-hw), float(y0), float(z1), float(hw), float(y0), float(z1),
                                       float(hw), float(y1), float(z1), float(-hw), float(y1), float(z1)};
            const std::vector<std::uint32_t> f{0, 2, 1, 0, 3, 2, 4, 5, 6, 4, 6, 7, 0, 1, 5, 0, 5, 4,
                                               1, 2, 6, 1, 6, 5, 2, 3, 7, 2, 7, 6, 3, 0, 4, 3, 4, 7};
            const MeshSolid probe = meshkernel::fromTriangles(v, f);
            REQUIRE(meshkernel::volume(probe) > 0);
            CHECK(meshkernel::volume(meshkernel::intersected({walls, probe})) < 1e-3);
        }
    }
}

TEST_CASE("Buildings: drawbridges, their hinges and chains", "[building]")
{
    BuildingSpec s = building::defaults(WallMaterial::Stone);
    s.roof = RoofKind::None;
    s.width = 6000;
    s.depth = 5000;
    s.height = 4500;
    int front = 0;
    for (int w = 0; w < 4; ++w)
        if (building::wallName(s, w) == "front")
            front = w;
    BuildingOpening g = building::openingAt(s, OpeningKind::Gateway, {front, building::face(s, front).length * s.scale / 2, 0});
    g.voussoirs = false;
    const double k = 1.0 / s.scale;
    const auto made = [&](BuildingOpening o) {
        BuildingSpec t = s;
        t.openings = {o};
        return building::make(t, true);
    };
    const auto pieceOf = [](const building::Made& m, const std::string& role) -> const Mesh* {
        for (const auto& [r, mesh] : m.pieces)
            if (r == role)
                return &mesh;
        return nullptr;
    };
    const double plain = volumeOf(made(g).walls);
    const Bounds plainBounds = boundsOf(made(g).walls);

    // Fixed down: lies out in front (the front's face at -depth/2), as long as the gateway's tall.
    BuildingOpening down = g;
    down.drawbridge = Drawbridge::Down;
    down.chains = Chains::None;
    {
        const auto m = made(down);
        CHECK(m.pieces.empty());
        CHECK(volumeOf(m.walls) > plain);
        const Bounds b = boundsOf(m.walls);
        CHECK(b.min[1] < plainBounds.min[1] - float(0.9 * g.height * k));
        CHECK(b.max[2] <= plainBounds.max[2] + 0.01f);
    }
    // Fixed up: against the face, closing the gateway, not out in front.
    BuildingOpening up = down;
    up.drawbridge = Drawbridge::Up;
    {
        const auto m = made(up);
        CHECK(volumeOf(m.walls) > plain);
        CHECK(boundsOf(m.walls).min[1] > plainBounds.min[1] - float(0.5 * s.wallThickness * k));
    }
    // Chains: holes take a little; modelled links add.
    BuildingOpening holes = down, links = down;
    holes.chains = Chains::Holes;
    links.chains = Chains::Modelled;
    const double vDown = volumeOf(made(down).walls);
    CHECK(volumeOf(made(holes).walls) < vDown);
    CHECK(volumeOf(made(links).walls) > vDown);

    // Its own piece, each hinge: the bridge apart from the walls; a printed pin its own piece too.
    for (Hinge h : {Hinge::FilamentPin, Hinge::PrintedPin, Hinge::SnapPegs}) {
        INFO(building::title(h));
        BuildingOpening sep = g;
        sep.drawbridge = Drawbridge::Separate;
        sep.hinge = h;
        const auto m = made(sep);
        const Mesh* bridge = pieceOf(m, "drawbridge");
        REQUIRE(bridge);
        CHECK(volumeOf(*bridge) > 0);
        CHECK((pieceOf(m, "pin") != nullptr) == (h == Hinge::PrintedPin));
        if (const Mesh* pin = pieceOf(m, "pin"))
            CHECK(volumeOf(*pin) > 0);
        // Nothing of the bridge inside the walls (it swings free): their overlap is nil.
        const MeshSolid w = meshkernel::fromTriangles(m.walls.positions, m.walls.indices);
        const MeshSolid br = meshkernel::fromTriangles(bridge->positions, bridge->indices);
        CHECK(meshkernel::volume(meshkernel::intersected({w, br})) < 1e-3);
        // Lying out in front, on the ground.
        const Bounds bb = boundsOf(*bridge);
        CHECK(bb.min[2] >= -0.01f);
        CHECK(bb.min[1] < plainBounds.min[1] - float(0.9 * g.height * k));
    }
    // Modelled chains on a separate bridge: holes instead, and a note.
    {
        BuildingOpening sep = g;
        sep.drawbridge = Drawbridge::Separate;
        sep.chains = Chains::Modelled;
        const auto m = made(sep);
        CHECK(std::any_of(m.notes.begin(), m.notes.end(), [](const std::string& n) { return n.find("Modelled chains") != std::string::npos; }));
    }

    // Saved and read back; the pieces added with the building and changed with it.
    BuildingSpec t = s;
    BuildingOpening sep = g;
    sep.drawbridge = Drawbridge::Separate;
    sep.hinge = Hinge::PrintedPin;
    sep.chains = Chains::Holes;
    t.openings = {sep};
    Document doc;
    CommandStack stack(doc);
    const ObjectId id = building::add(stack, doc, t, "Gate", 0, 0);
    const auto names = [&] {
        std::vector<std::string> out;
        for (ObjectId o : doc.topLevelIds())
            if (doc.find(o)->roofOf == id)
                out.push_back(doc.find(o)->name);
        std::sort(out.begin(), out.end());
        return out;
    };
    CHECK(names() == std::vector<std::string>{"Gate drawbridge", "Gate pin"});
    const auto path = std::filesystem::temp_directory_path() / "forge_drawbridge.f3d";
    file::save(doc, path, "test");
    Document other;
    other.replaceAll(file::load(path));
    std::filesystem::remove(path);
    CHECK(other.find(id)->building->openings == doc.find(id)->building->openings);
    t.openings[0].hinge = Hinge::SnapPegs;
    building::update(stack, doc, id, t);
    CHECK(names() == std::vector<std::string>{"Gate drawbridge"});
}

TEST_CASE("Buildings: a gatehouse's separate drawbridge clears its towers", "[building]")
{
    for (Hinge h : {Hinge::FilamentPin, Hinge::SnapPegs}) {
        BuildingSpec s = building::gatehouse(building::defaults(WallMaterial::Stone));
        s.openings[0].portcullis = Portcullis::None;
        s.openings[0].drawbridge = Drawbridge::Separate;
        s.openings[0].hinge = h;
        const auto m = building::make(s, true);
        REQUIRE(m.pieces.size() == 1);
        const MeshSolid w = meshkernel::fromTriangles(m.walls.positions, m.walls.indices);
        const MeshSolid br = meshkernel::fromTriangles(m.pieces[0].second.positions, m.pieces[0].second.indices);
        CHECK(meshkernel::volume(br) > 0);
        CHECK(meshkernel::volume(meshkernel::intersected({w, br})) < 1e-3);
    }
}

namespace {
// Whether a separate portcullis slides up its slot and out of the top, touching nothing.
bool slidesOut(const Mesh& walls, const Mesh& portcullis)
{
    const MeshSolid w = meshkernel::fromTriangles(walls.positions, walls.indices);
    const MeshSolid p = meshkernel::fromTriangles(portcullis.positions, portcullis.indices);
    const float top = walls.bounds().max[2], height = portcullis.bounds().max[2] - portcullis.bounds().min[2];
    const double rise = top - portcullis.bounds().min[2] + 1.0;
    for (int i = 0; i <= 24; ++i) {
        const double dz = rise * i / 24;
        const MeshSolid at = meshkernel::transformed(p, Transform::translation({0, 0, dz}));
        if (meshkernel::volume(meshkernel::intersected({w, at})) > 1e-3) {
            UNSCOPED_INFO("caught " << dz << " mm up (of " << rise << "; it's " << height << " tall)");
            return false;
        }
    }
    return true;
}
}  // namespace

TEST_CASE("Buildings: a separate portcullis slides up out of its slot", "[building]")
{
    for (int variant = 0; variant < 4; ++variant) {
        INFO("variant " << variant);
        BuildingSpec s = building::gatehouse(building::defaults(WallMaterial::Stone));
        s.towers.clear();
        s.openings[0].passage = false;
        s.openings[0].portcullis = Portcullis::Separate;
        s.battlements = variant == 1 || variant == 3;
        s.roof = variant >= 2 ? RoofKind::Gable : RoofKind::None;
        s.roofSeparate = false;
        const auto m = building::make(s, true);
        REQUIRE(m.pieces.size() == 1);
        CHECK(slidesOut(m.walls, m.pieces[0].second));
    }
}

TEST_CASE("Buildings: a snap-peg drawbridge drops in from above and clicks home", "[building]")
{
    BuildingSpec s = building::defaults(WallMaterial::Stone);
    s.roof = RoofKind::None;
    s.width = 6000;
    s.depth = 5000;
    s.height = 4500;
    int front = 0;
    for (int w = 0; w < 4; ++w)
        if (building::wallName(s, w) == "front")
            front = w;
    BuildingOpening g = building::openingAt(s, OpeningKind::Gateway, {front, building::face(s, front).length * s.scale / 2, 0});
    g.voussoirs = false;
    g.drawbridge = Drawbridge::Separate;
    g.hinge = Hinge::SnapPegs;
    g.chains = Chains::None;
    s.openings = {g};
    const auto m = building::make(s, true);
    REQUIRE(m.pieces.size() == 1);
    const MeshSolid w = meshkernel::fromTriangles(m.walls.positions, m.walls.indices);
    const MeshSolid br = meshkernel::fromTriangles(m.pieces[0].second.positions, m.pieces[0].second.indices);
    double most = 0;
    int touching = 0;
    for (int i = 0; i <= 60; ++i) {
        const double dz = 8.0 * i / 60;  // from 8 mm above, straight down into place
        const double v = meshkernel::volume(meshkernel::intersected({w, meshkernel::transformed(br, Transform::translation({0, 0, dz}))}));
        most = std::max(most, v);
        touching += v > 1e-4 ? 1 : 0;
        if (i == 0)
            CHECK(v < 1e-3);  // home: free to turn
    }
    CHECK(touching > 0);  // it clicks past the narrowing on its way down...
    CHECK(most < 4.0);    // ...just the pegs pressing the knuckles' sides apart (mm³)
    CHECK(meshkernel::volume(meshkernel::intersected({w, meshkernel::transformed(br, Transform::translation({0, 0, 8.0}))})) < 1e-3);
}

TEST_CASE("Buildings: hollow towers, their floors and ways up", "[building]")
{
    for (TowerShape shape : {TowerShape::Round, TowerShape::Square}) {
        INFO(building::title(shape));
        BuildingSpec s = building::defaults(WallMaterial::Stone);
        s.roof = RoofKind::None;
        s.width = 8000;
        s.depth = 6000;
        s.height = 4000;
        BuildingTower t = building::tower(s, shape, -4000, -3000);
        t.height = 10000;
        t.size = 4000;
        s.towers = {t};
        const double k = 1.0 / s.scale;
        const double solidVolume = volumeOf(building::make(s, true).walls);
        const auto withTower = [&](const BuildingTower& tt) {
            BuildingSpec u = s;
            u.towers = {tt};
            return building::make(u, true);
        };
        const auto roles = [](const building::Made& m) {
            std::vector<std::string> r;
            for (const auto& [role, mesh] : m.pieces)
                r.push_back(role);
            return r;
        };
        // Open to the top: much less of it; no pieces.
        BuildingTower open = t;
        open.hollow = true;
        open.floors = TowerFloors::Open;
        open.stairs = TowerStairs::Hatches;
        const auto mOpen = withTower(open);
        CHECK(volumeOf(mOpen.walls) < 0.8 * solidVolume);
        CHECK(mOpen.pieces.empty());
        // Drop-in floors: storeys of 3 m in a 10 m tower: floors at about 3, 6 (and 9 is too near the top), and the walkway.
        for (TowerStairs stairs : {TowerStairs::Ladders, TowerStairs::Hatches, TowerStairs::Spiral}) {
            INFO(building::title(stairs));
            BuildingTower h = t;
            h.hollow = true;
            h.floors = TowerFloors::DropIn;
            h.stairs = stairs;
            const auto m = withTower(h);
            CHECK(roles(m) == std::vector<std::string>{"tower1-floor1", "tower1-floor2", "tower1-floor3"});
            const MeshSolid w = meshkernel::fromTriangles(m.walls.positions, m.walls.indices);
            for (const auto& [role, mesh] : m.pieces) {
                INFO(role);
                CHECK(volumeOf(mesh) > 0);
                // Each floor's free of the tower, and lifts straight up out of the top past everything.
                const MeshSolid f = meshkernel::fromTriangles(mesh.positions, mesh.indices);
                const double rise = m.walls.bounds().max[2] - mesh.bounds().min[2] + 1.0;
                for (int i = 0; i <= 20; ++i) {
                    INFO("lifted " << rise * i / 20);
                    CHECK(meshkernel::volume(meshkernel::intersected({w, meshkernel::transformed(f, Transform::translation({0, 0, rise * i / 20}))})) < 1e-3);
                }
            }
            // Each stands on the one below (the first on the tower's foot): lowered a little, it meets it.
            for (std::size_t i = 0; i < m.pieces.size(); ++i) {
                INFO(m.pieces[i].first << " rests");
                const MeshSolid f = meshkernel::transformed(meshkernel::fromTriangles(m.pieces[i].second.positions, m.pieces[i].second.indices),
                                                            Transform::translation({0, 0, -0.5}));
                const MeshSolid under = i == 0 ? w : meshkernel::fromTriangles(m.pieces[i - 1].second.positions, m.pieces[i - 1].second.indices);
                CHECK(meshkernel::volume(meshkernel::intersected({under, f})) > 1e-3);
                if (i > 0) {
                    const MeshSolid at = meshkernel::fromTriangles(m.pieces[i].second.positions, m.pieces[i].second.indices);
                    CHECK(meshkernel::volume(meshkernel::intersected({under, at})) < 1e-2);  // just touching
                }
            }
            // The walkway floor at the walk's height.
            CHECK_THAT(double(m.pieces.back().second.bounds().max[2]), WithinAbs(t.height * k, 0.05));
        }
        // A roofed hollow tower: its roof lifts off.
        BuildingTower roofed = t;
        roofed.hollow = true;
        roofed.top = TowerTop::Roof;
        roofed.floors = TowerFloors::Open;
        const auto mr = withTower(roofed);
        REQUIRE(roles(mr) == std::vector<std::string>{"tower1-roof"});
        CHECK(mr.pieces[0].second.bounds().min[2] >= float(t.height * k - 0.01));
        // A window in a hollow tower goes right through; a slit opens out inside.
        BuildingSpec u = s;
        u.towers = {open};
        BuildingOpening win;
        win.kind = OpeningKind::Window;
        win.wall = building::kTowerWall;
        win.along = shape == TowerShape::Round ? 1.25 * 3.14159265358979 * t.size / 2 : t.size * 0.5;  // facing outward
        win.bottom = 2500;
        win.width = 800;
        win.height = 1200;
        u.openings = {win};
        const double withWindow = volumeOf(building::make(u, true).walls);
        CHECK(withWindow < volumeOf(mOpen.walls));
    }
    // Saved and read back.
    BuildingSpec s = building::defaults(WallMaterial::Stone);
    BuildingTower t = building::tower(s, TowerShape::Round, 0, 0);
    t.hollow = true;
    t.floors = TowerFloors::DropIn;
    t.stairs = TowerStairs::Spiral;
    t.storey = 2500;
    s.towers = {t};
    Document doc;
    CommandStack stack(doc);
    const ObjectId id = building::add(stack, doc, s, "Keep", 0, 0);
    const auto path = std::filesystem::temp_directory_path() / "forge_hollow.f3d";
    file::save(doc, path, "test");
    Document other;
    other.replaceAll(file::load(path));
    std::filesystem::remove(path);
    CHECK(other.find(id)->building->towers == doc.find(id)->building->towers);
}

namespace {
// A box as a solid, for measuring what's in it.
MeshSolid boxSolid(const std::array<double, 3>& lo, const std::array<double, 3>& hi)
{
    std::vector<float> p;
    for (int c = 0; c < 8; ++c)
        for (int a = 0; a < 3; ++a)
            p.push_back(float((c >> a) & 1 ? hi[a] : lo[a]));
    const std::vector<std::uint32_t> f{0, 2, 1, 1, 2, 3, 4, 5, 6, 5, 7, 6, 0, 1, 4, 1, 5, 4,
                                       2, 6, 3, 3, 6, 7, 0, 4, 2, 2, 4, 6, 1, 3, 5, 3, 7, 5};
    return meshkernel::fromTriangles(p, f);
}
}  // namespace

TEST_CASE("Buildings: playsets, open at the back, floors sliding in", "[building]")
{
    BuildingSpec s = building::defaults(WallMaterial::Stone);
    s.roof = RoofKind::Gable;
    s.width = 9000;
    s.depth = 6000;
    s.height = 7000;
    const double k = 1.0 / s.scale, T = s.wallThickness * k;
    const auto backMiddle = [&](const building::Made& m) {
        const MeshSolid w = meshkernel::fromTriangles(m.walls.positions, m.walls.indices);
        const double d = s.depth * k / 2;
        return meshkernel::volume(meshkernel::intersected({w, boxSolid({-10, d - 0.8 * T, 1}, {10, d + 0.5, s.height * k - 1})}));
    };
    const auto closed = building::make(s, true);
    CHECK(backMiddle(closed) > 1.0);
    CHECK(closed.pieces.empty());
    for (TowerStairs stairs : {TowerStairs::Ladders, TowerStairs::Hatches, TowerStairs::Spiral})
        for (TowerShape shape : {TowerShape::Round, TowerShape::Square}) {
            INFO(building::title(stairs) << ", " << building::title(shape));
            BuildingSpec p = s;
            p.playset = true;
            BuildingTower t = building::tower(p, shape, 4500, 3000);  // the back right corner
            t.height = 11000;
            t.size = 4000;
            t.hollow = true;
            t.playset = true;
            t.stairs = stairs;
            t.top = TowerTop::Roof;
            BuildingTower solid = building::tower(p, TowerShape::Square, -4500, -3000);  // the front left
            p.towers = {t, solid};
            const auto m = building::make(p, true);
            CHECK(backMiddle(m) < 1e-3);
            std::vector<std::string> roles;
            for (const auto& [role, mesh] : m.pieces)
                roles.push_back(role);
            // A 7 m building: a floor at 3 m (6 m is too near the eaves). An 11 m tower: 3, 6, 9 and its walk.
            // The building's floor goes round the tower; the part in front of it is an infill.
            CHECK(roles == std::vector<std::string>{"tower1-floor1", "tower1-floor2", "tower1-floor3", "tower1-floor4", "floor1",
                                                    "floor1-fill1", "tower1-roof"});
            // Nothing of the tower past its middle, at the back (the roof's cut in half too).
            const MeshSolid w = meshkernel::fromTriangles(m.walls.positions, m.walls.indices);
            const double cx = t.x * k, cy = t.y * k, R = t.size * k / 2;
            const auto boxOf = boxSolid;
            CHECK(meshkernel::volume(meshkernel::intersected({w, boxOf({cx - R - 5, cy + 0.01, s.height * k + 2}, {cx + R + 5, cy + R + 5, 1000})})) < 1e-3);
            CHECK(m.pieces.back().second.bounds().max[1] <= float(cy + 0.01));
            // Each floor slides out at the back past everything else (the walls and the other floors).
            for (std::size_t i = 0; i + 1 < m.pieces.size(); ++i) {
                INFO(m.pieces[i].first);
                const Mesh& f = m.pieces[i].second;
                CHECK(volumeOf(f) > 0);
                std::vector<MeshSolid> rest{w};
                for (std::size_t j = 0; j + 1 < m.pieces.size(); ++j)
                    if (j != i)
                        rest.push_back(meshkernel::fromTriangles(m.pieces[j].second.positions, m.pieces[j].second.indices));
                const MeshSolid others = meshkernel::merged(rest);
                const MeshSolid fs = meshkernel::fromTriangles(f.positions, f.indices);
                const double out = s.depth * k + 2 * R;
                if (m.pieces[i].first.find("-fill") != std::string::npos) {
                    // An infill goes in first (so: past the walls alone): across from beside the
                    // tower, then out at the back.
                    const MeshSolid wallsOnly = w;
                    const double across = f.bounds().max[0] - (cx - R - 0.3) + 0.01;
                    for (int n = 0; n <= 20; ++n) {
                        INFO("across " << across * n / 20);
                        CHECK(meshkernel::volume(meshkernel::intersected({wallsOnly, meshkernel::transformed(fs, Transform::translation({-across * n / 20, 0, 0}))})) < 1e-3);
                    }
                    for (int n = 0; n <= 40; ++n) {
                        INFO("out " << out * n / 40);
                        CHECK(meshkernel::volume(meshkernel::intersected({wallsOnly, meshkernel::transformed(fs, Transform::translation({-across, out * n / 40, 0}))})) < 1e-3);
                    }
                    CHECK(meshkernel::volume(meshkernel::intersected({others, fs})) < 1e-3);  // and in place
                } else {
                    for (int n = 0; n <= 40; ++n) {
                        INFO("slid " << out * n / 40);
                        CHECK(meshkernel::volume(meshkernel::intersected({others, meshkernel::transformed(fs, Transform::translation({0, out * n / 40, 0}))})) < 1e-3);
                    }
                }
                // and rests on something: lowered a little, it meets it.
                CHECK(meshkernel::volume(meshkernel::intersected({others, meshkernel::transformed(fs, Transform::translation({0, 0, -0.5}))})) > 1e-3);
            }
        }
    // Saved and read back.
    BuildingSpec p = s;
    p.playset = true;
    p.storey = 2500;
    BuildingTower t = building::tower(p, TowerShape::Round, 0, 3000);
    t.hollow = true;
    t.playset = true;
    p.towers = {t};
    Document doc;
    CommandStack stack(doc);
    const ObjectId id = building::add(stack, doc, p, "Toy fort", 0, 0);
    const auto path = std::filesystem::temp_directory_path() / "forge_playset.f3d";
    file::save(doc, path, "test");
    Document other;
    other.replaceAll(file::load(path));
    std::filesystem::remove(path);
    CHECK(*other.find(id)->building == *doc.find(id)->building);
}

TEST_CASE("Buildings: windows' fittings, and a playset's open walls when placing", "[building]")
{
    BuildingSpec s = building::defaults(WallMaterial::Brick);
    s.roof = RoofKind::None;
    s.width = 6000;
    s.depth = 4000;
    s.height = 6500;
    BuildingOpening win;
    win.kind = OpeningKind::Window;
    win.wall = 0;
    win.along = 3000;
    win.bottom = 1000;
    win.width = 1200;
    win.height = 1400;
    const auto volumeWith = [&](WindowFit fit) {
        BuildingSpec u = s;
        win.fit = fit;
        u.openings = {win};
        return volumeOf(building::make(u, true).walls);
    };
    const double bars = volumeWith(WindowFit::FrameAndBars), frame = volumeWith(WindowFit::FrameOnly),
                 hole = volumeWith(WindowFit::Opening);
    CHECK(bars > frame);
    CHECK(frame > hole);
    // The bare hole: all that's gone is the hole itself, nothing added round it.
    BuildingSpec none = s;
    const double k = 1.0 / s.scale;
    const double holeVolume = win.width * k * win.height * k * s.wallThickness * k;
    CHECK_THAT(volumeOf(building::make(none, true).walls) - hole, WithinRel(holeVolume, 0.15));

    // A playset: the back wall isn't there to put a window in; through the open back, the
    // front wall's inside is.
    BuildingSpec p = s;
    p.playset = true;
    int back = -1;
    for (int w = 0; w < building::wallCount(p); ++w)
        if (building::wallName(p, w) == "back")
            back = w;
    REQUIRE(back >= 0);
    CHECK(building::openWall(p, back));
    CHECK_FALSE(building::openWall(s, back));
    const double d = s.depth * k / 2;
    const auto hit = building::spotAt(p, {0, d + 100, 60}, {0, -1, 0});  // from behind, looking forward
    REQUIRE(hit);
    CHECK(building::wallName(p, hit->wall) == "front");
    const auto closedHit = building::spotAt(s, {0, d + 100, 60}, {0, -1, 0});
    REQUIRE(closedHit);
    CHECK(closedHit->wall == back);
    // A window left on the back wall from before isn't made (and comes back if it's closed).
    BuildingOpening onBack = win;
    onBack.wall = back;
    p.openings = {onBack};
    BuildingSpec q = p;
    q.openings.clear();
    CHECK_THAT(volumeOf(building::make(p, true).walls), WithinRel(volumeOf(building::make(q, true).walls), 1e-6));
}

TEST_CASE("Buildings: a floor at the foot, its materials; a playset's towers keep their faces", "[building]")
{
    BuildingSpec s = building::defaults(WallMaterial::Stone);
    s.roof = RoofKind::None;
    s.width = 6000;
    s.depth = 4000;
    s.height = 3000;
    const double k = 1.0 / s.scale;
    const double bare = volumeOf(building::make(s, true).walls);
    BuildingSpec smooth = s;
    smooth.floor = true;
    smooth.floorMaterial = FloorMaterial::Smooth;
    const double withFloor = volumeOf(building::make(smooth, true).walls);
    const double inside = (s.width * k - 2 * s.wallThickness * k) * (s.depth * k - 2 * s.wallThickness * k);
    CHECK(withFloor - bare > 0.8 * inside * 1.2);  // at least 1.2 mm thick over the inside
    for (FloorMaterial f : {FloorMaterial::Planks, FloorMaterial::Stone, FloorMaterial::RoughStone, FloorMaterial::Fieldstone,
                            FloorMaterial::Brick}) {
        INFO(building::title(f));
        BuildingSpec u = smooth;
        u.floorMaterial = f;
        const double v = volumeOf(building::make(u, true).walls);
        CHECK(v < withFloor);         // joints engraved
        CHECK(v > withFloor - 0.2 * (withFloor - bare));
    }
    // On a playset, out to the open back; round a tower at the back corner, the floor fills
    // all but the tower's own quarter.
    BuildingSpec p = smooth;
    p.playset = true;
    p.height = 6500;
    BuildingTower t = building::tower(p, TowerShape::Round, 3000, 2000);
    t.height = 9000;
    t.size = 3000;
    p.towers = {t};
    const auto m = building::make(p, true);
    const MeshSolid w = meshkernel::fromTriangles(m.walls.positions, m.walls.indices);
    const double d = s.depth * k / 2, T = s.wallThickness * k, R = t.size * k / 2;
    // The floor right at the back, in the middle: there.
    CHECK(meshkernel::volume(meshkernel::intersected({w, boxSolid({-5, d - 0.5 * T, 0.1}, {5, d - 0.1, 1.0})})) > 1.0);
    // Beside the tower, in front of it along the right wall: there (the upper floor's infill too).
    const double x = 3000 * k - T - 0.4 * (R - T);
    CHECK(meshkernel::volume(meshkernel::intersected({w, boxSolid({x - 0.5, -d + T + 2, 0.1}, {x + 0.5, d - R - 1, 1.0})})) > 1.0);
    // The tower's face where the back wall would have met it is its own (stones standing out
    // past a smooth wall's line): what's there matches the same spot on its other side.
    BuildingSpec rough = p;
    rough.floor = false;
    const auto mr = building::make(rough, true);
    const MeshSolid wr = meshkernel::fromTriangles(mr.walls.positions, mr.walls.indices);
    const double cx = 3000 * k, cy = 2000 * k;
    const auto at = [&](double ax, double ay) {
        return meshkernel::volume(meshkernel::intersected({wr, boxSolid({ax - 3, ay - 3, 10}, {ax + 3, ay + 3, 80})}));
    };
    // Just round from the back wall's line (west of the tower, at the back), against the mirror spot (north).
    CHECK_THAT(at(cx - R, cy), WithinRel(at(cx, cy + R), 0.25));
}

TEST_CASE("Buildings: render and concrete blocks; shop fronts and loading doors", "[building]")
{
    // Render: smooth, with a plinth and quoins standing out; concrete blocks laid as bricks.
    BuildingSpec r = building::defaults(WallMaterial::Rendered);
    r.width = 7000, r.depth = 5000, r.height = 6000;
    r.roof = RoofKind::None;
    const building::Made rendered = building::make(r);
    CHECK(volumeOf(rendered.walls) > 0);
    BuildingSpec plain = r;
    plain.quoins = false;
    const double withQuoins = volumeOf(rendered.walls), without = volumeOf(building::make(plain).walls);
    CHECK(withQuoins > without);
    CHECK(rendered.walls.bounds().max[0] > building::make(plain).walls.bounds().max[0] - 1e-3);  // (standing out at the corners)
    BuildingSpec c = building::defaults(WallMaterial::ConcreteBlock, r);
    CHECK(c.unitLength == 440.0);
    CHECK(c.unitHeight == 215.0);
    const building::Made blocks = building::make(c);
    CHECK(volumeOf(blocks.walls) > 0);
    CHECK(blocks.walls.triangleCount() > 4 * rendered.walls.triangleCount());  // (its blocks laid)
    // A shop front: from the ground, 3 m wide; fascia, pilasters and riser added, the wall cut.
    building::Spot spot;
    spot.wall = 0;
    spot.along = 3000;
    spot.up = 1000;
    const BuildingOpening shop = building::openingAt(r, OpeningKind::ShopFront, spot);
    CHECK(shop.bottom == 0.0);
    CHECK(shop.width == 3000.0);
    CHECK(building::fromFloor(OpeningKind::ShopFront));
    BuildingOpening tall = shop;
    tall.height = 50000;
    CHECK(building::keptIn(r, tall).height <= r.height - 600.0 + 1e-6);  // (room for its fascia)
    BuildingSpec withShop = r;
    withShop.openings = {shop};
    const Mesh shopWalls = building::make(withShop).walls;
    CHECK(volumeOf(shopWalls) > 0);
    CHECK(shopWalls.bounds().min[1] < rendered.walls.bounds().min[1] - 0.5);  // (its fascia standing out)
    // A loading door: up a storey, its hoist beam reaching out over the street.
    spot.up = 4000;
    const BuildingOpening loading = building::openingAt(r, OpeningKind::LoadingDoor, spot);
    CHECK(loading.bottom >= 2000.0);
    CHECK_FALSE(building::fromFloor(OpeningKind::LoadingDoor));
    BuildingSpec withDoor = r;
    withDoor.openings = {loading};
    const building::Made door = building::make(withDoor);
    CHECK(volumeOf(door.walls) > 0);
    CHECK(door.walls.bounds().min[1] < rendered.walls.bounds().min[1] - 900.0 / r.scale);  // the beam, 1 m out
    // Saved and read back.
    Document doc;
    CommandStack stack(doc);
    BuildingSpec both = r;
    both.quoins = false;
    both.openings = {shop, loading};
    const ObjectId id = building::add(stack, doc, both, "Shop", 0, 0);
    BuildingSpec cb = c;
    const ObjectId id2 = building::add(stack, doc, cb, "Blocks", 300, 0);
    const auto path = std::filesystem::temp_directory_path() / "forge_shop.f3d";
    file::save(doc, path, "test");
    Document other;
    other.replaceAll(file::load(path));
    std::filesystem::remove(path);
    REQUIRE(other.find(id)->building);
    CHECK(other.find(id)->building == doc.find(id)->building);
    CHECK(other.find(id)->building->material == WallMaterial::Rendered);
    CHECK_FALSE(other.find(id)->building->quoins);
    CHECK(other.find(id)->building->openings.at(0).kind == OpeningKind::ShopFront);
    CHECK(other.find(id)->building->openings.at(1).kind == OpeningKind::LoadingDoor);
    CHECK(other.find(id2)->building->material == WallMaterial::ConcreteBlock);
}

TEST_CASE("Buildings: six- and eight-sided towers; a chapel with a bell cote", "[building]")
{
    for (TowerShape shape : {TowerShape::Square, TowerShape::Hexagonal, TowerShape::Octagonal}) {
        INFO(building::title(shape));
        BuildingSpec s = building::defaults(WallMaterial::Stone);
        s.roof = RoofKind::Flat;
        BuildingTower t = building::tower(s, shape, -s.width / 2, -s.depth / 2);
        t.top = TowerTop::Roof;
        s.towers = {t};
        const int n = building::sidesOf(shape);
        CHECK_THAT(building::towerSide(t), WithinRel(t.size * std::tan(3.14159265358979 / n), 1e-9));
        const auto ring = building::towerRing(0, 0, 1.0, n);
        REQUIRE(int(ring.size()) == n);
        CHECK_THAT(ring[0][1], WithinAbs(-1.0, 1e-9));  // its first flat faces -Y, 1 out
        CHECK_THAT(ring[1][1], WithinAbs(-1.0, 1e-9));
        // Its walls laid, its roof a pyramid of n sides; about as wide as it's meant to be.
        const building::Made made = building::make(s);
        CHECK(volumeOf(made.walls) > 0);
        // A window clicked on its side lands on that side, within it.
        const double k = 1.0 / s.scale;
        const auto spot = building::spotAt(s, {t.x * k, t.y * k - 200, 0.5 * t.height * k}, {0, 1, 0});
        REQUIRE(spot);
        CHECK(spot->wall == building::kTowerWall);
        BuildingOpening w = building::openingAt(s, OpeningKind::Window, *spot);
        w.along = 0.99 * n * building::towerSide(t);  // (near the last side's end: kept on it)
        const BuildingOpening kept = building::keptIn(s, w);
        CHECK(kept.along + kept.width / 2 <= n * building::towerSide(t) + 1e-6);
        s.openings = {kept};
        CHECK(volumeOf(building::make(s).walls) > 0);
    }
    // A chapel: a bell cote above its ridge, on the front gable.
    const BuildingSpec c = building::chapel(35.0);
    CHECK(c.bellCote);
    CHECK(c.depth > c.width);
    const building::Made with = building::make(c);
    BuildingSpec plain = c;
    plain.bellCote = false;
    const building::Made without = building::make(plain);
    const Bounds rb = with.roof.bounds(), pb = without.roof.bounds();
    CHECK(rb.max[2] > pb.max[2] + 1000.0 / 35.0);  // standing up out of the ridge
    CHECK(with.roof.bounds().min[1] <= without.roof.bounds().min[1] + 1e-3);
    // Its centre over the front gable: in front of the building's middle.
    CHECK(std::abs(rb.center()[0] - pb.center()[0]) < 0.5);
    BuildingSpec hip = c;
    hip.roof = RoofKind::Hip;
    const building::Made hipped = building::make(hip);
    CHECK_FALSE(hipped.notes.empty());  // said: a bell cote needs a gable
    // Saved and read back.
    Document doc;
    CommandStack stack(doc);
    BuildingSpec k = building::keep(35.0);
    k.towers[0].shape = TowerShape::Octagonal;
    k.towers[1].shape = TowerShape::Hexagonal;
    const ObjectId kid = building::add(stack, doc, k, "Keep", 0, 0);
    const ObjectId cid = building::add(stack, doc, c, "Chapel", 600, 0);
    const auto path = std::filesystem::temp_directory_path() / "forge_chapel.f3d";
    file::save(doc, path, "test");
    Document other;
    other.replaceAll(file::load(path));
    std::filesystem::remove(path);
    CHECK(other.find(kid)->building == doc.find(kid)->building);
    CHECK(other.find(kid)->building->towers[0].shape == TowerShape::Octagonal);
    CHECK(other.find(cid)->building->bellCote);
}
