// SPDX-License-Identifier: GPL-3.0-or-later
// Slice 114: Forge3D Scenery's tree designer.
#include "forge/core/CommandStack.h"
#include "forge/core/Document.h"
#include "forge/core/FileFormat.h"
#include "forge/core/MeshKernel.h"
#include "forge/core/Tree.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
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
}  // namespace

TEST_CASE("Trees: every kind, to scale, standing flat", "[tree]")
{
    for (TreeKind kind : {TreeKind::Broadleaf, TreeKind::Conifer, TreeKind::Dead, TreeKind::Palm}) {
        INFO(tree::title(kind));
        const TreeSpec s = tree::defaults(kind);
        const double k = 1.0 / s.scale;
        const auto start = std::chrono::steady_clock::now();
        const Mesh m = tree::make(s);
        const double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        INFO("made in " << took << " s, " << m.triangleCount() << " triangles");
        CHECK(took < 20.0);
        CHECK(volumeOf(m) > 0);
        const Bounds b = m.bounds();
        CHECK_THAT(double(b.min[2]), WithinAbs(0.0, 0.01));
        CHECK_THAT(double(b.max[2]), WithinRel(s.height * k, 0.08));
        const double across = std::max(b.max[0] - b.min[0], b.max[1] - b.min[1]);
        CHECK(across < s.crownWidth * k * 1.15);
        CHECK(across > s.crownWidth * k * 0.6);
        // Flat on the ground: plenty of the underside at Z = 0.
        int onGround = 0;
        for (std::size_t i = 2; i < m.positions.size(); i += 3)
            onGround += std::abs(m.positions[i]) < 1e-3;
        CHECK(onGround > 10);
        // The quick one: simpler.
        CHECK(tree::make(s, true).triangleCount() > 0);
    }
}

TEST_CASE("Trees: seeds, leaves, branches, lean", "[tree]")
{
    TreeSpec s = tree::defaults(TreeKind::Broadleaf);
    const double a = volumeOf(tree::make(s));
    CHECK_THAT(volumeOf(tree::make(s)), WithinRel(a, 1e-9));
    s.seed = 2;
    CHECK(std::abs(volumeOf(tree::make(s)) - a) > 0.01 * a);
    // Bare: much less.
    TreeSpec bare = s;
    bare.leaves = false;
    CHECK(volumeOf(tree::make(bare)) < 0.5 * volumeOf(tree::make(s)));
    // More branches: more parts in the quick one.
    TreeSpec few = s, many = s;
    few.branches = 0;
    many.branches = 1;
    CHECK(tree::make(many, true).triangleCount() > tree::make(few, true).triangleCount());
    // Leaning: off to one side.
    TreeSpec lean = s;
    lean.lean = 20;
    const Bounds lb = tree::make(lean, true).bounds();
    CHECK(lb.max[0] + lb.min[0] > 0.0);
    // Thin branches are thickened to what prints.
    CHECK_THAT(tree::thinnest(s), WithinAbs(1.0, 1e-9));
    // Checked.
    TreeSpec tiny = s;
    tiny.height = 300;
    tiny.scale = 100;
    CHECK_THROWS_AS(tree::make(tiny), std::invalid_argument);
}

TEST_CASE("Trees: added, changed and saved", "[tree]")
{
    Document doc;
    CommandStack stack(doc);
    const TreeSpec s = tree::defaults(TreeKind::Conifer);
    const ObjectId id = tree::add(stack, doc, s, "Conifer", 20.0, 40.0);
    REQUIRE(doc.find(id));
    CHECK(doc.find(id)->tree);
    CHECK_THAT(double(doc.worldBounds(id).min[2]), WithinAbs(0.0, 0.05));
    // Where its foot is: the same after a change (the crown may differ).
    const auto foot = [&] { return doc.find(id)->placement.x - doc.find(id)->tree->offset[0]; };
    CHECK_THAT(foot(), WithinAbs(20.0, 3.0));
    const double x = foot();
    TreeSpec t = s;
    t.seed = 5;
    t.height = 14000;
    tree::update(stack, doc, id, t);
    CHECK(doc.find(id)->tree->height == 14000);
    CHECK_THAT(foot(), WithinAbs(x, 1e-9));
    stack.undo();
    CHECK(doc.find(id)->tree->height == s.height);
    const auto path = std::filesystem::temp_directory_path() / "forge_tree_test.f3d";
    file::save(doc, path, "test");
    Document other;
    other.replaceAll(file::load(path));
    std::filesystem::remove(path);
    CHECK(other.find(id)->tree == doc.find(id)->tree);
}

