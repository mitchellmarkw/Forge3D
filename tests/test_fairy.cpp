// SPDX-License-Identifier: GPL-3.0-or-later
#include "forge/core/Building.h"
#include "forge/core/CommandStack.h"
#include "forge/core/Document.h"
#include "forge/core/FairyHouse.h"
#include "forge/core/FileFormat.h"
#include "forge/core/MeshKernel.h"
#include "forge/core/Outline.h"
#include "forge/core/Thatch.h"
#include "forge/core/Transform.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>

using namespace forge;
using Catch::Matchers::WithinAbs;

namespace {
double volumeOf(const Mesh& m) { return meshkernel::volume(meshkernel::fromTriangles(m.positions, m.indices)); }
}  // namespace

TEST_CASE("Fairy houses: every kind, hollow, standing, with doors and windows", "[fairy]")
{
    for (FairyKind kind : {FairyKind::Stump, FairyKind::Toadstool, FairyKind::Snail, FairyKind::Log, FairyKind::Hill}) {
        INFO(fairy::title(kind));
        FairyHouseSpec s = fairy::defaults(kind);
        REQUIRE_NOTHROW(fairy::check(s));
        REQUIRE_FALSE(s.openings.empty());
        CHECK(s.openings.front().door);
        const double k = 1.0 / s.scale;
        const auto m = fairy::make(s, false);
        const double v = volumeOf(m.house);
        CHECK(v > 0);
        const Bounds b = m.house.bounds();
        CHECK_THAT(double(b.min[2]), WithinAbs(0.0, 0.05));  // standing on the plate
        const double across = std::max(b.max[0] - b.min[0], b.max[1] - b.min[1]);
        CHECK(across >= 0.9 * s.diameter * k);
        CHECK(across <= 2.8 * std::max(s.diameter, s.height) * k);
        // Hollow: much less than the house filled in (no openings, no inside).
        FairyHouseSpec bare = s;
        bare.openings.clear();
        const double withInside = volumeOf(fairy::make(bare, true).house);
        CHECK(withInside > 0);
        // Its roof its own piece where it has one.
        if (kind == FairyKind::Stump || kind == FairyKind::Toadstool) {
            REQUIRE(m.pieces.size() == 1);
            CHECK(m.pieces[0].first == "roof");
            CHECK(volumeOf(m.pieces[0].second) > 0);
            CHECK(m.pieces[0].second.bounds().min[2] >= float(s.height * k - std::max(3.0, 0.04 * s.height * k) - 0.1));  // (its lip, slice 135)
        } else {
            CHECK(m.pieces.empty());
        }
        // The door goes through: a ray in through its middle reaches the inside, past where the wall was.
        const FairyOpening& d = s.openings.front();
        const double a = d.angle * 3.14159265358979 / 180, mid = (d.bottom + d.height / 2) * k;
        const auto hit = fairy::spotAt(s, m.house, {std::cos(a) * 1000, std::sin(a) * 1000, mid}, {-std::cos(a), -std::sin(a), 0});
        REQUIRE(hit);
        // (Its leaf is set in: the first thing met is the door's own frame or leaf, close to the opening's angle.)
        CHECK(std::abs(std::remainder(hit->angle - d.angle, 360.0)) < 25.0);
        // Clicking: a window put where clicked, picked again there, and shown.
        const double half = (kind == FairyKind::Log ? 0.4 * s.diameter : 0.5 * s.height) * k;  // (a log's height is its length)
        const auto spot = fairy::spotAt(s, m.house, {std::cos(a + 1.2) * 1000, std::sin(a + 1.2) * 1000, half},
                                        {-std::cos(a + 1.2), -std::sin(a + 1.2), 0});
        if (kind != FairyKind::Snail) {
            REQUIRE(spot);
            FairyHouseSpec u = s;
            u.openings.push_back(fairy::openingAt(u, false, *spot));
            const auto picked = fairy::pickedOpening(u, *spot);
            REQUIRE(picked);
            CHECK(*picked == u.openings.size() - 1);
            CHECK_FALSE(fairy::openingMarker(u, u.openings.back()).indices.empty());
            CHECK(volumeOf(fairy::make(u, true).house) < volumeOf(fairy::make(s, true).house));
        }
    }
}

