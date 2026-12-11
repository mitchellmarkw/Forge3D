// SPDX-License-Identifier: GPL-3.0-or-later
// Slice 141: Scenery's Split to Fit — a scenery shape too big for the printer cut into
// keyed pieces that fit, its design kept inside them, one Undo putting it back.
#include "forge/core/Building.h"
#include "forge/core/CommandStack.h"
#include "forge/core/Document.h"
#include "forge/core/Layout.h"
#include "forge/core/PrintSplit.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>

using namespace forge;

TEST_CASE("Scenery shapes split to fit a small printer", "[scenery][fit]")
{
    Document doc;
    CommandStack stack(doc);
    BuildingSpec spec = building::defaults(WallMaterial::Brick);
    spec.scale = 48;
    const ObjectId house = building::add(stack, doc, spec, "Building 1", 0, 0);
    REQUIRE(doc.find(house));
    const Bounds box = doc.worldBounds(house);
    const std::array<double, 3> printer{0.6 * box.size()[0] + 10, 0.6 * box.size()[1] + 10, 250};
    KeyOptions keys;
    keys.diameter = 3;
    keys.length = 4;

    const FitPlan plan = planFitCuts(doc, house, printer, keys, false);
    REQUIRE(!plan.cuts.empty());
    CHECK(fitProblems(doc, house, plan, printer, keys).empty());
    const std::size_t before = doc.topLevelIds().size();
    stack.beginMacro("Split Building 1 to fit the printer");
    KeyedSplit made = splitAlong(stack, doc, house, plan.cuts, keys);
    // Its roof (its own shape) along the same lines, as Scenery does.
    ObjectId roof = kInvalidId;
    for (ObjectId id : doc.topLevelIds())
        if (doc.find(id)->roofOf == house)
            roof = id;
    REQUIRE(roof != kInvalidId);
    const KeyedSplit roofPieces = splitAlong(stack, doc, roof, plan.cuts, keys);
    CHECK(roofPieces.pieces.size() >= 2);
    made.pieces.insert(made.pieces.end(), roofPieces.pieces.begin(), roofPieces.pieces.end());
    LayoutOptions options;
    options.plate = printer;
    layOut(stack, doc, made.pieces, options);
    stack.endMacro();
    REQUIRE(made.pieces.size() >= 2);
    for (ObjectId p : made.pieces) {
        INFO(doc.find(p)->name);
        const auto s = doc.worldBounds(p).size();
        CHECK(s[0] <= printer[0] + 1e-3);
        CHECK(s[1] <= printer[1] + 1e-3);
        CHECK(s[2] <= printer[2] + 1e-3);
        CHECK(!doc.find(p)->building);  // a piece: not a building to change
    }
    CHECK(!doc.isTopLevel(house));
    CHECK(doc.find(house)->building);  // the design kept, inside the pieces

    stack.undo();  // one Undo: back in one piece, where it was
    CHECK(doc.isTopLevel(house));
    CHECK(doc.topLevelIds().size() == before);
    CHECK(doc.worldBounds(house).min == box.min);
}

// Slice 142: where the cuts go.
#include "forge/core/Boundary.h"
#include "forge/core/SceneryFit.h"
#include "forge/core/Terrain.h"

namespace {
bool crosses(const FitCut& c, const FitHints& h)
{
    for (const auto& [a, b] : h.avoid[std::size_t(c.axis)])
        if (c.position > a && c.position < b)
            return true;
    return false;
}
}  // namespace

TEST_CASE("Split to Fit cuts a building between its windows", "[scenery][fit]")
{
    Document doc;
    CommandStack stack(doc);
    BuildingSpec spec = building::defaults(WallMaterial::Brick);
    spec.scale = 35;
    spec.width = 16000;  // 457 mm long
    spec.openings.clear();
    for (int i = 0; i < 8; ++i) {  // a row of windows along the front, and the back
        for (int wall : {0, 2}) {
            BuildingOpening o;
            o.wall = wall;
            o.along = 1000.0 + i * 2000.0;
            o.width = 1200;
            spec.openings.push_back(o);
        }
    }
    const ObjectId house = building::add(stack, doc, spec, "Building 1", 0, 0);
    const FitHints hints = sceneryFitHints(doc, house);
    REQUIRE(hints.avoid[0].size() >= 8);
    const std::array<double, 3> printer{220, 220, 250};
    const FitPlan plan = planFitCuts(doc, house, printer, KeyOptions{}, false, hints);
    REQUIRE(!plan.cuts.empty());
    for (const FitCut& c : plan.cuts) {
        INFO("cut at " << c.position << " across " << c.axis);
        CHECK(!crosses(c, hints));
    }
    CHECK(fitProblems(doc, house, plan, printer, KeyOptions{}).empty());
}

TEST_CASE("Split to Fit cuts terrain into even tiles", "[scenery][fit]")
{
    Document doc;
    CommandStack stack(doc);
    TerrainSpec spec = terrain::defaults();
    spec.scale = 35;
    spec.width = 20000;  // 571 mm: three tiles across
    spec.depth = 12000;  // 343 mm: two deep
    const ObjectId ground = terrain::add(stack, doc, spec, "Terrain 1", 0, 0);
    const FitHints hints = sceneryFitHints(doc, ground);
    CHECK(hints.even);
    const Bounds box = doc.worldBounds(ground);
    const FitPlan plan = planFitCuts(doc, ground, {220, 220, 250}, KeyOptions{}, false, hints);
    for (int axis : {0, 1}) {
        std::vector<double> at{box.min[std::size_t(axis)]};
        for (const FitCut& c : plan.cuts)
            if (c.axis == axis) {
                CHECK(c.tilt == 0.0);
                at.push_back(c.position);
            }
        at.push_back(box.max[std::size_t(axis)]);
        std::sort(at.begin(), at.end());
        REQUIRE(at.size() >= 3);
        const double even = (at.back() - at.front()) / double(at.size() - 1);
        for (std::size_t i = 1; i < at.size(); ++i)
            CHECK(std::abs(at[i] - at[i - 1] - even) < 1.0);
    }
}

TEST_CASE("Split to Fit keeps a wall's gateway whole", "[scenery][fit]")
{
    Document doc;
    CommandStack stack(doc);
    BoundarySpec spec = boundary::defaults(BoundaryKind::Wall);
    spec.points = {{0, 0}, {17500, 0}};  // real mm: 500 model mm at 1:35
    BoundaryGate g;
    g.segment = 0;
    g.along = 250 * spec.scale;  // right in the middle, where an even cut would go
    g.gate.kind = OpeningKind::Gateway;
    g.gate.width = 3000;
    g.gate.height = 3500;
    spec.gates = {g};
    const ObjectId wall = boundary::add(stack, doc, spec, "Wall 1", 0, 0);
    const FitHints hints = sceneryFitHints(doc, wall);
    REQUIRE(hints.avoid[0].size() == 1);
    const Bounds box = doc.worldBounds(wall);
    CHECK(hints.avoid[0][0][0] > box.min[0]);
    CHECK(hints.avoid[0][0][1] < box.max[0]);
    const FitPlan plan = planFitCuts(doc, wall, {350, 350, 250}, KeyOptions{}, false, hints);
    REQUIRE(plan.cuts.size() == 1);
    CHECK(!crosses(plan.cuts[0], hints));
}

// Slice 143: wall panels.
#include "forge/core/BuildingPanels.h"
#include "forge/core/MeshKernel.h"

TEST_CASE("A building comes apart as flat wall panels", "[scenery][panels]")
{
    Document doc;
    CommandStack stack(doc);
    BuildingSpec spec = building::defaults(WallMaterial::Brick);
    spec.scale = 35;
    spec.roofSeparate = true;
    const ObjectId house = building::add(stack, doc, spec, "Building 1", 0, 0);
    const double before = meshkernel::volume(doc.meshSolid(house));
    const std::size_t count = doc.topLevelIds().size();

    stack.beginMacro("Lay Building 1 flat as panels");
    const building::PanelsMade made = building::layFlat(stack, doc, house);
    stack.endMacro();
    REQUIRE(made.panels.size() == 4);  // front, right, back, left
    double after = 0;
    const double T = spec.wallThickness / spec.scale;
    for (ObjectId id : made.panels) {
        const Body* b = doc.find(id);
        REQUIRE(b);
        INFO(b->name);
        const MeshSolid solid = doc.meshSolid(id);
        CHECK(meshkernel::pieces(solid).size() == 1);
        after += meshkernel::volume(solid);
        // Lying flat: as thick as the wall (and its bricks' faces), on the plate.
        const Bounds box = doc.worldBounds(id);
        CHECK(box.min[2] == Catch::Approx(0.0).margin(1e-3));
        CHECK(box.size()[2] < T + 1.0);
        CHECK(box.size()[2] > T - 0.5);
    }
    if (made.rest != kInvalidId) {
        after += meshkernel::volume(doc.meshSolid(made.rest));
    }
    CHECK(after == Catch::Approx(before).epsilon(0.01));  // nothing lost
    CHECK(!doc.find(house));

    stack.undo();
    CHECK(doc.find(house));
    CHECK(doc.topLevelIds().size() == count);
}

TEST_CASE("Wall panels: towers and the inside stay whole; logs and curves can't", "[scenery][panels]")
{
    BuildingSpec spec = building::defaults(WallMaterial::Stone);
    spec.scale = 48;
    spec.width = 12000;
    spec.depth = 10000;
    spec.shape = BuildingShape::L;
    spec.towers.push_back(building::tower(spec, TowerShape::Round, -spec.width / 2, -spec.depth / 2));
    spec.floor = true;
    const building::Made made = building::make(spec);
    const building::Panels p = building::panels(spec, meshkernel::fromTriangles(made.walls.positions, made.walls.indices));
    CHECK(p.panels.size() == 6);  // an L's six walls
    CHECK(!p.rest.indices.empty());  // the tower and floor
    for (const building::Panel& panel : p.panels)
        CHECK(!panel.name.empty());

    CHECK(!building::panelProblem(building::defaults(WallMaterial::Logs)).empty());
    BuildingSpec drawn = building::defaults(WallMaterial::Brick);
    drawn = building::withOutline(drawn, {{-3000, -2000, 0}, {3000, -2000, 0.4}, {3000, 2000, 0}, {-3000, 2000, 0}});
    CHECK(!building::panelProblem(drawn).empty());
    CHECK(building::panelProblem(building::defaults(WallMaterial::Brick)).empty());
}

