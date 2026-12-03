// SPDX-License-Identifier: GPL-3.0-or-later
#include "forge/core/Building.h"
#include "forge/core/CommandStack.h"
#include "forge/core/Document.h"
#include "forge/core/FairyHouse.h"
#include "forge/core/FileFormat.h"
#include "forge/core/MeshKernel.h"
#include "forge/core/Outline.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <filesystem>

using namespace forge;

namespace {
std::vector<OutlinePoint> pts(std::initializer_list<std::array<double, 2>> l)
{
    std::vector<OutlinePoint> o;
    for (auto p : l)
        o.push_back({p[0], p[1], 0.0});
    return o;
}
double topOf(const MeshSolid& m)
{
    return meshkernel::bounds(m).max[2];
}
}  // namespace

TEST_CASE("Outlines: arcs, turning, crossing, problems", "[outline]")
{
    // A square with its front wall bowed out into a half circle.
    auto o = pts({{-1000, -1000}, {1000, -1000}, {1000, 1000}, {-1000, 1000}});
    o[0].bulge = 1.0;
    const auto p = outline::polygon(o);
    CHECK(p.size() == 4 + outline::kArcWalls - 1);
    double lowest = 0;
    for (const auto& q : p)
        lowest = std::min(lowest, q[1]);
    CHECK(std::abs(lowest - -2000) < 1);  // the arc's bottom, a radius below the front wall
    CHECK(outline::area(p) > 4e6);
    // Drawn the other way round: turned anticlockwise, the arc still out at the front.
    std::vector<OutlinePoint> cw(o.rbegin(), o.rend());
    for (std::size_t i = 0; i < cw.size(); ++i)
        cw[i].bulge = 0;
    cw[2].bulge = -1.0;  // the same wall (from (1000,-1000) to (-1000,-1000)), bowing to its left
    const auto back = outline::anticlockwise(cw);
    CHECK(outline::area(outline::polygon(back)) > 0);
    double low2 = 0;
    for (const auto& q : outline::polygon(back))
        low2 = std::min(low2, q[1]);
    CHECK(std::abs(low2 - -2000) < 1);
    // A bow tie crosses itself.
    CHECK(outline::crosses(outline::polygon(pts({{0, 0}, {1000, 1000}, {1000, 0}, {0, 1000}}))));
    CHECK(outline::problem(pts({{0, 0}, {1000, 1000}, {1000, 0}, {0, 1000}}), 200).has_value());
    CHECK_FALSE(outline::problem(pts({{0, 0}, {3000, 0}, {3000, 2000}, {0, 2000}}), 200).has_value());
    // Too narrow for its walls.
    CHECK(outline::problem(pts({{0, 0}, {3000, 0}, {3000, 300}, {0, 300}}), 200).has_value());
    // A corner put in on the arc and taken out again.
    const auto more = outline::withCorner(o, 0, {0, -2000});
    REQUIRE(more.size() == 5);
    CHECK(std::abs(more[1].x) < 1);
    CHECK(std::abs(more[1].y - -2000) < 1);
    CHECK(std::abs(more[0].bulge - std::tan(3.14159265 / 8)) < 1e-3);
    CHECK(outline::withoutCorner(more, 1).size() == 4);
    // Bending through a point and back.
    const double b = outline::bulgeThrough(o, 0, {0, -1500});
    CHECK(std::abs(b - 0.5) < 1e-9);
}

TEST_CASE("Outlines: freehand simplified, corners snapped", "[outline]")
{
    std::vector<outline::P2> path;
    for (int i = 0; i < 200; ++i) {  // a wobbly circle
        const double a = 2 * 3.14159265 * i / 200;
        path.push_back({2000 * std::cos(a) + 15 * std::sin(17 * a), 2000 * std::sin(a)});
    }
    const auto o = outline::simplified(path, 80);
    CHECK(o.size() >= 8);
    CHECK(o.size() <= 60);
    CHECK(outline::area(outline::polygon(o)) > 0);
    // Snapping: onto the grid, square with the last wall.
    const auto sofar = pts({{0, 0}, {3000, 0}});
    const auto q = outline::snapped({3080, 1460}, sofar, 100, true);
    CHECK(q[0] == 3000);
    CHECK(q[1] == 1500);
    const auto free = outline::snapped({3080, 1460}, sofar, 0, false);
    CHECK(free[0] == 3080);
}