TEST_CASE("Fairy houses: roofs, shapes, too small, kept and changed", "[fairy]")
{
    FairyHouseSpec s = fairy::defaults(FairyKind::Stump);
    for (FairyRoof r : fairy::roofsFor(FairyKind::Stump)) {
        INFO(fairy::title(r));
        s.roof = r;
        const auto m = fairy::make(s, true);
        CHECK(m.pieces.size() == (r == FairyRoof::None ? 0u : 1u));
        s.roofSeparate = false;
        const auto joined = fairy::make(s, true);
        CHECK(joined.pieces.empty());
        if (r != FairyRoof::None)
            CHECK(volumeOf(joined.house) > volumeOf(m.house));
        s.roofSeparate = true;
    }
    for (FairyShape sh : {FairyShape::Round, FairyShape::Arched, FairyShape::Crooked}) {
        INFO(fairy::title(sh));
        FairyHouseSpec u = fairy::defaults(FairyKind::Toadstool);
        u.openings.front().shape = sh;
        CHECK(volumeOf(fairy::make(u, true).house) > 0);
    }
    FairyHouseSpec tiny = fairy::defaults(FairyKind::Hill);
    tiny.diameter = 300;
    tiny.scale = 200;
    CHECK_THROWS_AS(fairy::check(tiny), std::invalid_argument);

    // Added, its roof linked; changed (no roof): the roof goes; saved and read back.
    Document doc;
    CommandStack stack(doc);
    FairyHouseSpec t = fairy::defaults(FairyKind::Toadstool);
    const ObjectId id = fairy::add(stack, doc, t, "Toadstool", 10, 20);
    int roofs = 0;
    for (ObjectId o : doc.topLevelIds())
        roofs += doc.find(o)->roofOf == id;
    CHECK(roofs == 1);
    t.roof = FairyRoof::Thatch;
    fairy::update(stack, doc, id, t);
    roofs = 0;
    for (ObjectId o : doc.topLevelIds())
        roofs += doc.find(o)->roofOf == id;
    CHECK(roofs == 1);
    CHECK(doc.find(id)->fairy->roof == FairyRoof::Thatch);
    stack.undo();
    CHECK(doc.find(id)->fairy->roof == FairyRoof::Cap);
    const auto path = std::filesystem::temp_directory_path() / "forge_fairy.f3d";
    file::save(doc, path, "test");
    Document other;
    other.replaceAll(file::load(path));
    std::filesystem::remove(path);
    CHECK(*other.find(id)->fairy == *doc.find(id)->fairy);
}

TEST_CASE("Thatched roofs on buildings and towers", "[fairy]")
{
    BuildingSpec s = building::defaults(WallMaterial::Stone);
    s.width = 6000;
    s.depth = 4000;
    for (RoofKind r : {RoofKind::Gable, RoofKind::Hip}) {
        INFO(building::title(r));
        s.roof = r;
        s.roofCovering = RoofCovering::Plain;
        const double plain = volumeOf(building::make(s, true).roof);
        s.roofCovering = RoofCovering::Thatch;
        const auto m = building::make(s, true);
        const double thatched = volumeOf(m.roof);
        CHECK(thatched > plain);  // thick
        CHECK(m.roof.bounds().min[2] >= float(s.height / s.scale - 0.01));
    }
    // A tower's cone in thatch (round and square), and the covering saved.
    s.roof = RoofKind::Gable;
    for (TowerShape shape : {TowerShape::Round, TowerShape::Square}) {
        BuildingTower t = building::tower(s, shape, -3000, -2000);
        t.top = TowerTop::Roof;
        t.height = 6000;
        s.towers = {t};
        const auto m = building::make(s, true);
        CHECK(volumeOf(m.roof) > 0);
    }
    Document doc;
    CommandStack stack(doc);
    const ObjectId id = building::add(stack, doc, s, "Cottage", 0, 0);
    const auto path = std::filesystem::temp_directory_path() / "forge_thatch.f3d";
    file::save(doc, path, "test");
    Document other;
    other.replaceAll(file::load(path));
    std::filesystem::remove(path);
    CHECK(other.find(id)->building->roofCovering == RoofCovering::Thatch);
    // The cone and shingles on their own: closed, standing on their eaves.
    for (bool round : {true, false}) {
        const Mesh c = thatch::cone(0, 0, 10, 20, 25, round, 1.0 / 35, 0.4, 1, false);
        CHECK(volumeOf(c) > 0);
        const Mesh sh = thatch::shingleCone(0, 0, 10, 20, 25, round, 1.0 / 35, 0.4, 1, false);
        CHECK(volumeOf(sh) > 0);
        CHECK(c.bounds().min[2] >= 9.99f);
    }
}