// Slice 144: terrain tiles that join.
static double kPiApprox() { return 3.14159265358979; }
TEST_CASE("Terrain tiles join with clips or magnets", "[scenery][terrain][join]")
{
    TerrainSpec s = terrain::defaults();
    s.scale = 35;
    s.width = 152.4 * 35;  // a 6-inch tile
    s.depth = 152.4 * 35;
    s.hillHeight = 300;
    s.join = TerrainJoin::Clips;
    s.joinSpacing = 50.8;
    const auto spots = terrain::joinSpots(s);
    REQUIRE(spots.size() == 12);  // three a side
    // The front's and the back's line up (two tiles one behind the other, either way round).
    std::vector<double> front, back;
    for (const auto& p : spots) {
        if (p.outY < -0.5)
            front.push_back(p.x);
        if (p.outY > 0.5)
            back.push_back(p.x);
    }
    std::sort(front.begin(), front.end());
    std::sort(back.begin(), back.end());
    REQUIRE(front.size() == back.size());
    for (std::size_t i = 0; i < front.size(); ++i)
        CHECK(front[i] == Catch::Approx(back[i]));
    CHECK(front[1] == Catch::Approx(0.0).margin(1e-9));  // the middle one in the middle

    TerrainSpec plain = s;
    plain.join = TerrainJoin::None;
    const auto vol = [](const Mesh& m) { return meshkernel::volume(meshkernel::fromTriangles(m.positions, m.indices)); };
    const double whole = vol(terrain::make(plain, true));
    const double slotted = vol(terrain::make(s, true));
    // Twelve half dog-bones taken out of the underside.
    // (its round end, and its neck from the edge to where it meets the round end)
    const double r = terrain::kClipEnd, w = terrain::kClipNeck / 2;
    const double half = (kPiApprox() * r * r + 2 * w * (terrain::kClipReach - std::sqrt(r * r - w * w))) * terrain::kClipDepth;
    CHECK(whole - slotted == Catch::Approx(12 * half).epsilon(0.1));

    s.join = TerrainJoin::Magnets;
    const double holed = vol(terrain::make(s, true));
    CHECK(whole - holed == Catch::Approx(12 * kPiApprox() * 3.1 * 3.1 * 2.2).epsilon(0.1));

    // Clips: whole dog-bones, a little smaller, as many as asked.
    const Mesh c = terrain::clips(6);
    CHECK(meshkernel::pieces(meshkernel::fromTriangles(c.positions, c.indices)).size() == 6);

    // Not on a round base, a bevel, or without level edges; nor on a base too thin.
    TerrainSpec bad = s;
    bad.base = TerrainBase::Round;
    CHECK_THROWS(terrain::check(bad));
    bad = s;
    bad.levelEdges = false;
    CHECK_THROWS(terrain::check(bad));
    bad = s;
    bad.join = TerrainJoin::Clips;
    bad.baseThickness = 2.5;
    CHECK_THROWS(terrain::check(bad));
}

#include "forge/core/FileFormat.h"

#include <filesystem>

TEST_CASE("A joining tile's settings are saved", "[scenery][terrain][join]")
{
    Document doc;
    CommandStack stack(doc);
    TerrainSpec s = terrain::defaults();
    s.width = s.depth = 101.6 * s.scale;
    s.join = TerrainJoin::Magnets;
    s.joinSpacing = 25.4;
    s.magnetDiameter = 8;
    s.magnetDepth = 1.5;
    s.texture = GroundTexture::Cobbles;
    s.textureSize = 160;
    terrain::add(stack, doc, s, "Tile", 0, 0);
    TerrainSpec hex = terrain::baseFor(35, TerrainBase::Hexagon, 30, 26);
    hex.magnetUnder = true;
    terrain::add(stack, doc, hex, "Base", 50, 0);
    TerrainSpec tech = terrain::techTile(35);
    TerrainFeature crate = terrain::feature(tech, TerrainFeatureKind::Crate, 300, 200);
    crate.angle = 30;
    tech.features = {crate};
    terrain::add(stack, doc, tech, "Tech Tile", -200, 0);
    const auto path = std::filesystem::temp_directory_path() / "forge_tile_join.f3d";
    file::save(doc, path, "test");
    const auto bodies = file::load(path);
    std::filesystem::remove(path);
    REQUIRE(bodies.size() == 3);
    REQUIRE(bodies[2].terrain);
    CHECK(bodies[2].terrain->texture == GroundTexture::DeckPlates);
    REQUIRE(bodies[2].terrain->features.size() == 1);
    CHECK(bodies[2].terrain->features[0].kind == TerrainFeatureKind::Crate);
    CHECK(bodies[2].terrain->features[0].angle == 30);
    REQUIRE(bodies[1].terrain);
    CHECK(bodies[1].terrain->base == TerrainBase::Hexagon);
    CHECK(bodies[1].terrain->magnetUnder);
    CHECK(bodies[1].terrain->texture == GroundTexture::Grass);
    REQUIRE(bodies[0].terrain);
    CHECK(bodies[0].terrain->join == TerrainJoin::Magnets);
    CHECK(bodies[0].terrain->joinSpacing == 25.4);
    CHECK(bodies[0].terrain->magnetDiameter == 8);
    CHECK(bodies[0].terrain->magnetDepth == 1.5);
    CHECK(bodies[0].terrain->texture == GroundTexture::Cobbles);
    CHECK(bodies[0].terrain->textureSize == 160);
}

// Slice 145: bases and ground textures.
TEST_CASE("Figure bases: hexagons, textures, a magnet underneath", "[scenery][terrain][base]")
{
    // A 25 mm hexagon (across its flats), grassed, a 5 x 2 mm magnet underneath.
    TerrainSpec hex = terrain::baseFor(56, TerrainBase::Hexagon, 25 * 2 / std::sqrt(3.0), 25);
    hex.magnetUnder = true;
    hex.magnetDiameter = 5;
    hex.magnetDepth = 2;
    const Mesh m = terrain::make(hex, true);
    const MeshSolid solid = meshkernel::fromTriangles(m.positions, m.indices);
    const Bounds box = meshkernel::bounds(solid);
    CHECK(box.size()[0] == Catch::Approx(25 * 2 / std::sqrt(3.0)).margin(0.3));
    CHECK(box.size()[1] == Catch::Approx(25).margin(0.3));
    // The magnet's hole: nothing at the middle from the underside up to its depth.
    const MeshSolid probe = meshkernel::extruded({{{-1, -1}, {1, -1}, {1, 1}, {-1, 1}}}, 0.1, 2.0);
    CHECK(meshkernel::volume(meshkernel::intersected({solid, probe})) < 0.01);

    // Each texture makes a rougher top than plain ground, and still one piece.
    TerrainSpec plain = terrain::baseFor(56, TerrainBase::Round, 40, 40);
    plain.texture = GroundTexture::None;
    const auto area = [](const Mesh& mm) {
        double a = 0;
        for (std::size_t i = 0; i + 2 < mm.indices.size(); i += 3) {
            const auto p = [&](std::uint32_t j) {
                return Vec3{mm.positions[3 * j], mm.positions[3 * j + 1], mm.positions[3 * j + 2]};
            };
            const Vec3 A = p(mm.indices[i]), B = p(mm.indices[i + 1]), C = p(mm.indices[i + 2]);
            const Vec3 u{B[0] - A[0], B[1] - A[1], B[2] - A[2]}, v{C[0] - A[0], C[1] - A[1], C[2] - A[2]};
            a += 0.5 * std::sqrt(std::pow(u[1] * v[2] - u[2] * v[1], 2) + std::pow(u[2] * v[0] - u[0] * v[2], 2) +
                                 std::pow(u[0] * v[1] - u[1] * v[0], 2));
        }
        return a;
    };
    const double flat = area(terrain::make(plain, true));
    for (GroundTexture t : {GroundTexture::Grass, GroundTexture::Gravel, GroundTexture::Cobbles, GroundTexture::Flagstones,
                            GroundTexture::Mud}) {
        TerrainSpec s = plain;
        s.texture = t;
        s.textureSize = std::max(terrain::textureSize(t), 3.5 * s.smallest * s.scale);
        INFO(terrain::title(t));
        const Mesh made = terrain::make(s, true);
        CHECK(area(made) > flat * 1.01);
        int real = 0;  // (pieces, not specks from rounding)
        for (const MeshSolid& p : meshkernel::pieces(meshkernel::fromTriangles(made.positions, made.indices)))
            real += meshkernel::volume(p) > 0.5 ? 1 : 0;
        CHECK(real == 1);
    }

    // Too fine to print, or a magnet too big: refused.
    TerrainSpec fine = plain;
    fine.texture = GroundTexture::Gravel;
    fine.textureSize = 20;
    CHECK_THROWS(terrain::check(fine));
    TerrainSpec big = hex;
    big.magnetDiameter = 20;
    big.depth = 20 * big.scale;
    CHECK_THROWS(terrain::check(big));
}

