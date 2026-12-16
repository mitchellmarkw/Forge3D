// SPDX-License-Identifier: GPL-3.0-or-later
#include "forge/core/CommandStack.h"
#include "forge/core/Document.h"
#include "forge/core/LDraw.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <miniz.h>

#include <filesystem>
#include <fstream>

using namespace forge;
using Catch::Approx;
namespace fs = std::filesystem;

namespace {

void write(const fs::path& p, const std::string& text)
{
    fs::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary) << text;
}

// A tiny parts library: a box primitive (-1..1), a 2 x 4 brick made of it, and the colours.
const char* kBox = "0 Box\n0 !LDRAW_ORG Primitive\n0 BFC CERTIFY CCW\n"
                   "4 16 -1 -1 -1 1 -1 -1 1 -1 1 -1 -1 1\n"   // y = -1 (LDraw's up)
                   "4 16 -1 1 -1 -1 1 1 1 1 1 1 1 -1\n"       // y = 1
                   "4 16 -1 -1 -1 -1 1 -1 1 1 -1 1 -1 -1\n"   // z = -1
                   "4 16 -1 -1 1 1 -1 1 1 1 1 -1 1 1\n"       // z = 1
                   "4 16 -1 -1 -1 -1 -1 1 -1 1 1 -1 1 -1\n"   // x = -1
                   "4 16 1 -1 -1 1 1 -1 1 1 1 1 -1 1\n";      // x = 1
const char* kBrick = "0 Brick  2 x  4\n0 Name: 3001.dat\n0 !LDRAW_ORG Part UPDATE 2004-03\n0 BFC CERTIFY CCW\n"
                     "1 16 0 12 0 40 0 0 0 12 0 0 0 20 box.dat\n";
const char* kConfig = "0 LDraw.org Configuration File\n0 !COLOUR Red CODE 4 VALUE #C91A09 EDGE #333333\n";

fs::path makeLibrary()
{
    const fs::path lib = fs::temp_directory_path() / "forge_ldraw_lib";
    fs::remove_all(lib);
    write(lib / "p" / "box.dat", kBox);
    write(lib / "parts" / "3001.dat", kBrick);
    write(lib / "LDConfig.ldr", kConfig);
    return lib;
}

}  // namespace

TEST_CASE("LDraw: a model's bricks at real size, each its own shape in its colour", "[ldraw]")
{
    const fs::path lib = makeLibrary();
    CHECK(ldraw::isLibrary(lib));
    CHECK_FALSE(ldraw::isLibrary(lib / "parts"));
    // Two bricks, the blue one on the red (LDraw's up is -Y).
    const std::string model = "0 Two bricks\n1 4 0 0 0 1 0 0 0 1 0 0 0 1 3001.dat\n1 1 0 -24 0 1 0 0 0 1 0 0 0 1 3001.DAT\n";
    const auto r = ldraw::read(model, "/tmp/two.ldr", lib);
    REQUIRE(r.meshes.size() == 2);
    CHECK(r.parts == 2);
    CHECK(r.missing.empty());
    CHECK(r.meshes[0].name == "Brick 2 x 4");
    CHECK(r.meshes[0].colour == 0xC91A09u);  // (LDConfig's red)
    CHECK(r.meshes[1].colour == 0x1E5AA8u);  // (blue: not in this LDConfig, the usual one)
    for (int k = 0; k < 2; ++k) {
        Bounds b;
        const auto& p = r.meshes[std::size_t(k)].positions;
        for (std::size_t i = 0; i + 2 < p.size(); i += 3)
            b.expand(p[i], p[i + 1], p[i + 2]);
        // 4 studs long (32 mm), 2 deep (16 mm), a brick tall (9.6 mm), one on the other.
        CHECK(b.size()[0] == Approx(32.0).margin(1e-4));
        CHECK(b.size()[1] == Approx(16.0).margin(1e-4));
        CHECK(b.size()[2] == Approx(9.6).margin(1e-4));
        CHECK(b.min[2] == Approx(k == 0 ? -9.6 : 0.0).margin(1e-4));
    }
    // One shape.
    ldraw::Options one;
    one.shapePerPart = false;
    CHECK(ldraw::read(model, "/tmp/two.ldr", lib, one).meshes.size() == 1);
    // A missing part is named; with no library, nothing to make.
    const auto partly = ldraw::read(model + "1 4 0 0 0 1 0 0 0 1 0 0 0 1 99999.dat\n", "/tmp/two.ldr", lib);
    CHECK(partly.meshes.size() == 2);
    CHECK(partly.missing == std::vector<std::string>{"99999.dat"});
    CHECK_THROWS_AS(ldraw::read(model, "/tmp/two.ldr", {}), ImportError);
}

