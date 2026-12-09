// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "forge/core/Body.h"
#include "forge/core/Mesh.h"
#include "forge/core/TerrainSpec.h"

#include <optional>
#include <string>

// Forge3D Scenery's terrain designer (slice 113): a base (rectangle or round, plain or
// bevelled edge) with rolling hills, craters, crags and paths, from real sizes at the
// model's scale. Craters, crags and paths are placed by a click or scattered at random.
namespace forge {

class CommandStack;
class Document;

namespace terrain {

TerrainSpec defaults();
// A figure's base (slice 145): round, bevelled, flat, grassed, `across` x `deep` model mm.
TerrainSpec baseFor(double scale, TerrainBase shape, double across, double deep);
const char* title(GroundTexture t);
// The usual size of a texture's piece (real mm): a cobble 150, a flagstone 600...
double textureSize(GroundTexture t);
const char* title(TerrainFeatureKind k);
// A new feature of kind k at (x, y), sized for the spec (a path: from there to (x2, y2)).
TerrainFeature feature(const TerrainSpec& s, TerrainFeatureKind k, double x, double y, double x2 = 0, double y2 = 0);
// Throws std::invalid_argument, in plain words, if it can't be made.
void check(const TerrainSpec& s);

// Inside the base's outline? (real mm from its middle)
bool inside(const TerrainSpec& s, double x, double y);
// The ground's height there (model mm above the base's underside), crags left out.
double heightAt(const TerrainSpec& s, double x, double y);
// Where a ray (model mm, from the terrain's own origin) first meets the ground: real mm.
std::optional<std::array<double, 2>> hitAt(const TerrainSpec& s, const std::array<double, 3>& origin,
                                           const std::array<double, 3>& direction);
// The feature at a spot (real mm), if any: the nearest whose area it's in.
std::optional<std::size_t> pickedFeature(const TerrainSpec& s, double x, double y);
// Replaces the scattered features with new ones: craters, crags and paths, at random.
void scatter(TerrainSpec& s, int craters, int crags, int paths, std::uint32_t seed, int shellHoles = 0, int techParts = 0);
// Setting a shape on the terrain (slice 170). `points`: the shape's, seen from above (model mm, in the
// terrain's own frame), `angle` its turn there (degrees). With `pad` (a building), a level pad is
// put under them (pads already under them taken out); otherwise it goes on the lowest of the ground
// under them. Returns the spec and the height (model mm above the underside) for its underside.
struct Seat {
    TerrainSpec spec;
    double z = 0.0;
};
Seat seat(const TerrainSpec& s, const std::vector<std::array<double, 2>>& points, double angle, bool pad);
// A pad's level (model mm above the underside).
double padLevel(const TerrainSpec& s, const TerrainFeature& pad);

// A tech tile (slice 148): a 6 inch square, flat, deck-plated, level at the edges.
TerrainSpec techTile(double scale);

// Joining tiles (slice 144). Where the clips' slots or the magnets' holes go (model mm, the
// base's middle at 0, 0), with the way out of the edge each is on.
struct JoinSpot {
    double x = 0.0, y = 0.0;
    double outX = 0.0, outY = 0.0;
};
std::vector<JoinSpot> joinSpots(const TerrainSpec& s);
// The dog-bone clip's size (model mm): its round ends' radius and their middles' distance from
// the join, its neck's width, and how deep its slot is (the clip a little smaller all round).
inline constexpr double kClipEnd = 3.0, kClipReach = 4.5, kClipNeck = 3.0, kClipDepth = 2.0, kClipGap = 0.15;
// `count` clips, side by side in rows, flat on Z = 0 (model mm).
Mesh clips(int count);

// In model mm: the base's middle at X = Y = 0, its underside on Z = 0. `quick`: coarser.
Mesh make(const TerrainSpec& s, bool quick = false);
// A see-through column round a feature, to show it's picked (model mm).
Mesh marker(const TerrainSpec& s, const TerrainFeature& f);

Body body(const TerrainSpec& s, const Mesh& made, const std::string& name, double x, double y);
ObjectId add(CommandStack& stack, Document& doc, TerrainSpec s, const std::string& name, double x, double y);
void update(CommandStack& stack, Document& doc, ObjectId id, TerrainSpec s);

}  // namespace terrain
}  // namespace forge