// Slice 146: bases that join.
TEST_CASE("Square and hexagon bases join too", "[scenery][terrain][join]")
{
    // A 25 mm square base: one clip slot in the middle of each side.
    TerrainSpec sq = terrain::baseFor(56, TerrainBase::Rectangle, 25, 25);
    sq.edge = TerrainEdge::Plain;
    sq.levelEdges = true;
    sq.join = TerrainJoin::Clips;
    CHECK_NOTHROW(terrain::check(sq));
    const auto spots = terrain::joinSpots(sq);
    REQUIRE(spots.size() == 4);
    for (const auto& p : spots)
        CHECK(std::abs(p.x * p.outY - p.y * p.outX) < 1e-9);  // each in its side's middle

    // A 40 mm hexagon (across its flats): one on each of its six sides, facing out of it.
    TerrainSpec hex = terrain::baseFor(56, TerrainBase::Hexagon, 40 * 2 / std::sqrt(3.0), 40);
    hex.edge = TerrainEdge::Plain;
    hex.levelEdges = true;
    hex.join = TerrainJoin::Magnets;
    CHECK_NOTHROW(terrain::check(hex));
    const auto six = terrain::joinSpots(hex);
    REQUIRE(six.size() == 6);
    for (const auto& p : six) {
        CHECK(std::hypot(p.outX, p.outY) == Catch::Approx(1.0));
        CHECK(std::hypot(p.x, p.y) == Catch::Approx(20.0).margin(0.01));  // a regular hexagon's sides are 20 from its middle
    }
    const Mesh m = terrain::make(hex, true);
    CHECK(!m.indices.empty());

    // Not round, nor bevelled; nor too small for the slots.
    TerrainSpec round = sq;
    round.base = TerrainBase::Round;
    CHECK_THROWS(terrain::check(round));
    TerrainSpec bevelled = sq;
    bevelled.edge = TerrainEdge::Bevelled;
    CHECK_THROWS(terrain::check(bevelled));
    TerrainSpec tiny = terrain::baseFor(56, TerrainBase::Rectangle, 15, 15);
    tiny.edge = TerrainEdge::Plain;
    tiny.levelEdges = true;
    tiny.join = TerrainJoin::Clips;
    CHECK_THROWS(terrain::check(tiny));
}

// Slice 147: rivers, trenches, shell holes.
TEST_CASE("Rivers hold level water; trenches are deep; shell holes are sharp", "[scenery][terrain][water]")
{
    TerrainSpec s = terrain::defaults();
    s.scale = 56;
    s.width = 200 * 56.0;
    s.depth = 150 * 56.0;
    s.hillHeight = 0;
    s.roughness = 0.1;
    s.baseThickness = 24;  // deep enough for a trench (1100 mm at 1:56: about 20 mm)
    const double k = 1.0 / s.scale;
    TerrainFeature river = terrain::feature(s, TerrainFeatureKind::River, -6000, -3000, 6000, -3000);
    TerrainFeature trench = terrain::feature(s, TerrainFeatureKind::Trench, -6000, 2500, 6000, 2500);
    s.features = {river, trench};
    CHECK(isLine(TerrainFeatureKind::River));
    CHECK(isLine(TerrainFeatureKind::Trench));
    CHECK(!isLine(TerrainFeatureKind::ShellHole));

    const double plain = terrain::heightAt(s, 3000, 0);
    // The water: level along the river, below the banks.
    const double w1 = terrain::heightAt(s, -4000, -3000), w2 = terrain::heightAt(s, 4000, -3000);
    CHECK(std::abs(w1 - w2) < 0.3);  // (ripples)
    CHECK(w1 < plain - 0.5 * river.depth * k * 0.6);
    // For resin: the channel's open, lower than the water was.
    TerrainSpec resin = s;
    resin.waterForResin = true;
    CHECK(terrain::heightAt(resin, 0, -3000) < w1 - 0.1);
    // The trench: its bottom well down; its parapet above the ground beside it.
    const double bottom = terrain::heightAt(s, 0, 2500);
    CHECK(bottom < plain - 0.8 * trench.depth * k);
    double lip = 0;
    for (double off = 500; off < 1600; off += 50)
        lip = std::max(lip, terrain::heightAt(s, 0, 2500 + off));
    CHECK(lip > plain + 0.15 * trench.depth * k);

    // A shell hole: deeper in the middle than a crater the same size, its rim up.
    TerrainSpec hole = s;
    hole.features = {terrain::feature(s, TerrainFeatureKind::ShellHole, 0, 0)};
    const TerrainFeature& h = hole.features[0];
    CHECK(terrain::heightAt(hole, 0, 0) < plain - 0.9 * h.depth * k);
    double rim = 0;
    for (double a = 0; a < 6.28; a += 0.2)
        for (double r = 0.8 * h.size / 2; r < 1.3 * h.size / 2; r += 20)
            rim = std::max(rim, terrain::heightAt(hole, r * std::cos(a), r * std::sin(a)));
    CHECK(rim > plain + 0.1 * h.depth * k);

    // Made, and scattered.
    CHECK(!terrain::make(s, true).indices.empty());
    TerrainSpec field = s;
    field.features.clear();
    terrain::scatter(field, 0, 0, 0, 5, 30);
    CHECK(field.features.size() == 30);
    CHECK(field.features[0].kind == TerrainFeatureKind::ShellHole);
}

// Slice 148: tech tiles.
TEST_CASE("Tech tiles: plated, with parts standing on them", "[scenery][terrain][tech]")
{
    TerrainSpec s = terrain::techTile(56);
    CHECK(isTech(s.texture));
    CHECK_NOTHROW(terrain::check(s));
    const auto vol = [](const Mesh& m) { return meshkernel::volume(meshkernel::fromTriangles(m.positions, m.indices)); };
    const double plain = vol(terrain::make(s, true));
    // Each part adds its own bulk, standing on the plates, and stays joined to the tile.
    for (TerrainFeatureKind kind : {TerrainFeatureKind::Crate, TerrainFeatureKind::Vent, TerrainFeatureKind::Hatch,
                                    TerrainFeatureKind::Console, TerrainFeatureKind::Pylon, TerrainFeatureKind::Pipe}) {
        TerrainSpec t = s;
        TerrainFeature f = isLine(kind) ? terrain::feature(t, kind, -2000, 0, 2000, 500) : terrain::feature(t, kind, 500, -300);
        f.angle = 30;
        t.features = {f};
        INFO(terrain::title(kind));
        CHECK(isPart(kind));
        const Mesh m = terrain::make(t, true);
        CHECK(vol(m) > plain + 1.0);
        int real = 0;
        for (const MeshSolid& p : meshkernel::pieces(meshkernel::fromTriangles(m.positions, m.indices)))
            real += meshkernel::volume(p) > 0.5 ? 1 : 0;
        CHECK(real == 1);
    }
    // The console: low at the front, high at the back.
    {
        TerrainSpec t = s;
        t.features = {terrain::feature(t, TerrainFeatureKind::Console, 0, 0)};
        const Mesh m = terrain::make(t, true);
        const MeshSolid solid = meshkernel::fromTriangles(m.positions, m.indices);
        const double k = 1.0 / t.scale, S = t.features[0].size * k, H = t.features[0].depth * k;
        const auto probe = [&](double y) {
            return meshkernel::volume(meshkernel::intersected(
                {solid, meshkernel::extruded({{{-0.1, y - 0.1}, {0.1, y - 0.1}, {0.1, y + 0.1}, {-0.1, y + 0.1}}}, 4.0 + 0.85 * H, 4.0 + 0.95 * H)}));
        };
        CHECK(probe(0.25 * 0.6 * S) > 0.001);   // at the back, it reaches up there
        CHECK(probe(-0.25 * 0.6 * S) < 1e-6);   // at the front, it doesn't
    }
    // Each tech surface differs from plain plates.
    for (GroundTexture g : {GroundTexture::TreadPlate, GroundTexture::Grating}) {
        TerrainSpec t = s;
        t.texture = g;
        t.textureSize = std::max(terrain::textureSize(g), 3.5 * t.smallest * t.scale);
        CHECK(!terrain::make(t, true).indices.empty());
    }
    // Scattered.
    TerrainSpec field = s;
    terrain::scatter(field, 0, 0, 0, 9, 0, 12);
    CHECK(field.features.size() == 12);
    for (const TerrainFeature& f : field.features)
        CHECK(isPart(f.kind));
}

// Slice 170: shapes set on terrain; level pads.
TEST_CASE("Set on terrain: a building on a level pad, a rock on the lowest ground under it", "[scenery][terrain][seat]")
{
    TerrainSpec s = terrain::defaults();
    s.width = 12000;
    s.depth = 9000;
    s.hillHeight = 1500;
    const double k = 1.0 / s.scale;
    CHECK(!isLine(TerrainFeatureKind::Pad));
    CHECK(!isPart(TerrainFeatureKind::Pad));
    CHECK(terrain::title(TerrainFeatureKind::Pad) == std::string("Level pad"));
    // A building's footprint (model mm in the terrain's frame), 4 m x 3 m, turned 30 degrees.
    const double a = 30.0 * 3.14159265358979 / 180.0;
    std::vector<std::array<double, 2>> foot;
    for (double u = -2000; u <= 2000; u += 500)
        for (double v = -1500; v <= 1500; v += 500)
            foot.push_back({(1000 + u * std::cos(a) - v * std::sin(a)) * k, (500 + u * std::sin(a) + v * std::cos(a)) * k});
    const terrain::Seat seat = terrain::seat(s, foot, 30.0, true);
    REQUIRE(seat.spec.features.size() == 1);
    const TerrainFeature& pad = seat.spec.features[0];
    CHECK(pad.kind == TerrainFeatureKind::Pad);
    CHECK(pad.angle == 30.0);
    CHECK(std::abs(pad.x - 1000) < 1);
    CHECK(std::abs(pad.y - 500) < 1);
    CHECK(pad.size > 4000);
    CHECK(pad.depth > 3000);
    CHECK(pad.size < 5000);
    // Level under the whole footprint, at the height given.
    for (const auto& p : foot)
        CHECK(std::abs(terrain::heightAt(seat.spec, p[0] * s.scale, p[1] * s.scale) - seat.z) < 0.05);
    CHECK(std::abs(seat.z - terrain::padLevel(seat.spec, pad)) < 1e-9);
    // Set again (moved a little): the old pad goes, a new one comes.
    std::vector<std::array<double, 2>> moved = foot;
    for (auto& p : moved)
        p[0] += 300 * k;
    const terrain::Seat again = terrain::seat(seat.spec, moved, 30.0, true);
    REQUIRE(again.spec.features.size() == 1);
    CHECK(std::abs(again.spec.features[0].x - 1300) < 1);
    // A rock: no pad; on the lowest of the ground under it.
    const terrain::Seat rock = terrain::seat(s, foot, 0.0, false);
    CHECK(rock.spec.features.empty());
    double lo = 1e9;
    for (const auto& p : foot)
        lo = std::min(lo, terrain::heightAt(s, p[0] * s.scale, p[1] * s.scale));
    CHECK(std::abs(rock.z - lo) < 1e-9);
    // Made (one piece), saved and loaded.
    const Mesh m = terrain::make(seat.spec, true);
    int real = 0;
    for (const MeshSolid& p : meshkernel::pieces(meshkernel::fromTriangles(m.positions, m.indices)))
        real += meshkernel::volume(p) > 0.5 ? 1 : 0;
    CHECK(real == 1);
    Document doc;
    CommandStack stack(doc);
    terrain::add(stack, doc, seat.spec, "Padded", 0, 0);
    const auto file = std::filesystem::temp_directory_path() / "forge_pad.f3d";
    file::save(doc, file, "test");
    const auto bodies = file::load(file);
    std::filesystem::remove(file);
    REQUIRE(bodies.size() == 1);
    REQUIRE(bodies[0].terrain);
    REQUIRE(bodies[0].terrain->features.size() == 1);
    CHECK(bodies[0].terrain->features[0] == pad);
}

