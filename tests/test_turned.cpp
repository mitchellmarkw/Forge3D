// Slice 161: shapes turned (in Scenery or Forge3D) stay turned, and in place, when changed.
#include "forge/core/Building.h"
#include "forge/core/CommandStack.h"
#include "forge/core/Commands.h"
#include "forge/core/Document.h"
#include "forge/core/Rock.h"
#include "forge/core/Transform.h"
#include "forge/core/Tree.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using namespace forge;
using Catch::Matchers::WithinAbs;

namespace {

// Turns a shape and its pieces about (cx, cy), as Scenery's Turn does.
void turn(CommandStack& stack, Document& doc, ObjectId id, double degrees, double cx, double cy)
{
    const Transform t = Transform::translation({cx, cy, 0}) * Transform::rotationXYZ(0, 0, degrees) *
                        Transform::translation({-cx, -cy, 0});
    std::vector<ObjectId> ids{id};
    for (ObjectId o : doc.topLevelIds())
        if (const Body* b = doc.find(o); b && b->roofOf == id)
            ids.push_back(o);
    for (ObjectId o : ids) {
        const Body* b = doc.find(o);
        const Vec3 c = pivotOf(*b);
        stack.execute(std::make_unique<SetPlacementCommand>(o, placementFromTransform(t * placementTransform(b->placement, c), c), false));
    }
}

Bounds allOf(const Document& doc)
{
    Bounds all;
    for (ObjectId id : doc.topLevelIds()) {
        const Bounds b = doc.worldBounds(id);
        all.expand(b.min[0], b.min[1], b.min[2]);
        all.expand(b.max[0], b.max[1], b.max[2]);
    }
    return all;
}

}  // namespace

TEST_CASE("Turned shapes stay turned and in place when changed", "[scenery][turn]")
{
    SECTION("A building and its roof")
    {
        Document doc;
        CommandStack stack(doc);
        BuildingSpec s = building::defaults(WallMaterial::Brick);
        s.width = 8000, s.depth = 4000;
        const ObjectId id = building::add(stack, doc, s, "Building", 30.0, 10.0);
        const Bounds before = allOf(doc);
        turn(stack, doc, id, 90.0, before.center()[0], before.center()[1]);
        const Bounds turned = allOf(doc);
        // Long in Y now, about the same middle.
        CHECK_THAT(double(turned.size()[0]), WithinAbs(double(before.size()[1]), 0.05));
        CHECK_THAT(double(turned.size()[1]), WithinAbs(double(before.size()[0]), 0.05));
        // Changed (a little taller): still long in Y, its middle kept, the roof turned with it.
        s.height = 3200;
        building::update(stack, doc, id, s);
        const Bounds after = allOf(doc);
        CHECK(after.size()[1] > 1.5 * after.size()[0]);
        CHECK_THAT(double(after.center()[0]), WithinAbs(double(turned.center()[0]), 0.1));
        CHECK_THAT(double(after.center()[1]), WithinAbs(double(turned.center()[1]), 0.1));
        CHECK(after.max[2] > turned.max[2]);
        for (ObjectId o : doc.topLevelIds())
            CHECK_THAT(doc.find(o)->placement.rotationZ, WithinAbs(90.0, 1e-6));
        // Not turned: as before (unchanged behaviour).
        turn(stack, doc, id, -90.0, after.center()[0], after.center()[1]);
        s.height = 2800;
        building::update(stack, doc, id, s);
        const Bounds back = allOf(doc);
        CHECK_THAT(double(back.center()[0]), WithinAbs(double(before.center()[0]), 0.1));
        CHECK_THAT(double(back.size()[0]), WithinAbs(double(before.size()[0]), 0.05));
    }
    SECTION("A tree in two shapes, and a rock")
    {
        Document doc;
        CommandStack stack(doc);
        TreeSpec t = tree::defaults(TreeKind::Pine);
        t.lean = 15;
        const ObjectId id = tree::add(stack, doc, t, "Pine", 0.0, 0.0);
        const Bounds before = allOf(doc);
        turn(stack, doc, id, 45.0, 0.0, 0.0);
        const Bounds turned = allOf(doc);
        tree::update(stack, doc, id, t);  // the same: it must stay exactly where it was
        const Bounds same = allOf(doc);
        for (int i = 0; i < 3; ++i) {
            CHECK_THAT(double(same.min[i]), WithinAbs(double(turned.min[i]), 0.05));
            CHECK_THAT(double(same.max[i]), WithinAbs(double(turned.max[i]), 0.05));
        }
        CHECK(std::abs(turned.size()[0] - before.size()[0]) + std::abs(turned.size()[1] - before.size()[1]) > 0.1);
        RockSpec r = rock::defaults(RockKind::Boulder);
        const ObjectId rid = rock::add(stack, doc, r, "Rock", 40.0, 0.0);
        const Bounds rb = doc.worldBounds(rid);
        turn(stack, doc, rid, 30.0, rb.center()[0], rb.center()[1]);
        const Bounds rt = doc.worldBounds(rid);
        rock::update(stack, doc, rid, r);
        const Bounds ru = doc.worldBounds(rid);
        CHECK_THAT(double(ru.center()[0]), WithinAbs(double(rt.center()[0]), 0.05));
        CHECK_THAT(double(ru.center()[1]), WithinAbs(double(rt.center()[1]), 0.05));
    }
}
