// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "forge/core/Import.h"

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

// Import from LDraw (slice 190): models from LeoCAD, BrickLink Studio, LDCad, MLCad and the
// like (.ldr, .mpd, .dat), at real brick size. LDraw measures in LDraw units (LDU): a stud
// is 20 LDU from the next (8 mm), a brick 24 LDU tall (9.6 mm), so 1 LDU = 0.4 mm. Its up is
// -Y and a model's front faces -Z; Forge3D's up is +Z and its front -Y.
//
// An LDraw model names its parts ("3001.dat", a 2 x 4 brick) rather than holding their shapes:
// the shapes come from the LDraw parts library, a folder (from ldraw.org's complete.zip,
// unzipped) or the zip itself, or LeoCAD's library.bin (the same library zipped).
namespace forge::ldraw {

constexpr double kMmPerLdu = 0.4;

// Where the parts library is, if it can be found: LDRAWDIR, the usual folders, LeoCAD's.
std::optional<std::filesystem::path> findLibrary();

// Whether this is a parts library (a folder or a zip with parts/ and p/ in it).
bool isLibrary(const std::filesystem::path& location);

struct Options {
    bool shapePerPart = true;  // each brick its own shape (in its colour); else the model as one shape
};

struct Result {
    std::vector<RawMesh> meshes;       // millimetres, Forge3D's axes
    std::vector<std::string> missing;  // parts (files) that weren't found
    std::size_t parts = 0;             // how many parts the model has
};

// Reads a model (`text`, from `file`; MPD files hold their submodels) with the parts from
// `library` (a folder or zip). Throws ImportError if nothing could be made.
Result read(const std::string& text, const std::filesystem::path& file, const std::filesystem::path& library,
            const Options& options = {});

// A LeoCAD OBJ export into millimetres and Forge3D's axes: multiplied by `scale` (kMmPerLdu for
// LDraw units), and turned so the file's +Y is up if `yUp`.
void fromLeoCadObj(std::vector<RawMesh>& meshes, double scale, bool yUp);

}  // namespace forge::ldraw