// Slice 175: a new road as wide as the piece allows (up to 7 m); its kerbs slope with it.
TEST_CASE("Roads: wide enough to start; kerbs follow a slope", "[scenery][terrain][roads]")
{
    TerrainSpec s = terrain::defaults();
    CHECK(terrain::feature(s, TerrainFeatureKind::Road, 0, 0, 1000, 0).size ==
          std::min(7000.0, 0.65 * std::min(s.width, s.depth)));
    s.width = 20000;
    s.depth = 16000;
    CHECK(terrain::feature(s, TerrainFeatureKind::Road, 0, 0, 1000, 0).size == 7000.0);
    s.width = 12000;
    s.depth = 9000;
    s.baseThickness = 6;
    s.hillHeight = 3000;
    const double k = 1.0 / s.scale;
    s.features = {terrain::feature(s, TerrainFeatureKind::Road, -6500, -1000, 6500, -1000)};
    const TerrainFeature& r = s.features[0];
    const Mesh m = terrain::make(s, true);
    const MeshSolid solid = meshkernel::fromTriangles(m.positions, m.indices);
    // Along the kerb's middle, its top (the highest point there) is the road's level there plus the kerb's
    // height, all the way along, not stepped.
    const double kerbV = (0.32 * r.size + 75.0) * k;  // (model mm out from the middle line)
    int checked = 0;
    for (double x = -5000; x <= 5000; x += 370) {
        const double mx = x * k, my = -1000 * k + kerbV;
        const MeshSolid there = meshkernel::intersected(
            {solid, meshkernel::extruded({{{mx - 0.3, my - 0.3}, {mx + 0.3, my - 0.3}, {mx + 0.3, my + 0.3}, {mx - 0.3, my + 0.3}}}, -1, 500)});
        if (meshkernel::isEmpty(there))
            continue;
        const double top = meshkernel::displayMesh(there).bounds().max[2];
        ++checked;
        INFO("x " << x << " top " << top << " road " << terrain::heightAt(s, x, -1000) << " at kerb " << terrain::heightAt(s, x, -1000 + kerbV / k));
        CHECK(std::abs(top - (terrain::heightAt(s, x, -1000) + r.depth * k)) < 1.6);  // (its stones straight between their ends)
    }
    CHECK(checked > 10);
}

// Slice 169: roads; paths' own surfaces and edging.
TEST_CASE("Roads: level across, kerbs and pavements, a centre line; paths laid with their own surface", "[scenery][terrain][roads]")
{
    TerrainSpec s = terrain::defaults();
    s.width = 12000;
    s.depth = 9000;
    s.baseThickness = 6;
    const double k = 1.0 / s.scale;
    CHECK(isLine(TerrainFeatureKind::Road));
    CHECK(!isPart(TerrainFeatureKind::Road));
    CHECK(terrain::title(TerrainFeatureKind::Road) == std::string("Road"));
    const auto vol = [](const Mesh& m) { return meshkernel::volume(meshkernel::fromTriangles(m.positions, m.indices)); };
    const auto pieces = [](const Mesh& m) {
        int real = 0;
        for (const MeshSolid& p : meshkernel::pieces(meshkernel::fromTriangles(m.positions, m.indices)))
            real += meshkernel::volume(p) > 0.5 ? 1 : 0;
        return real;
    };

    // A road across the hills, kerbs and pavements to start.
    TerrainSpec road = s;
    road.features = {terrain::feature(s, TerrainFeatureKind::Road, -5000, -1500, 5000, -500)};
    TerrainFeature& r = road.features[0];
    CHECK(r.edged);
    CHECK(r.surface == GroundTexture::None);
    CHECK(r.depth > 50);
    const double w = r.size;
    // Level across its carriageway, wherever along it; its pavements up at the kerbs' height.
    for (const double x : {-3000.0, 0.0, 3000.0}) {
        const double y = -1000 + x / 10;  // (on its middle line)
        const double mid = terrain::heightAt(road, x, y);
        CHECK(std::abs(terrain::heightAt(road, x, y + 0.2 * w) - mid) < 0.3);
        CHECK(std::abs(terrain::heightAt(road, x, y - 0.2 * w) - mid) < 0.3);
        const double pave = terrain::heightAt(road, x, y + 0.43 * w) - mid;
        CHECK(pave > 0.7 * r.depth * k);
        CHECK(pave < r.depth * k + 1.0);
    }
    const Mesh kerbed = terrain::make(road, true);
    CHECK(pieces(kerbed) == 1);
    // Without: the whole width's carriageway; no kerbs.
    TerrainSpec plain = road;
    plain.features[0].edged = false;
    CHECK(std::abs(terrain::heightAt(plain, 0, -1000 + 0.43 * w) - terrain::heightAt(plain, 0, -1000)) < 0.3);
    // Cobbled: the stones show (and no centre line).
    TerrainSpec cobbled = plain;
    cobbled.features[0].surface = GroundTexture::Cobbles;
    double lo = 1e9, hi = -1e9;
    for (double u = -500; u <= 500; u += 37)
        for (double v = -600; v <= 600; v += 41) {
            const double h = terrain::heightAt(cobbled, u, -1000 + u / 10 + v);
            lo = std::min(lo, h), hi = std::max(hi, h);
        }
    CHECK(hi - lo > 0.3 * 0.22 * terrain::textureSize(GroundTexture::Cobbles) * k);
    CHECK(pieces(terrain::make(cobbled, true)) == 1);

    // A path with flagstones and edging stones: laid along it; the edging adds stone.
    TerrainSpec path = s;
    path.features = {terrain::feature(s, TerrainFeatureKind::Path, -3000, 2000, 3000, 2000)};
    const double bare = vol(terrain::make(path, true));
    path.features[0].surface = GroundTexture::Flagstones;
    // (the slabs' rows run along it: across it, the joints come every row; along a row, fewer)
    const double before = terrain::heightAt(path, 0, 2000);
    path.features[0].edged = true;
    const Mesh edged = terrain::make(path, true);
    CHECK(vol(edged) > bare + 0.5);
    CHECK(pieces(edged) == 1);
    CHECK(std::abs(terrain::heightAt(path, 0, 2000) - before) < 1e-9);  // (the edging's a solid on it)

    // Saved and loaded.
    Document doc;
    CommandStack stack(doc);
    TerrainSpec both = s;
    both.features = {road.features[0], path.features[0], cobbled.features[0]};
    terrain::add(stack, doc, both, "Roads", 0, 0);
    const auto file = std::filesystem::temp_directory_path() / "forge_roads.f3d";
    file::save(doc, file, "test");
    const auto bodies = file::load(file);
    std::filesystem::remove(file);
    REQUIRE(bodies.size() == 1);
    REQUIRE(bodies[0].terrain);
    REQUIRE(bodies[0].terrain->features.size() == 3);
    CHECK(bodies[0].terrain->features[0] == road.features[0]);
    CHECK(bodies[0].terrain->features[1] == path.features[0]);
    CHECK(bodies[0].terrain->features[2] == cobbled.features[0]);
}

