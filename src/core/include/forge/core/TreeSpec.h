// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <array>
#include <cstdint>

// A tree's description (Forge3D Scenery's tree designer, slice 114): kept on the shape it
// made, so it can be changed and made again. Sizes are real-world millimetres; `scale`
// turns them into the model's (1:scale).
namespace forge {

// Broadleaf: spreading branches, a rounded crown (an oak). Conifer: a straight trunk and
// tiers of drooping branches (a pine or fir). Dead: bare, gnarled branches. Palm: a tall
// curved trunk with fronds at the top.
// (Slice 120.) Willow: a short trunk, arching boughs, long hanging strands. Birch: one or two
// slender trunks, a narrow oval crown. Cypress: a flame-shaped column. Fruit: a short trunk, a
// broad round crown with fruit. Bush: stems from the ground under heaped foliage. Alien: one of
// the AlienStyles.
// (Slice 158.) Bamboo: a clump of jointed canes, sprays of leaves up them. Cactus: a ribbed column
// with arms (a saguaro), flowers on top. Pine: a tall bare trunk, a flat-topped crown of a few
// boughs (a Scots pine).
enum class TreeKind { Broadleaf, Conifer, Dead, Palm, Willow, Birch, Cypress, Fruit, Bush, Alien, Bamboo, Cactus, Pine };
// (Slice 158.) Crystal: pointed six-sided crystals from a rock. Coral: branching coral, knobbed tips.
// (Slice 172.) Eyestalks: curving stalks, an eye on each, its pupil looking out (its "fruit").
enum class AlienStyle { Pods, Spiral, Tendrils, Mushroom, Crystal, Coral, Eyestalks };
// A palm's kind (slice 172). Coconut: a curved trunk, drooping feathery fronds, coconuts. Date: a
// straight trunk rough with old leaf bases, a dense crown of stiffer fronds, hanging bunches of dates.
// Fan: a straight trunk, round fan-shaped leaves on long stalks.
enum class PalmStyle { Coconut, Date, Fan };
// What it stands on (slice 173). Flat: its roots cut flat, as before. Peg: a round peg under its foot,
// to push into a hole in a base or terrain. Base: a round, bevelled base under it (a gaming base).
enum class TreeFoot { Flat, Peg, Base };

struct TreeSpec {
    double scale = 35.0;
    TreeKind kind = TreeKind::Broadleaf;
    double height = 9000.0;         // to the top of the crown
    double crownWidth = 7000.0;     // across the crown (a palm's: its fronds)
    double trunkDiameter = 600.0;   // at the bottom, above the roots
    double branches = 0.5;          // 0 few, 1 many
    bool leaves = true;             // foliage clumps (never on a dead tree)
    double foliage = 0.5;           // how full the clumps are: 0 sparse, 1 full
    double lean = 0.0;              // degrees from upright
    AlienStyle alien = AlienStyle::Pods;  // an alien tree's style
    bool fruit = true;                    // a fruit tree's fruit (slice 172: a palm's, an eyestalk's pupils)
    PalmStyle palm = PalmStyle::Coconut;  // (slice 172)
    // Slice 173: its foot; its peg's or base's diameter and its peg's length or base's thickness,
    // as printed (model mm; 0: worked out from the tree).
    TreeFoot foot = TreeFoot::Flat;
    double footSize = 0.0;
    double footHeight = 0.0;
    // Slice 158: its trunk (and branches) and its foliage two shapes, each its own colour (a
    // cactus's flowers, a crystal tree's crystals, a coral's tips are its "foliage"). Slice 172: its
    // fruit (coconuts, dates, pupils) a third shape, its own colour.
    bool twoShapes = false;
    std::uint32_t seed = 1;         // which tree of this kind
    double smallest = 0.4;          // model mm: the finest detail the printer makes
    std::array<double, 3> offset{0.0, 0.0, 0.0};  // as BuildingSpec::offset
    bool operator==(const TreeSpec&) const = default;
};

}  // namespace forge
