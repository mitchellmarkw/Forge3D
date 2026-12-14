// SPDX-License-Identifier: GPL-3.0-or-later
// Slice 107: brick figure.
#include "forge/core/CommandStack.h"
#include "forge/core/Commands.h"
#include "forge/core/Document.h"
#include "forge/core/FileFormat.h"
#include "forge/core/History.h"
#include "forge/core/BrickFigure.h"
#include "forge/core/FigureStyle.h"
#include "forge/core/Layout.h"
#include "forge/core/Picking.h"
#include "forge/core/LimbCut.h"
#include "forge/core/MeshKernel.h"
#include "forge/core/Rig.h"
#include "forge/core/Socket.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <memory>
#include <set>
#include <vector>

using namespace forge;
using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;
using rig::Joint;
using rig::Point;

namespace {

MeshSolid boxOf(Vec3 lo, Vec3 hi)
{
    return meshkernel::extruded({{{lo[0], lo[1]}, {hi[0], lo[1]}, {hi[0], hi[1]}, {lo[0], hi[1]}}}, lo[2], hi[2]);
}

struct Capsule {
    Vec3 a, b;
    double r;
};

double capsuleField(const Capsule& c, const Vec3& q)
{
    const Vec3 d{c.b[0] - c.a[0], c.b[1] - c.a[1], c.b[2] - c.a[2]};
    const Vec3 e{q[0] - c.a[0], q[1] - c.a[1], q[2] - c.a[2]};
    const double dd = d[0] * d[0] + d[1] * d[1] + d[2] * d[2];
    const double t = std::clamp((e[0] * d[0] + e[1] * d[1] + e[2] * d[2]) / dd, 0.0, 1.0);
    const Vec3 f{e[0] - t * d[0], e[1] - t * d[1], e[2] - t * d[2]};
    return c.r - std::sqrt(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
}

// A figure about 148 mm tall in a T pose, made of rounded rods, standing on the plate
// and facing -Y.
MeshSolid tFigure(double armDrop = 0.0)
{
    // The arms 60 mm long from the shoulders, dropped this many degrees from level.
    const double c = 60.0 * std::cos(armDrop * 3.14159265358979 / 180.0);
    const double d = 60.0 * std::sin(armDrop * 3.14159265358979 / 180.0);
    const std::vector<Capsule> parts{
        {{0, 0, 62}, {0, 0, 112}, 12},     // torso
        {{0, 0, 112}, {0, 0, 128}, 5},     // neck
        {{0, 0, 136}, {0, 0, 138}, 10},    // head
        {{12, 0, 118}, {12 + c, 0, 118 - d}, 4.5},  // left arm (+X)
        {{-12, 0, 118}, {-12 - c, 0, 118 - d}, 4.5},
        {{9, 0, 62}, {12, 0, 7}, 6},       // left leg
        {{-9, 0, 62}, {-12, 0, 7}, 6},
        {{12, 2, 4}, {12, -14, 3.5}, 3.5},  // feet
        {{-12, 2, 4}, {-12, -14, 3.5}, 3.5},
    };
    const auto field = [&](const Vec3& q) {
        double best = -1e9;
        for (const Capsule& c : parts)
            best = std::max(best, capsuleField(c, q));
        return best;
    };
    Bounds box;
    box.expand(-85, -25, -2);
    box.expand(85, 20, 152);
    return meshkernel::levelSet(field, box, 1.5, 0.0);
}

Mesh trianglesOf(const MeshSolid& s)
{
    Mesh m;
    meshkernel::triangles(s, m.positions, m.indices);
    return m;
}

ObjectId addFigure(CommandStack& stack, Document& doc, const Mesh& figure)
{
    auto data = std::make_shared<MeshData>();
    data->positions = figure.positions;
    data->indices = figure.indices;
    const Bounds b = figure.bounds();
    const float cx = b.center()[0], cy = b.center()[1], z0 = b.min[2];
    for (std::size_t i = 0; i < data->positions.size(); i += 3) {
        data->positions[i] -= cx;
        data->positions[i + 1] -= cy;
        data->positions[i + 2] -= z0;
    }
    data->size = b.size();
    MeshSpec spec;
    spec.data = data;
    spec.width = b.size()[0];
    spec.depth = b.size()[1];
    spec.height = b.size()[2];
    Body body;
    body.id = doc.allocateId();
    body.spec = spec;
    body.name = "Figure";
    stack.execute(std::make_unique<AddBodyCommand>(body));
    return body.id;
}

Mesh onPlate(const Document& doc, ObjectId id)
{
    Mesh m = *doc.mesh(id);
    const Transform t = doc.worldTransform(id);
    for (std::size_t i = 0; i + 2 < m.positions.size(); i += 3) {
        const Vec3 p = t.apply(Vec3{m.positions[i], m.positions[i + 1], m.positions[i + 2]});
        for (std::size_t k = 0; k < 3; ++k)
            m.positions[i + k] = float(p[k]);
    }
    return m;
}

}  // namespace

TEST_CASE("Brick figure: the body's parts", "[brickfig]")
{
    brickfig::Settings s;
    s.height = 60.0;
    const std::vector<brickfig::Part> parts = brickfig::body(s);
    REQUIRE(parts.size() == 6);
    std::vector<std::string> names;
    double lowest = 1e9, highest = -1e9;
    std::vector<MeshSolid> solids;
    for (const auto& p : parts) {
        names.push_back(p.name);
        const MeshSolid m = meshkernel::fromTriangles(p.mesh.positions, p.mesh.indices);
        CHECK(meshkernel::volume(m) > 50.0);
        const Bounds b = p.mesh.bounds();
        lowest = std::min(lowest, double(b.min[2]));
        highest = std::max(highest, double(b.max[2]));
        solids.push_back(m);
    }
    CHECK(names == std::vector<std::string>{"Torso", "Left arm", "Right arm", "Left leg", "Right leg", "Hips"});
    CHECK_THAT(lowest, WithinAbs(0.0, 0.5));  // standing on the plate
    const brickfig::Seat seat = brickfig::seatFor(s);
    CHECK_THAT(highest, WithinAbs(seat.z + seat.postHeight, 0.5));
    CHECK_THAT(seat.z, WithinAbs(28.88 / brickfig::kStandardHeight * s.height, 1e-9));
    // The parts don't overlap (they're made the fit apart, pegs in holes).
    for (std::size_t i = 0; i < solids.size(); ++i)
        for (std::size_t j = i + 1; j < solids.size(); ++j)
            CHECK(meshkernel::volume(meshkernel::intersected({solids[i], solids[j]})) < 0.5);
    // The left parts on the left (+X).
    CHECK(parts[1].mesh.bounds().min[0] > 0.0);
    CHECK(parts[3].mesh.bounds().min[0] > 0.0);
    CHECK(parts[2].mesh.bounds().max[0] < 0.0);
    // One piece.
    s.build = brickfig::Build::OnePiece;
    const auto one = brickfig::body(s);
    REQUIRE(one.size() == 1);
    CHECK(one[0].name == "Body");
    // The toys' own size (slice 182, from their drawing): 41.83 mm; the torso 15.44 wide at the waist,
    // 8 deep, 12.77 tall; the legs 13.96 tall, 15.15 wide (both), 7.83 deep; the hips 14.60 wide and
    // 2.15 tall, their posts 4.75 up into the torso. Each arm's peg its own, 3.3 mm and more into a
    // hole in the torso's side.
    s = brickfig::Settings{};
    CHECK(s.height == brickfig::kStandardHeight);
    CHECK(s.height == 41.83);
    const auto toy = brickfig::body(s);
    const Bounds torso = toy[0].mesh.bounds();
    CHECK_THAT(double(torso.size()[0]), WithinAbs(15.44, 0.35));  // (its bottom edge rounded, its sides sloping in)
    CHECK_THAT(double(torso.size()[1]), WithinAbs(8.0, 0.2));
    CHECK_THAT(double(torso.min[2]), WithinAbs(16.11, 0.15));
    const Bounds legsBox = toy[3].mesh.bounds(), legsBox2 = toy[4].mesh.bounds();
    CHECK_THAT(double(legsBox.max[2]), WithinAbs(13.96, 0.25));
    CHECK_THAT(double(legsBox.max[0]) - double(legsBox2.min[0]), WithinAbs(15.15, 0.2));
    CHECK_THAT(double(legsBox.size()[1]), WithinAbs(7.83 + 0.015 * s.height, 0.25));  // (the foot a little forward)
    const Bounds hips = toy[5].mesh.bounds();
    CHECK_THAT(double(hips.max[2]), WithinAbs(16.11 + 4.75, 0.15));  // (to its posts' tops)
    {
        const MeshSolid h = meshkernel::fromTriangles(toy[5].mesh.positions, toy[5].mesh.indices);
        const Bounds band = meshkernel::bounds(meshkernel::intersected({h, boxOf({-20, -20, 14.5}, {20, 20, 15.5})}));
        CHECK_THAT(double(band.size()[0]), WithinAbs(14.60, 0.2));
        CHECK_THAT(double(band.size()[1]), WithinAbs(7.85, 0.2));
        // Its two posts, 4.8 across, 8 mm apart.
        const Bounds posts = meshkernel::bounds(meshkernel::intersected({h, boxOf({-20, -20, 17.0}, {20, 20, 17.5})}));
        CHECK_THAT(double(posts.size()[0]), WithinAbs(8.0 + 4.8, 0.2));
        CHECK_THAT(double(posts.size()[1]), WithinAbs(4.8, 0.2));
        // And in the torso's sockets, the fit apart.
        const MeshSolid t = meshkernel::fromTriangles(toy[0].mesh.positions, toy[0].mesh.indices);
        CHECK(meshkernel::volume(meshkernel::intersected({h, t})) < 0.05);
        CHECK(meshkernel::volume(meshkernel::intersected({t, boxOf({2.4, -1.6, 16.4}, {5.6, 1.6, 20.6})})) < 0.05);
    }
    const Bounds leftArm = toy[1].mesh.bounds(), rightArm = toy[2].mesh.bounds();
    const double top = 28.88, shoulder = top - 0.065 * s.height, hip = 16.11;
    const double shoulderHalf = 0.5 * (15.44 + (11.0 - 15.44) * (shoulder - hip) / (top - hip));
    CHECK(shoulderHalf - leftArm.min[0] > 3.3);
    CHECK(shoulderHalf + rightArm.max[0] > 3.3);
    CHECK(leftArm.min[0] > 1.0);  // (the torso's middle left whole between the holes)
    // Checked.
    s.height = 10.0;
    CHECK_THROWS_AS(brickfig::check(s), std::invalid_argument);
    s.height = 30.0;
    s.grip = 8.0;
    CHECK_THROWS_AS(brickfig::check(s), std::invalid_argument);
}

TEST_CASE("Brick figure: the figure's head on a brick body", "[brickfig]")
{
    Document doc;
    CommandStack stack(doc);
    const ObjectId figure = addFigure(stack, doc, trianglesOf(tFigure()));
    const PosedFinish skeleton = rig::fit(onPlate(doc, figure));
    const std::size_t before = stack.count();
    brickfig::Settings s;
    s.height = 80.0;
    const brickfig::Made made = brickfig::make(stack, doc, figure, skeleton.points, s);
    CHECK(stack.count() == before + 1);
    REQUIRE(made.parts.size() == 7);
    CHECK(doc.find(made.parts[0])->name == "Brick head");
    CHECK(doc.isTopLevel(figure));  // the figure stays
    const Bounds head = doc.worldBounds(made.parts[0]);
    const Bounds torso = doc.worldBounds(made.parts[1]);
    // The head the top 30% of the height, on the torso's top, its socket over the post.
    CHECK_THAT(double(head.size()[2]), WithinAbs(12.95 / brickfig::kStandardHeight * s.height, 1.0));
    CHECK_THAT(double(head.min[2]), WithinAbs(28.88 / brickfig::kStandardHeight * s.height, 0.8));
    CHECK(torso.max[2] > head.min[2]);  // the post up into it
    const auto onPlateSolid = [&](ObjectId id) { return meshkernel::transformed(doc.meshSolid(id), doc.worldTransform(id)); };
    CHECK(meshkernel::volume(meshkernel::intersected({onPlateSolid(made.parts[0]), onPlateSolid(made.parts[1])})) < 0.5);
    // Beside the figure.
    CHECK(head.min[0] > doc.worldBounds(figure).max[0]);
    stack.undo();
    CHECK(doc.find(made.parts[0]) == nullptr);

    // One piece: one shape.
    s.build = brickfig::Build::OnePiece;
    const brickfig::Made one = brickfig::make(stack, doc, figure, skeleton.points, s);
    REQUIRE(one.parts.size() == 1);
    CHECK(doc.find(one.parts[0])->name == "Brick figure");
    CHECK_THAT(double(doc.worldBounds(one.parts[0]).size()[2]), WithinAbs(s.height, 1.5));
}
TEST_CASE("Brick figure: a big head cut under its chin, centred on the post", "[brickfig]")
{
    Document doc;
    CommandStack stack(doc);
    MeshSolid big = tFigure();
    Bounds hb;
    hb.expand(-20, -24, 122);
    hb.expand(20, 18, 164);
    // A big head, set a little forward of the neck.
    big = meshkernel::merged({big, meshkernel::levelSet(
                                       [](const Vec3& q) {
                                           return 18.0 - std::sqrt(q[0] * q[0] + (q[1] + 3.0) * (q[1] + 3.0) +
                                                                   (q[2] - 142.0) * (q[2] - 142.0));
                                       },
                                       hb, 1.0, 0.0)});
    const ObjectId figure = addFigure(stack, doc, trianglesOf(big));
    const PosedFinish skeleton = rig::fit(onPlate(doc, figure));
    brickfig::Settings s;
    s.height = 60.0;
    const brickfig::Made made = brickfig::make(stack, doc, figure, skeleton.points, s);
    const Bounds head = doc.worldBounds(made.parts[0]);
    const Bounds torso = doc.worldBounds(made.parts[1]);
    // All the head (36 mm round, cut under it): 30% of the height, a sphere's width.
    CHECK_THAT(double(head.size()[2]), WithinAbs(12.95 / brickfig::kStandardHeight * s.height, 1.0));
    CHECK(head.size()[0] > 0.8 * head.size()[2]);
    // Its neck on the post's middle: the head a little forward of the torso's middle (as it
    // was of its neck), not more.
    CHECK_THAT(double(head.center()[0]), WithinAbs(double(torso.center()[0]), 0.5));
    CHECK(head.center()[1] < torso.center()[1] + 0.5);
    CHECK(head.center()[1] > torso.center()[1] - 3.0);
    // Moved back by hand.
    stack.undo();
    s.headForward = -2.0;
    const brickfig::Made back = brickfig::make(stack, doc, figure, skeleton.points, s);
    CHECK_THAT(double(doc.worldBounds(back.parts[0]).center()[1]), WithinAbs(double(head.center()[1]) + 2.0, 0.3));
    // And sideways (slice 160): to the right as you face it, +X; the socket stays over the post.
    stack.undo();
    s.headSide = 1.5;
    const brickfig::Made side = brickfig::make(stack, doc, figure, skeleton.points, s);
    CHECK_THAT(double(doc.worldBounds(side.parts[0]).center()[0]), WithinAbs(double(head.center()[0]) + 1.5, 0.3));
    CHECK(brickfig::seatFor(s).postHeight == 5.8);
    s.headSide = 0.3 * s.height;
    CHECK_THROWS_AS(brickfig::check(s), std::invalid_argument);
    s.headSide = 0.0;
    s.postHeight = 0.3 * s.height;
    CHECK_THROWS_AS(brickfig::check(s), std::invalid_argument);
}

TEST_CASE("Brick figure: a quick preview, and a head marked with a mask", "[brickfig]")
{
    Document doc;
    CommandStack stack(doc);
    const ObjectId figure = addFigure(stack, doc, trianglesOf(tFigure()));
    const PosedFinish skeleton = rig::fit(onPlate(doc, figure));
    brickfig::Settings s;
    s.height = 60.0;
    // The preview: where the parts will be made, nothing added.
    const std::size_t before = stack.count();
    const auto start = std::chrono::steady_clock::now();
    const Mesh shown = brickfig::preview(doc, figure, skeleton.points, s);
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    WARN("preview: " << seconds << " s, " << shown.triangleCount() << " triangles");
    CHECK(stack.count() == before);
    const Bounds pb = shown.bounds();
    const auto made = brickfig::build(doc, figure, skeleton.points, s);
    Bounds mb;
    for (const auto& p : made) {
        const Bounds b = p.mesh.bounds();
        mb.expand(b.min[0], b.min[1], b.min[2]);
        mb.expand(b.max[0], b.max[1], b.max[2]);
    }
    for (int k = 0; k < 3; ++k) {
        CHECK_THAT(double(pb.min[std::size_t(k)]), WithinAbs(double(mb.min[std::size_t(k)]), 1.0));
        CHECK_THAT(double(pb.max[std::size_t(k)]), WithinAbs(double(mb.max[std::size_t(k)]), 1.0));
    }
    CHECK(shown.triangleCount() < made[1].mesh.triangleCount());  // coarser

    // The head as masked: a ball of mask over it, down to the neck.
    const Bounds b = doc.worldBounds(figure);
    MaskDab dab;
    dab.centre = {b.center()[0], b.center()[1], b.max[2] - 12.0};
    dab.radius = 17.0;
    s.headMask = {dab};
    const auto masked = brickfig::build(doc, figure, skeleton.points, s);
    const Bounds head = masked[0].mesh.bounds();
    CHECK_THAT(double(head.size()[2]), WithinAbs(12.95 / brickfig::kStandardHeight * s.height, 1.0));
    CHECK_THAT(double(head.min[2]), WithinAbs(28.88 / brickfig::kStandardHeight * s.height, 0.8));
    // Nothing masked round the neck (a speck on the foot): refused, plainly.
    MaskDab speck;
    speck.centre = {b.center()[0] + 12.0, b.min[1], 3.0};
    speck.radius = 0.5;
    s.headMask = {speck};
    CHECK_THROWS_AS(brickfig::build(doc, figure, skeleton.points, s), std::invalid_argument);
}

TEST_CASE("Brick figure: put where there's room on the plate", "[brickfig]")
{
    // Room on plate 1 for a box: as near where it's wanted as it can be, clear of what's there.
    {
        Document empty;
        Bounds box;
        box.expand(0, 0, 0);
        box.expand(10, 10, 10);
        const auto at = roomOnPlate(empty, {box}, {100, 100, 100}, {20, 0, 0});
        REQUIRE(at[0]);
        CHECK_THAT((*at[0])[0] + 5.0, WithinAbs(20.0, 1.0));
        CHECK_THAT((*at[0])[1] + 5.0, WithinAbs(0.0, 1.0));
        Bounds tall = box;
        tall.expand(0, 0, 200);
        CHECK_FALSE(roomOnPlate(empty, {tall}, {100, 100, 100}, {0, 0, 0})[0]);
    }
    Document doc;
    CommandStack stack(doc);
    const ObjectId figure = addFigure(stack, doc, trianglesOf(tFigure()));
    const PosedFinish skeleton = rig::fit(onPlate(doc, figure));
    brickfig::Settings s;
    s.height = 80.0;
    s.plate = {220.0, 220.0, 250.0};
    const brickfig::Made made = brickfig::make(stack, doc, figure, skeleton.points, s);
    CHECK(made.onPlate);
    const Bounds fb = doc.worldBounds(figure);
    std::vector<Bounds> boxes;
    for (ObjectId id : made.parts) {
        const Bounds b = doc.worldBounds(id);
        INFO(doc.find(id)->name);
        // On plate 1...
        CHECK(plateHolding(b, s.plate) == 0);
        // ...clear of the figure, and of each other.
        const bool clear = b.min[0] >= fb.max[0] || b.max[0] <= fb.min[0] || b.min[1] >= fb.max[1] || b.max[1] <= fb.min[1];
        CHECK(clear);
        for (const Bounds& o : boxes)
            CHECK((b.min[0] >= o.max[0] || b.max[0] <= o.min[0] || b.min[1] >= o.max[1] || b.max[1] <= o.min[1]));
        if (!made.together)
            boxes.push_back(b);
    }
    stack.undo();
    // A plate too small for it: what doesn't fit stays beside the figure (said so).
    s.plate = {60.0, 60.0, 250.0};
    const brickfig::Made squeezed = brickfig::make(stack, doc, figure, skeleton.points, s);
    CHECK_FALSE(squeezed.onPlate);
    CHECK(doc.worldBounds(squeezed.parts[0]).min[0] > fb.max[0]);
}

TEST_CASE("Brick figure: the head's cut dragged in the view", "[brickfig]")
{
    Document doc;
    CommandStack stack(doc);
    const ObjectId figure = addFigure(stack, doc, trianglesOf(tFigure()));
    const Mesh surface = onPlate(doc, figure);
    const PosedFinish skeleton = rig::fit(surface);
    const figurestyle::NeckCut nc = figurestyle::neckCut(surface, skeleton.points);
    const double R = std::max(2.4 * nc.radius, 4.0);
    const Vec3 p = nc.point;
    // Picked in the middle, from above: it slides; dragged (seen from the side) 3 mm up, it's 3 mm higher.
    const auto middle = figurestyle::gripDisc(surface, skeleton.points, 0.0, 0.0, nc, R, {p[0], p[1], p[2] + 100}, {0, 0, -1});
    REQUIRE(middle);
    CHECK_FALSE(middle->tipping);
    const auto up = figurestyle::dragDisc(*middle, {p[0] + 100, p[1], p[2] + 3.0}, {-1, 0, 0});
    CHECK_THAT(up[0], WithinAbs(3.0 * nc.normal[2], 0.3));
    CHECK(up[1] == 0.0);
    // Missed: nothing.
    CHECK_FALSE(figurestyle::gripDisc(surface, skeleton.points, 0.0, 0.0, nc, R, {p[0] + 3 * R, p[1], p[2] + 100}, {0, 0, -1}));
    // Picked at its front edge (-Y) and dragged down: it tips forward.
    const Vec3 front{p[0], p[1] - 0.9 * R, p[2]};
    const auto edge = figurestyle::gripDisc(surface, skeleton.points, 0.0, 0.0, nc, R, {front[0], front[1], front[2] + 100}, {0, 0, -1});
    REQUIRE(edge);
    CHECK(edge->tipping);
    const auto tipped = figurestyle::dragDisc(*edge, {front[0] + 100, front[1], front[2] - 2.0}, {-1, 0, 0});
    CHECK(tipped[1] > 3.0);
    CHECK(tipped[1] <= figurestyle::kMostTilt);
    CHECK(tipped[0] == 0.0);
    // ...and up: back.
    CHECK(figurestyle::dragDisc(*edge, {front[0] + 100, front[1], front[2] + 2.0}, {-1, 0, 0})[1] < -3.0);
}

TEST_CASE("Brick figure: the head sized across the face by two points", "[brickfig]")
{
    Document doc;
    CommandStack stack(doc);
    const ObjectId figure = addFigure(stack, doc, trianglesOf(tFigure()));
    const Mesh surface = onPlate(doc, figure);
    const PosedFinish skeleton = rig::fit(surface);
    brickfig::Settings s;
    s.height = 80.0;
    // The points picked on the head's sides, as clicked in the view (straight on).
    const auto left = firstHit(surface, Ray{{60, 0, 137}, {-1, 0, 0}});
    const auto right = firstHit(surface, Ray{{-60, 0, 137}, {1, 0, 0}});
    REQUIRE(left);
    REQUIRE(right);
    CHECK_THAT((*left)[0], WithinAbs(10.0, 0.8));
    s.headWidthPoints = std::array<Vec3, 2>{Vec3{(*left)[0], (*left)[1], (*left)[2]}, Vec3{(*right)[0], (*right)[1], (*right)[2]}};
    const double across = (*left)[0] - (*right)[0];
    // The head as wide as the toys' face (10.11 mm at their 41.83 mm) between them, whatever its height.
    const auto parts = brickfig::build(doc, figure, skeleton.points, s, true);
    const Bounds head = parts[0].mesh.bounds();
    const double want = 10.11 / brickfig::kStandardHeight * s.height;
    CHECK_THAT(double(head.size()[0]), WithinAbs(want * 20.0 / across, 0.8));
    // Their own width; Head size on top.
    s.headWidth = 12.0;
    s.headSize = 1.2;
    const Bounds bigger = brickfig::build(doc, figure, skeleton.points, s, true)[0].mesh.bounds();
    CHECK_THAT(double(bigger.size()[0]), WithinAbs(12.0 * 1.2 * 20.0 / across, 0.8));
    // The same point twice: said.
    s.headWidthPoints = std::array<Vec3, 2>{(*s.headWidthPoints)[0], (*s.headWidthPoints)[0]};
    CHECK_THROWS_AS(brickfig::build(doc, figure, skeleton.points, s, true), std::invalid_argument);
    // Too wide: checked.
    s.headWidthPoints.reset();
    s.headWidth = 0.7 * s.height;
    CHECK_THROWS_AS(brickfig::check(s), std::invalid_argument);
}

// Slice 176: a bust or a head alone keeps all its head; a hand raised over the head isn't kept;
// long hair below the cut, painted, kept and squared off round the torso; centred on a feature.
namespace {

MeshSolid capsules(const std::vector<Capsule>& parts, const Bounds& box, double edge = 1.2)
{
    return meshkernel::levelSet(
        [&](const Vec3& q) {
            double best = -1e9;
            for (const Capsule& c : parts)
                best = std::max(best, capsuleField(c, q));
            return best;
        },
        box, edge, 0.0);
}

}  // namespace

TEST_CASE("Brick figure: a bust keeps all its head", "[brickfig][bust]")
{
    Document doc;
    CommandStack stack(doc);
    // Shoulders and chest, a neck, a big head: a bust 80 mm tall.
    Bounds box;
    box.expand(-45, -22, -2);
    box.expand(45, 22, 84);
    const MeshSolid bust = capsules({{{-28, 0, 14}, {28, 0, 14}, 14},  // the shoulders
                                     {{0, 0, 4}, {0, 0, 24}, 18},      // the chest
                                     {{0, 0, 26}, {0, 0, 44}, 7},      // the neck
                                     {{0, -2, 58}, {0, -2, 62}, 18}},  // the head, 36 wide, 82 tall at its top
                                    box);
    const ObjectId figure = addFigure(stack, doc, trianglesOf(bust));
    const PosedFinish skeleton = rig::fit(onPlate(doc, figure));
    brickfig::Settings s;
    s.height = 60.0;
    // Wherever the cut is put on the neck, all the head above it: a sphere's width, its top kept.
    for (const double raise : {-4.0, 0.0, 4.0}) {
        s.raise = raise;
        const auto parts = brickfig::build(doc, figure, skeleton.points, s, true);
        const Bounds head = parts[0].mesh.bounds();
        INFO("raise " << raise);
        CHECK(head.size()[0] > 0.75 * head.size()[2]);  // (36 wide, about 44 tall over the cut)
        CHECK(head.size()[1] > 0.75 * head.size()[2]);
    }
    // And by a mask over the head.
    s.raise = 0.0;
    const Bounds b = doc.worldBounds(figure);
    MaskDab dab;
    dab.centre = {b.center()[0], b.center()[1] - 2.0, b.min[2] + 60.0};
    dab.radius = 22.0;
    s.headMask = {dab};
    const Bounds masked = brickfig::build(doc, figure, skeleton.points, s, true)[0].mesh.bounds();
    CHECK(masked.size()[0] > 0.75 * masked.size()[2]);
}

TEST_CASE("Brick figure: a hand over the head isn't kept; long hair is, round the torso", "[brickfig][hair]")
{
    Document doc;
    CommandStack stack(doc);
    // The T figure with one arm raised over its head, and long hair down its back to 96 mm.
    Bounds box;
    box.expand(-85, -25, -2);
    box.expand(85, 26, 175);
    std::vector<Capsule> parts{
        {{0, 0, 62}, {0, 0, 112}, 12},  {{0, 0, 112}, {0, 0, 128}, 5},  {{0, 0, 136}, {0, 0, 138}, 10},
        {{-12, 0, 118}, {-72, 0, 118}, 4.5},                              // left arm out
        {{12, 0, 118}, {22, 0, 160}, 4.5},                                // right arm raised over the head
        {{9, 0, 62}, {12, 0, 7}, 6},    {{-9, 0, 62}, {-12, 0, 7}, 6},
        {{12, 2, 4}, {12, -14, 3.5}, 3.5}, {{-12, 2, 4}, {-12, -14, 3.5}, 3.5},
    };
    const MeshSolid plain = capsules(parts, box, 1.5);
    parts.push_back({{-6, 10, 136}, {-6, 15, 96}, 4.0});  // the hair: two hanks down the back
    parts.push_back({{6, 10, 136}, {6, 15, 96}, 4.0});
    const MeshSolid haired = capsules(parts, box, 1.5);

    // The raised hand: not part of the head.
    {
        const ObjectId figure = addFigure(stack, doc, trianglesOf(plain));
        const PosedFinish skeleton = rig::fit(onPlate(doc, figure));
        brickfig::Settings s;
        s.height = 60.0;
        const Bounds head = brickfig::build(doc, figure, skeleton.points, s, true)[0].mesh.bounds();
        CHECK(head.size()[0] < 1.3 * head.size()[1]);  // (just the head, as wide as deep)
        stack.undo();
    }
    // Long hair: kept below the cut where it's painted, nothing of it where the torso goes.
    const ObjectId figure = addFigure(stack, doc, trianglesOf(haired));
    const PosedFinish skeleton = rig::fit(onPlate(doc, figure));
    brickfig::Settings s;
    s.height = 60.0;
    // Where the shape's own (0, 0, 0) went on the plate.
    const Bounds b = doc.worldBounds(figure), own = meshkernel::bounds(haired);
    const double x0 = double(b.min[0] - own.min[0]), y0 = double(b.min[1] - own.min[1]);
    const double z0 = double(b.min[2] - own.min[2]);
    for (const double z : {100.0, 108.0, 116.0, 124.0, 132.0})
        for (const double x : {-6.0, 6.0}) {
            MaskDab dab;
            dab.centre = {x0 + x, y0 + 15.0, z0 + z};
            dab.radius = 5.0;
            s.headMask.push_back(dab);
        }
    s.longHair = true;
    brickfig::Settings cutAlone = s;
    cutAlone.headMask.clear();
    const Bounds cutOnly = brickfig::build(doc, figure, skeleton.points, cutAlone, true)[0].mesh.bounds();
    const auto made = brickfig::build(doc, figure, skeleton.points, s);
    const Bounds head = made[0].mesh.bounds(), torso = made[1].mesh.bounds();
    // Down past the torso's top behind it.
    CHECK(head.min[2] < cutOnly.min[2] - 3.0);
    CHECK(head.min[2] < torso.max[2] - 3.0);
    // Clear of the torso.
    const MeshSolid hs = meshkernel::fromTriangles(made[0].mesh.positions, made[0].mesh.indices);
    const MeshSolid ts = meshkernel::fromTriangles(made[1].mesh.positions, made[1].mesh.indices);
    CHECK(meshkernel::volume(meshkernel::intersected({hs, ts})) < 0.05);
    // Behind it, not in it.
    CHECK(head.max[1] > torso.max[1] + 0.5);
    // The hair solid, as thick as it is (slice 178: it was the painted skin capped across, paper thin).
    const auto below = [&](const brickfig::Part& h) {
        const MeshSolid m = meshkernel::fromTriangles(h.mesh.positions, h.mesh.indices);
        const Bounds hb = h.mesh.bounds();
        const double z = double(cutOnly.min[2]) - 1.0;
        return meshkernel::intersected({m, boxOf({hb.min[0] - 1, hb.min[1] - 1, hb.min[2] - 1}, {hb.max[0] + 1, hb.max[1] + 1, z})});
    };
    const MeshSolid hair = below(made[0]);
    const Bounds hairBox = meshkernel::bounds(hair);
    CHECK(hairBox.size()[1] > 2.0);
    CHECK(meshkernel::volume(hair) > 0.25 * hairBox.size()[0] * hairBox.size()[1] * hairBox.size()[2]);

    // A hollow scan (its walls 1.2 mm; both arms out), made solid: the same hair as the solid figure's.
    parts[4] = {{12, 0, 118}, {72, 0, 118}, 4.5};
    const MeshSolid straight = capsules(parts, box, 1.5);
    std::vector<Capsule> inner = parts;
    for (Capsule& c : inner)
        c.r -= 1.2;
    const MeshSolid hollow = meshkernel::subtracted(straight, {capsules(inner, box, 1.5)});
    REQUIRE(meshkernel::volume(hollow) < 0.6 * meshkernel::volume(straight));
    const auto hairOf = [&](ObjectId id) {
        const Bounds at = doc.worldBounds(id), own2 = meshkernel::bounds(straight);
        brickfig::Settings t = s;
        t.headMask.clear();
        for (const double z : {100.0, 108.0, 116.0, 124.0, 132.0})
            for (const double x : {-6.0, 6.0}) {
                MaskDab dab;
                dab.centre = {double(at.min[0] - own2.min[0]) + x, double(at.min[1] - own2.min[1]) + 15.0,
                              double(at.min[2] - own2.min[2]) + z};
                dab.radius = 5.0;
                t.headMask.push_back(dab);
            }
        return below(brickfig::build(doc, id, rig::fit(onPlate(doc, id)).points, t)[0]);
    };
    const ObjectId solidFigure = addFigure(stack, doc, trianglesOf(straight));
    const double solidHair = meshkernel::volume(hairOf(solidFigure));
    const ObjectId scan = addFigure(stack, doc, trianglesOf(hollow));
    Body filled;
    filled.id = doc.allocateId();
    filled.name = "Made Solid";
    filled.boolean = BooleanSpec{};
    filled.boolean->op = BooleanOp::MakeSolid;
    filled.boolean->operands = {scan};
    filled.boolean->makeSolid = MakeSolidFinish{};
    stack.execute(std::make_unique<CombineCommand>(filled));
    CHECK_THAT(meshkernel::volume(doc.meshSolid(filled.id)), WithinRel(meshkernel::volume(straight), 0.03));
    // Its hair below the cut solid too (where the neck's cut comes isn't quite the same on the copy, so
    // nor is how much of it's below).
    const MeshSolid scanHair = hairOf(filled.id);
    const Bounds sh = meshkernel::bounds(scanHair);
    CHECK(sh.size()[1] > 2.0);
    CHECK(meshkernel::volume(scanHair) > 0.25 * sh.size()[0] * sh.size()[1] * sh.size()[2]);
    CHECK(solidHair > 0.0);
}

TEST_CASE("Brick figure: the head centred on a feature", "[brickfig]")
{
    Document doc;
    CommandStack stack(doc);
    const ObjectId figure = addFigure(stack, doc, trianglesOf(tFigure()));
    const Mesh surface = onPlate(doc, figure);
    const PosedFinish skeleton = rig::fit(surface);
    brickfig::Settings s;
    s.height = 60.0;
    // A point 3 mm to the right of the head's middle (as you face it): the head moved left to put it
    // over the post.
    const Bounds b = doc.worldBounds(figure);
    const Vec3 nose{b.center()[0] + 3.0, b.min[1], b.min[2] + 137.0};
    const double side = brickfig::sideToCentre(doc, figure, skeleton.points, s, nose);
    CHECK(side < 0);
    const Bounds plainHead = brickfig::build(doc, figure, skeleton.points, s, true)[0].mesh.bounds();
    const double scale = plainHead.size()[0] / 20.0;  // (the head 20 mm across)
    CHECK_THAT(side, WithinAbs(-3.0 * scale, 0.15 * scale + 0.1));
    // Made with it: the head that much to the left.
    s.headSide = side;
    const auto parts = brickfig::build(doc, figure, skeleton.points, s, true);
    CHECK_THAT(double(parts[0].mesh.bounds().center()[0]), WithinAbs(double(plainHead.center()[0]) + side, 0.2));
}

TEST_CASE("Brick figure: the toys' 4.9 mm neck stud, the head's collar, a round lug for the legs", "[brickfig][stud]")
{
    // The post's width across, by a thin slice through it half way up.
    const auto postAcross = [](const brickfig::Settings& s) {
        const auto parts = brickfig::body(s);
        const brickfig::Seat seat = brickfig::seatFor(s);
        const MeshSolid torso = meshkernel::fromTriangles(parts[0].mesh.positions, parts[0].mesh.indices);
        const double zz = seat.z + seat.postHeight / 2;
        const MeshSolid slab = boxOf({-20, -20, zz - 0.1}, {20, 20, zz + 0.1});
        const Bounds b = meshkernel::bounds(meshkernel::intersected({torso, slab}));
        return std::array<double, 2>{double(b.size()[0]), double(b.size()[1])};
    };
    brickfig::Settings s;  // (41 mm)
    auto across = postAcross(s);
    CHECK_THAT(across[0], WithinAbs(4.9, 0.08));
    CHECK_THAT(across[1], WithinAbs(4.9, 0.08));
    // Set, it stays 4.9 mm at any height.
    s.postDiameter = 4.9;
    s.height = 36.0;
    s.grip = 2.0;
    s.studHole = 0.0;  // (too narrow at 36 mm for 5 mm holes)
    CHECK_THAT(postAcross(s)[0], WithinAbs(4.9, 0.08));
    s.height = 60.0;
    CHECK_THAT(postAcross(s)[0], WithinAbs(4.9, 0.08));
    CHECK(brickfig::seatFor(s).postRadius == 2.45);
    s.postDiameter = 0.5;
    CHECK_THROWS_AS(brickfig::check(s), std::invalid_argument);
    s.postDiameter = 30.0;
    CHECK_THROWS_AS(brickfig::check(s), std::invalid_argument);

    // The lug between the legs (on the hips) round about their axle, as the legs' tops: as deep as a
    // leg there.
    s = brickfig::Settings{};
    const auto parts = brickfig::body(s);
    const MeshSolid torso = meshkernel::fromTriangles(parts[5].mesh.positions, parts[5].mesh.indices);
    const MeshSolid leg = meshkernel::fromTriangles(parts[3].mesh.positions, parts[3].mesh.indices);
    const double axle = 13.96 - 3.54;
    const MeshSolid middle = boxOf({-0.2, -20, axle - 20}, {0.2, 20, axle - 0.3});  // (below the axle)
    const Bounds lug = meshkernel::bounds(meshkernel::intersected({torso, middle}));
    const double cut = axle + 0.5;  // (the leg's round top, by the axle)
    const Bounds legTop = meshkernel::bounds(meshkernel::intersected({leg, boxOf({-30, -30, cut - 0.1}, {30, 30, cut + 0.1})}));
    CHECK_THAT(double(lug.size()[1]), WithinAbs(double(legTop.size()[1]) - 2 * s.fit, 0.3));
    CHECK_THAT(double(lug.min[2]), WithinAbs(axle - 3.54 + s.fit, 0.3));

    // The head stands on its collar, part of it: 6.52 mm across and 1.2 mm tall, on the torso's top.
    Document doc;
    CommandStack stack(doc);
    const ObjectId figure = addFigure(stack, doc, trianglesOf(tFigure()));
    const PosedFinish skeleton = rig::fit(onPlate(doc, figure));
    for (const bool preview : {false, true}) {
        const auto made = brickfig::build(doc, figure, skeleton.points, s, preview);
        const MeshSolid head = meshkernel::fromTriangles(made[0].mesh.positions, made[0].mesh.indices);
        const Bounds hb = meshkernel::bounds(head);
        const double top = brickfig::seatFor(s).z;
        CHECK_THAT(double(hb.min[2]), WithinAbs(top, 0.05));
        // (wherever it's put on the plate)
        const double cx = (hb.min[0] + hb.max[0]) / 2, cy = (hb.min[1] + hb.max[1]) / 2;
        const MeshSolid ring = boxOf({cx - 20, cy - 20, top + 0.3}, {cx + 20, cy + 20, top + 0.9});
        const Bounds cb = meshkernel::bounds(meshkernel::intersected({head, ring}));
        CHECK_THAT(double(cb.size()[0]), WithinAbs(6.52, 0.15));
        CHECK_THAT(double(cb.size()[1]), WithinAbs(6.52, 0.15));
        // The head above it, its full height over the collar.
        CHECK_THAT(double(hb.max[2]), WithinAbs(s.height, 0.8));
    }
}

TEST_CASE("Brick figure: stud holes under the feet and in the backs of the legs", "[brickfig][studholes]")
{
    brickfig::Settings s;  // the toys' size, 5 mm holes
    const auto parts = brickfig::body(s);
    REQUIRE(parts.size() == 6);
    const MeshSolid left = meshkernel::fromTriangles(parts[3].mesh.positions, parts[3].mesh.indices);
    const MeshSolid right = meshkernel::fromTriangles(parts[4].mesh.positions, parts[4].mesh.indices);
    const auto in = [](const MeshSolid& m, Vec3 lo, Vec3 hi) { return meshkernel::volume(meshkernel::intersected({m, boxOf(lo, hi)})); };
    const double foot = 0.015 * s.height / 2;  // (the foot's a little forward)
    for (const double x : {4.0, -4.0}) {
        const MeshSolid& leg = x > 0 ? left : right;
        // Up into the foot, a stud's pitch from the middle: empty 1.9 mm up, 5 mm across.
        CHECK(in(leg, {x - 1.6, -1.6 - foot, 0.05}, {x + 1.6, 1.6 - foot, 1.8}) < 0.05);
        CHECK(in(leg, {x - 1.6, -1.6 - foot, 2.0}, {x + 1.6, 1.6 - foot, 2.3}) > 1.0);  // (a roof over it)
        // Two into the back, one over the other 8 mm apart, the upper one just under the hips.
        const double backY = 7.83 / 2, upper = 13.96 - 2.5 - 0.15;
        for (const double backZ : {upper, upper - 8.0}) {
            CHECK(in(leg, {x - 1.6, backY - 1.2, backZ - 1.6}, {x + 1.6, backY + 1.0, backZ + 1.6}) < 0.05);
            CHECK(in(leg, {x - 1.6, backY - 3.0, backZ - 1.6}, {x + 1.6, backY - 2.1, backZ + 1.6}) > 1.0);
        }
        CHECK(in(leg, {x - 1.6, backY - 1.8, 7.6}, {x + 1.6, backY - 0.2, 8.6}) > 1.0);  // (leg between them)
    }
    // Their middles 8 mm apart: a hole each side of x = 4 is a hole, outside it isn't.
    CHECK(in(left, {6.6, -1, 0.05}, {6.9, 1, 1.5}) > 0.05);
    // None.
    s.studHole = 0.0;
    const auto plain = brickfig::body(s);
    const MeshSolid solidLeg = meshkernel::fromTriangles(plain[3].mesh.positions, plain[3].mesh.indices);
    CHECK(in(solidLeg, {2.4, -1.6, 0.05}, {5.6, 1.6, 1.8}) > 10.0);
    CHECK(meshkernel::volume(solidLeg) > meshkernel::volume(left) + 40.0);
    // Too big for the legs.
    s.studHole = 7.0;
    CHECK_THROWS_AS(brickfig::check(s), std::invalid_argument);
    s.studHole = 5.0;
    s.height = 33.0;
    CHECK_THROWS_AS(brickfig::check(s), std::invalid_argument);
}

TEST_CASE("Brick figure: the arms clip into the torso", "[brickfig][clip]")
{
    brickfig::Settings s;  // the toys' size, fit 0.15
    const auto parts = brickfig::body(s);
    const MeshSolid torso = meshkernel::fromTriangles(parts[0].mesh.positions, parts[0].mesh.indices);
    const MeshSolid arm = meshkernel::fromTriangles(parts[1].mesh.positions, parts[1].mesh.indices);
    const auto in = [](const MeshSolid& m, Vec3 lo, Vec3 hi) { return meshkernel::volume(meshkernel::intersected({m, boxOf(lo, hi)})); };
    // Where the peg goes: along X at the shoulders' height, from the hole's end (`bottom`) outwards.
    const double T = s.height, mouth = 1.96 / brickfig::kStandardHeight * T;  // (the toys' true R1.96)
    const Bounds tb = meshkernel::bounds(torso);
    const double sz = 28.88 / brickfig::kStandardHeight * T - 0.065 * T;  // (the shoulders' height)
    // The hole's end: the deepest point of the empty space along the axis.
    double bottom = 0;
    for (double x = 0.0; x < double(tb.max[0]); x += 0.05)
        if (in(torso, {x, -0.05, sz - 0.05}, {x + 0.05, 0.05, sz + 0.05}) < 1e-6) {
            bottom = x;
            break;
        }
    REQUIRE(bottom > 0.5);
    // Inside, wider than the mouth (empty in a ring between them); at the mouth, not.
    const double r = mouth + 0.12;
    CHECK(in(torso, {bottom + 0.4, r - 0.02, sz - 0.03}, {bottom + 0.9, r + 0.02, sz + 0.03}) < 1e-4);
    CHECK(in(torso, {bottom + 1.8, r - 0.02, sz - 0.03}, {bottom + 2.2, r + 0.02, sz + 0.03}) > 1e-4);
    // The arm's peg: its tip at bottom + fit, a rim 0.1 bigger than the mouth past the slope.
    const double tip = bottom + s.fit;
    CHECK(in(arm, {tip + 0.45, -0.03, sz + mouth + 0.06}, {tip + 0.8, 0.03, sz + mouth + 0.09}) < 1e-6);  // (the slit)
    CHECK(in(arm, {tip + 0.45, mouth + 0.02, sz - 0.1}, {tip + 0.8, mouth + 0.08, sz + 0.1}) > 1e-4);  // the rim, side on
    CHECK(in(arm, {tip + 1.4, mouth + 0.02, sz - 0.1}, {tip + 1.8, mouth + 0.08, sz + 0.1}) < 1e-6);   // past it, the peg
    // The slit: nothing within 0.08 of the middle along the peg, to the torso's side.
    CHECK(in(arm, {tip + 0.1, -0.08, sz - 0.5}, {tip + 2.5, 0.08, sz + 0.5}) < 1e-6);
    CHECK(in(arm, {tip + 0.1, 0.15, sz - 0.5}, {tip + 2.5, 0.4, sz + 0.5}) > 0.1);
}

TEST_CASE("Brick figure: a standard brick head with the figure's face", "[brickfig][brickhead]")
{
    // The figure with a nose on its face (facing -Y).
    std::vector<Capsule> parts{
        {{0, 0, 62}, {0, 0, 112}, 12}, {{0, 0, 112}, {0, 0, 128}, 5}, {{0, 0, 136}, {0, 0, 138}, 10},
        {{0, -9.0, 135.5}, {0, -11.5, 134.0}, 2.2},  // the nose
        {{12, 0, 118}, {50, 0, 90}, 4.5}, {{-12, 0, 118}, {-50, 0, 90}, 4.5},
        {{9, 0, 62}, {12, 0, 7}, 6}, {{-9, 0, 62}, {-12, 0, 7}, 6},
        {{12, 2, 4}, {12, -14, 3.5}, 3.5}, {{-12, 2, 4}, {-12, -14, 3.5}, 3.5},
    };
    Bounds box;
    box.expand(-60, -30, -5);
    box.expand(60, 30, 155);
    const MeshSolid shape = capsules(parts, box, 1.0);
    Document doc;
    CommandStack stack(doc);
    const ObjectId figure = addFigure(stack, doc, trianglesOf(shape));
    const rig::Points points = rig::fit(onPlate(doc, figure)).points;
    const Bounds at = doc.worldBounds(figure), own = meshkernel::bounds(shape);
    const auto plate = [&](double x, double y, double z) {
        return Vec3{x + at.min[0] - own.min[0], y + at.min[1] - own.min[1], z + at.min[2] - own.min[2]};
    };
    brickfig::Settings s;  // the toys' size
    s.headStyle = brickfig::HeadStyle::BrickRound;
    s.facePoints = std::array<Vec3, 3>{plate(3.5, -9.2, 140.0), plate(-3.5, -9.2, 140.0), plate(0, -8.4, 129.5)};
    const auto headOf = [&](const brickfig::Settings& t) {
        const auto made = brickfig::build(doc, figure, points, t);
        const Bounds torso = made[1].mesh.bounds();
        const Bounds h = made[0].mesh.bounds();
        // (about the torso's middle: the head's on its post)
        const double cx = (torso.min[0] + torso.max[0]) / 2, cy = (torso.min[1] + torso.max[1]) / 2;
        return std::array<double, 6>{h.min[0] - cx, h.max[0] - cx, h.min[1] - cy, h.max[1] - cy, h.min[2] - torso.max[2] + 4.9 / 2,
                                     h.max[2] - h.min[2]};
    };
    const double R = 10.11 / 2;
    auto h = headOf(s);
    CHECK_THAT(h[1] - h[0], WithinAbs(2 * R, 0.15));                // as wide as the toys'
    CHECK_THAT(h[3], WithinAbs(R, 0.1));                            // round at the back
    CHECK_THAT(h[5], WithinAbs(1.21 + 9.74 + 2.0, 0.15));            // collar, head and stud
    // The face as it is (slice 184): its nose standing out in proportion (its 2.5 mm, and the face's
    // own rise up and down it, at about half size), not pressed flat.
    const double asIs = -h[2] - R;
    CHECK(asIs > 1.5);
    CHECK(asIs < 4.0);
    // Half as deep: half as far out.
    s.faceDepth = 0.5;
    CHECK_THAT(-headOf(s)[2] - R, WithinAbs(asIs / 2, 0.25));
    s.faceDepth = 1.0;
    // Set in 0.5 mm: all of it 0.5 mm further in.
    s.faceInset = 0.5;
    CHECK_THAT(-headOf(s)[2] - R, WithinAbs(asIs - 0.5, 0.1));
    s.faceInset = 0.0;
    // A limit: no more than 0.8 out (pressed in, so still out near that).
    s.faceStandOut = 0.8;
    h = headOf(s);
    CHECK(h[2] > -R - 0.85);
    CHECK(h[2] < -R - 0.5);
    s.faceStandOut = 0.0;
    // Flat in front: the flat 0.7 of the way out, the face on it as it is.
    s.headStyle = brickfig::HeadStyle::BrickFlat;
    h = headOf(s);
    CHECK(h[2] < -0.7 * R - 1.5);
    CHECK_THAT(h[3], WithinAbs(R, 0.1));
    // The face painted instead.
    s.headStyle = brickfig::HeadStyle::BrickRound;
    s.facePoints.reset();
    for (const double x : {-5.0, 0.0, 5.0})
        for (const double z : {130.0, 135.0, 140.0}) {
            MaskDab dab;
            dab.centre = plate(x, -9.5, z);
            dab.radius = 3.5;
            s.faceMask.push_back(dab);
        }
    h = headOf(s);
    CHECK(h[2] < -R - 0.4);  // (painted wider than the face: it's made smaller)
    // Its stud hollow: nothing in the middle just under its top.
    {
        const auto made = brickfig::build(doc, figure, points, s);
        const MeshSolid head = meshkernel::fromTriangles(made[0].mesh.positions, made[0].mesh.indices);
        const Bounds hb = meshkernel::bounds(head);
        const double cx = (made[1].mesh.bounds().min[0] + made[1].mesh.bounds().max[0]) / 2,
                     cy = (made[1].mesh.bounds().min[1] + made[1].mesh.bounds().max[1]) / 2;
        CHECK(meshkernel::volume(meshkernel::intersected({head, boxOf({cx - 1, cy - 1, hb.max[2] - 1.2}, {cx + 1, cy + 1, hb.max[2] - 0.1})})) < 0.01);
        CHECK(meshkernel::volume(meshkernel::intersected({head, boxOf({cx + 1.7, cy - 0.3, hb.max[2] - 1.2}, {cx + 2.3, cy + 0.3, hb.max[2] - 0.1})})) > 0.1);
    }
    // No face chosen.
    s.faceMask.clear();
    CHECK_THROWS_AS(brickfig::build(doc, figure, points, s), std::invalid_argument);
    s.faceInset = 3.5;
    CHECK_THROWS_AS(brickfig::check(s), std::invalid_argument);
    s.faceInset = 0.0;
    s.faceDepth = 0.1;
    CHECK_THROWS_AS(brickfig::check(s), std::invalid_argument);
}

TEST_CASE("Brick figure: the hair as a piece that goes on the brick head", "[brickfig][brickhair]")
{
    // The figure with a nose, and hair over the top and back of its head (facing -Y).
    std::vector<Capsule> parts{
        {{0, 0, 62}, {0, 0, 112}, 12}, {{0, 0, 112}, {0, 0, 128}, 5}, {{0, 0, 136}, {0, 0, 138}, 10},
        {{0, -9.0, 135.5}, {0, -11.5, 134.0}, 2.2},  // the nose
        {{0, 2.5, 140}, {0, 3.5, 143}, 10.8},        // the hair
        {{0, 10, 138}, {0, 16, 108}, 4.0},           // and down its back (slice 186)
        {{9, 2, 134}, {15, 3, 104}, 2.5},            // and a lock over its left shoulder (slice 187)
        {{12, 0, 118}, {50, 0, 90}, 4.5}, {{-12, 0, 118}, {-50, 0, 90}, 4.5},
        {{9, 0, 62}, {12, 0, 7}, 6}, {{-9, 0, 62}, {-12, 0, 7}, 6},
        {{12, 2, 4}, {12, -14, 3.5}, 3.5}, {{-12, 2, 4}, {-12, -14, 3.5}, 3.5},
    };
    Bounds box;
    box.expand(-60, -30, -5);
    box.expand(60, 30, 160);
    const MeshSolid shape = capsules(parts, box, 1.0);
    Document doc;
    CommandStack stack(doc);
    const ObjectId figure = addFigure(stack, doc, trianglesOf(shape));
    const rig::Points points = rig::fit(onPlate(doc, figure)).points;
    const Bounds at = doc.worldBounds(figure), own = meshkernel::bounds(shape);
    const auto plate = [&](double x, double y, double z) {
        return Vec3{x + at.min[0] - own.min[0], y + at.min[1] - own.min[1], z + at.min[2] - own.min[2]};
    };
    brickfig::Settings s;  // the toys' size
    s.headStyle = brickfig::HeadStyle::BrickRound;
    s.facePoints = std::array<Vec3, 3>{plate(3.5, -9.2, 140.0), plate(-3.5, -9.2, 140.0), plate(0, -8.4, 129.5)};
    for (const Vec3& c : {Vec3{0, 0, 154}, Vec3{0, 8, 148}, Vec3{0, 12, 140}, Vec3{8, 4, 147}, Vec3{-8, 4, 147},
                          Vec3{10, 8, 140}, Vec3{-10, 8, 140}, Vec3{5, -5, 151}, Vec3{-5, -5, 151},
                          Vec3{0, 14, 128}, Vec3{0, 17, 118}, Vec3{0, 19, 108},
                          Vec3{11, 2, 125}, Vec3{13, 3, 115}, Vec3{15, 3, 106}}) {
        MaskDab dab;
        dab.centre = plate(c[0], c[1], c[2]);
        dab.radius = 6.0;
        s.hairMask.push_back(dab);
    }
    REQUIRE_NOTHROW(brickfig::check(s));
    const auto made = brickfig::build(doc, figure, points, s);
    REQUIRE(made.back().name == "Hair");
    const MeshSolid head = meshkernel::fromTriangles(made[0].mesh.positions, made[0].mesh.indices);
    const MeshSolid hair = meshkernel::fromTriangles(made.back().mesh.positions, made.back().mesh.indices);
    REQUIRE(!meshkernel::isEmpty(hair));
    const Bounds hb = meshkernel::bounds(head), rb = meshkernel::bounds(hair), tb = made[1].mesh.bounds();
    const double cx = (tb.min[0] + tb.max[0]) / 2, cy = (tb.min[1] + tb.max[1]) / 2;
    // On the head, not into it (the fit between them, but at the stud, which it grips).
    CHECK(meshkernel::volume(meshkernel::intersected({head, hair})) < 0.05);
    // Over its top, at least a wall thick over the stud; and round its back.
    CHECK(double(rb.max[2]) > double(hb.max[2]) + 0.75);
    CHECK(double(rb.max[1]) > double(hb.max[1]) + 0.75);
    CHECK(double(rb.min[0]) < double(hb.min[0]) - 0.75);
    CHECK(double(rb.max[0]) > double(hb.max[0]) + 0.75);
    // Nothing on the torso.
    CHECK(double(rb.min[2]) > double(hb.min[2]) + 0.1);
    // The stud gripped: hair round it, right up against its side, not over the face.
    const double studO = 3.08 / 2 + 0.90, top = double(hb.max[2]);
    CHECK(meshkernel::volume(meshkernel::intersected({hair, boxOf({cx + studO + 0.02, cy - 0.3, top - 1.2}, {cx + studO + 0.3, cy + 0.3, top - 0.4})})) > 0.05);
    CHECK(meshkernel::volume(meshkernel::intersected({hair, boxOf({cx - 2, double(hb.min[1]) - 2, top - 8.0}, {cx + 2, double(hb.min[1]) + 1.5, top - 5.0})})) < 0.01);
    // Hanging below the head (slice 186): down its back, past the shoulders, clear of the torso.
    s.hairBelow = true;
    const auto hanging = brickfig::build(doc, figure, points, s);
    REQUIRE(hanging.back().name == "Hair");
    const MeshSolid longHair = meshkernel::fromTriangles(hanging.back().mesh.positions, hanging.back().mesh.indices);
    const Bounds lb = meshkernel::bounds(longHair);
    CHECK(double(lb.min[2]) < double(hb.min[2]) - 4.0);
    CHECK(double(lb.max[1]) > double(tb.max[1]) + 0.5);  // (behind the torso)
    for (std::size_t i = 0; i + 1 < hanging.size(); ++i) {
        INFO(hanging[i].name);
        const MeshSolid part = meshkernel::fromTriangles(hanging[i].mesh.positions, hanging[i].mesh.indices);
        CHECK(meshkernel::volume(meshkernel::intersected({part, longHair})) < 0.05);
    }
    // Clear of where the arms go as they turn (slice 187): round the arm, below its top.
    for (const auto& part : hanging) {
        if (part.name != "Left arm" && part.name != "Right arm")
            continue;
        INFO(part.name);
        const Bounds ab = part.mesh.bounds();
        const double ym = (double(ab.min[1]) + double(ab.max[1])) / 2;
        const double x0 = part.name == "Left arm" ? double(ab.max[0]) - 3.0 : double(ab.min[0]);
        CHECK(meshkernel::volume(meshkernel::intersected(
                  {longHair, boxOf({x0, ym - 4, double(ab.min[2]) + 3}, {x0 + 3.0, ym + 4, double(ab.max[2])})})) < 0.05);
    }
    // An own head can't have one.
    s.headStyle = brickfig::HeadStyle::Own;
    CHECK_THROWS_AS(brickfig::check(s), std::invalid_argument);
}
