// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <array>
#include <cstdint>
#include <vector>

// A terrain piece's description (Forge3D Scenery's terrain designer, slice 113): kept on
// the shape it made, so it can be changed and made again. Ground sizes are real-world
// millimetres (`scale` turns them into the model's); the base's are the model's own.
namespace forge {

enum class TerrainBase { Rectangle, Round, Hexagon };  // Round: a circle or an oval; Hexagon (slice 145): points left and right
enum class TerrainEdge { Plain, Bevelled };
// Slice 147: River (a channel with water in it, a line like a path), Trench (steep-sided, deep,
// a parapet each side), ShellHole (a sharp, ragged crater).
// Slice 148, tech tiles' parts: a Crate, a Vent (slotted), a Hatch (round), a Console (a sloped
// desk), a Pylon (a banded column), a Pipe (a line, on supports).
// Slice 168: Moat (a line: a flat-bedded channel with water, its sides lined with stone under a
// coping), Well (a part: a stone well with a roof on posts, a winch and a bucket).
// Slice 169: Road (a line: level across, kerbs and pavements or none, tarmac with a centre line or a
// surface of its own).
// Slice 170: Pad (a level platform, cut into the ground or built up, its sides sloping off: for a
// building set on the terrain; `size` its width, `depth` its length, turned by `angle`).
enum class TerrainFeatureKind { Crater, Crag, Path, River, Trench, ShellHole, Crate, Vent, Hatch, Console, Pylon, Pipe, Moat, Well, Road, Pad };
// A tech tile's part (slice 148), or a well: made as a solid on the ground, not shaped into it.
inline bool isPart(TerrainFeatureKind k)
{
    return (k >= TerrainFeatureKind::Crate && k <= TerrainFeatureKind::Pipe) || k == TerrainFeatureKind::Well;
}
// Whether it runs from (x, y) to (x2, y2) rather than sitting at (x, y).
inline bool isLine(TerrainFeatureKind k)
{
    return k == TerrainFeatureKind::Path || k == TerrainFeatureKind::River || k == TerrainFeatureKind::Trench ||
           k == TerrainFeatureKind::Pipe || k == TerrainFeatureKind::Moat || k == TerrainFeatureKind::Road;
}
// How tiles join (slice 144): none; dog-bone clips (a slot under each edge, half on each tile, a clip
// printed apart pressed into both); magnet holes underneath (to hold to a steel sheet).
enum class TerrainJoin { None, Clips, Magnets };
// The ground's surface (slice 145): its own, or grass (stubbly tufts), gravel (pebbles), cobbles
// (rounded setts), flagstones (flat slabs in rows), mud (rutted, puddled).
// Slice 148, tech: deck plates (panels, seams and rivets), tread plate (raised diamonds), grating
// (a grid of slots).
enum class GroundTexture { None, Grass, Gravel, Cobbles, Flagstones, Mud, DeckPlates, TreadPlate, Grating };
inline bool isTech(GroundTexture t)
{
    return t >= GroundTexture::DeckPlates;
}

// Something on the ground, at (x, y) from the base's middle (real mm). A path runs from
// there to (x2, y2).
struct TerrainFeature {
    TerrainFeatureKind kind = TerrainFeatureKind::Crater;
    double x = 0.0, y = 0.0;
    double x2 = 0.0, y2 = 0.0;
    double size = 2000.0;   // a crater's or crag's across; a path's, river's or trench's width
    double depth = 600.0;   // a crater's depth; a crag's height; how far a path, river or trench is sunk
    bool scattered = false;  // put there by Scatter (Scatter again replaces it)
    double angle = 0.0;      // slice 148: a part's turn about the vertical (degrees)
    // Slice 169, a path or road: its own surface, laid along it (None: a path's as the ground's, a
    // road's tarmac); `edged`: a path's edging stones, a road's kerbs and pavements.
    GroundTexture surface = GroundTexture::None;
    bool edged = false;
    bool operator==(const TerrainFeature&) const = default;
};

struct TerrainSpec {
    double scale = 35.0;
    TerrainBase base = TerrainBase::Rectangle;
    double width = 8000.0, depth = 6000.0;  // along X, along Y
    double baseThickness = 3.0;  // model mm: the flat slab under the ground
    TerrainEdge edge = TerrainEdge::Plain;
    double bevel = 3.0;          // model mm: how far a bevelled edge slopes in
    // The ground: rolling hills up to `hillHeight`, about `hillSize` across, roughened.
    double hillHeight = 1200.0;
    double hillSize = 6000.0;
    double roughness = 0.4;
    bool levelEdges = true;  // the ground meets the edge at the base's height (pieces line up)
    std::vector<TerrainFeature> features;
    // Joining tiles (slice 144; a rectangle with plain edges): `joinSpacing` (model mm) apart along
    // each edge about its middle, so edges the same length (or whole numbers of the spacing) line
    // up whichever way round. Magnets' holes: `magnetDiameter` across,
    // `magnetDepth` deep (model mm, a magnet's own size: the hole's a little bigger).
    TerrainJoin join = TerrainJoin::None;
    double joinSpacing = 50.8;
    double magnetDiameter = 6.0, magnetDepth = 2.0;
    // Slice 145: a magnet's hole under the middle (a figure's base), the magnets' size above.
    bool magnetUnder = false;
    // Slice 145: the ground's surface; `textureSize` (real mm) a tuft's, pebble's, cobble's or
    // flagstone's size.
    GroundTexture texture = GroundTexture::None;
    double textureSize = 150.0;
    // Slice 147: rivers' water: a flat surface with ripples (part of the piece, to paint), or left
    // out for resin (the channel open, dammed where it leaves the piece).
    bool waterForResin = false;
    std::uint32_t seed = 1;
    double smallest = 0.4;  // model mm
    std::array<double, 3> offset{0.0, 0.0, 0.0};  // as BuildingSpec::offset
    bool operator==(const TerrainSpec&) const = default;
};

}  // namespace forge
