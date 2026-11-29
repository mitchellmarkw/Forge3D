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
// Throws std::invalid_argument, in plain words, if it can't be made.
void check(const BoundarySpec& s);
// How long its line is (real mm).
double length(const BoundarySpec& s);
// The thinnest part made (model mm across): thinner ones are thickened to it.
double thinnest(const BoundarySpec& s);

// In model mm, its points at their places (real mm / scale), standing on Z = 0. `notes`:
// what was changed to print. `quick`: plainer.
Mesh make(const BoundarySpec& s, bool quick = false, std::vector<std::string>* notes = nullptr);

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
