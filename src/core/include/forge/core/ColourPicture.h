// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "forge/core/Export.h"
#include "forge/core/Mesh.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

// Colour pictures to hold up to the light (Forge3D Lumen): a picture printed as a stack
// of see-through filaments, with a white relief on top.
//
//   relief   white, as thick as the picture needs (or the subject's shape)   <- the front
//   yellow   0..n layers where the picture needs it, white filling the rest
//   magenta  the same
//   cyan     the same
//   base     white                                                           <- on the plate
//
// Light goes in at the back (the plate side) and each layer takes some of it away, as ink
// does, so the colours are cyan, magenta and yellow: any two of them make red, green or
// blue. (Red over green only makes a dark brown.)
namespace forge::colourpicture {

// A picture's pixels, row by row from the top, 8 bits each of red, green, blue (sRGB).
struct Pixels {
    int width = 0;
    int height = 0;
    std::vector<std::uint8_t> rgb;
};

// From straight RGBA bytes; see-through parts are blended onto white.
Pixels fromRgba(int width, int height, const std::vector<std::uint8_t>& rgba);

// How a filament passes light: the share of red, green and blue light (linear, 0..1)
// that gets through `kSample` mm of it.
inline constexpr double kSample = 0.4;
struct Filament {
    std::string name;
    std::uint32_t colour = 0xFFFFFF;       // shown for it here and in the slicer
    std::array<double, 3> passes{1, 1, 1};
    // Stronger (above 1) or weaker (below 1) than that: as if it were this much thicker.
    double strength = 1.0;

    // What gets through `mm` of it.
    std::array<double, 3> through(double mm) const;
};

struct Filaments {
    Filament white;
    std::array<Filament, 3> colours;  // from the plate up
};

// Cyan, magenta, yellow and white. Typical values for lithophane filaments, not measured
// from any one brand: adjust each one's strength to suit yours.
Filaments cmyWhite();

enum class ShapeFrom {
    Light,    // the picture's light parts raised
    Dark,     // its dark parts raised
    Picture,  // a second picture (a depth map): its light parts raised
};

struct Settings {
    double width = 100.0;       // mm across, without the frame
    double cell = 0.4;          // mm: the smallest patch of colour (about the nozzle's width)
    double layer = 0.08;        // mm: layer height
    double firstLayer = 0.2;    // mm: the first layer's height; must match the slicer's
    int colourLayers = 5;       // layers of each colour at its strongest
    double thinnest = 0.16;     // mm of white over the colours at the brightest places
    double thickest = 2.4;      // mm of white over the colours at the darkest places
    // What the relief follows: 0 = the picture's brightness (dark is thick; the truest
    // colours), 1 = the subject's shape, between = some of each.
    double shape = 0.0;
    ShapeFrom shapeFrom = ShapeFrom::Light;
    double shapeHeight = 1.0;   // mm: the shape's relief from its lowest to its highest
    double smoothing = 1.0;     // mm: how far the shape is smoothed (texture ignored)
    double frame = 3.0;         // mm wide, all round (0: none)
    double brightness = 0.0;    // -1..1
    double contrast = 0.0;      // -1..1
    double saturation = 0.0;    // -1 (grey) .. 1
};

// Throws std::invalid_argument, in words for the user, for settings that can't be made.
void check(const Settings& settings);

// What to print: for every cell, how many layers of each colour, and how much white.
struct Plan {
    Settings settings;
    int columns = 0, rows = 0;                           // with the frame; row 0 is the top
    int frameCells = 0;
    std::array<std::vector<std::uint8_t>, 3> layers;     // of each colour, per cell
    std::vector<float> white;                            // mm of white over the colours, per cell
    double lamp = 1.0;  // the light's brightness: what makes the brightest places white

    double width() const { return columns * settings.cell; }
    double height() const { return rows * settings.cell; }
    double coloursFrom() const { return settings.firstLayer + settings.layer; }  // z, mm
    double coloursTo() const { return coloursFrom() + 3 * settings.colourLayers * settings.layer; }
    double thickness() const;                            // mm, at its thickest
};

// Works out the stack that looks most like the picture with light behind it. `shape` is
// used for ShapeFrom::Picture (ignored otherwise).
Plan plan(const Pixels& picture, const Pixels& shape, const Filaments& filaments, const Settings& settings);

// How it should look with the light on, one pixel per cell (sRGB). An estimate: light
// spreading sideways in the plastic isn't counted.
Pixels lit(const Plan& plan, const Filaments& filaments);
// How far that is from the picture asked for, on average (CIE76 colour difference; about
// 2 is just noticeable). The frame isn't counted.
double difference(const Plan& plan, const Pixels& picture, const Filaments& filaments);

// The parts to print, white first then the colours from the plate up; a colour the picture
// doesn't use is left out. They fit together exactly, in one position, centred on the
// plate, the picture facing up.
struct Part {
    ExportMesh mesh;
    int filament = 1;  // which one to print it in: 1 white, then 2, 3, 4 for the colours
};
std::vector<Part> parts(const Plan& plan, const Filaments& filaments);

// The whole piece as one surface for the view, painted as it looks lit (or plain white).
Mesh displayMesh(const Plan& plan, const Filaments& filaments, bool light);

// The families of slicers keep which part is which filament in different ways, and each
// ignores the other's.
enum class SlicerFamily {
    Orca,   // OrcaSlicer, Bambu Studio, and those made from them (Creality Print, ...)
    Prusa,  // PrusaSlicer, SuperSlicer
};

// One object with a part for each filament, already set to filaments 1, 2, 3 and 4, with
// the layer height and solid infill it needs. Throws ExportError.
void write3mf(const std::vector<Part>& parts, const Plan& plan, const std::string& name, SlicerFamily slicer,
              const std::filesystem::path& path);

}  // namespace forge::colourpicture
