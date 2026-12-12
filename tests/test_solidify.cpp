// SPDX-License-Identifier: GPL-3.0-or-later
#include "forge/core/CommandStack.h"
#include "forge/core/Commands.h"
#include "forge/core/Document.h"
#include "forge/core/FileFormat.h"
#include "forge/core/History.h"
#include "forge/core/MeshKernel.h"
#include "forge/core/Solidify.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>

using namespace forge;
using Catch::Matchers::WithinRel;

namespace {

constexpr double kPi = 3.14159265358979;

MeshSolid ball(double r, double edge = 0.5)
{
    Bounds b;
    b.expand(float(-r - 1), float(-r - 1), float(-r - 1));
    b.expand(float(r + 1), float(r + 1), float(r + 1));
    return meshkernel::levelSet([r](const Vec3& p) { return r - std::sqrt(p[0] * p[0] + p[1] * p[1] + p[2] * p[2]); }, b,
                                edge, 0.0);
}

Mesh surfaceOf(const MeshSolid& s)
{
    Mesh m;
    meshkernel::triangles(s, m.positions, m.indices);
    return m;
}

// The triangles as they'd come from an STL: each its own corners.
Mesh unwelded(const Mesh& m, bool keep(const Vec3&))
{
    Mesh out;
    for (std::size_t t = 0; t + 2 < m.indices.size(); t += 3) {
        Vec3 c{0, 0, 0};
        for (int v = 0; v < 3; ++v)
            for (int a = 0; a < 3; ++a)
                c[std::size_t(a)] += m.positions[3 * m.indices[t + std::size_t(v)] + std::size_t(a)] / 3.0;
        if (!keep(c))
            continue;
        for (int v = 0; v < 3; ++v) {
            for (int a = 0; a < 3; ++a)
                out.positions.push_back(m.positions[3 * m.indices[t + std::size_t(v)] + std::size_t(a)]);
            out.indices.push_back(std::uint32_t(out.indices.size()));
        }
    }
    return out;
}

}  // namespace

TEST_CASE("Make Solid: a hollow scan filled", "[solidify]")
{
    const double full = 4.0 / 3.0 * kPi * 1000.0;  // a ball 10 mm round
    const MeshSolid outer = ball(10.0);
    // Closed, the inside empty (an inner wall 1.5 mm in): filled, its outside as it was.
    const MeshSolid hollow = meshkernel::subtracted(outer, {ball(8.5)});
    REQUIRE(meshkernel::volume(hollow) < 0.45 * full);
    const MeshSolid filled = solidify::solidified(surfaceOf(hollow), 0.0, hollow);
    CHECK_THAT(meshkernel::volume(filled), WithinRel(meshkernel::volume(outer), 0.01));
    CHECK(meshkernel::pieces(filled).size() == 1);

    // Hollow and open underneath (the walls cut off flat, as a bust): filled up to the cut.
    const MeshSolid bust = meshkernel::trimmed(hollow, {0, 0, -6}, {0, 0, 1});
    const MeshSolid solidBust = meshkernel::trimmed(outer, {0, 0, -6}, {0, 0, 1});
    CHECK_THAT(meshkernel::volume(solidify::solidified(surfaceOf(bust), 0.0, bust)),
               WithinRel(meshkernel::volume(solidBust), 0.005));  // (right down to the opening)

    // Just a surface, open underneath, its triangles loose (as an STL's): made again, solid.
    const Mesh open = unwelded(surfaceOf(outer), [](const Vec3& c) { return c[2] > -6.0; });
    const MeshSolid made = solidify::solidified(open, 0.0, std::nullopt);
    CHECK_THAT(meshkernel::volume(made), WithinRel(meshkernel::volume(solidBust), 0.01));

    // A surface with a hole in its side (and none of it inside): filled, the hole sealed.
    const Mesh holed = unwelded(surfaceOf(outer), [](const Vec3& c) { return !(c[0] > 9.0 && std::abs(c[2]) < 1.0); });
    CHECK_THAT(meshkernel::volume(solidify::solidified(holed, 0.0, std::nullopt)), WithinRel(full, 0.015));
}