TEST_CASE("Trees: willow, birch, cypress, fruit, bush and alien ones", "[tree]")
{
    struct Kind {
        TreeKind kind;
        AlienStyle alien;
    };
    for (const Kind& c : {Kind{TreeKind::Willow, AlienStyle::Pods}, Kind{TreeKind::Birch, AlienStyle::Pods},
                          Kind{TreeKind::Cypress, AlienStyle::Pods}, Kind{TreeKind::Fruit, AlienStyle::Pods},
                          Kind{TreeKind::Bush, AlienStyle::Pods}, Kind{TreeKind::Alien, AlienStyle::Pods},
                          Kind{TreeKind::Alien, AlienStyle::Spiral}, Kind{TreeKind::Alien, AlienStyle::Tendrils},
                          Kind{TreeKind::Alien, AlienStyle::Mushroom}}) {
        TreeSpec s = tree::defaults(c.kind);
        s.alien = c.alien;
        INFO(tree::title(c.kind) << " " << tree::title(c.alien));
        const double k = 1.0 / s.scale;
        const auto start = std::chrono::steady_clock::now();
        const Mesh m = tree::make(s);
        const double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        INFO("made in " << took << " s, " << m.triangleCount() << " triangles");
        CHECK(took < 30.0);
        CHECK(volumeOf(m) > 0);
        const Bounds b = m.bounds();
        CHECK_THAT(double(b.min[2]), WithinAbs(0.0, 0.01));
        CHECK_THAT(double(b.max[2]), WithinRel(s.height * k, 0.12));
        const double across = std::max(b.max[0] - b.min[0], b.max[1] - b.min[1]);
        CHECK(across < s.crownWidth * k * 1.3);
        CHECK(across > s.crownWidth * k * 0.4);
        // Bare too (the alien ones are the same either way).
        TreeSpec bare = s;
        bare.leaves = false;
        CHECK_NOTHROW(tree::make(bare, true));
    }
    // A fruit tree's fruit: more to it.
    TreeSpec fruit = tree::defaults(TreeKind::Fruit);
    TreeSpec none = fruit;
    none.fruit = false;
    CHECK(tree::make(fruit, true).triangleCount() > tree::make(none, true).triangleCount());
    // Saved and read back.
    Document doc;
    CommandStack stack(doc);
    TreeSpec alien = tree::defaults(TreeKind::Alien);
    alien.alien = AlienStyle::Tendrils;
    const ObjectId id = tree::add(stack, doc, alien, "Alien", 0, 0);
    const auto path = std::filesystem::temp_directory_path() / "forge_tree_kinds.f3d";
    file::save(doc, path, "test");
    Document other;
    other.replaceAll(file::load(path));
    std::filesystem::remove(path);
    CHECK(other.find(id)->tree == doc.find(id)->tree);
}