TEST_CASE("LDraw: MPD submodels, mirrored parts, a zipped library, and onto the plate", "[ldraw]")
{
    const fs::path lib = makeLibrary();
    // An MPD whose model uses a submodel (turned, moved) and a mirrored brick.
    const std::string mpd = "0 FILE main.ldr\n0 Main\n1 16 100 0 0 0 0 1 0 1 0 -1 0 0 sub.ldr\n"
                            "1 14 0 0 0 -1 0 0 0 1 0 0 0 1 3001.dat\n0 NOFILE\n"
                            "0 FILE sub.ldr\n0 Sub\n1 2 0 0 0 1 0 0 0 1 0 0 0 1 3001.dat\n0 NOFILE\n";
    const auto r = ldraw::read(mpd, "/tmp/m.mpd", lib);
    REQUIRE(r.meshes.size() == 2);
    CHECK(r.meshes[0].colour == 0x00852Bu);  // (green, from inside the submodel)
    for (const auto& m : r.meshes) {
        // Outward-facing: a positive volume, the brick's (32 x 16 x 9.6).
        double v = 0;
        for (std::size_t t = 0; t + 2 < m.indices.size(); t += 3) {
            const float* a = &m.positions[3 * m.indices[t]];
            const float* b = &m.positions[3 * m.indices[t + 1]];
            const float* c = &m.positions[3 * m.indices[t + 2]];
            v += double(a[0]) * (double(b[1]) * c[2] - double(b[2]) * c[1]) - double(a[1]) * (double(b[0]) * c[2] - double(b[2]) * c[0]) +
                 double(a[2]) * (double(b[0]) * c[1] - double(b[1]) * c[0]);
        }
        CHECK(v / 6 == Approx(32.0 * 16.0 * 9.6).epsilon(1e-4));
    }
    // The submodel turned a quarter: its brick 16 wide (x), 32 deep.
    Bounds b;
    for (std::size_t i = 0; i + 2 < r.meshes[0].positions.size(); i += 3)
        b.expand(r.meshes[0].positions[i], r.meshes[0].positions[i + 1], r.meshes[0].positions[i + 2]);
    CHECK(b.size()[0] == Approx(16.0).margin(1e-4));
    CHECK(b.size()[1] == Approx(32.0).margin(1e-4));
    CHECK((b.min[0] + b.max[0]) / 2 == Approx(40.0).margin(1e-4));

    // The library zipped (as ldraw.org's complete.zip, or LeoCAD's library.bin).
    const fs::path zip = fs::temp_directory_path() / "forge_ldraw_lib.zip";
    fs::remove(zip);
    mz_zip_archive z{};
    REQUIRE(mz_zip_writer_init_file(&z, zip.string().c_str(), 0));
    for (const auto& [name, text] : std::vector<std::pair<std::string, std::string>>{
             {"ldraw/p/box.dat", kBox}, {"ldraw/parts/3001.dat", kBrick}, {"ldraw/LDConfig.ldr", kConfig}})
        mz_zip_writer_add_mem(&z, name.c_str(), text.data(), text.size(), MZ_DEFAULT_COMPRESSION);
    mz_zip_writer_finalize_archive(&z);
    mz_zip_writer_end(&z);
    CHECK(ldraw::isLibrary(zip));
    CHECK(ldraw::read(mpd, "/tmp/m.mpd", zip).meshes.size() == 2);

    // Onto the plate: shapes in millimetres, one undo step.
    Document doc;
    CommandStack stack(doc);
    const auto made = importMeshes(stack, doc, r.meshes, "Import from LDraw m.mpd");
    REQUIRE(made.bodies.size() == 2);
    const Bounds w = doc.worldBounds(made.bodies[1]);
    CHECK(w.size()[0] == Approx(32.0).margin(0.01));
    CHECK(w.size()[2] == Approx(9.6).margin(0.01));
    CHECK(doc.find(made.bodies[0])->colour == 0x00852Bu);
    stack.undo();
    CHECK(doc.find(made.bodies[0]) == nullptr);
}

TEST_CASE("LDraw: a LeoCAD OBJ into millimetres", "[ldraw]")
{
    std::vector<RawMesh> m(1);
    m[0].positions = {0, 0, 0, 80, 24, 40};
    ldraw::fromLeoCadObj(m, ldraw::kMmPerLdu, true);
    CHECK(m[0].positions[3] == Approx(32.0f));
    CHECK(m[0].positions[4] == Approx(-16.0f));
    CHECK(m[0].positions[5] == Approx(9.6f));
}

TEST_CASE("LDraw: a model as LeoCAD saves it (a 1 x 1 brick)", "[ldraw]")
{
    const fs::path lib = makeLibrary();
    write(lib / "parts" / "3005.dat", "0 Brick  1 x  1\n0 Name: 3005.dat\n0 !LDRAW_ORG Part UPDATE 2004-03\n0 BFC CERTIFY CCW\n"
                                      "1 16 0 12 0 10 0 0 0 12 0 0 0 10 box.dat\n");
    // (the user's sample, from LeoCAD: a light grey brick placed off the middle, up a brick)
    const std::string model = "0 \n0 Name: New Model.ldr\n0 Author: LDraw\n1 7 20 -24 40 1 0 0 0 1 0 0 0 1 3005.dat\n\n";
    const auto r = ldraw::read(model, "/tmp/New Model.ldr", lib);
    REQUIRE(r.meshes.size() == 1);
    CHECK(r.meshes[0].name == "Brick 1 x 1");
    CHECK(r.meshes[0].colour == 0x8A928Du);  // (7: light grey)
    Bounds b;
    for (std::size_t i = 0; i + 2 < r.meshes[0].positions.size(); i += 3)
        b.expand(r.meshes[0].positions[i], r.meshes[0].positions[i + 1], r.meshes[0].positions[i + 2]);
    CHECK(b.size()[0] == Approx(8.0).margin(1e-4));  // a stud square
    CHECK(b.size()[2] == Approx(9.6).margin(1e-4));  // a brick tall
    CHECK((b.min[0] + b.max[0]) / 2 == Approx(8.0).margin(1e-4));  // 20 LDU across
    CHECK((b.min[1] + b.max[1]) / 2 == Approx(16.0).margin(1e-4)); // 40 LDU back
    CHECK(b.min[2] == Approx(0.0).margin(1e-4));                    // up a brick (its foot at -24 + 24)
    // Without the part in the library: named as missing, and nothing to make.
    fs::remove(lib / "parts" / "3005.dat");
    CHECK_THROWS_AS(ldraw::read(model, "/tmp/New Model.ldr", lib), ImportError);
}
