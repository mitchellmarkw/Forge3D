// SPDX-License-Identifier: GPL-3.0-or-later
// Slice 141: Scenery's Split to Fit — a scenery shape too big for the printer cut into
// keyed pieces that fit, its design kept inside them, one Undo putting it back.
#include "forge/core/Building.h"
#include "forge/core/CommandStack.h"
#include "forge/core/Document.h"
#include "forge/core/Layout.h"
#include "forge/core/PrintSplit.h"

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
