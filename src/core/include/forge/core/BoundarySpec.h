// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "forge/core/BuildingSpec.h"

#include <array>
#include <cstdint>
#include <vector>

// A free-standing wall or a fence's description (Forge3D Scenery, slice 119): kept on the
// shape it made, so it can be changed and made again. Sizes are real-world millimetres
// (`scale` turns them into the model's), its line's points from its own origin.
namespace forge {

// Wall: a garden, field or castle curtain wall in brick or stone. Picket: pointed pickets on
// rails between posts. PostRail: posts and rails. Wattle: woven rods round stakes. ChainLink:
// a diamond mesh on round posts. BarbedWire: strands of barbed wire on posts.
// Hedge (slice 120): a hedge along the line, clipped neat or grown wild.
enum class BoundaryKind { Wall, Picket, PostRail, Wattle, ChainLink, BarbedWire, Hedge };

struct BoundarySpec {
    double scale = 35.0;
    BoundaryKind kind = BoundaryKind::Wall;
    std::vector<std::array<double, 2>> points;  // its line, corner to corner
    bool closed = false;                        // the last point joined back to the first
    double height = 1500.0;
    // A wall's.
    WallMaterial material = WallMaterial::Stone;  // brick, stone blocks, rough-hewn stone or fieldstone
    double thickness = 350.0;
    double unitLength = 400.0, unitHeight = 250.0, joint = 15.0;
    bool mortar = true;
    bool piers = true;           // at its corners and ends, and along it
    double pierSpacing = 3000.0;
    bool coping = true;          // a cap along its top
    bool battlements = false;
    double parapetHeight = 900.0, merlonWidth = 700.0, crenelWidth = 500.0;
    // A fence's.
    double postSpacing = 2000.0;
    int rails = 3;       // post-and-rail rails; barbed-wire strands
    bool base = true;    // a thin strip under it, to stand it up and print it
    // A hedge's: its width is `thickness`.
    bool clipped = true;  // neatly clipped, or grown wild
    std::uint32_t seed = 1;
    double smallest = 0.4;  // model mm
    std::array<double, 3> offset{0.0, 0.0, 0.0};  // as BuildingSpec::offset
    bool operator==(const BoundarySpec&) const = default;
};

}  // namespace forge