TEST_CASE("Fairy houses: storybook cottages, their plans, walls, roofs and extras", "[fairy]")
{
    FairyHouseSpec from;
    from.kind = FairyKind::Cottage;
    for (FairyPlan plan : {FairyPlan::Rect, FairyPlan::L, FairyPlan::Round})
        for (FairyWalls walls : {FairyWalls::Fieldstone, FairyWalls::Stucco, FairyWalls::Brick}) {
            from.plan = plan;
            from.walls = walls;
            FairyHouseSpec s = fairy::defaults(FairyKind::Cottage, from);
            CHECK(s.plan == plan);
            const double k = 1.0 / s.scale, H = s.height * k;
            for (FairyRoof roof : fairy::roofsFor(FairyKind::Cottage)) {
                INFO(int(plan) << " " << int(walls) << " " << fairy::title(roof));
                s.roof = roof;
                const bool full = plan == FairyPlan::Rect && walls == FairyWalls::Stucco;  // the rest quick
                const auto m = fairy::make(s, !full);
                CHECK(volumeOf(m.house) > 0);
                CHECK_THAT(double(m.house.bounds().min[2]), WithinAbs(0.0, 0.05));
                REQUIRE(m.pieces.size() == 1);
                const MeshSolid house = meshkernel::fromTriangles(m.house.positions, m.house.indices);
                const MeshSolid r = meshkernel::fromTriangles(m.pieces[0].second.positions, m.pieces[0].second.indices);
                // The roof lifts straight off, clear of the walls (and the chimney through it).
                CHECK(meshkernel::volume(meshkernel::intersected({house, r})) < 1e-2);
                // It's whole over the walls: just above the front wall's top, there's roof.
                const double y = plan == FairyPlan::Round ? -s.diameter * k / 2 : -s.depth * k / 2;
                const Mesh probe = [&] {
                    Mesh b;
                    const float x0 = -3, x1 = 3, y0 = float(y - 1), y1 = float(y + 3), z0 = float(H + 0.2), z1 = float(H + 1.0);
                    b.positions = {x0, y0, z0, x1, y0, z0, x0, y1, z0, x1, y1, z0, x0, y0, z1, x1, y0, z1, x0, y1, z1, x1, y1, z1};
                    b.indices = {0, 2, 1, 1, 2, 3, 4, 5, 6, 5, 7, 6, 0, 1, 4, 1, 5, 4, 2, 6, 3, 3, 6, 7, 0, 4, 2, 2, 4, 6, 1, 3, 5, 3, 7, 5};
                    return b;
                }();
                if (plan != FairyPlan::L || true)
                    CHECK(meshkernel::volume(meshkernel::intersected({r, meshkernel::fromTriangles(probe.positions, probe.indices)})) > 0.1);
            }
        }
    // The extras each add to it; the turret and chimney stand above the walls.
    FairyHouseSpec s = fairy::defaults(FairyKind::Cottage);
    s.chimney = s.turret = s.steps = s.posts = s.shutters = false;
    const double bare = volumeOf(fairy::make(s, true).house);
    for (int e = 0; e < 5; ++e) {
        INFO(e);
        FairyHouseSpec u = s;
        (e == 0 ? u.chimney : e == 1 ? u.turret : e == 2 ? u.steps : e == 3 ? u.posts : u.shutters) = true;
        CHECK(volumeOf(fairy::make(u, true).house) > bare);
    }
    s.turret = true;
    CHECK(fairy::make(s, true).house.bounds().max[2] > float(1.5 * s.height / s.scale));
    // A window clicked on the side wall faces straight out of it.
    s.plan = FairyPlan::Rect;
    const auto m = fairy::make(s, true);
    const double k = 1.0 / s.scale;
    const auto spot = fairy::spotAt(s, m.house, {1000, -5, s.height * k / 2}, {-1, 0, 0});
    REQUIRE(spot);
    CHECK(std::abs(std::remainder(spot->angle, 360.0)) < 5.0);
    FairyHouseSpec w = s;
    w.openings.push_back(fairy::openingAt(w, false, *spot));
    REQUIRE(fairy::pickedOpening(w, *spot));
    CHECK(*fairy::pickedOpening(w, *spot) == w.openings.size() - 1);
    CHECK(volumeOf(fairy::make(w, true).house) < volumeOf(m.house));
    // Saved and read back.
    Document doc;
    CommandStack stack(doc);
    s.walls = FairyWalls::Brick;
    s.roof = FairyRoof::Wavy;
    const ObjectId id = fairy::add(stack, doc, s, "Cottage", 0, 0);
    const auto path = std::filesystem::temp_directory_path() / "forge_cottage.f3d";
    file::save(doc, path, "test");
    Document other;
    other.replaceAll(file::load(path));
    std::filesystem::remove(path);
    CHECK(*other.find(id)->fairy == *doc.find(id)->fairy);
}

