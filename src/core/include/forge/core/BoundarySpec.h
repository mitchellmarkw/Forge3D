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
// Slice 164: Palisade: pointed logs side by side on rails. Ranch: wide boards on the posts' face.
// IronRailings: upright bars with spear tops between rails, on stout posts. Hurdles: woven panels
// on stakes, each its own.
enum class BoundaryKind { Wall, Picket, PostRail, Wattle, ChainLink, BarbedWire, Hedge, Palisade, Ranch, IronRailings, Hurdles };

// What's in an opening (slice 164): a wall's gateway in a block of its own (slice 126), a gap
// (the wall or fence just stops, with piers or posts either side), or a gate hung in the gap.
enum class GateStyle { Gateway, Gap, Gate };

// A gateway in a wall (slice 126): in a block of the wall's own, taller than the wall if it
// needs to be, round its arch. Its front (the drawbridge's, the portcullis's way) is on the
// right of the wall's line, going from point to point, or on its left.
struct BoundaryGate {
    int segment = 0;       // the run it's in: from point `segment` to the next
    double along = 0.0;    // its middle, from that run's start (real mm)
    bool leftSide = false;  // its front on the line's left
    GateStyle style = GateStyle::Gateway;  // slice 164
    BuildingOpening gate;   // a gateway's: width, height, top, arch stones, portcullis, drawbridge, hinge, chains
                            // (a gap's or a gate's: its width; a gate's height)
    bool operator==(const BoundaryGate&) const = default;
};

struct BoundarySpec {
    double scale = 35.0;
    BoundaryKind kind = BoundaryKind::Wall;
    std::vector<std::array<double, 2>> points;  // its line, corner to corner
    bool closed = false;                        // the last point joined back to the first
    bool curved = false;  // slice 165: the line goes smoothly through its points (else straight between them)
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
    std::vector<BoundaryGate> gates;  // slice 126
    // A castle's curtain wall (slice 149). Its outside: the right of its line, going from point to
    // point (or its left). Towers at its corners and ends (in place of piers there), joined by it:
    // `towerSize` across (0: three times the wall's thickness, 3 m at least), rising `towerRise`
    // above its top. Stairs up its inside to the top, one flight in each run. Buttresses on its
    // outside, `buttressSpacing` apart.
    bool outsideLeft = false;
    bool towers = false;
    TowerShape towerShape = TowerShape::Round;
    double towerSize = 0.0;
    double towerRise = 2500.0;
    TowerTop towerTop = TowerTop::Battlements;
    bool stairs = false;
    bool buttresses = false;
    double buttressSpacing = 4000.0;
    Gallery gallery = Gallery::None;  // slice 150: over its battlements' outside, and its towers'
    // A ruin (slice 157): broken down by up to `ruin` % of its height (walls and fences), its
    // bricks or stones `missing` %, `shellHoles` (walls), rubble at its foot (walls).
    double ruin = 0.0;
    double missing = 0.0;
    int shellHoles = 0;
    bool rubble = true;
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