TEST_CASE("Outlines: hipped roofs over any plan", "[outline]")
{
    const double slope = 1.0;
    // A rectangle 4 x 2: its ridge a half-width up.
    const MeshSolid rect = outline::hipRoof({{0, 0}, {4, 0}, {4, 2}, {0, 2}}, 0, 0.1, slope);
    CHECK(std::abs(topOf(rect) - 1.1) < 1e-3);
    CHECK(std::abs(meshkernel::volume(rect) - (0.8 + 4.0 * (12 - 2) / 12)) < 5e-3);  // W^2 (3L - W) / 12
    // An L: no higher than its wings' half-widths; valley at the inside corner.
    const std::vector<outline::P2> L{{0, 0}, {6, 0}, {6, 2}, {2, 2}, {2, 6}, {0, 6}};
    const MeshSolid lr = outline::hipRoof(L, 0, 0.0, slope);
    CHECK(topOf(lr) < 1.0 + 1e-3);
    CHECK(topOf(lr) > 1.0 - 1e-3);
    // The valley: just inside the inside corner, along its bisector, height equals distance to each wall.
    const MeshSolid probe = meshkernel::extruded({{{2.4, 1.4}, {2.6, 1.4}, {2.6, 1.6}, {2.4, 1.6}}}, 0, 10);
    const auto pb = meshkernel::bounds(meshkernel::intersected({lr, probe}));
    CHECK(pb.max[2] > 0.35);
    CHECK(pb.max[2] < 0.65);
    // A U with arms of different widths: each arm's ridge at its own half-width.
    const std::vector<outline::P2> U{{0, 0}, {10, 0}, {10, 8}, {6, 8}, {6, 3}, {3, 3}, {3, 8}, {0, 8}};
    const MeshSolid ur = outline::hipRoof(U, 0, 0.0, slope);
    const auto arm = [&](double x0, double x1) {
        return meshkernel::bounds(meshkernel::intersected({ur, meshkernel::extruded({{{x0, 5}, {x1, 5}, {x1, 6}, {x0, 6}}}, -1, 10)})).max[2];
    };
    CHECK(std::abs(arm(0.1, 2.9) - 1.5) < 0.02);
    CHECK(std::abs(arm(6.1, 9.9) - 2.0) < 0.02);
    // An odd shape (drawn by hand): no fin left standing where two faces' reaches meet.
    std::vector<outline::P2> odd;
    for (const auto& q : std::vector<outline::P2>{{-3800, -2700}, {900, -2700}, {2200, -400}, {807.099, 387.292}, {1600, 2700}, {-3800, 3000}})
        odd.push_back({q[0] / 35, q[1] / 35});
    odd = outline::offset(odd, 500.0 / 35);
    CHECK(topOf(outline::hipRoof(odd, 0, 0, slope)) < outline::inradius(odd) * slope);
    CHECK(topOf(outline::styledRoof(odd, 0, 200, 1.0, [](std::size_t, double d, double, double) { return d; })) < outline::inradius(odd) + 1);
    // A circle-ish polygon: a cone.
    std::vector<outline::P2> c;
    for (int i = 0; i < 40; ++i)
        c.push_back({3 * std::cos(2 * 3.14159265 * i / 40), 3 * std::sin(2 * 3.14159265 * i / 40)});
    CHECK(std::abs(topOf(outline::hipRoof(c, 0, 0, slope)) - 3 * std::cos(3.14159265 / 40)) < 0.05);
}

TEST_CASE("Buildings with a drawn outline", "[outline]")
{
    BuildingSpec s = building::defaults(WallMaterial::Brick);
    s = building::withShape(s, BuildingShape::Drawn);
    REQUIRE(s.outline.size() == 4);  // the rectangle it was
    CHECK(building::corners(s).size() == 4);
    // A hexagon-ish house with an angled front and a curved back.
    s = building::withOutline(s, {{-3000, -2000, 0}, {0, -3200, 0}, {3000, -2000, 0}, {3000, 2000, 0.5}, {-3000, 2000, 0}});
    CHECK(s.width == 6000);
    CHECK(building::wallCount(s) == 4 + outline::kArcWalls);
    s.roof = RoofKind::Hip;
    for (WallMaterial m : {WallMaterial::Brick, WallMaterial::Stone, WallMaterial::Fieldstone, WallMaterial::Logs, WallMaterial::Planks}) {
        INFO(building::title(m));
        BuildingSpec t = building::defaults(m, s);
        t.shape = BuildingShape::Drawn;
        t.outline = s.outline;
        t.roof = RoofKind::Hip;
        const building::Made made = building::make(t, true);
        const MeshSolid walls = meshkernel::fromTriangles(made.walls.positions, made.walls.indices);
        CHECK(meshkernel::volume(walls) > 0);
        REQUIRE_FALSE(made.roof.indices.empty());
        // Nothing of the walls outside the outline (bricks cut back at angled corners).
        const auto b = meshkernel::bounds(walls);
        CHECK(b.min[1] > -3200 / t.scale - 0.5 - 40.0 / t.scale);
    }
    // Full detail (brick), a door on the angled front, the floor and a flat roof.
    s.openings.clear();
    BuildingOpening door;
    door.kind = OpeningKind::Door;
    door.wall = 0;
    door.along = 1800;
    door.width = 900;
    door.height = 2000;
    s.openings.push_back(building::keptIn(s, door));
    s.floor = true;
    const building::Made full = building::make(s);
    CHECK_FALSE(full.walls.indices.empty());
    // Dragging a corner reshapes it; a door on a moved wall stays on it.
    const BuildingSpec moved = building::movedCorner(s, 1, 0, -4000);
    CHECK(moved.outline[1].y == -4000);
    REQUIRE(moved.openings.size() == 1);
    CHECK(moved.openings[0].wall == 0);
    // A corner dragged across makes it cross itself: kept as it was.
    CHECK(building::movedCorner(s, 1, 0, 3000) == s);
    // Bending a wall.
    const BuildingSpec b2 = building::bent(s, 0, -1500, -3600);
    CHECK(std::abs(b2.outline[0].bulge) > 0.05);
    // Saved and read back.
    Document doc;
    CommandStack stack(doc);
    const ObjectId id = building::add(stack, doc, s, "Drawn house", 0, 0);
    const auto path = std::filesystem::temp_directory_path() / "forge_drawn.f3d";
    file::save(doc, path, "test");
    Document other;
    other.replaceAll(file::load(path));
    std::filesystem::remove(path);
    const BuildingSpec back = *other.find(id)->building;
    CHECK(back.shape == BuildingShape::Drawn);
    CHECK(back.outline == s.outline);
}