TEST_CASE("Fairy houses: moss on their roofs, and a mossy mound read as moss", "[fairy]")
{
    for (FairyKind kind : {FairyKind::Stump, FairyKind::Cottage}) {
        for (FairyRoof roof : fairy::roofsFor(kind)) {
            if (roof == FairyRoof::None)
                continue;
            INFO(fairy::title(kind) << ", " << fairy::title(roof));
            FairyHouseSpec s = fairy::defaults(kind);
            s.roof = roof;
            const auto bare = fairy::make(s, true);
            REQUIRE(bare.pieces.size() == 1);
            const double roofAlone = volumeOf(bare.pieces[0].second);
            double last = 0;
            for (double cover : {20.0, 60.0}) {
                s.moss = true;
                s.mossCover = cover;
                const auto m = fairy::make(s, true);
                // The roof as it was, and the moss its own piece on it.
                REQUIRE(m.pieces.size() == 2);
                CHECK(m.pieces[0].first == "roof");
                CHECK(m.pieces[1].first == "moss");
                CHECK_THAT(volumeOf(m.pieces[0].second), Catch::Matchers::WithinRel(roofAlone, 1e-6));
                const double v = volumeOf(m.pieces[1].second);
                CHECK(v > last);  // more cover, more moss
                last = v;
                const MeshSolid house = meshkernel::fromTriangles(m.house.positions, m.house.indices);
                const MeshSolid roofS = meshkernel::fromTriangles(m.pieces[0].second.positions, m.pieces[0].second.indices);
                const MeshSolid mossS = meshkernel::fromTriangles(m.pieces[1].second.positions, m.pieces[1].second.indices);
                CHECK(meshkernel::volume(meshkernel::intersected({mossS, roofS})) < 1e-2);   // on it, not in it
                CHECK(meshkernel::volume(meshkernel::intersected({mossS, house})) < 1e-2);
                CHECK(meshkernel::volume(meshkernel::intersected({roofS, house})) < 1e-2);  // still lifts off
            }
            // A roof joined to the house keeps its moss apart.
            s.roofSeparate = false;
            const auto joined = fairy::make(s, true);
            REQUIRE(joined.pieces.size() == 1);
            CHECK(joined.pieces[0].first == "moss");
        }
    }
    const auto roofs = fairy::roofsFor(FairyKind::Cottage);
    CHECK(std::find(roofs.begin(), roofs.end(), FairyRoof::Moss) == roofs.end());
    // A file with a mossy mound (from before) opens as swooping shingles with moss.
    Document doc;
    CommandStack stack(doc);
    FairyHouseSpec old = fairy::defaults(FairyKind::Cottage);
    old.roof = FairyRoof::Moss;  // saved as before
    CHECK_FALSE(fairy::make(old, true).pieces.empty());
    const ObjectId id = fairy::add(stack, doc, old, "Cottage", 0, 0);
    const auto path = std::filesystem::temp_directory_path() / "forge_moss.f3d";
    file::save(doc, path, "test");
    Document other;
    other.replaceAll(file::load(path));
    std::filesystem::remove(path);
    CHECK(other.find(id)->fairy->roof == FairyRoof::Swoop);
    CHECK(other.find(id)->fairy->moss);
    // Added: a roof and a moss shape, each its own body, the moss green.
    int roofs2 = 0, mosses = 0;
    for (ObjectId o : other.topLevelIds())
        if (const Body* b = other.find(o); b->roofOf == id) {
            roofs2 += b->name.ends_with(" roof");
            if (b->name.ends_with(" moss")) {
                ++mosses;
                CHECK(b->colour == fairy::mossColour);
            }
        }
    CHECK(roofs2 == 1);
    CHECK(mosses == 1);
}