// Slice 168: a moat (its sides lined with stone) and a well.
TEST_CASE("Moats: level water, a flat bed, stone sides under a coping; wells stand up", "[scenery][terrain][castle]")
{
    TerrainSpec s = terrain::defaults();
    s.scale = 56;
    s.width = 200 * 56.0;
    s.depth = 150 * 56.0;
    s.hillHeight = 0;
    s.roughness = 0.1;
    s.baseThickness = 30;
    const double k = 1.0 / s.scale;
    CHECK(isLine(TerrainFeatureKind::Moat));
    CHECK(!isPart(TerrainFeatureKind::Moat));
    CHECK(isPart(TerrainFeatureKind::Well));
    CHECK(!isLine(TerrainFeatureKind::Well));
    CHECK(terrain::title(TerrainFeatureKind::Moat) == std::string("Moat"));
    CHECK(terrain::title(TerrainFeatureKind::Well) == std::string("Well"));
    const double plain = terrain::heightAt(s, 3000, 3000);
    const auto vol = [](const Mesh& m) { return meshkernel::volume(meshkernel::fromTriangles(m.positions, m.indices)); };
    const auto pieces = [](const Mesh& m) {
        int real = 0;
        for (const MeshSolid& p : meshkernel::pieces(meshkernel::fromTriangles(m.positions, m.indices)))
            real += meshkernel::volume(p) > 0.5 ? 1 : 0;
        return real;
    };
    const double bare = vol(terrain::make(s, true));

    // The moat, running off both ends of the piece.
    TerrainSpec moat = s;
    moat.features = {terrain::feature(s, TerrainFeatureKind::Moat, -6000, -2000, 6000, -2000)};
    const TerrainFeature& m = moat.features[0];
    CHECK(m.size > 2000);
    CHECK(m.depth > 1000);
    // Level water, well below the bank; a near-upright side (a little in from it, the bank's height).
    const double w1 = terrain::heightAt(moat, -3000, -2000), w2 = terrain::heightAt(moat, 3000, -2000);
    CHECK(std::abs(w1 - w2) < 0.3);
    CHECK(w1 < plain - 0.3 * m.depth * k);
    CHECK(terrain::heightAt(moat, 0, -2000 + 0.56 * m.size) > plain - 0.5);
    // Without water (for resin): the bed is flat across most of its width.
    TerrainSpec resin = moat;
    resin.waterForResin = true;
    const double bedMid = terrain::heightAt(resin, 0, -2000), bedSide = terrain::heightAt(resin, 0, -2000 + 0.4 * m.size);
    CHECK(bedMid < plain - 0.8 * m.depth * k);
    CHECK(std::abs(bedMid - bedSide) < 0.15 * m.depth * k);
    // Its lining adds stone, stays one piece, and stays within the base.
    const Mesh mm = terrain::make(moat, true);
    CHECK(pieces(mm) == 1);
    double lo = 1e9, hi = -1e9;
    for (std::size_t i = 0; i < mm.positions.size(); i += 3)
        lo = std::min<double>(lo, mm.positions[i]), hi = std::max<double>(hi, mm.positions[i]);
    CHECK(lo > -s.width / 2 * k - 0.01);
    CHECK(hi < s.width / 2 * k + 0.01);
    // (the lining: solid in a thin slice along the side, inside the cut)
    const auto slab = [&](const Mesh& mesh, double y) {
        return meshkernel::volume(meshkernel::intersected(
            {meshkernel::fromTriangles(mesh.positions, mesh.indices),
             meshkernel::extruded({{{-20, y - 0.6}, {20, y - 0.6}, {20, y + 0.6}, {-20, y + 0.6}}}, 0, 200)}));
    };
    CHECK(slab(mm, (-2000 + 0.47 * m.size) * k) > 0.0);

    // The well: on the ground, one piece with it, tall with its roof; turnable.
    TerrainSpec well = s;
    well.features = {terrain::feature(s, TerrainFeatureKind::Well, 1000, 1000)};
    well.features[0].angle = 30;
    const Mesh wm = terrain::make(well, true);
    CHECK(vol(wm) > bare + 1.0);
    CHECK(pieces(wm) == 1);
    double top = -1e9;
    for (std::size_t i = 2; i < wm.positions.size(); i += 3)
        top = std::max<double>(top, wm.positions[i]);
    CHECK(top > plain + (well.features[0].depth + 1500) * k);

    // Saved and loaded.
    Document doc;
    CommandStack stack(doc);
    TerrainSpec both = s;
    both.features = {moat.features[0], well.features[0]};
    terrain::add(stack, doc, both, "Castle Ground", 0, 0);
    const auto path = std::filesystem::temp_directory_path() / "forge_moat_well.f3d";
    file::save(doc, path, "test");
    const auto bodies = file::load(path);
    std::filesystem::remove(path);
    REQUIRE(bodies.size() == 1);
    REQUIRE(bodies[0].terrain);
    REQUIRE(bodies[0].terrain->features.size() == 2);
    CHECK(bodies[0].terrain->features[0].kind == TerrainFeatureKind::Moat);
    CHECK(bodies[0].terrain->features[1].kind == TerrainFeatureKind::Well);
    CHECK(bodies[0].terrain->features[1].angle == 30);
}

// Slice 149: curtain walls.
TEST_CASE("Curtain walls: towers at the corners, stairs, buttresses", "[scenery][castle]")
{
    BoundarySpec s = boundary::defaults(BoundaryKind::Wall);
    s.scale = 56;
    s.points = {{0, 0}, {20000, 0}, {20000, 15000}};
    s.height = 5000;
    s.thickness = 1500;
    s.battlements = true;
    const auto volOf = [](const BoundarySpec& b) {
        const Mesh m = boundary::make(b, true);
        return meshkernel::volume(meshkernel::fromTriangles(m.positions, m.indices));
    };
    const Mesh plainMesh = boundary::make(s, true);
    const Bounds plainBox = meshkernel::bounds(meshkernel::fromTriangles(plainMesh.positions, plainMesh.indices));
    const double plain = volOf(s);

    BoundarySpec towered = s;
    towered.towers = true;
    const Mesh tm = boundary::make(towered, true);
    const MeshSolid ts = meshkernel::fromTriangles(tm.positions, tm.indices);
    const Bounds tb = meshkernel::bounds(ts);
    CHECK(tb.max[2] > plainBox.max[2] + 0.8 * towered.towerRise / s.scale);  // they rise above it
    CHECK(tb.min[0] < -0.95 * boundary::towerAcross(towered) / 2 / s.scale);  // round its ends
    const auto count = [](const MeshSolid& m) {
        int n = 0;
        for (const MeshSolid& p : meshkernel::pieces(m))
            n += meshkernel::volume(p) > 1.0 ? 1 : 0;
        return n;
    };
    CHECK(count(ts) <= count(meshkernel::fromTriangles(plainMesh.positions, plainMesh.indices)));  // joined to the wall

    BoundarySpec stairs = s;
    stairs.stairs = true;
    CHECK(volOf(stairs) > plain + 10.0);
    BoundarySpec buttressed = s;
    buttressed.buttresses = true;
    const Mesh bm = boundary::make(buttressed, true);
    const Bounds bb = meshkernel::bounds(meshkernel::fromTriangles(bm.positions, bm.indices));
    CHECK(bb.min[1] < plainBox.min[1] - 0.3 * s.thickness / s.scale);  // standing out on the outside (the right: -Y)
    BoundarySpec left = buttressed;
    left.outsideLeft = true;
    const Mesh lm = boundary::make(left, true);
    const Bounds lb = meshkernel::bounds(meshkernel::fromTriangles(lm.positions, lm.indices));
    CHECK(lb.min[1] > bb.min[1] + 0.3 * s.thickness / s.scale);  // not on the right now
}

// Slice 150: keeps, machicolations and hoardings.
#include "forge/core/CastleTrim.h"

TEST_CASE("Machicolations and hoardings stand out round battlements; a keep", "[scenery][castle]")
{
    // A ring's edges face out of it.
    const auto edges = castle::ringEdges({{0, 0}, {10, 0}, {10, 10}, {0, 10}});
    REQUIRE(edges.size() == 4);
    CHECK(edges[0].out[1] == Catch::Approx(-1.0));

    BuildingSpec s = building::defaults(WallMaterial::Stone);
    s.scale = 56;
    s.battlements = true;
    s.roof = RoofKind::Flat;
    s.towers.push_back(building::tower(s, TowerShape::Round, -s.width / 2, -s.depth / 2));
    s.towers.back().top = TowerTop::Battlements;
    const auto boxOf = [](const BuildingSpec& b) {
        const building::Made m = building::make(b, true);
        return meshkernel::bounds(meshkernel::fromTriangles(m.walls.positions, m.walls.indices));
    };
    const auto volOf = [](const BuildingSpec& b) {
        const building::Made m = building::make(b, true);
        return meshkernel::volume(meshkernel::fromTriangles(m.walls.positions, m.walls.indices));
    };
    const Bounds plain = boxOf(s);
    const double plainVol = volOf(s);
    BuildingSpec mach = s;
    mach.gallery = Gallery::Machicolations;
    const Bounds mb = boxOf(mach);
    CHECK(mb.max[0] > plain.max[0] + 0.3 * 450 / s.scale);  // standing out
    CHECK(volOf(mach) > plainVol);
    BuildingSpec hoard = s;
    hoard.gallery = Gallery::Hoardings;
    const Bounds hb = boxOf(hoard);
    CHECK(hb.max[0] > mb.max[0]);       // further out
    CHECK(hb.max[2] > plain.max[2]);    // its roof over the parapet

    // A curtain wall's: on its outside only.
    BoundarySpec w = boundary::defaults(BoundaryKind::Wall);
    w.scale = 56;
    w.points = {{0, 0}, {15000, 0}};
    w.height = 5000;
    w.thickness = 1500;
    w.battlements = true;
    w.piers = false;
    const auto wallBox = [](const BoundarySpec& b) {
        const Mesh m = boundary::make(b, true);
        return meshkernel::bounds(meshkernel::fromTriangles(m.positions, m.indices));
    };
    const Bounds wp = wallBox(w);
    w.gallery = Gallery::Machicolations;
    const Bounds wm = wallBox(w);
    CHECK(wm.min[1] < wp.min[1] - 0.3 * 450 / w.scale);  // out on the right (its outside)
    CHECK(wm.max[1] == Catch::Approx(wp.max[1]).margin(0.05));  // not on its inside

    // A keep: square, towered at its corners, slit, a door, machicolated.
    const BuildingSpec k = building::keep(56);
    CHECK_NOTHROW(building::check(k));
    CHECK(k.towers.size() == 4);
    CHECK(k.gallery == Gallery::Machicolations);
    int slits = 0, doors = 0;
    for (const BuildingOpening& o : k.openings) {
        slits += o.kind == OpeningKind::ArrowSlit;
        doors += o.kind == OpeningKind::Door;
    }
    CHECK(slits == 11);
    CHECK(doors == 1);
    CHECK(!building::make(k, true).walls.indices.empty());
}

