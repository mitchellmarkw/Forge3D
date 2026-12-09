// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include "forge/core/Body.h"
#include "forge/core/BoundarySpec.h"
#include "forge/core/Mesh.h"

#include <optional>
#include <string>
#include <vector>

// Forge3D Scenery's walls and fences (slice 119): drawn as a line of points on the plate, a
// wall laid in brick or stone (piers, coping, battlements) or a fence (picket, post and
// rail, wattle, chain-link, barbed wire), at the model's scale.
namespace forge {

class CommandStack;
class Document;

namespace boundary {

BoundarySpec defaults(BoundaryKind k, const BoundarySpec& from = {});
const char* title(BoundaryKind k);
const char* title(GateStyle g);  // slice 164
// A fence's posts' width (real mm; a hedge's gate's posts), slice 164.
double postWidth(BoundaryKind k);
// Throws std::invalid_argument, in plain words, if it can't be made.
void check(const BoundarySpec& s);
// How long its line is (real mm).
double length(const BoundarySpec& s);
// The thinnest part made (model mm across): thinner ones are thickened to it.
double thinnest(const BoundarySpec& s);

// In model mm, its points at their places (real mm / scale), standing on Z = 0. `notes`:
// what was changed to print. `quick`: plainer.
// `pieces` (slice 126): its gates' separate pieces ("portcullis", "drawbridge", "pin"), each
// in place in the same terms.
Mesh make(const BoundarySpec& s, bool quick = false, std::vector<std::string>* notes = nullptr,
          std::vector<std::pair<std::string, Mesh>>* pieces = nullptr);

// Gates (slice 126). A new one, as wide and high as `gate`, where a ray (model mm, from its
// origin) passes nearest a wall's run (if near enough); the gate picked by a ray; one kept
// within its run (clear of its ends and the gates either side are its caller's lookout).
std::optional<BoundaryGate> gateAt(const BoundarySpec& s, const std::array<double, 3>& origin,
                                   const std::array<double, 3>& direction);
std::optional<std::size_t> pickedGate(const BoundarySpec& s, const std::array<double, 3>& origin,
                                      const std::array<double, 3>& direction);
BoundaryGate keptIn(const BoundarySpec& s, BoundaryGate g);
// How wide the block round a gate is, and how high (real mm).
double gateBlockWidth(const BoundarySpec& s, const BoundaryGate& g);
// A curtain wall's towers' size across (real mm; slice 149).
double towerAcross(const BoundarySpec& s);
double gateBlockHeight(const BoundarySpec& s, const BoundaryGate& g);

// Posts at its points, to see and drag them (model mm); the picked one's taller.
Mesh pointMarkers(const BoundarySpec& s, int picked = -1);
// The point a ray (model mm, from its origin) passes near, if any.
std::optional<std::size_t> pickedPoint(const BoundarySpec& s, const std::array<double, 3>& origin,
                                       const std::array<double, 3>& direction);
// Where a ray meets the plate (Z = 0), real mm from its origin.
std::optional<std::array<double, 2>> onPlate(const BoundarySpec& s, const std::array<double, 3>& origin,
                                             const std::array<double, 3>& direction);

// Its colour as made (and shown while designing): the wall's material, the fence's wood or wire.
std::uint32_t colour(const BoundarySpec& s);
Body body(const BoundarySpec& s, const Mesh& made, const std::string& name, double x, double y);
ObjectId add(CommandStack& stack, Document& doc, BoundarySpec s, const std::string& name, double x, double y);
void update(CommandStack& stack, Document& doc, ObjectId id, BoundarySpec s);

}  // namespace boundary
}  // namespace forge