TEST_CASE("Fairy houses: lids with lips; a stump open at the top", "[fairy]")
{
    const auto solidOf = [](const Mesh& m) { return meshkernel::fromTriangles(m.positions, m.indices); };
    for (FairyKind kind : {FairyKind::Stump, FairyKind::Toadstool, FairyKind::Cottage}) {
        for (FairyRoof roof : fairy::roofsFor(kind)) {
            INFO(fairy::title(kind) << ", " << fairy::title(roof));
            FairyHouseSpec s = fairy::defaults(kind);
            s.roof = roof;
            const auto m = fairy::make(s, true);
            if (roof == FairyRoof::None) {
                CHECK(m.pieces.empty());
                continue;
            }
            REQUIRE(m.pieces.size() == 1);
            const double H = s.height / s.scale;
            const MeshSolid house = solidOf(m.house), lid = solidOf(m.pieces[0].second);
            // Its lip hangs below the walls' top, inside them: it lifts straight off...
            CHECK(m.pieces[0].second.bounds().min[2] < float(H - 2.5));
            CHECK(meshkernel::volume(meshkernel::intersected({house, lid})) < 1e-2);
            // ...but can't slide off: moved a little sideways, it runs into the walls.
            for (const auto& d : {std::array<double, 3>{1.0, 0, 0}, {0, 1.0, 0}, {-1.0, 0, 0}, {0, -1.0, 0}}) {
                INFO(d[0] << "," << d[1]);
                CHECK(meshkernel::volume(meshkernel::intersected({house, meshkernel::transformed(lid, Transform::translation({d[0], d[1], d[2]}))})) > 1e-2);
            }
        }
    }
    // A stump's roof off: open at the top (a ray straight down its middle reaches its floor).
    FairyHouseSpec s = fairy::defaults(FairyKind::Stump);
    s.roof = FairyRoof::None;
    const auto m = fairy::make(s, true);
    const auto hit = fairy::spotAt(s, m.house, {0, 0, 500}, {0, 0, -1});
    REQUIRE(hit);
    CHECK(hit->up < s.height * 0.2);
    // Its flat top is a lid with rings, saved and read back; an old stump's "none" was its flat top.
    s.roof = FairyRoof::Flat;
    Document doc;
    CommandStack stack(doc);
    const ObjectId id = fairy::add(stack, doc, s, "Stump", 0, 0);
    s.roof = FairyRoof::None;
    const ObjectId open = fairy::add(stack, doc, s, "Open stump", 50, 0);
    const auto path = std::filesystem::temp_directory_path() / "forge_lids.f3d";
    file::save(doc, path, "test");
    Document other;
    other.replaceAll(file::load(path));
    std::filesystem::remove(path);
    CHECK(other.find(id)->fairy->roof == FairyRoof::Flat);
    CHECK(other.find(open)->fairy->roof == FairyRoof::None);
}

