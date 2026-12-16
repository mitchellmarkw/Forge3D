// SPDX-License-Identifier: GPL-3.0-or-later
#include "forge/core/CommandStack.h"
#include "forge/core/Document.h"
#include "forge/core/MegaFigure.h"
#include "forge/core/MeshKernel.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>

using namespace forge;
using Catch::Approx;

namespace {

MeshSolid solidOf(const Mesh& m) { return meshkernel::fromTriangles(m.positions, m.indices); }

double overlap(const MeshSolid& a, const MeshSolid& b) { return meshkernel::volume(meshkernel::intersected({a, b})); }

void dump(const std::vector<megafig::Part>& parts, const char* path)
{
    FILE* f = std::fopen(path, "w");
    std::uint32_t base = 1;
    for (const auto& p : parts) {
        for (std::size_t i = 0; i + 2 < p.mesh.positions.size(); i += 3)
            std::fprintf(f, "v %f %f %f\n", p.mesh.positions[i], p.mesh.positions[i + 1], p.mesh.positions[i + 2]);
        for (std::size_t i = 0; i + 2 < p.mesh.indices.size(); i += 3)
            std::fprintf(f, "f %u %u %u\n", p.mesh.indices[i] + base, p.mesh.indices[i + 1] + base, p.mesh.indices[i + 2] + base);
        base += std::uint32_t(p.mesh.positions.size() / 3);
    }
    std::fclose(f);
}

}  // namespace

TEST_CASE("Mega-style figure: the pieces, and how they go together", "[megafig]")
{
    for (const auto build : {megafig::Build::Heroic, megafig::Build::Realistic}) {
        const bool heroic = build == megafig::Build::Heroic;
        INFO((heroic ? "Heroic" : "Realistic"));
        megafig::Settings s;
        s.build = build;
        const auto parts = megafig::build(s);
        if (std::getenv("FORGE_DUMP"))
            dump(parts, heroic ? "/tmp/rend/mega_heroic.obj" : "/tmp/rend/mega_real.obj");
        REQUIRE(parts.size() == 18);
        std::map<std::string, MeshSolid> p;
        Bounds all;
        for (const auto& part : parts) {
            INFO(part.name);
            const MeshSolid solid = solidOf(part.mesh);
            CHECK(meshkernel::volume(solid) > 1.0);
            p[part.name] = solid;
            const Bounds b = part.mesh.bounds();
            all.expand(b.min[0], b.min[1], b.min[2]);
            all.expand(b.max[0], b.max[1], b.max[2]);
        }
        // 50 mm tall, standing on the plate, about 24 mm across the shoulders.
        CHECK(all.min[2] > -0.01);
        CHECK(all.max[2] > 49.5);
        CHECK(all.max[2] < 50.5);
        CHECK(all.max[0] - all.min[0] > 21.0);
        CHECK(all.max[0] - all.min[0] < 26.0);
        // Mega's measured sizes: the T connector 14.3 long, its balls 11.16 across; the connector's
        // torso peg 4.5 out of its 4 mm ball, its arm peg 3.2 out of its flat face (0.5 from its middle).
        const Bounds tb = parts[2].mesh.bounds();
        CHECK(parts[2].name == "T connector");
        CHECK(tb.size()[2] == Approx(14.3).margin(0.02));
        CHECK(tb.size()[0] == Approx(11.16).margin(0.02));
        const Bounds cb = parts[10].mesh.bounds();
        CHECK(parts[10].name == "Left shoulder connector");
        CHECK(cb.size()[0] == Approx(2.0 + 2.0 + 4.5).margin(0.03));
        CHECK(cb.size()[1] == Approx(2.0 + 0.5 + 3.2).margin(0.03));
        // The right side the left's mirror.
        for (const std::string side : {"upper arm", "lower arm", "hand", "shoulder connector", "elbow connector", "thigh", "lower leg"}) {
            INFO(side);
            CHECK(std::abs(meshkernel::volume(p["Left " + side]) - meshkernel::volume(p["Right " + side])) < 0.02);
        }
        // Every joint goes together without the pieces running into each other.
        const std::vector<std::pair<std::string, std::string>> joints{
            {"Head", "Torso"},
            {"Torso", "T connector"},
            {"Waist", "T connector"},
            {"Waist", "Torso"},
            {"T connector", "Left thigh"},
            {"T connector", "Right thigh"},
            {"Waist", "Left thigh"},
            {"Left thigh", "Left lower leg"},
            {"Right thigh", "Right lower leg"},
            {"Torso", "Left shoulder connector"},
            {"Torso", "Right shoulder connector"},
            {"Left shoulder connector", "Left upper arm"},
            {"Torso", "Left upper arm"},
            {"Left upper arm", "Left elbow connector"},
            {"Left elbow connector", "Left lower arm"},
            {"Left upper arm", "Left lower arm"},
            {"Left lower arm", "Left hand"},
            {"Right lower arm", "Right hand"},
        };
        for (const auto& [a, b] : joints) {
            INFO(a << " with " << b);
            CHECK(overlap(p[a], p[b]) < 0.05);
        }
        // The foot's stud hole (empty up to 1.9 mm), the hand's grip and the back's accessory hole.
        CHECK(overlap(p["Left lower leg"], meshkernel::extruded({{{2.3, -2.9}, {5.7, -2.9}, {5.7, 0.5}, {2.3, 0.5}}}, 0.1, 1.8)) < 0.02);
        CHECK(overlap(p["Left lower leg"], meshkernel::extruded({{{2.0, -3.2}, {6.0, -3.2}, {6.0, 0.8}, {2.0, 0.8}}}, 2.0, 2.5)) > 1.0);
        const double hx = heroic ? 9.2 : 8.7, hz = 18.21;  // (the grip's middle)
        CHECK(overlap(p["Left hand"], meshkernel::extruded({{{hx - 1.1, -4}, {hx + 1.1, -4}, {hx + 1.1, 4}, {hx - 1.1, 4}}}, hz - 1.1, hz + 1.1)) < 0.02);
        CHECK(overlap(p["Left hand"], meshkernel::extruded({{{hx - 2.5, -4}, {hx + 2.5, -4}, {hx + 2.5, 4}, {hx - 2.5, 4}}}, hz - 2.5, hz + 2.5)) > 5.0);
        CHECK(overlap(p["Torso"], meshkernel::extruded({{{-1.0, 1.6}, {1.0, 1.6}, {1.0, 8.0}, {-1.0, 8.0}}}, 33.4, 35.4)) < 0.05);
    }
    megafig::Settings bad;
    bad.height = 30;
    CHECK_THROWS_AS(megafig::check(bad), std::invalid_argument);
    bad = {};
    bad.neckSocket = 3.5;
    CHECK_THROWS_AS(megafig::check(bad), std::invalid_argument);
}

TEST_CASE("Mega-style figure: made as shapes, one undo step", "[megafig]")
{
    Document doc;
    CommandStack stack(doc);
    megafig::Settings s;
    s.build = megafig::Build::Realistic;
    s.plate = {220, 220, 250};
    const auto made = megafig::make(stack, doc, s);
    CHECK(made.parts.size() == 18);
    CHECK(made.onPlate);
    CHECK(doc.find(made.parts.front())->name == "Realistic head");
    const Bounds b = doc.worldBounds(made.parts[1]);
    CHECK(b.min[0] > 0);
    CHECK(b.max[0] < 220);
    stack.undo();
    CHECK(doc.find(made.parts.front()) == nullptr);
}