// Slice 151: hoardings' corners and roof posts; a keep's slits left open.
TEST_CASE("Hoardings meet at their corners and their roof is carried; slits stay open", "[scenery][castle]")
{
    castle::Sizes z;
    z.out = 10;
    z.walk = 50;
    z.parapet = 10;
    z.spacing = 15;
    z.smallest = 0.4;
    const MeshSolid h = castle::hoardings(castle::ringEdges({{0, 0}, {60, 0}, {60, 60}, {0, 60}}), z);
    std::vector<float> pos;
    std::vector<std::uint32_t> idx;
    meshkernel::triangles(h, pos, idx);
    // The highest point over (x, y): straight down onto the triangles.
    const auto topAt = [&](double x, double y) {
        double best = -1e9;
        for (std::size_t t = 0; t + 2 < idx.size(); t += 3) {
            const float* a = &pos[3 * idx[t]];
            const float* b = &pos[3 * idx[t + 1]];
            const float* c = &pos[3 * idx[t + 2]];
            const double d = (b[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (b[1] - a[1]);
            if (std::abs(d) < 1e-12)
                continue;
            const double u = ((x - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (y - a[1])) / d;
            const double v = ((b[0] - a[0]) * (y - a[1]) - (x - a[0]) * (b[1] - a[1])) / d;
            if (u < 0 || v < 0 || u + v > 1)
                continue;
            best = std::max(best, a[2] + u * (b[2] - a[2]) + v * (c[2] - a[2]));
        }
        return best;
    };
    // Hipped at its corners: 8 out from one side and 2 from the other, the roof's as low as 8
    // out (the old crossing slabs stood there as high as 2 out, along the other side).
    const double p = 10, over = 1.5, back = 5, top = z.walk + z.parapet + 1.2, rise = 0.55 * (p + over + back);
    const auto roofAt = [&](double w) { return top + rise * (p + over - w) / (p + over + back); };
    CHECK(topAt(-8, -2) == Catch::Approx(roofAt(8)).margin(0.05));
    CHECK(topAt(30, -2) == Catch::Approx(roofAt(2)).margin(0.05));  // (mid-side: as before)
    // Posts on the walk inside the parapet, up to the roof's high edge.
    bool post = false;
    for (std::size_t i = 0; i + 2 < pos.size(); i += 3)
        if (pos[i] > 2 && pos[i] < 58 && pos[i + 1] > 2 && pos[i + 1] < 58 && pos[i + 2] < z.walk + 0.1)
            post = true;
    CHECK(post);

    // A keep's slits, laid in stone between its square towers: open right through their mouths
    // (the wall's face was triangulated wrongly over them).
    const BuildingSpec k = building::keep(56);
    const Mesh w = building::make(k, false).walls;
    const double face = -k.depth / 2 / k.scale;
    int open = 0, slits = 0;
    for (const BuildingOpening& o : k.openings) {
        if (o.wall != 0 || o.kind != OpeningKind::ArrowSlit)
            continue;
        ++slits;
        const double zc = (o.bottom + o.height / 2) / k.scale, xc = 0;
        // Any triangle crossing the slit's middle within the wall's outer half?
        bool covered = false;
        for (std::size_t t = 0; t + 2 < w.indices.size() && !covered; t += 3) {
            const float* a = &w.positions[3 * w.indices[t]];
            const float* b = &w.positions[3 * w.indices[t + 1]];
            const float* c = &w.positions[3 * w.indices[t + 2]];
            const double y0 = std::min({a[1], b[1], c[1]}), y1 = std::max({a[1], b[1], c[1]});
            if (y1 < face - 1 || y0 > face + 4 || y1 - y0 > 1e-3)
                continue;  // only faces across the slit's mouth, upright facing out
            const auto side = [&](const float* p, const float* q) { return (q[0] - p[0]) * (zc - p[2]) - (q[2] - p[2]) * (xc - p[0]); };
            const double s0 = side(a, b), s1 = side(b, c), s2 = side(c, a);
            covered = (s0 > 0 && s1 > 0 && s2 > 0) || (s0 < 0 && s1 < 0 && s2 < 0);
        }
        open += !covered;
    }
    CHECK(slits == 2);
    CHECK(open == slits);
}

// Slice 152: timber framing and jettied storeys.
TEST_CASE("Timber framing: storeys, jetties, the roof and openings with them; saved", "[scenery][timber]")
{
    BuildingSpec s = building::timberHouse(56);
    CHECK_NOTHROW(building::check(s));
    CHECK(building::storeys(s) == 2);
    CHECK(building::jettied(s));
    CHECK(building::storeys(building::defaults(WallMaterial::Brick)) == 1);
    BuildingSpec bat = s;
    bat.battlements = true;
    CHECK_FALSE(building::jettied(bat));
    BuildingSpec bad = s;
    bad.jetty = 2000;
    CHECK_THROWS(building::check(bad));

    const double k = 1.0 / s.scale, tp = std::max({50.0 * k, 0.75 * s.smallest, 0.3});
    const building::Made m = building::make(s, false);
    const MeshSolid walls = meshkernel::fromTriangles(m.walls.positions, m.walls.indices);
    const Bounds wb = meshkernel::bounds(walls);
    // The upper storey jettied out over the front only, its timbers proud of it.
    // (windows' sills stand a little further out)
    const auto outBy = [&](double got, double want) { return got >= want - 0.01 && got <= want + 2.0; };
    CHECK(outBy(-wb.min[1], (s.depth / 2 + s.jetty) * k + tp));
    CHECK(wb.max[1] == Catch::Approx(s.depth / 2 * k + tp).margin(0.05));
    CHECK(outBy(wb.max[0], s.width / 2 * k + tp));  // (not jettied at the sides)
    // The roof over the top storey: out past it by its overhang at the front.
    const Bounds rb = meshkernel::bounds(meshkernel::fromTriangles(m.roof.positions, m.roof.indices));
    CHECK(rb.min[1] == Catch::Approx(-(s.depth / 2 + s.jetty + s.overhang) * k).margin(0.05));
    CHECK(rb.max[1] == Catch::Approx((s.depth / 2 + s.overhang) * k).margin(0.05));
    // Proud timbers: more than the plain walls.
    const double plain = meshkernel::volume(meshkernel::fromTriangles(building::make(s, true).walls.positions,
                                                                      building::make(s, true).walls.indices));
    CHECK(meshkernel::volume(walls) > plain + 1.0);

    // An upper window, on the jettied storey: cut through there (nothing across its middle).
    const BuildingOpening* up = nullptr;
    for (const BuildingOpening& o : s.openings)
        if (o.wall == 0 && o.bottom > s.storey)
            up = &o;
    REQUIRE(up);
    const building::Face f = building::face(s, 0);
    // (a quarter in from its middle: clear of its glazing bars)
    const double c = (up->along + up->width / 4) * k, zc = (up->bottom + up->height * 0.7) * k;
    const std::array<double, 3> mid{f.start[0] + f.along[0] * c, f.start[1] + f.along[1] * c, zc};
    bool covered = false;
    for (std::size_t t = 0; t + 2 < m.walls.indices.size() && !covered; t += 3) {
        const float* a = &m.walls.positions[3 * m.walls.indices[t]];
        const float* b = &m.walls.positions[3 * m.walls.indices[t + 1]];
        const float* d = &m.walls.positions[3 * m.walls.indices[t + 2]];
        const double y0 = std::min({a[1], b[1], d[1]}), y1 = std::max({a[1], b[1], d[1]});
        if (y1 - y0 > 1e-3 || y0 > mid[1] + 1)
            continue;  // faces across its mouth, facing front, out to the jetty
        const auto side = [&](const float* p, const float* q) { return (q[0] - p[0]) * (zc - p[2]) - (q[2] - p[2]) * (mid[0] - p[0]); };
        const double s0 = side(a, b), s1 = side(b, d), s2 = side(d, a);
        covered = (s0 > 0 && s1 > 0 && s2 > 0) || (s0 < 0 && s1 < 0 && s2 < 0);
    }
    CHECK_FALSE(covered);
    // Picked on the jettied face: the front wall, where it is.
    const auto spot = building::spotAt(s, {mid[0], mid[1] - 50, zc}, {0, 1, 0});
    REQUIRE(spot);
    CHECK(spot->wall == 0);
    CHECK(spot->along == Catch::Approx(up->along + up->width / 4).margin(1));
    CHECK(spot->up == Catch::Approx(up->bottom + up->height * 0.7).margin(1));

    // Every pattern, jettied all round on three storeys.
    for (TimberPattern p : {TimberPattern::Square, TimberPattern::Close, TimberPattern::Braced, TimberPattern::Crossed}) {
        BuildingSpec b = s;
        b.timberPattern = p;
        b.jettySides = JettySides::AllRound;
        b.height = 8100;
        const Bounds bb = meshkernel::bounds(meshkernel::fromTriangles(building::make(b, false).walls.positions,
                                                                       building::make(b, false).walls.indices));
        CHECK(outBy(bb.max[0], (b.width / 2 + 2 * b.jetty) * k + tp));
    }
    // Not laid flat as panels.
    CHECK_FALSE(building::panelProblem(s).empty());

    // Saved.
    Document doc;
    CommandStack stack(doc);
    s.timberPattern = TimberPattern::Crossed;
    s.timberSpacing = 900;
    s.jettySides = JettySides::FrontAndBack;
    building::add(stack, doc, s, "House", 0, 0);
    const auto path = std::filesystem::temp_directory_path() / "forge_timber.f3d";
    file::save(doc, path, "test");
    const auto bodies = file::load(path);
    std::filesystem::remove(path);
    REQUIRE_FALSE(bodies.empty());
    REQUIRE(bodies[0].building);
    const BuildingSpec& r = *bodies[0].building;
    CHECK(r.material == WallMaterial::Timbered);
    CHECK(r.timberPattern == TimberPattern::Crossed);
    CHECK(r.timberSpacing == 900);
    CHECK(r.jetty == s.jetty);
    CHECK(r.jettySides == JettySides::FrontAndBack);
    CHECK(r.storey == s.storey);
}

// Slice 153: framed gables, dormers, porches.
TEST_CASE("Framed gables, dormers and porches", "[scenery][timber][dormer]")
{
    BuildingSpec s = building::timberHouse(56);
    const double k = 1.0 / s.scale;
    const auto boundsOf = [](const Mesh& m) { return meshkernel::bounds(meshkernel::fromTriangles(m.positions, m.indices)); };
    const auto volumeOf = [](const Mesh& m) { return meshkernel::volume(meshkernel::fromTriangles(m.positions, m.indices)); };
    const building::Made plain = building::make(s, false);
    // The gable ends are framed walls: the walls go up into them.
    CHECK(boundsOf(plain.walls).max[2] > s.height * k + 10);
    CHECK(plain.notes.empty());

    // A dormer on the back slope (set back), one on the jettied front (on its line).
    BuildingSpec d = s;
    BuildingOpening back = building::openingAt(d, OpeningKind::Dormer, {2, 3500, 4000});
    CHECK(back.bottom == 300);
    d.openings.push_back(back);
    BuildingOpening front = back;
    front.wall = 0;
    front.along = 1500;
    front.bottom = 0;
    CHECK_FALSE(building::clashes(d, front));
    d.openings.push_back(building::keptIn(d, front));
    BuildingOpening near = back;
    near.along += 300;
    CHECK(building::clashes(d, near));  // (on another dormer)
    const building::Made dm = building::make(d, false);
    CHECK(dm.notes.empty());
    const Bounds pr = boundsOf(plain.roof), dr = boundsOf(dm.roof);
    CHECK(dr.max[2] == Catch::Approx(pr.max[2]).margin(0.01));  // under the ridge
    CHECK(volumeOf(dm.roof) > volumeOf(plain.roof) + 50);
    CHECK_FALSE(building::openingMarker(d, back).indices.empty());
    // Not on a gable end; too tall for a shallow roof: noted, left off.
    BuildingSpec bad = s;
    bad.openings.push_back(building::keptIn(bad, building::openingAt(bad, OpeningKind::Dormer, {1, 2500, 4000})));
    BuildingSpec flat = s;
    flat.pitch = 15;
    flat.openings.push_back(back);
    for (const BuildingSpec& b : {bad, flat}) {
        const building::Made m = building::make(b, false);
        REQUIRE(m.notes.size() == 1);
        CHECK(m.notes[0].find("dormer") != std::string::npos);
        BuildingSpec without = b;
        without.openings.pop_back();
        CHECK(volumeOf(m.roof) == Catch::Approx(volumeOf(building::make(without, false).roof)).epsilon(1e-6));
    }

    // Porches over a brick cottage's doors: gabled on posts out front; a hood.
    BuildingSpec c = building::defaults(WallMaterial::Brick);
    c.scale = 56;
    c.openings.clear();
    BuildingOpening door = building::openingAt(c, OpeningKind::Door, {0, 3000, 1000});
    const building::Made none = building::make(c, true);
    c.openings.push_back(door);
    c.openings[0].porch = PorchKind::Gabled;
    const Bounds gb = boundsOf(building::make(c, true).walls);
    CHECK(-gb.min[1] > c.depth / 2 * k + 1400 * k - 0.01);
    CHECK(gb.max[2] <= c.height * k + 1e-3);  // (under the eaves)
    c.openings[0].porch = PorchKind::Hood;
    const Bounds hb = boundsOf(building::make(c, true).walls);
    CHECK(-hb.min[1] > c.depth / 2 * k + 700 * k - 0.01);
    CHECK(-hb.min[1] < -gb.min[1]);
    (void)none;

    // Saved.
    Document doc;
    CommandStack stack(doc);
    d.openings[0].porch = PorchKind::None;
    for (BuildingOpening& o : d.openings)
        if (o.kind == OpeningKind::Door)
            o.porch = PorchKind::Hood;
    building::add(stack, doc, d, "House", 0, 0);
    const auto path = std::filesystem::temp_directory_path() / "forge_dormer.f3d";
    file::save(doc, path, "test");
    const auto bodies = file::load(path);
    std::filesystem::remove(path);
    REQUIRE_FALSE(bodies.empty());
    REQUIRE(bodies[0].building);
    CHECK(bodies[0].building->openings == d.openings);
}

// Slice 154: tiles, slates and corrugated metal.
#include "forge/core/RoofCover.h"
TEST_CASE("Roof coverings: tiles, slates, corrugated metal", "[scenery][roof]")
{
    const double k = 1.0 / 56, sm = 0.4;
    // Tiles' and slates' courses: proud at their feet, flush at their heads, down into the joints.
    for (RoofCovering c : {RoofCovering::Tiles, RoofCovering::Slates}) {
        const double g = c == RoofCovering::Tiles ? std::max(100 * k, 3 * sm) : std::max(200 * k, 4 * sm);
        const double w = c == RoofCovering::Tiles ? std::max(165 * k, 3 * sm) : std::max(250 * k, 4.5 * sm);
        const double foot = cover::relief(c, 2 * g + 1e-6, 0.5 * w, k, sm, 1, false);
        CHECK(foot > 0.15);
        CHECK(cover::relief(c, 3 * g - 1e-6, 0.5 * w, k, sm, 1, false) < 0.01);
        CHECK(cover::relief(c, 2 * g + 1e-6, 0.0, k, sm, 1, false) < 0.01);  // (a joint, this course)
        CHECK(cover::relief(c, 3 * g + 1e-6, 0.0, k, sm, 1, false) > 0.1);   // (staggered: not the next)
    }
    // Metal's waves across the slope.
    const double p = std::max(76 * k, 4 * sm);
    const double sheet = std::max(2400 * k, 25 * sm);
    CHECK(cover::relief(RoofCovering::Metal, sheet / 2, 0, k, sm, 1, false) < 0.01);
    CHECK(cover::relief(RoofCovering::Metal, sheet / 2, p / 2, k, sm, 1, false) > 0.3);
    CHECK_FALSE(cover::laid(RoofCovering::Plain));
    CHECK_FALSE(cover::laid(RoofCovering::Thatch));

    // On a building's gable and hip roofs, its towers' cones and a drawn outline's roof; saved.
    BuildingSpec b = building::defaults(WallMaterial::Brick);
    b.scale = 56;
    b.pitch = 40;
    BuildingTower t;
    t.top = TowerTop::Roof;
    t.size = 2500;
    t.height = 4500;
    t.x = b.width / 2;
    t.y = -b.depth / 2;
    b.towers = {t};
    const auto roofOf = [](const BuildingSpec& s) {
        const Mesh m = building::make(s, true).roof;
        return meshkernel::fromTriangles(m.positions, m.indices);
    };
    const MeshSolid plain = roofOf(b);
    for (RoofKind r : {RoofKind::Gable, RoofKind::Hip})
        for (RoofCovering c : {RoofCovering::Tiles, RoofCovering::Slates, RoofCovering::Metal}) {
            BuildingSpec s = b;
            s.roof = r;
            s.roofCovering = c;
            const building::Made m = building::make(s, false);
            const MeshSolid roof = meshkernel::fromTriangles(m.roof.positions, m.roof.indices);
            BuildingSpec flat = b;
            flat.roof = r;
            CHECK(meshkernel::volume(roof) > meshkernel::volume(roofOf(flat)));  // (the courses, the capping, on it)
            const Bounds rb = meshkernel::bounds(roof), pb = meshkernel::bounds(roofOf(flat));
            CHECK(rb.max[2] < pb.max[2] + 3.0);
            CHECK(rb.min[0] == Catch::Approx(pb.min[0]).margin(0.5));
        }
    (void)plain;
    BuildingSpec d = b;
    d.towers.clear();
    d = building::withShape(d, BuildingShape::Drawn);
    d.roof = RoofKind::Hip;
    d.roofCovering = RoofCovering::Slates;
    CHECK_FALSE(building::make(d, true).roof.indices.empty());

    Document doc;
    CommandStack stack(doc);
    BuildingSpec saved = b;
    saved.roofCovering = RoofCovering::Metal;
    building::add(stack, doc, saved, "Shed", 0, 0);
    const auto path = std::filesystem::temp_directory_path() / "forge_cover.f3d";
    file::save(doc, path, "test");
    const auto bodies = file::load(path);
    std::filesystem::remove(path);
    REQUIRE_FALSE(bodies.empty());
    REQUIRE(bodies[0].building);
    CHECK(bodies[0].building->roofCovering == RoofCovering::Metal);
}

// Slice 155: lean-to, sawtooth and dome roofs.
TEST_CASE("Lean-to, sawtooth and dome roofs", "[scenery][roof]")
{
    BuildingSpec b = building::defaults(WallMaterial::Brick);
    b.scale = 56;
    b.width = 8000;
    b.depth = 10000;
    b.height = 3500;
    const double k = 1.0 / b.scale, o = b.overhang * k, e = std::max(150.0 * k, 2 * b.smallest);
    const double top = b.height * k;
    const auto roofOf = [](const BuildingSpec& s, bool quick) {
        const Mesh m = building::make(s, quick).roof;
        return meshkernel::fromTriangles(m.positions, m.indices);
    };
    // A lean-to: low at the front, high at the back.
    BuildingSpec lean = b;
    lean.roof = RoofKind::LeanTo;
    lean.pitch = 20;
    const double t20 = std::tan(20 * 3.14159265358979 / 180);
    const Bounds lb = meshkernel::bounds(roofOf(lean, true));
    CHECK(lb.max[2] == Catch::Approx(top + e + (b.depth * k + 2 * o) * t20).margin(0.05));
    CHECK(lb.min[1] == Catch::Approx(-b.depth / 2 * k - o).margin(0.05));
    // A sawtooth: its teeth no higher than one tooth's rise; glazed in its uprights (the roof
    // less than the solid teeth).
    BuildingSpec saw = b;
    saw.roof = RoofKind::Sawtooth;
    saw.pitch = 25;
    const int n = std::max(2, int(std::lround(b.depth / 4500.0)));
    const double W = (b.depth * k + 2 * o) / n, t25 = std::tan(25 * 3.14159265358979 / 180);
    const MeshSolid sr = roofOf(saw, true);
    CHECK(meshkernel::bounds(sr).max[2] == Catch::Approx(top + e + W * t25).margin(0.05));
    const double solidTeeth = n * (2 * (b.width / 2 * k + o)) * (W * e + 0.5 * W * W * t25);
    CHECK(meshkernel::volume(sr) < solidTeeth - 1);
    CHECK(meshkernel::volume(sr) > 0.8 * solidTeeth);
    // A dome: half a sphere at 45°, on a flat roof, a finial on top.
    BuildingSpec dome = b;
    dome.roof = RoofKind::Dome;
    dome.pitch = 45;
    const double R = 0.92 * b.width / 2 * k;
    const Bounds db = meshkernel::bounds(roofOf(dome, true));
    CHECK(db.max[2] > top + e + R + 0.15 * R);
    CHECK(db.max[2] < top + e + R + 0.15 * R + 2 * 0.09 * R + 1);
    // Covered: each in metal, slates; thatch on a dome or sawtooth: plain, noted.
    for (RoofKind r : {RoofKind::LeanTo, RoofKind::Sawtooth, RoofKind::Dome}) {
        BuildingSpec c = b;
        c.width = 5000, c.depth = 4500;
        c.roof = r;
        c.pitch = r == RoofKind::Dome ? 45 : 20;
        c.roofCovering = RoofCovering::Slates;
        CHECK(meshkernel::volume(roofOf(c, false)) > 0);
        c.roofCovering = RoofCovering::Thatch;
        const building::Made m = building::make(c, true);
        const bool noted = std::any_of(m.notes.begin(), m.notes.end(), [](const std::string& t) { return t.find("Thatch") != std::string::npos; });
        CHECK(noted == (r != RoofKind::LeanTo));
    }
    // A drawn outline: a dome round its middle; a lean-to hipped, noted.
    BuildingSpec d = building::withShape(b, BuildingShape::Drawn);
    d.roof = RoofKind::Dome;
    CHECK(meshkernel::bounds(roofOf(d, true)).max[2] > top + e + 10);
    d.roof = RoofKind::LeanTo;
    CHECK_FALSE(building::make(d, true).notes.empty());

    // Saved.
    Document doc;
    CommandStack stack(doc);
    building::add(stack, doc, saw, "Works", 0, 0);
    const auto path = std::filesystem::temp_directory_path() / "forge_saw.f3d";
    file::save(doc, path, "test");
    const auto bodies = file::load(path);
    std::filesystem::remove(path);
    REQUIRE_FALSE(bodies.empty());
    REQUIRE(bodies[0].building);
    CHECK(bodies[0].building->roof == RoofKind::Sawtooth);
}

// Slice 156: ruins.
TEST_CASE("Ruins: broken tops, missing bricks, shell holes, rubble", "[scenery][ruin]")
{
    BuildingSpec b = building::defaults(WallMaterial::Brick);
    b.scale = 56;
    b.width = 6000;
    b.depth = 4000;
    b.height = 3000;
    b.rubble = false;
    const double k = 1.0 / b.scale;
    const auto wallsOf = [](const BuildingSpec& s) {
        const building::Made m = building::make(s, false);
        return std::pair{meshkernel::fromTriangles(m.walls.positions, m.walls.indices), m};
    };
    const auto [whole, wm] = wallsOf(b);
    CHECK_FALSE(building::ruined(b));
    // Broken down: lower in places (never under its foot's courses), less of it; no roof.
    BuildingSpec r = b;
    r.ruin = 70;
    CHECK(building::ruined(r));
    const auto [broken, bm] = wallsOf(r);
    CHECK(bm.roof.indices.empty());
    CHECK(meshkernel::volume(broken) < 0.95 * meshkernel::volume(whole));
    CHECK(meshkernel::bounds(broken).max[2] <= meshkernel::bounds(whole).max[2] + 1e-3);
    CHECK(meshkernel::bounds(broken).min[2] > -1e-3);
    // Every piece of it stands on the ground.
    for (const MeshSolid& p : meshkernel::pieces(broken))
        CHECK(meshkernel::bounds(p).min[2] < 0.05);
    // Bricks missing: less wall, the same height.
    BuildingSpec m = b;
    m.missing = 40;
    const auto [holey, hm] = wallsOf(m);
    CHECK(meshkernel::volume(holey) < meshkernel::volume(whole) - 1);
    CHECK(meshkernel::bounds(holey).max[2] == Catch::Approx(meshkernel::bounds(whole).max[2]).margin(1e-3));
    CHECK_FALSE(hm.roof.indices.empty());  // (not broken down: its roof's still on)
    // Shell holes: less wall again.
    BuildingSpec sh = b;
    sh.shellHoles = 4;
    CHECK(meshkernel::volume(wallsOf(sh).first) < meshkernel::volume(whole) - 10);
    // Rubble: heaps on the ground round it (out past the walls).
    BuildingSpec rb = r;
    rb.rubble = true;
    const auto [rubbled, rm] = wallsOf(rb);
    CHECK(meshkernel::volume(rubbled) > meshkernel::volume(broken));
    const Bounds a = meshkernel::bounds(rubbled), w = meshkernel::bounds(broken);
    CHECK((a.min[0] < w.min[0] - 0.5 || a.min[1] < w.min[1] - 0.5 || a.max[0] > w.max[0] + 0.5 || a.max[1] > w.max[1] + 0.5));
    CHECK(a.min[2] > -1e-3);
    // The same ruin each time (from its seed).
    CHECK(meshkernel::volume(wallsOf(r).first) == Catch::Approx(meshkernel::volume(broken)));
    BuildingSpec bad = r;
    bad.shellHoles = 40;
    CHECK_THROWS(building::check(bad));

    // Saved.
    Document doc;
    CommandStack stack(doc);
    BuildingSpec saved = r;
    saved.missing = 15;
    saved.shellHoles = 3;
    building::add(stack, doc, saved, "Ruin", 0, 0);
    const auto path = std::filesystem::temp_directory_path() / "forge_ruin.f3d";
    file::save(doc, path, "test");
    const auto bodies = file::load(path);
    std::filesystem::remove(path);
    REQUIRE_FALSE(bodies.empty());
    REQUIRE(bodies[0].building);
    CHECK(bodies[0].building->ruin == 70);
    CHECK(bodies[0].building->missing == 15);
    CHECK(bodies[0].building->shellHoles == 3);
    CHECK_FALSE(bodies[0].building->rubble);
    (void)k;
}

// Slice 157: towers broken across; walls' and fences' ruins.
TEST_CASE("Ruined towers break across; ruined walls and fences", "[scenery][ruin]")
{
    // A building's round tower: broken across, lower on one side than the other.
    BuildingSpec b = building::defaults(WallMaterial::Stone);
    b.scale = 35;
    b.width = 5000;
    b.depth = 4000;
    b.height = 3000;
    BuildingTower t;
    t.shape = TowerShape::Round;
    t.size = 2400;
    t.height = 6000;
    t.x = b.width / 2;
    t.y = -b.depth / 2;
    t.top = TowerTop::Flat;
    b.towers = {t};
    b.ruin = 60;
    b.rubble = false;
    const double k = 1.0 / b.scale, R = t.size / 2 * k, cx = t.x * k, cy = t.y * k;
    const Mesh m = building::make(b, false).walls;
    const MeshSolid walls = meshkernel::fromTriangles(m.positions, m.indices);
    double lo = 1e9, hi = -1e9;
    for (int q = 0; q < 8; ++q) {
        // (the tower's top in each of eight wedges round it, out past the walls)
        const double a0 = q * 3.14159265358979 / 4, a1 = a0 + 3.14159265358979 / 4;
        const std::vector<std::array<double, 2>> wedge{{cx, cy}, {cx + 2 * R * std::cos(a0), cy + 2 * R * std::sin(a0)},
                                                       {cx + 2 * R * std::cos(a1), cy + 2 * R * std::sin(a1)}};
        const MeshSolid part = meshkernel::intersected({walls, meshkernel::extruded({wedge}, b.height * k + 1, 1000)});
        if (meshkernel::isEmpty(part))
            continue;
        const double top = meshkernel::bounds(part).max[2];
        lo = std::min(lo, top), hi = std::max(hi, top);
    }
    REQUIRE(hi > lo);
    CHECK(hi < t.height * k);       // (broken down)
    CHECK(hi - lo > 0.1 * t.height * k);  // (across: lower one side)
    for (const MeshSolid& p : meshkernel::pieces(walls))
        CHECK(meshkernel::bounds(p).min[2] < 0.05);

    // A curtain wall with towers: broken down, bricks missing, holed, rubble at its foot.
    BoundarySpec w = boundary::defaults(BoundaryKind::Wall);
    w.scale = 56;
    w.points = {{0, 0}, {10000, 0}, {10000, 6000}};
    w.height = 4000;
    w.thickness = 1200;
    w.towers = true;
    const auto volumeOf = [](const BoundarySpec& s) {
        const Mesh mm = boundary::make(s, false, nullptr, nullptr);
        return meshkernel::fromTriangles(mm.positions, mm.indices);
    };
    const MeshSolid whole = volumeOf(w);
    BoundarySpec r = w;
    r.ruin = 60;
    r.missing = 15;
    r.shellHoles = 3;
    r.rubble = false;
    const MeshSolid ruin = volumeOf(r);
    CHECK(meshkernel::volume(ruin) < 0.9 * meshkernel::volume(whole));
    for (const MeshSolid& p : meshkernel::pieces(ruin))
        CHECK(meshkernel::bounds(p).min[2] < 0.05);
    r.rubble = true;
    const Bounds rb = meshkernel::bounds(volumeOf(r)), wb = meshkernel::bounds(whole);
    CHECK((rb.min[1] < wb.min[1] - 0.5 || rb.max[0] > wb.max[0] + 0.5 || rb.max[1] > wb.max[1] + 0.5 || rb.min[0] < wb.min[0] - 0.5));
    BoundarySpec bad = r;
    bad.ruin = 120;
    CHECK_THROWS(boundary::check(bad));
    // A picket fence: broken down too.
    BoundarySpec f = boundary::defaults(BoundaryKind::Picket);
    f.scale = 56;
    f.points = {{0, 0}, {8000, 0}};
    const double fence = meshkernel::volume(volumeOf(f));
    f.ruin = 70;
    CHECK(meshkernel::volume(volumeOf(f)) < 0.97 * fence);

    // Saved.
    Document doc;
    CommandStack stack(doc);
    boundary::add(stack, doc, r, "Ruined wall", 0, 0);
    const auto path = std::filesystem::temp_directory_path() / "forge_ruinwall.f3d";
    file::save(doc, path, "test");
    const auto bodies = file::load(path);
    std::filesystem::remove(path);
    REQUIRE_FALSE(bodies.empty());
    REQUIRE(bodies[0].boundary);
    CHECK(bodies[0].boundary->ruin == 60);
    CHECK(bodies[0].boundary->missing == 15);
    CHECK(bodies[0].boundary->shellHoles == 3);
    CHECK(bodies[0].boundary->rubble);
}
