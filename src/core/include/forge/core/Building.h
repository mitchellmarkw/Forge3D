// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "forge/core/Body.h"
#include "forge/core/BuildingSpec.h"
#include "forge/core/Mesh.h"
#include "forge/core/MeshKernel.h"

#include <optional>
#include <string>
#include <vector>

// Forge3D Scenery's building designer (slice 111): walls of brick, stone blocks, logs or
// planks, from real sizes at the model's scale, with doors and windows, and a roof.
namespace forge {

class CommandStack;
class Document;

namespace building {

// A material's usual sizes (real mm): units, joint, wall thickness.
BuildingSpec defaults(WallMaterial m, const BuildingSpec& from = {});
const char* title(WallMaterial m);  // "Brick", "Stone blocks"...
const char* title(RoofKind r);
const char* title(BuildingShape s);

// The footprint (real mm, the building's middle at 0, 0): its outline counter-clockwise from
// the front-left corner, then a courtyard's inner outline (clockwise). Its sides are the walls.
std::vector<std::vector<std::array<double, 2>>> outlines(const BuildingSpec& s);
int wallCount(const BuildingSpec& s);
// A name for a wall ("front", "right"..., or "inner front"...).
std::string wallName(const BuildingSpec& s, int wall);
// Openings on towers (slice 122): `wall` from kTowerWall up is tower (wall - kTowerWall), and
// `along` is round its outside (real mm): from due east anticlockwise for a round tower; along
// its front, right, back then left side for a square one.
inline constexpr int kTowerWall = 1000;
inline bool onTower(const BuildingOpening& o) { return o.wall >= kTowerWall; }
// Where an opening is, for people: "front wall", "tower 2".
std::string placeName(const BuildingSpec& s, int wall);
// Without tower i: its openings gone too, the later towers' renumbered.
BuildingSpec withoutTower(const BuildingSpec& s, std::size_t i);
// The wings (real mm: x0, y0, x1, y1), rectangles that make up the footprint: each gets its
// own roof.
std::vector<std::array<double, 4>> wings(const BuildingSpec& s);
// A shape's usual wing sizes for this width and depth.
BuildingSpec withShape(const BuildingSpec& s, BuildingShape shape);
// The wing sizes kept to what can be built (each wing at least 2.5 walls thick, an open
// middle at least 500 mm across); openings on walls it hasn't got dropped.
BuildingSpec kept(BuildingSpec s);

// Towers (slice 117).
const char* title(TowerShape t);
const char* title(TowerTop t);
const char* title(OpeningKind k);  // "Door", "Window", "Arrow slit", "Cross slit"
const char* title(ArchShape a);    // "Flat (lintel)", "Round arch"...
const char* title(Portcullis p);   // "None", "Raised (fixed)"...
const char* title(Drawbridge d);   // "None", "Down (fixed)", "Up (fixed)", "Its own piece (hinged)"
const char* title(Hinge h);        // "Hole for 1.75 mm filament", "Printed pin", "Snap-in pegs"
const char* title(RoofCovering c);   // "Plain", "Thatch"
const char* title(FloorMaterial m);  // "Wood planks", "Stone flags", ...
const char* title(WindowFit f);    // "Frame and bars", "Frame, no bars", "Just the opening"
const char* title(Chains c);       // "None", "Holes for real chain or thread", "Modelled links"
const char* title(TowerFloors f);  // "Open to the top", "Drop-in floors on ledges"
const char* title(TowerStairs s);  // "Spiral stair", "Ladders through hatches", "Hatches only"
const char* title(TimberPattern p);  // "Square panels", "Close studding", "Braced", "Crossed (St Andrew's)"
const char* title(JettySides j);     // "Front", "Front and back", "All round"
const char* title(PorchKind p);      // "None", "Hood on brackets", "Gabled porch on posts"
// A timber-framed building's storeys (as near `storey` high as fit its walls); others: 1.
int storeys(const BuildingSpec& s);
// Whether its storeys jetty out (timber framed, a jetty, two storeys or more; not battlemented, a
// playset or a solid block).
bool jettied(const BuildingSpec& s);
// Whether it's a ruin (broken down, bricks missing or shell holes; slice 156).
bool ruined(const BuildingSpec& s);

// A ruin's pieces (slice 157; buildings' and walls'), model mm. A tower in it: broken on its own.
struct RuinTower {
    double cx = 0, cy = 0, R = 0, top = 0;
    bool round = true;
};
// `walls` (their top `wallTop` high) broken down by up to `ruin` % of their height: jagged, course
// by course (`course` up, half a `unit` along), deeper in some places than others; each tower
// broken across, lower one side, stepped by its blocks round it.
MeshSolid brokenDown(const MeshSolid& walls, double wallTop, double ruin, double unit, double course, std::uint32_t seed,
                     const std::vector<RuinTower>& towers);
// Low heaps of rubble round `spots`: smooth mounds (no wider round than `reach`, for the wall's
// size) strewn with tumbled blocks about `block` long and `blockHeight` high (none under the
// ground).
MeshSolid rubbleHeaps(const std::vector<std::array<double, 2>>& spots, double reach, double block, double blockHeight, double k,
                      double sm, std::uint32_t seed);
// A shell hole's rough ball, `r` round `at`.
MeshSolid blastBall(const std::array<double, 3>& at, double r, std::uint32_t seed);
// Only its pieces standing on the ground (any left hanging dropped).
MeshSolid standingOnly(const MeshSolid& m);
// Doors and gateways stand on the floor; the rest have a bottom of their own.
// A tower's flat sides (slice 167): 0 round, 4 square, 6 or 8; one side's length (real mm; a
// round one's half way round); its outline, `r` to its flats' middles, a flat facing -Y first.
int sidesOf(TowerShape s);
double towerSide(const BuildingTower& t);
std::vector<std::array<double, 2>> towerRing(double cx, double cy, double r, int sides);
// A wall material's own colour, as its building's walls are given (slice 166).
std::uint32_t colourOf(WallMaterial m);
inline bool fromFloor(OpeningKind k)
{
    return k == OpeningKind::Door || k == OpeningKind::Gateway || k == OpeningKind::ShopFront;
}
// A gatehouse (slice 124), at this one's scale and material: a 6 x 5 m block 4.5 m high, a gateway
// through it front to back (round-arched, portcullis down) and round towers at its front corners.
BuildingSpec gatehouse(const BuildingSpec& from);
// How high its arch rises above the springing line (real mm), for its width and height.
double archRise(const BuildingOpening& o);
// A tower for this building at (x, y) real mm: sized to it, and snapped (see snapTower).
BuildingTower tower(const BuildingSpec& s, TowerShape shape, double x, double y);
// A castle's keep (slice 150): a square stone great tower, battlemented, machicolated, square
// turrets at its corners, slits up its walls, a round-arched door at its foot.
BuildingSpec keep(double scale);
// A timber-framed house (slice 152): two storeys, the upper jettied out over the front, braced,
// on a low plinth, under a steep gable roof; a door and windows on both storeys.
BuildingSpec timberHouse(double scale);
// A chapel (slice 167): a stone nave, its gable end to the front with a pointed doorway, tall
// pointed windows down its sides, a big one at the back, a steep slate roof and a bell cote.
BuildingSpec chapel(double scale);
// (x, y) snapped: onto a corner of the footprint if near one, else onto a wall's middle line if
// near one (a tower astride the wall), else where it is.
std::array<double, 2> snapTower(const BuildingSpec& s, double size, double x, double y);
// Which tower a ray (model mm) passes through, if any, and how high (model mm).
std::optional<std::size_t> pickedTower(const BuildingSpec& s, const std::array<double, 3>& origin,
                                       const std::array<double, 3>& direction, double* height = nullptr);
// A see-through shape round a tower, to show it's picked (model mm).
Mesh towerMarker(const BuildingSpec& s, std::size_t i);

// The footprint's corners that can be dragged (real mm): the four outside corners (width
// and depth) first, then the inner ones (the wings' sizes).
std::vector<std::array<double, 2>> corners(const BuildingSpec& s);
// The spec with corner `i` dragged to (x, y), real mm (kept buildable).
BuildingSpec movedCorner(const BuildingSpec& s, std::size_t i, double x, double y);
// A see-through post at a corner, up past the roof (model mm): to grab and drag.
// None for a corner a tower stands over (slice 123): it'd stick up through the tower, and
// the tower is picked there instead.
Mesh cornerMarker(const BuildingSpec& s, std::size_t i);
bool cornerUnderTower(const BuildingSpec& s, std::size_t i);
// Which corner's post a ray (model mm) passes, if any, and how high (model mm).
std::optional<std::size_t> pickedCorner(const BuildingSpec& s, const std::array<double, 3>& origin,
                                        const std::array<double, 3>& direction, double* height = nullptr);

// A drawn outline (slice 137): the spec with this outline (anticlockwise, its width and depth
// kept to it), doors and windows kept where they were on the nearest wall.
BuildingSpec withOutline(const BuildingSpec& s, std::vector<OutlinePoint> o);
// A drawn outline's bend handles, one at each wall's middle (real mm on the plate; model mm
// for the marker and the ray): which one a ray passes, and the spec with wall i bent through
// (x, y).
Mesh bendMarker(const BuildingSpec& s, std::size_t i);
std::optional<std::size_t> pickedBend(const BuildingSpec& s, const std::array<double, 3>& origin,
                                      const std::array<double, 3>& direction, double* height = nullptr);
BuildingSpec bent(const BuildingSpec& s, std::size_t i, double x, double y);
// Which wall of the outline (not the straight pieces of a curved one) a wall is part of.
int outlineWall(const BuildingSpec& s, int wall);

// Throws std::invalid_argument, in plain words, if it can't be made.
void check(const BuildingSpec& s);

// What's made, in model mm: the building centred on X = Y = 0, standing on Z = 0, its
// front to -Y. `notes`: what was changed to print (mortar widened...).
struct Made {
    Mesh walls;
    Mesh roof;  // empty: no roof, or it's in the walls
    // Other pieces printed on their own (slice 124): ("portcullis", its mesh)...
    std::vector<std::pair<std::string, Mesh>> pieces;
    // Slots and holes (a portcullis's, a hinge's) to cut on through anything put on it after.
    Mesh cuts;
    std::vector<std::string> notes;
};
// `quick`: plain walls (no bricks, logs or planks), for a preview while dragging.
Made make(const BuildingSpec& s, bool quick = false);

// A wall's outside face, in model mm: its left end at the bottom, the way along it and
// out of it, its length and height.
struct Face {
    std::array<double, 3> start, along, out;
    double length = 0.0, height = 0.0;
};
Face face(const BuildingSpec& s, int wall);

// Where a ray (model mm, the building's coordinates) first meets a wall's outside face:
// the wall, and the point's distance along it and up it (real mm).
struct Spot {
    int wall = 0;
    double along = 0.0, up = 0.0;
};
// (A playset's open walls are passed through; through its open back, a wall's inside face is
// met too, slice 129.)
std::optional<Spot> spotAt(const BuildingSpec& s, const std::array<double, 3>& origin,
                           const std::array<double, 3>& direction);
// A playset's wall left off: an outside wall facing the back (slice 128).
bool openWall(const BuildingSpec& s, int wall);
// An opening of this kind, its middle at the spot (a door standing on the floor), kept
// inside its wall.
BuildingOpening openingAt(const BuildingSpec& s, OpeningKind kind, const Spot& spot);
// Kept inside its wall, clear of the corners.
BuildingOpening keptIn(const BuildingSpec& s, BuildingOpening o);

// A thin plate just out from the wall where the opening is (model mm): to show which one
// is picked.
Mesh openingMarker(const BuildingSpec& s, const BuildingOpening& o);
// Whether an opening would overlap another (their frames included), leaving out the one
// at `skip` (itself, when it's being moved).
bool clashes(const BuildingSpec& s, const BuildingOpening& o, std::optional<std::size_t> skip = std::nullopt);
// Which opening a spot is on, if any (its index).
std::optional<std::size_t> pickedOpening(const BuildingSpec& s, const Spot& spot);

// The shapes to add (the walls first, then the roof if it's its own), placed so the
// building's middle is at (x, y) on the plate.
std::vector<Body> bodies(const BuildingSpec& s, const Made& made, const std::string& name, double x, double y);

// Adds a new building at (x, y) on the plate: one undo step. Returns the walls' id.
ObjectId add(CommandStack& stack, Document& doc, BuildingSpec s, const std::string& name, double x, double y);
// Makes the building `walls` again from `s` (its roof added, changed or removed to
// match), where it is: one undo step.
void update(CommandStack& stack, Document& doc, ObjectId walls, BuildingSpec s);

}  // namespace building
}  // namespace forge