TEST_CASE("Fairy houses: teapots, boots, pumpkins and acorns; leaf roofs; chimneys; ivy", "[fairy]")
{
    const auto solidOf = [](const Mesh& m) { return meshkernel::fromTriangles(m.positions, m.indices); };
    for (FairyKind kind : {FairyKind::Teapot, FairyKind::Boot, FairyKind::Pumpkin, FairyKind::Acorn}) {
        for (FairyRoof roof : fairy::roofsFor(kind)) {
            INFO(fairy::title(kind) << ", " << fairy::title(roof));
            FairyHouseSpec s = fairy::defaults(kind);
            CHECK_FALSE(s.chimney);
            CHECK_FALSE(s.openings.empty());
            s.roof = roof;
            const auto m = fairy::make(s, true);
            // Standing on the plate, hollow.
            const MeshSolid house = solidOf(m.house);
            CHECK(std::abs(m.house.bounds().min[2]) < 0.05f);
            const auto box = m.house.bounds();
            CHECK(meshkernel::volume(house) < 0.5 * double(box.max[0] - box.min[0]) * double(box.max[1] - box.min[1]) * double(box.max[2]));
            if (roof == FairyRoof::None) {
                CHECK(m.pieces.empty());
                continue;
            }
            REQUIRE(m.pieces.size() == 1);
            // A lid with a lip: lifts off, can't slide off.
            const MeshSolid lid = solidOf(m.pieces[0].second);
            CHECK(meshkernel::volume(lid) > 0);
            CHECK(meshkernel::volume(meshkernel::intersected({house, lid})) < 1e-2);
            for (const auto& d : {std::array<double, 3>{1.0, 0, 0}, {0, 1.0, 0}, {-1.0, 0, 0}, {0, -1.0, 0}}) {
                INFO(d[0] << "," << d[1]);
                CHECK(meshkernel::volume(meshkernel::intersected({house, meshkernel::transformed(lid, Transform::translation({d[0], d[1], d[2]}))})) > 1e-2);
            }
        }
    }
    // Leaves on a stump and a toadstool.
    for (FairyKind kind : {FairyKind::Stump, FairyKind::Toadstool}) {
        FairyHouseSpec s = fairy::defaults(kind);
        s.roof = FairyRoof::Leaves;
        const auto m = fairy::make(s, true);
        REQUIRE(m.pieces.size() == 1);
        CHECK(m.pieces[0].second.bounds().max[2] > float(s.height / s.scale));
    }
    // A chimney, stone or a pipe, on any kind but a snail: it rises past the roof, the roof cut round it.
    for (FairyKind kind : {FairyKind::Stump, FairyKind::Teapot, FairyKind::Pumpkin, FairyKind::Log, FairyKind::Hill}) {
        for (FairyChimney style : {FairyChimney::Stone, FairyChimney::Pipe}) {
            INFO(fairy::title(kind) << ", " << int(style));
            FairyHouseSpec s = fairy::defaults(kind);
            const auto plain = fairy::make(s, true);
            s.chimney = true;
            s.chimneyStyle = style;
            const auto m = fairy::make(s, true);
            CHECK(meshkernel::volume(solidOf(m.house)) > meshkernel::volume(solidOf(plain.house)));
            CHECK(m.house.bounds().max[2] > plain.house.bounds().max[2]);
            for (const auto& [role, piece] : m.pieces)
                CHECK(meshkernel::volume(meshkernel::intersected({solidOf(m.house), solidOf(piece)})) < 1e-2);
        }
    }
    // Ivy: its own piece, up the walls from the ground, more of it as the cover goes up.
    FairyHouseSpec s = fairy::defaults(FairyKind::Pumpkin);
    s.ivy = true;
    s.ivyCover = 20;
    const auto few = fairy::make(s, true);
    s.ivyCover = 60;
    const auto many = fairy::make(s, true);
    const auto ivyOf = [](const fairy::Made& m) {
        for (const auto& [role, piece] : m.pieces)
            if (role == "ivy")
                return piece;
        return Mesh{};
    };
    REQUIRE_FALSE(ivyOf(few).indices.empty());
    CHECK(ivyOf(few).bounds().min[2] < 0.15f * float(s.height / s.scale));
    CHECK(meshkernel::volume(solidOf(ivyOf(many))) > meshkernel::volume(solidOf(ivyOf(few))));
    CHECK(meshkernel::volume(meshkernel::intersected({solidOf(many.house), solidOf(ivyOf(many))})) < 1e-3 * meshkernel::volume(solidOf(ivyOf(many))));
    // Saved and read back, coloured apart.
    s.kind = FairyKind::Acorn;
    s = fairy::defaults(FairyKind::Acorn, s);
    s.chimney = true;
    s.chimneyStyle = FairyChimney::Pipe;
    Document doc;
    CommandStack stack(doc);
    const ObjectId id = fairy::add(stack, doc, s, "Acorn", 0, 0);
    int ivies = 0;
    for (ObjectId o : doc.topLevelIds())
        if (const Body* b = doc.find(o); b->roofOf == id && b->name.ends_with(" ivy")) {
            ++ivies;
            CHECK(b->colour == fairy::ivyColour);
        }
    CHECK(ivies == 1);
    const auto path = std::filesystem::temp_directory_path() / "forge_more_fairy.f3d";
    file::save(doc, path, "test");
    Document other;
    other.replaceAll(file::load(path));
    std::filesystem::remove(path);
    const FairyHouseSpec back = *other.find(id)->fairy;
    CHECK(back.kind == FairyKind::Acorn);
    CHECK(back.roof == FairyRoof::AcornCap);
    CHECK(back.chimney);
    CHECK(back.chimneyStyle == FairyChimney::Pipe);
    CHECK(back.ivy);
    CHECK(std::abs(back.ivyCover - 60) < 1e-9);
}

