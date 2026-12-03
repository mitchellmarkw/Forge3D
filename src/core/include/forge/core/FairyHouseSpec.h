// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "forge/core/OutlinePoint.h"

#include <array>
#include <cstdint>
#include <vector>

// A fairy or mythical house's description (Forge3D Scenery's fairy house designer, slice
// 131): kept on the shape it made, so it can be changed and made again. Sizes are real-world
// millimetres; `scale` turns them into the model's (1:scale).
namespace forge {

// Stump: a hollowed tree stump, bark and spreading roots. Toadstool: a fat stem for walls,
// a spotted cap for a roof. Snail: a spiral shell on a snail's foot, the door in the spiral.
// Log: a hollow log on its side. Hill: a grassy mound with a round door (a gnome's).
// Cottage (slice 132): a storybook cottage, built: crooked walls on a plan, a swooping roof.
// Teapot, Boot, Pumpkin, Acorn (slice 136): a round-bellied teapot (spout, handle, its lid the
// roof); an old boot (the door in its toe, laces up its leg); a ribbed pumpkin (its top a lid,
// stalk and all); an acorn (its scaly cup the lid).
enum class FairyKind { Stump, Toadstool, Snail, Log, Hill, Cottage, Teapot, Boot, Pumpkin, Acorn };
// Its roof: none, thatch, a mushroom cap (spotted, or not), or a cone of scalloped shingles.
// (A cottage's, slice 132: swooping shingles, the eaves curling and the ends rolling down; wavy
// tiles over drooping eaves; a lumpy mossy mound.)
// (Moss: no longer offered — moss is a roof's patches now, slice 133 — read as swooping shingles with moss.)
// (Flat, slice 135: a stump's flat top, its rings of growth on it, a lid like the others. A
// stump's None is open at the top.)
// (Slice 136: big overlapping leaves; a teapot's lid with its knob; a pumpkin's own top with its
// stalk; an acorn's scaly cup with its stalk.)
enum class FairyRoof { None, Thatch, Cap, Shingles, Swoop, Wavy, Moss, Flat, Leaves, PotLid, PumpkinTop, AcornCap };
// A chimney (slice 136): stacked stones, or a little pipe with a hat.
enum class FairyChimney { Stone, Pipe };
// A cottage's plan and walls.
enum class FairyPlan { Rect, L, Round, Drawn };  // Drawn: slice 138
enum class FairyWalls { Fieldstone, Stucco, Brick };
// A door's or window's shape: round, arched (round-topped), or crooked (leaning, peaked).
enum class FairyShape { Round, Arched, Crooked };

struct FairyOpening {
    bool door = false;
    FairyShape shape = FairyShape::Round;
    double angle = -90.0;   // degrees round the house from +X (anticlockwise seen from above): -90 faces the front
    double bottom = 900.0;  // its foot's height from the ground
    double width = 600.0;
    double height = 600.0;
    bool bars = true;       // a window's cross bars
    // A door (slice 139): flat whatever the wall's shape; set into the wall (its face at the wall's
    // deepest point over it, the wall cut back flat round it) or standing proud (at its farthest
    // out, the wall built out flat behind it).
    bool proud = false;
    bool operator==(const FairyOpening&) const = default;
};

struct FairyHouseSpec {
    double scale = 35.0;
    FairyKind kind = FairyKind::Stump;
    double diameter = 3000.0;  // across its body (a toadstool's stem; a snail's shell)
    double height = 2800.0;    // its body's height (a log's length)
    FairyRoof roof = FairyRoof::Thatch;
    double roofWidth = 3900.0;   // across the roof (the cap)
    double roofHeight = 1800.0;  // the roof's (cap's) rise
    bool roofSeparate = true;    // the roof its own shape (it lifts off)
    bool spots = true;           // a cap's spots
    // Moss on the roof (slice 133): rough patches here and there, covering about `mossCover` %.
    bool moss = false;
    double mossCover = 35.0;
    // Ivy up its walls (slice 136): its own piece, covering about `ivyCover` % of them.
    bool ivy = false;
    double ivyCover = 30.0;
    FairyChimney chimneyStyle = FairyChimney::Stone;  // (`chimney`, below: any kind but a snail, slice 136)
    // A cottage's (slice 132): `diameter` its width (X), this its depth (Y); its roof's overhang.
    FairyPlan plan = FairyPlan::Rect;
    // A drawn plan's outline (slice 138): real mm about the house's middle, anticlockwise; its
    // width (diameter) and depth kept to it.
    std::vector<OutlinePoint> outline;
    FairyWalls walls = FairyWalls::Stucco;
    double depth = 3600.0;
    double overhang = 500.0;
    bool posts = false;     // timber posts at its corners
    bool chimney = true;    // crooked, of stacked stones
    bool turret = false;    // a round tower at its front left, its own pointed roof
    bool steps = true;      // curved stone steps up to its first door
    bool shutters = false;  // shutters and a window box at each window
    std::vector<FairyOpening> openings;
    std::uint32_t seed = 1;
    double smallest = 0.4;  // model mm: the finest detail the printer makes
    std::array<double, 3> offset{0.0, 0.0, 0.0};  // as BuildingSpec::offset
    bool operator==(const FairyHouseSpec&) const = default;
};

}  // namespace forge