TEST_CASE("Make Solid: what's outside stays outside", "[solidify]")
{
    // A ring: its hole isn't filled.
    Bounds b;
    b.expand(-14, -14, -5);
    b.expand(14, 14, 5);
    const MeshSolid ring = meshkernel::levelSet(
        [](const Vec3& p) {
            const double q = std::sqrt(p[0] * p[0] + p[1] * p[1]) - 9.0;
            return 3.0 - std::sqrt(q * q + p[2] * p[2]);
        },
        b, 0.4, 0.0);
    CHECK_THAT(meshkernel::volume(solidify::solidified(surfaceOf(ring), 0.0, ring)), WithinRel(meshkernel::volume(ring), 0.005));
    // A cup with its mouth wider than the gap sealed: not filled either.
    const MeshSolid cup = meshkernel::trimmed(meshkernel::subtracted(ball(10.0), {ball(8.0)}), {0, 0, 3}, {0, 0, -1});
    CHECK_THAT(meshkernel::volume(solidify::solidified(surfaceOf(cup), 0.5, cup)), WithinRel(meshkernel::volume(cup), 0.01));
    // Upside down, it's a hollow bust's inside: filled, unless that's not wanted.
    const MeshSolid bell = meshkernel::trimmed(meshkernel::subtracted(ball(10.0), {ball(8.0)}), {0, 0, -3}, {0, 0, 1});
    CHECK(meshkernel::volume(solidify::solidified(surfaceOf(bell), 0.5, bell)) > 2.0 * meshkernel::volume(bell));
    CHECK_THAT(meshkernel::volume(solidify::solidified(surfaceOf(bell), 0.5, bell, false)),
               WithinRel(meshkernel::volume(bell), 0.01));
    CHECK_THROWS(solidify::solidified(Mesh{}, 0.0, std::nullopt));
}

TEST_CASE("Make Solid: what's nearest a painted part", "[solidify]")
{
    const MeshSolid outer = ball(10.0);
    // The top cap chosen: about the top half's volume (all nearer it than the bottom).
    const MeshSolid near = solidify::nearestTo(surfaceOf(outer), [](const Vec3& p) { return p[2] > 0; }, 12.0, 0.3);
    const MeshSolid part = meshkernel::intersected({outer, near});
    CHECK_THAT(meshkernel::volume(part), WithinRel(meshkernel::volume(outer) / 2, 0.05));
    CHECK(meshkernel::bounds(part).min[2] > -1.0);
    // Only 3 mm in: a shell.
    const MeshSolid shallow =
        meshkernel::intersected({outer, solidify::nearestTo(surfaceOf(outer), [](const Vec3& p) { return p[2] > 0; }, 3.0, 0.3)});
    CHECK(meshkernel::volume(shallow) < 0.8 * meshkernel::volume(part));
    CHECK(meshkernel::isEmpty(solidify::nearestTo(surfaceOf(outer), [](const Vec3&) { return false; }, 3.0, 0.3)));
}

TEST_CASE("Make Solid: a step on an imported scan, open or hollow", "[solidify]")
{
    Document doc;
    CommandStack stack(doc);
    // An open scan (a dome, its triangles loose), as imported: not a solid until it's made one.
    const MeshSolid outer = ball(10.0);
    const Mesh open = unwelded(surfaceOf(outer), [](const Vec3& c) { return c[2] > -6.0; });
    auto data = std::make_shared<MeshData>();
    data->positions = open.positions;
    data->indices = open.indices;
    const Bounds b = open.bounds();
    for (std::size_t i = 0; i < data->positions.size(); i += 3)
        data->positions[i + 2] -= b.min[2];
    data->size = b.size();
    MeshSpec spec;
    spec.data = data;
    spec.width = b.size()[0];
    spec.depth = b.size()[1];
    spec.height = b.size()[2];
    Body scan;
    scan.id = doc.allocateId();
    scan.spec = spec;
    scan.name = "Scan";
    stack.execute(std::make_unique<AddBodyCommand>(scan));
    CHECK_THROWS(doc.meshSolid(scan.id));

    Body step;
    step.id = doc.allocateId();
    step.name = "Made Solid";
    step.boolean = BooleanSpec{};
    step.boolean->op = BooleanOp::MakeSolid;
    step.boolean->operands = {scan.id};
    step.boolean->makeSolid = MakeSolidFinish{};
    stack.execute(std::make_unique<CombineCommand>(step));
    const double solid = meshkernel::volume(meshkernel::trimmed(outer, {0, 0, -6}, {0, 0, 1}));
    CHECK_THAT(meshkernel::volume(doc.meshSolid(step.id)), WithinRel(solid, 0.015));
    CHECK(!doc.knownProblem(step.id));
    CHECK(history::describe(doc, step.id).find("open underneath filled") != std::string::npos);

    // Saved and opened again.
    const std::string json = file::toJson(doc, "test");
    CHECK(json.find("\"makeSolid\"") != std::string::npos);
    Document again;
    again.replaceAll(file::fromJson(json, [&](const std::string&) { return file::meshToBytes(*data); }));
    const Body* back = again.find(step.id);
    REQUIRE(back);
    REQUIRE(back->boolean->makeSolid);
    CHECK(*back->boolean->makeSolid == MakeSolidFinish{});
    // Undone: just the scan.
    stack.undo();
    CHECK(doc.find(step.id) == nullptr);
}