TEST_CASE("Trees: bamboo, cactus, pine, crystal and coral, in two shapes", "[tree]")
{
    struct Kind {
        TreeKind kind;
        AlienStyle alien;
    };
    for (const Kind& c : {Kind{TreeKind::Bamboo, AlienStyle::Pods}, Kind{TreeKind::Cactus, AlienStyle::Pods},
                          Kind{TreeKind::Pine, AlienStyle::Pods}, Kind{TreeKind::Alien, AlienStyle::Crystal},
                          Kind{TreeKind::Alien, AlienStyle::Coral}}) {
        TreeSpec s = tree::defaults(c.kind);
        s.alien = c.alien;
        INFO(tree::title(c.kind) << " " << tree::title(c.alien));
        CHECK(s.twoShapes);
        const double k = 1.0 / s.scale;
        const auto start = std::chrono::steady_clock::now();
        const tree::Made m = tree::makeParts(s);
        const double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        INFO("made in " << took << " s");
        CHECK(took < 30.0);
        // Both there, both solid, the foliage clear of the wood.
        const double w = volumeOf(m.wood), f = volumeOf(m.foliage);
        CHECK(w > 0);
        CHECK(f > 0);
        const auto wood = meshkernel::fromTriangles(m.wood.positions, m.wood.indices);
        const auto leaves = meshkernel::fromTriangles(m.foliage.positions, m.foliage.indices);
        CHECK(meshkernel::volume(meshkernel::intersected({wood, leaves})) < 1e-3 * (w + f));
        // Together: to scale, standing flat.
        Mesh all = m.wood;
        const auto base = std::uint32_t(all.positions.size() / 3);
        all.positions.insert(all.positions.end(), m.foliage.positions.begin(), m.foliage.positions.end());
        for (auto i : m.foliage.indices)
            all.indices.push_back(i + base);
        const Bounds b = all.bounds();
        CHECK_THAT(double(b.min[2]), WithinAbs(0.0, 0.01));
        CHECK_THAT(double(b.max[2]), WithinRel(s.height * k, 0.15));
        const double across = std::max(b.max[0] - b.min[0], b.max[1] - b.min[1]);
        CHECK(across < s.crownWidth * k * 1.3);
        CHECK(across > s.crownWidth * k * 0.3);
        // In one shape too, and quick.
        CHECK(tree::make(s, true).triangleCount() > 0);
        CHECK(tree::woodColour(s) != tree::foliageColour(s));
    }
}

TEST_CASE("Trees: the foliage goes with its tree", "[tree]")
{
    Document doc;
    CommandStack stack(doc);
    TreeSpec s = tree::defaults(TreeKind::Pine);
    const ObjectId id = tree::add(stack, doc, s, "Pine", 10.0, 0.0);
    const auto foliage = [&] {
        ObjectId f = kInvalidId;
        int n = 0;
        for (ObjectId o : doc.topLevelIds())
            if (const Body* b = doc.find(o); b && b->roofOf == id)
                f = o, ++n;
        CHECK(n <= 1);
        return f;
    };
    const ObjectId f = foliage();
    REQUIRE(f != kInvalidId);
    CHECK(doc.find(f)->name == "Pine foliage");
    CHECK(doc.find(f)->colour != doc.find(id)->colour);
    CHECK_FALSE(doc.find(f)->tree);
    // Changed: the same foliage, changed with it.
    TreeSpec t = s;
    t.seed = 7;
    tree::update(stack, doc, id, t);
    CHECK(foliage() == f);
    CHECK(doc.find(id)->tree->seed == 7);
    // In one shape: the foliage goes; back in two: it's back.
    t.twoShapes = false;
    tree::update(stack, doc, id, t);
    CHECK(foliage() == kInvalidId);
    stack.undo();
    CHECK(foliage() == f);
    // Undone whole.
    stack.undo();
    stack.undo();
    CHECK(doc.topLevelIds().empty());
    stack.redo();
    CHECK(foliage() != kInvalidId);
    // Saved and read back, with the new names.
    TreeSpec crystal = tree::defaults(TreeKind::Alien);
    crystal.alien = AlienStyle::Coral;
    const ObjectId c = tree::add(stack, doc, crystal, "Coral", 0, 0);
    const auto path = std::filesystem::temp_directory_path() / "forge_tree_two.f3d";
    file::save(doc, path, "test");
    Document other;
    other.replaceAll(file::load(path));
    std::filesystem::remove(path);
    CHECK(other.find(c)->tree == doc.find(c)->tree);
    CHECK(other.find(c)->tree->twoShapes);
    CHECK(other.find(c)->tree->alien == AlienStyle::Coral);
}

