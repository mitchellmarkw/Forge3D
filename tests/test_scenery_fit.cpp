// SPDX-License-Identifier: GPL-3.0-or-later
// Slice 141: Scenery's Split to Fit — a scenery shape too big for the printer cut into
// keyed pieces that fit, its design kept inside them, one Undo putting it back.
#include "forge/core/Building.h"
#include "forge/core/CommandStack.h"
#include "forge/core/Document.h"
#include "forge/core/Layout.h"
#include "forge/core/PrintSplit.h"

#include <catch2/catch_test_macros.hpp>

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
