// SPDX-License-Identifier: GPL-3.0-or-later
// Forge3D Lumen: colour pictures as stacks of see-through filament.
#include "forge/core/ColourPicture.h"

#include <miniz.h>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <numeric>
#include <string>

using namespace forge;
using namespace forge::colourpicture;
using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;

namespace {

Pixels plain(int w, int h, int r, int g, int b)
{
    Pixels p{w, h, {}};
    for (int i = 0; i < w * h; ++i)
        p.rgb.insert(p.rgb.end(), {std::uint8_t(r), std::uint8_t(g), std::uint8_t(b)});
    return p;
}

// Every hue across, white to the colour to black down.
Pixels chart(int w, int h)
{
    Pixels p{w, h, {}};
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const double v = double(y) / (h - 1), hue = 6.0 * x / w;
            for (int c = 0; c < 3; ++c) {
                const double k = std::fmod(5 - 2 * c + hue, 6.0);
                const double full = 1 - std::clamp(std::min(k, 4 - k), 0.0, 1.0);
                const double s = v < 0.5 ? 1 - (1 - full) * 2 * v : full * (2 - 2 * v);
                p.rgb.push_back(std::uint8_t(std::lround(255 * s)));
            }
        }
    return p;
}

Settings small()
{
    Settings s;
    s.width = 16;
    s.frame = 1.2;
    return s;
}

std::array<int, 3> middle(const Pixels& p)
{
    const std::size_t i = (std::size_t(p.height / 2) * std::size_t(p.width) + std::size_t(p.width / 2)) * 3;
    return {p.rgb[i], p.rgb[i + 1], p.rgb[i + 2]};
}

std::array<int, 3> layersInMiddle(const Plan& p)
{
    const std::size_t i = std::size_t(p.rows / 2) * std::size_t(p.columns) + std::size_t(p.columns / 2);
    return {p.layers[0][i], p.layers[1][i], p.layers[2][i]};
}

std::string entry(const std::filesystem::path& path, const char* name)
{
    mz_zip_archive zip{};
    REQUIRE(mz_zip_reader_init_file(&zip, path.string().c_str(), 0));
    size_t size = 0;
    void* data = mz_zip_reader_extract_file_to_heap(&zip, name, &size, 0);
    REQUIRE(data);
    std::string out(static_cast<const char*>(data), size);
    mz_free(data);
    mz_zip_reader_end(&zip);
    return out;
}

}  // namespace

TEST_CASE("Colour picture: white is thin and uncoloured, black thick", "[lumen]")
{
    const Filaments f = cmyWhite();
    const Plan white = plan(plain(40, 40, 255, 255, 255), {}, f, small());
    CHECK(layersInMiddle(white) == std::array<int, 3>{0, 0, 0});
    CHECK_THAT(white.white[std::size_t(white.rows / 2 * white.columns + white.columns / 2)], WithinAbs(0.16, 0.01));
    CHECK(middle(lit(white, f))[1] >= 253);

    const Plan black = plan(plain(40, 40, 0, 0, 0), {}, f, small());
    CHECK(middle(lit(black, f))[1] < 45);
    CHECK(black.white[std::size_t(black.rows / 2 * black.columns + black.columns / 2)] > 2.0);
}

TEST_CASE("Colour picture: two inks make the colours between them", "[lumen]")
{
    const Filaments f = cmyWhite();
    const auto of = [&f](int r, int g, int b) {
        const Plan p = plan(plain(40, 40, r, g, b), {}, f, small());
        const auto seen = middle(lit(p, f));
        INFO("asked " << r << "," << g << "," << b << " got " << seen[0] << "," << seen[1] << "," << seen[2]);
        CHECK(difference(p, plain(40, 40, r, g, b), f) < 9);
        return layersInMiddle(p);
    };
    const auto red = of(200, 60, 50), green = of(80, 170, 80), blue = of(70, 80, 160);
    CHECK((red[0] < red[1] && red[1] > 0 && red[2] > 0));       // magenta and yellow
    CHECK((green[1] < green[0] && green[0] > 0 && green[2] > 0));  // cyan and yellow
    CHECK((blue[2] < blue[0] && blue[0] > 0 && blue[1] > 0));    // cyan and magenta
}

TEST_CASE("Colour picture: size, frame and settings that can't be made", "[lumen]")
{
    const Filaments f = cmyWhite();
    Settings s = small();
    const Plan p = plan(plain(80, 40, 120, 120, 120), {}, f, s);
    CHECK(p.columns == 40 + 2 * 3);
    CHECK(p.rows == 20 + 2 * 3);
    CHECK(p.layers[0][0] == 0);                         // the frame: white only
    CHECK(p.white[0] >= p.white[std::size_t(p.columns * p.rows / 2 + p.columns / 2)]);
    CHECK_THAT(p.coloursFrom(), WithinAbs(0.28, 1e-9));
    CHECK_THAT(p.coloursTo(), WithinAbs(0.28 + 15 * 0.08, 1e-9));

    s.thickest = s.thinnest;
    CHECK_THROWS_AS(plan(plain(4, 4, 0, 0, 0), {}, f, s), std::invalid_argument);
    CHECK_THROWS_AS(plan(Pixels{}, {}, f, small()), std::invalid_argument);
    s = small();
    s.width = 1000;
    s.cell = 0.1;
    CHECK_THROWS_AS(plan(plain(40, 40, 0, 0, 0), {}, f, s), std::invalid_argument);
}