// Slice 172: palms of three kinds; eyes on stalks; fruit as a shape of its own.
TEST_CASE("Trees: coconut, date and fan palms, eyes on stalks, fruit in its own colour", "[tree][palms]")
{
    struct Kind {
        TreeKind kind;
        PalmStyle palm;
        AlienStyle alien;
        bool fruit;
    };
    for (const Kind& c : {Kind{TreeKind::Palm, PalmStyle::Coconut, AlienStyle::Pods, true},
                          Kind{TreeKind::Palm, PalmStyle::Date, AlienStyle::Pods, true},
                          Kind{TreeKind::Palm, PalmStyle::Fan, AlienStyle::Pods, false},
                          Kind{TreeKind::Alien, PalmStyle::Coconut, AlienStyle::Eyestalks, true},
                          Kind{TreeKind::Fruit, PalmStyle::Coconut, AlienStyle::Pods, true}}) {
        TreeSpec s = tree::defaults(c.kind);
        s.palm = c.palm;
        s.alien = c.alien;
        s.twoShapes = true;
        INFO(tree::title(c.kind) << " " << tree::title(c.palm) << " " << tree::title(c.alien));
        CHECK(tree::fruiting(s) == c.fruit);
        const double k = 1.0 / s.scale;
        const tree::Made m = tree::makeParts(s);
        const double w = volumeOf(m.wood), f = volumeOf(m.foliage);
        CHECK(w > 0);
        CHECK(f > 0);
        const auto wood = meshkernel::fromTriangles(m.wood.positions, m.wood.indices);
        const auto leaves = meshkernel::fromTriangles(m.foliage.positions, m.foliage.indices);
        if (c.fruit) {
            // Fruit there, clear of the wood and the foliage.
            const double fr = volumeOf(m.fruit);
            CHECK(fr > 0);
            const auto fruit = meshkernel::fromTriangles(m.fruit.positions, m.fruit.indices);
            CHECK(meshkernel::volume(meshkernel::intersected({wood, fruit})) < 1e-3 * (w + fr));
            CHECK(meshkernel::volume(meshkernel::intersected({leaves, fruit})) < 1e-3 * (f + fr));
            CHECK(tree::fruitColour(s) != tree::foliageColour(s));
        } else {
            CHECK(m.fruit.indices.empty());
        }
        // In one shape: to scale, standing flat.
        const Mesh one = tree::make(s);
        const Bounds b = one.bounds();
        CHECK_THAT(double(b.min[2]), WithinAbs(0.0, 0.01));
        CHECK_THAT(double(b.max[2]), WithinRel(s.height * k, 0.15));
        // Fruit off: none.
        TreeSpec bare = s;
        bare.fruit = false;
        CHECK_FALSE(tree::fruiting(bare));
        CHECK(tree::makeParts(bare, true).fruit.indices.empty());
    }
    // The kinds of palm differ.
    TreeSpec coconut = tree::defaults(TreeKind::Palm), date = coconut, fan = coconut;
    date.palm = PalmStyle::Date;
    fan.palm = PalmStyle::Fan;
    CHECK(tree::make(coconut, true).triangleCount() != tree::make(date, true).triangleCount());
    CHECK(tree::make(date, true).triangleCount() != tree::make(fan, true).triangleCount());
}

TEST_CASE("Trees: the fruit goes with its tree, and is saved", "[tree][palms]")
{
    Document doc;
    CommandStack stack(doc);
    TreeSpec s = tree::defaults(TreeKind::Palm);
    s.palm = PalmStyle::Date;
    s.twoShapes = true;
    const ObjectId id = tree::add(stack, doc, s, "Date palm", 0.0, 0.0);
    const auto pieces = [&] {
        std::vector<std::string> names;
        for (ObjectId o : doc.topLevelIds())
            if (const Body* b = doc.find(o); b && b->roofOf == id)
                names.push_back(b->name);
        std::sort(names.begin(), names.end());
        return names;
    };
    CHECK(pieces() == std::vector<std::string>{"Date palm foliage", "Date palm fruit"});
    ObjectId fruit = kInvalidId;
    for (ObjectId o : doc.topLevelIds())
        if (const Body* b = doc.find(o); b && b->name == "Date palm fruit")
            fruit = o;
    CHECK(doc.find(fruit)->colour == tree::fruitColour(s));
    // Changed: the same fruit shape; fruit off: it goes; a fan palm: none; undone: back.
    TreeSpec t = s;
    t.seed = 5;
    tree::update(stack, doc, id, t);
    CHECK(doc.find(fruit));
    t.fruit = false;
    tree::update(stack, doc, id, t);
    CHECK(pieces() == std::vector<std::string>{"Date palm foliage"});
    stack.undo();
    CHECK(pieces() == std::vector<std::string>{"Date palm foliage", "Date palm fruit"});
    CHECK(doc.find(fruit));
    // Saved and read back.
    TreeSpec eyes = tree::defaults(TreeKind::Alien);
    eyes.alien = AlienStyle::Eyestalks;
    const ObjectId e = tree::add(stack, doc, eyes, "Eyes", 30, 0);
    const auto path = std::filesystem::temp_directory_path() / "forge_tree_palms.f3d";
    file::save(doc, path, "test");
    Document other;
    other.replaceAll(file::load(path));
    std::filesystem::remove(path);
    CHECK(other.find(id)->tree == doc.find(id)->tree);
    CHECK(other.find(id)->tree->palm == PalmStyle::Date);
    CHECK(other.find(e)->tree->alien == AlienStyle::Eyestalks);
}

