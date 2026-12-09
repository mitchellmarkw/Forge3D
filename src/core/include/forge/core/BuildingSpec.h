// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

#include "forge/core/OutlinePoint.h"

// A building's description (Forge3D Scenery's building designer, slice 111): kept on the
// shape it made, so it can be changed and made again. Sizes are real-world millimetres;
// `scale` turns them into the model's (1:scale).
namespace forge {

// RoughStone: roughly squared, rock-faced stones in courses of varying height. Fieldstone:
// rounded stones of every shape set in wide mortar (a "giraffe" stone house). (Slice 116.)
// Timbered (slice 152): timber framed, oak timbers standing proud of smooth plaster infill.
// Slice 166: Rendered: smooth plaster or render (stone quoins at the corners, a plinth along the
// foot); ConcreteBlock: big concrete blocks, laid as bricks are.
enum class WallMaterial { Brick, Stone, Logs, Planks, RoughStone, Fieldstone, Timbered, Rendered, ConcreteBlock };
// A timber frame's pattern (slice 152): square panels (posts and a middle rail); close studding
// (upright studs close together); braced (square panels, a brace in each end panel); crossed
// (square panels, a St Andrew's cross in each lower one).
enum class TimberPattern { Square, Close, Braced, Crossed };
// Which outside walls' storeys jetty out over the one below: the front's, the front's and
// back's, or all round.
enum class JettySides { Front, FrontAndBack, AllRound };
// Slice 155: a lean-to (one slope, falling to the front); a sawtooth (lean-tos in a row, each with
// glazing in its upright back); a dome (on a flat roof, its shape by the pitch: 45° a half sphere).
enum class RoofKind { None, Flat, Gable, Hip, LeanTo, Sawtooth, Dome };
// What a sloping roof (and a tower's cone) is covered in (slice 131): plain, thatch; laid in clay
// tiles, slates or corrugated metal (slice 154).
enum class RoofCovering { Plain, Thatch, Tiles, Slates, Metal };
// Slits (slice 121): an arrow slit, or a cross slit (a cross bar through it); narrow outside,
// splayed wide inside.
// A gateway (slice 124): a big passage from the ground, no frame or door; maybe tunnelled
// right through to the far wall, maybe with a portcullis.
// Dormer (slice 153): a gabled dormer with a window, standing out of the roof's slope above an
// eaves wall; its `bottom` is how far back from the wall's face it stands.
// Slice 166: ShopFront: a wide shop window from the ground, a stall riser under it, pilasters either
// side and a fascia (its sign board) over it. LoadingDoor: an upper floor's double doors with a hoist
// beam over them.
enum class OpeningKind { Door, Window, ArrowSlit, CrossSlit, Gateway, Dormer, ShopFront, LoadingDoor };
// A door's porch (slice 153): none; a hood on brackets; a gabled porch on two posts.
enum class PorchKind { None, Hood, Gabled };
// A gateway's portcullis: none; fixed raised (its spiked bottom showing) or lowered; or its
// own piece, sliding in a slot up through the wall's top.
enum class Portcullis { None, Raised, Lowered, Separate };
// A gateway's drawbridge (slice 125): none; fixed down (lying out in front) or up (closing
// the gateway); or its own piece, hinged at the gateway's foot to raise and lower.
enum class Drawbridge { None, Down, Up, Separate };
// What a separate drawbridge's hinge turns on: a length of 1.75 mm filament (or wire) through
// holes; a printed pin (its own piece); or pegs on the bridge snapped into sockets.
enum class Hinge { FilamentPin, PrintedPin, SnapPegs };
// Its chains: none; holes (through the bridge's far end and the wall above the gateway) for
// real chain or thread; or modelled links (fixed bridges only).
enum class Chains { None, Holes, Modelled };
// A window's fittings (slice 129): its frame with the bars across it (stiles and rails), the
// frame alone, or just the hole.
// A building's ground floor (slice 130): what its top's laid as.
enum class FloorMaterial { Planks, Stone, RoughStone, Fieldstone, Brick, Smooth };
enum class WindowFit { FrameAndBars, FrameOnly, Opening };
// An opening's top (slice 121): flat (a lintel), a round (semicircular) arch, a pointed (Gothic,
// equilateral) arch or a segmental (shallow) arch. Its height is to the top of the arch.
enum class ArchShape { Flat, Round, Pointed, Segmental };
// The footprint (slice 115). L: a wing along the front and one up the left side. T: a bar
// along the back and a stem down the middle to the front. U: a bar along the back and an
// arm down each side, open to the front. Courtyard: wings all round an open middle.
enum class BuildingShape { Rectangle, L, T, U, Courtyard, Drawn };  // Drawn: slice 137

// A door or window in a wall. The walls are the footprint's outline's sides, counter-
// clockwise seen from above, from the front-left corner: a rectangle's 0 the front (-Y),
// 1 the right (+X), 2 the back (+Y), 3 the left (-X); then a courtyard's inner walls. `along`: its middle's distance from the wall's
// left end (as seen from outside); `bottom`: its sill's height (a door's: 0).
// A tower (slice 117): round or square, standing at (x, y) real mm from the building's
// middle (at a corner or on a wall, or on its own), `size` across, `height` to its top (its
// walkway, under a parapet). Its top: flat, battlements round it, or a roof (a cone on a
// round one, a pyramid on a square one).
enum class TowerShape { Round, Square, Hexagonal, Octagonal };  // (six- and eight-sided: slice 167)
// Over a castle's battlements (slice 150): machicolations (a corbelled ledge under the parapet,
// slots in its floor) or hoardings (a planked timber gallery round the parapet under a lean-to
// roof). On the building's walls and its battlemented towers (a curtain wall's: its outside).
enum class Gallery { None, Machicolations, Hoardings };
enum class TowerTop { Flat, Battlements, Roof };
// A hollow tower's insides (slice 127): open to the top, or floors (each its own piece) dropped
// onto ledges at each storey; and between them a spiral stair up the wall, ladders up through
// hatches, or just hatches.
enum class TowerFloors { Open, DropIn };
enum class TowerStairs { Spiral, Ladders, Hatches };

struct BuildingTower {
    TowerShape shape = TowerShape::Round;
    double x = 0.0, y = 0.0;
    double size = 3000.0;
    double height = 5000.0;
    TowerTop top = TowerTop::Battlements;
    // Its own wall material (slice 118); none: the building's.
    std::optional<WallMaterial> material{};
    // Hollow (slice 127): its doors, windows and slits go right through; its top (a roof, or the
    // walkway) lifts off.
    bool hollow = false;
    TowerFloors floors = TowerFloors::DropIn;
    TowerStairs stairs = TowerStairs::Ladders;
    double storey = 3000.0;  // floor to floor
    bool playset = false;    // slice 128 (hollow only): its back half cut away, floors slide in on ledges
    bool operator==(const BuildingTower&) const = default;
};

struct BuildingOpening {
    OpeningKind kind = OpeningKind::Window;
    int wall = 0;
    double along = 0.0;
    double bottom = 900.0;
    double width = 900.0;
    double height = 1200.0;
    ArchShape arch = ArchShape::Flat;
    bool voussoirs = false;  // wedge stones fanned round the top, a keystone in the middle
    // A gateway's (slice 124).
    bool passage = false;  // tunnelled through to the wall opposite
    Portcullis portcullis = Portcullis::None;
    Drawbridge drawbridge = Drawbridge::None;  // slice 125: as long as the gateway's tall
    Hinge hinge = Hinge::FilamentPin;
    Chains chains = Chains::Holes;
    WindowFit fit = WindowFit::FrameAndBars;  // windows
    PorchKind porch = PorchKind::None;        // doors (slice 153)
    bool operator==(const BuildingOpening&) const = default;
};

struct BuildingSpec {
    double scale = 35.0;  // 1:scale
    // Outside sizes: along X, along Y, the walls' height.
    double width = 6000.0, depth = 4000.0, height = 2800.0;
    BuildingShape shape = BuildingShape::Rectangle;
    // A drawn shape's outline (slice 137): real mm about the building's middle, anticlockwise.
    // Its width and depth are kept to the outline's.
    std::vector<OutlinePoint> outline;
    // The wings' sizes (not a rectangle's): `wingDepth` front to back (the L's front wing,
    // the T's and U's back bar, the courtyard's front and back wings); `wingWidth` across
    // (the L's side wing, the T's stem, the U's arms, the courtyard's sides).
    double wingDepth = 3000.0, wingWidth = 3000.0;
    WallMaterial material = WallMaterial::Brick;
    bool quoins = true;  // rendered walls' stone quoins at the corners (slice 166)
    // The wall's units: a brick's or block's length, height and depth; a log's diameter
    // is unitHeight; a plank's showing width is unitHeight.
    double unitLength = 194.0, unitHeight = 57.0, unitDepth = 92.0;
    bool mortar = true;
    double joint = 10.0;          // the mortar between units
    double wallThickness = 230.0;  // logs: their diameter, whatever this says
    RoofKind roof = RoofKind::Gable;
    double pitch = 35.0;     // degrees
    double overhang = 300.0;  // past the walls, all round
    bool roofSeparate = true;  // the roof its own shape (it lifts off)
    bool bellCote = false;     // slice 167: a stone bell cote on the front gable (a gable roof on a rectangle)
    RoofCovering roofCovering = RoofCovering::Plain;
    std::vector<BuildingOpening> openings;
    // Battlements (slice 117): the walls carried up `parapetHeight` past the roof's level as a
    // parapet, notched with crenels `crenelWidth` wide between merlons `merlonWidth` wide (the
    // towers' battlements the same). With them a roof sits inside the parapet.
    bool battlements = false;
    double parapetHeight = 1000.0, merlonWidth = 700.0, crenelWidth = 500.0;
    Gallery gallery = Gallery::None;  // slice 150
    // A timber-framed building's (slice 152): its walls in storeys `storey` high (as near as
    // fits its height), each framed in `timberPattern`, the posts about `timberSpacing` apart
    // (a timber `unitHeight` wide); each storey above the first out `jetty` past the one below
    // on `jettySides` (0: none).
    TimberPattern timberPattern = TimberPattern::Braced;
    double timberSpacing = 1200.0;
    double jetty = 0.0;
    JettySides jettySides = JettySides::Front;
    // A ruin (slice 156): its walls' tops broken down by up to `ruin` % of their height (jagged,
    // course by course; no roof); `missing` % of its bricks or stones gone (more higher up);
    // `shellHoles` holes blasted in it (some right through); rubble heaped at its foot.
    double ruin = 0.0;
    double missing = 0.0;
    int shellHoles = 0;
    bool rubble = true;
    std::vector<BuildingTower> towers;
    // Internal (not saved): a solid block, faced on every side, no inside (a stretch of free-
    // standing wall or a pier, slice 119); the wall's thickness is then half its depth.
    bool solid = false;
    // Slice 128: a playset, its back walls open; floors at each storey slide in on ledges.
    bool playset = false;
    double storey = 3000.0;  // floor to floor
    bool floor = false;  // slice 130: a floor inside at the foot, part of the walls
    FloorMaterial floorMaterial = FloorMaterial::Planks;
    std::uint32_t seed = 1;  // stone blocks' lengths
    double smallest = 0.4;   // model mm: the finest detail the printer makes
    // Where the shape's own origin is in the building's coordinates (set when it's made;
    // keeps a remade building where it was).
    std::array<double, 3> offset{0.0, 0.0, 0.0};
    bool operator==(const BuildingSpec&) const = default;
};

}  // namespace forge