TEST_CASE("Colour picture: a weak filament is made up for", "[lumen]")
{
    const Pixels cyan = plain(40, 40, 120, 190, 220);
    Filaments f = cmyWhite();
    const int normal = layersInMiddle(plan(cyan, {}, f, small()))[0];
    f.colours[0].strength = 0.5;
    CHECK(layersInMiddle(plan(cyan, {}, f, small()))[0] > normal);
}

TEST_CASE("Colour picture: the relief can follow the subject's shape", "[lumen]")
{
    // Dark on the left, light on the right.
    Pixels p{40, 40, {}};
    for (int y = 0; y < 40; ++y)
        for (int x = 0; x < 40; ++x)
            p.rgb.insert(p.rgb.end(), 3, std::uint8_t(60 + 4 * x));
    const Filaments f = cmyWhite();
    Settings s = small();
    s.frame = 0;
    const auto ends = [](const Plan& q) {
        const std::size_t row = std::size_t(q.rows / 2) * std::size_t(q.columns);
        return std::pair{q.white[row + 2], q.white[row + std::size_t(q.columns) - 3]};
    };
    const auto bright = ends(plan(p, {}, f, s));
    CHECK(bright.first > bright.second + 0.3f);  // by brightness: the dark end is thick
    s.shape = 1;
    const auto light = ends(plan(p, {}, f, s));
    CHECK(light.second > light.first + 0.5f);    // light parts raised
    s.shapeFrom = ShapeFrom::Dark;
    const auto dark = ends(plan(p, {}, f, s));
    CHECK(dark.first > dark.second + 0.5f);
    // From a depth picture that's the other way round to the light.
    s.shapeFrom = ShapeFrom::Picture;
    CHECK_THROWS_AS(plan(p, {}, f, s), std::invalid_argument);
    Pixels depth = p;
    for (auto& v : depth.rgb)
        v = std::uint8_t(255 - v);
    const auto near = ends(plan(p, depth, f, s));
    CHECK(near.first > near.second + 0.5f);
    // Never lower than asked, nor higher.
    for (float w : plan(p, depth, f, s).white)
        CHECK((w >= 0.16f - 1e-4f && w <= 1.16f + 1e-4f));
}

TEST_CASE("Colour picture: the parts fill the whole piece, closed, in fixed filaments", "[lumen]")
{
    const Filaments f = cmyWhite();
    const Plan p = plan(chart(60, 40), {}, f, small());
    const auto all = parts(p, f);
    REQUIRE(all.size() == 4);
    double sum = 0;
    for (std::size_t i = 0; i < all.size(); ++i) {
        CHECK(all[i].filament == int(i) + 1);
        CHECK(all[i].mesh.openEdges == 0);
        CHECK(all[i].mesh.volume() > 0);
        sum += all[i].mesh.volume();
    }
    // Each colour is as much as the plan says.
    for (std::size_t c = 0; c < 3; ++c) {
        const double boxes = std::accumulate(p.layers[c].begin(), p.layers[c].end(), 0.0);
        CHECK_THAT(all[c + 1].mesh.volume(), WithinRel(boxes * 0.4 * 0.4 * 0.08, 0.002));
    }
    double whole = 0;
    for (float w : p.white)
        whole += 0.4 * 0.4 * (p.coloursTo() + w);
    CHECK_THAT(sum, WithinRel(whole, 0.01));

    // No cyan in a pure yellow: magenta and yellow keep their own filament numbers.
    const auto yellow = parts(plan(plain(40, 40, 255, 235, 60), {}, f, small()), f);
    REQUIRE(yellow.size() == 2);
    CHECK(yellow[1].filament == 4);
}

TEST_CASE("Colour picture: the 3MF is one object with a filament for each part", "[lumen]")
{
    const Filaments f = cmyWhite();
    const Plan p = plan(chart(60, 40), {}, f, small());
    const auto path = std::filesystem::temp_directory_path() / "forge_colour_picture.3mf";
    const auto all = parts(p, f);
    write3mf(all, p, "Cat & \"dog\"", SlicerFamily::Orca, path);
    std::string model = entry(path, "3D/3dmodel.model");
    CHECK(model.find("<component objectid=\"4\"/>") != std::string::npos);
    CHECK(model.find("<item objectid=\"5\"/>") != std::string::npos);
    CHECK(model.find("Cat &amp; &quot;dog&quot;") != std::string::npos);
    const std::string orca = entry(path, "Metadata/model_settings.config");
    // PrusaSlicer takes components for separate objects: one mesh, its triangles shared out.
    write3mf(all, p, "Cat", SlicerFamily::Prusa, path);
    model = entry(path, "3D/3dmodel.model");
    CHECK(model.find("<component") == std::string::npos);
    const std::string prusa = entry(path, "Metadata/Slic3r_PE_model.config");
    std::size_t triangles = 0;
    for (std::size_t i = 0; i < all.size(); ++i) {
        const std::string n = std::to_string(i + 1);
        CHECK(orca.find("key=\"extruder\" value=\"" + n + "\"") != std::string::npos);
        CHECK(prusa.find("type=\"volume\" key=\"extruder\" value=\"" + n + "\"") != std::string::npos);
        CHECK(prusa.find("firstid=\"" + std::to_string(triangles) + "\"") != std::string::npos);
        triangles += all[i].mesh.triangleCount();
    }
    CHECK(prusa.find("lastid=\"" + std::to_string(triangles - 1) + "\"") != std::string::npos);
    CHECK(orca.find("key=\"layer_height\" value=\"0.08\"") != std::string::npos);
    std::filesystem::remove(path);
}