// Slice 173: a peg or a base under a tree.
TEST_CASE("Trees: on a peg or a round base", "[tree][foot]")
{
    TreeSpec s = tree::defaults(TreeKind::Broadleaf);
    const double k = 1.0 / s.scale;
    CHECK(tree::footOf(s) == std::array<double, 2>{0.0, 0.0});
    // A peg: the tree lifted by its length, the peg narrow under it, joined to the wood.
    TreeSpec peg = s;
    peg.foot = TreeFoot::Peg;
    const auto [pd, pl] = tree::footOf(peg);
    CHECK(pd >= 2.0);
    CHECK(pl >= 3.0);
    const tree::Made pm = tree::makeParts(peg);
    const Bounds pb = pm.wood.bounds();
    CHECK_THAT(double(pb.min[2]), WithinAbs(0.0, 0.01));
    double widest = 0;
    for (std::size_t i = 0; i < pm.wood.positions.size(); i += 3)
        if (pm.wood.positions[i + 2] < 0.8 * pl)
            widest = std::max(widest, std::hypot(double(pm.wood.positions[i]), double(pm.wood.positions[i + 1])));
    CHECK(widest <= pd / 2 + 0.01);
    CHECK(meshkernel::pieces(meshkernel::fromTriangles(pm.wood.positions, pm.wood.indices)).size() == 1);
    const Bounds flat = tree::make(s).bounds();
    CHECK_THAT(double(tree::make(peg).bounds().max[2]), WithinAbs(double(flat.max[2]) + pl, 0.05));
    // Sizes asked for are kept.
    peg.footSize = 4.0;
    peg.footHeight = 7.5;
    CHECK(tree::footOf(peg) == std::array<double, 2>{4.0, 7.5});
    // A base: a gaming size, 3 mm thick, under it, the tree on top.
    TreeSpec base = s;
    base.foot = TreeFoot::Base;
    const auto [bd, bt] = tree::footOf(base);
    CHECK((bd == 25.0 || bd == 32.0 || bd == 40.0 || bd == 50.0 || bd == 60.0));
    CHECK(bd >= std::min(60.0, 0.33 * s.crownWidth * k) - 1e-9);
    CHECK(bt == 3.0);
    const Mesh bm = tree::make(base);
    const Bounds bb = bm.bounds();
    CHECK_THAT(double(bb.min[2]), WithinAbs(0.0, 0.01));
    CHECK(bb.max[0] - bb.min[0] >= bd - 0.1);
    CHECK_THAT(double(bb.max[2]), WithinAbs(double(flat.max[2]) + bt, 0.05));
    CHECK(volumeOf(bm) > volumeOf(tree::make(s)) + 0.9 * 3.14159 * bd * bd / 4 * (bt - 1.0));
    // In two shapes, the foliage lifted with it; quick too.
    base.twoShapes = true;
    const tree::Made parts = tree::makeParts(base);
    CHECK(parts.foliage.bounds().min[2] > bt - 0.01);
    CHECK(tree::make(base, true).bounds().max[2] > bt);
    // A bad size: told.
    base.footSize = 0.5;
    CHECK_THROWS_AS(tree::check(base), std::invalid_argument);
    // Saved and read back.
    Document doc;
    CommandStack stack(doc);
    peg.twoShapes = false;
    const ObjectId id = tree::add(stack, doc, peg, "Pegged", 0, 0);
    const auto path = std::filesystem::temp_directory_path() / "forge_tree_peg.f3d";
    file::save(doc, path, "test");
    Document other;
    other.replaceAll(file::load(path));
    std::filesystem::remove(path);
    CHECK(other.find(id)->tree == doc.find(id)->tree);
    CHECK(other.find(id)->tree->foot == TreeFoot::Peg);
}