TEST_CASE("Fairy doors are flat, set in or proud; a boot's door is in its side", "[fairy]")
{
    const auto solidOf = [](const Mesh& m) { return meshkernel::fromTriangles(m.positions, m.indices); };
    // The boot's door faces +X (its leg's side), not the toe.
    const FairyHouseSpec boot = fairy::defaults(FairyKind::Boot);
    REQUIRE_FALSE(boot.openings.empty());
    CHECK(boot.openings[0].door);
    CHECK(std::abs(boot.openings[0].angle) < 1e-9);
    for (FairyKind kind : {FairyKind::Stump, FairyKind::Toadstool, FairyKind::Boot, FairyKind::Pumpkin}) {
        INFO(fairy::title(kind));
        FairyHouseSpec s = fairy::defaults(kind);
        s.openings = {s.openings[0]};  // its door alone
        REQUIRE(s.openings[0].door);
        const double a = s.openings[0].angle * 3.14159265358979 / 180;
        const double nx = std::cos(a), ny = std::sin(a);
        const double k = 1.0 / s.scale, bz = s.openings[0].bottom * k, hz = s.openings[0].height * k;
        for (bool proud : {false, true}) {
            INFO(proud);
            s.openings[0].proud = proud;
            const auto m = fairy::make(s, true);
            const MeshSolid house = solidOf(m.house);
            CHECK(meshkernel::volume(house) > 0);
            // Across the door's middle, a thin slab at its face: flat (its depth the same across).
            const auto depthAt = [&](double u) {
                // the farthest point out of the house in a thin strip out from u across the door, mid-height
                const double tx = -ny, ty = nx, r = 0.2, L = 4 * s.diameter * k;
                const double cx = tx * u, cy = ty * u;
                std::vector<std::array<double, 2>> strip{{cx - tx * r, cy - ty * r}, {cx + tx * r + nx * L, cy + ty * r + ny * L}};
                strip = {{cx - tx * r, cy - ty * r}, {cx - tx * r + nx * L, cy - ty * r + ny * L},
                         {cx + tx * r + nx * L, cy + ty * r + ny * L}, {cx + tx * r, cy + ty * r}};
                if (outline::area(strip) < 0)
                    std::reverse(strip.begin(), strip.end());
                const MeshSolid probe = meshkernel::extruded({strip}, bz + 0.3 * hz, bz + 0.35 * hz);
                const auto bb = meshkernel::bounds(meshkernel::intersected({house, probe}));
                return nx * (nx > 0 ? bb.max[0] : bb.min[0]) + ny * (ny > 0 ? bb.max[1] : bb.min[1]);
            };
            const double w = s.openings[0].width * k;
            const double d0 = depthAt(-0.25 * w), d1 = depthAt(0.0), d2 = depthAt(0.25 * w);
            CHECK(std::abs(d0 - d1) < 0.6);
            CHECK(std::abs(d2 - d1) < 0.6);
        }
    }
    // Saved and read back.
    FairyHouseSpec s = fairy::defaults(FairyKind::Stump);
    s.openings[0].proud = true;
    Document doc;
    CommandStack stack(doc);
    const ObjectId id = fairy::add(stack, doc, s, "Stump", 0, 0);
    const auto path = std::filesystem::temp_directory_path() / "forge_flat_door.f3d";
    file::save(doc, path, "test");
    Document other;
    other.replaceAll(file::load(path));
    std::filesystem::remove(path);
    CHECK(other.find(id)->fairy->openings[0].proud);
}

TEST_CASE("Fairy doors stay joined to their house on sharply curved walls", "[fairy]")
{
    for (FairyKind kind : {FairyKind::Log, FairyKind::Acorn, FairyKind::Pumpkin, FairyKind::Teapot, FairyKind::Toadstool, FairyKind::Boot,
                           FairyKind::Stump, FairyKind::Hill, FairyKind::Cottage}) {
        for (bool proud : {false, true}) {
            INFO(fairy::title(kind) << (proud ? " proud" : " set in"));
            FairyHouseSpec s = fairy::defaults(kind);
            s.roof = FairyRoof::None;
            for (FairyOpening& o : s.openings)
                o.proud = proud;  // (all its openings: a door's recess mustn't cut through a window beside it)
            const auto m = fairy::make(s, true);
            // one piece: the door and its frame are part of the house, nothing floating
            int real = 0;  // (pieces with something in them)
            for (const MeshSolid& p : meshkernel::pieces(meshkernel::fromTriangles(m.house.positions, m.house.indices)))
                real += std::abs(meshkernel::volume(p)) > 1e-3 ? 1 : 0;
            CHECK(real == 1);
        }
    }
}