TEST_CASE("Outlines: styled roofs over any plan", "[outline]")
{
    // A plain surface the same as a hipped roof.
    const std::vector<outline::P2> L{{0, 0}, {6, 0}, {6, 2}, {2, 2}, {2, 6}, {0, 6}};
    const MeshSolid styled = outline::styledRoof(L, 0, 5, 0.05, [](std::size_t, double d, double, double) { return d; });
    const MeshSolid hip = outline::hipRoof(L, 0, 0, 1.0);
    CHECK(std::abs(meshkernel::volume(styled) - meshkernel::volume(hip)) < 0.03 * meshkernel::volume(hip));
    CHECK(meshkernel::bounds(styled).max[2] < 1.05);
}

TEST_CASE("Drawn cottages and thatched drawn buildings", "[outline][fairy]")
{
    FairyHouseSpec s = fairy::defaults(FairyKind::Cottage);
    s = fairy::withPlan(s, FairyPlan::Drawn);
    REQUIRE(s.outline.size() == 4);
    // An L-ish cottage with a curved back.
    s = fairy::withOutline(s, {{-2500, -1800, 0}, {500, -1800, 0}, {500, -3200, 0}, {2500, -3200, 0}, {2500, 1800, 0.4}, {-2500, 1800, 0}});
    CHECK(s.diameter == 5000);
    s.turret = true;
    s.steps = true;
    for (FairyRoof r : {FairyRoof::Swoop, FairyRoof::Wavy, FairyRoof::Thatch}) {
        INFO(fairy::title(r));
        FairyHouseSpec t = s;
        t.roof = r;
        const auto m = fairy::make(t, true);
        const MeshSolid house = meshkernel::fromTriangles(m.house.positions, m.house.indices);
        CHECK(meshkernel::volume(house) > 0);
        REQUIRE_FALSE(m.pieces.empty());
        CHECK(m.pieces[0].second.bounds().max[2] > float(t.height / t.scale));
    }
    // Full detail, one style.
    s.roof = FairyRoof::Swoop;
    const auto full = fairy::make(s);
    CHECK_FALSE(full.house.indices.empty());
    // Round to drawn: four quarter circles.
    FairyHouseSpec round = fairy::defaults(FairyKind::Cottage);
    round.plan = FairyPlan::Round;
    round = fairy::withPlan(round, FairyPlan::Drawn);
    REQUIRE(round.outline.size() == 4);
    CHECK(std::abs(round.outline[0].bulge - std::tan(3.14159265 / 8)) < 1e-9);
    // Saved and read back.
    Document doc;
    CommandStack stack(doc);
    const ObjectId id = fairy::add(stack, doc, s, "Drawn cottage", 0, 0);
    const auto path = std::filesystem::temp_directory_path() / "forge_drawn_cottage.f3d";
    file::save(doc, path, "test");
    Document other;
    other.replaceAll(file::load(path));
    std::filesystem::remove(path);
    const FairyHouseSpec back = *other.find(id)->fairy;
    CHECK(back.plan == FairyPlan::Drawn);
    CHECK(back.outline == s.outline);
    // A thatched building on a drawn outline.
    BuildingSpec b = building::defaults(WallMaterial::Brick);
    b = building::withOutline(building::withShape(b, BuildingShape::Drawn), {{-3000, -2000, 0}, {3000, -2000, 0}, {3000, 2000, 0.3}, {-3000, 2000, 0}});
    b.roof = RoofKind::Hip;
    b.roofCovering = RoofCovering::Thatch;
    const auto made = building::make(b, true);
    REQUIRE_FALSE(made.roof.indices.empty());
    for (const auto& n : made.notes)
        CHECK(n.find("Thatch") == std::string::npos);
}
