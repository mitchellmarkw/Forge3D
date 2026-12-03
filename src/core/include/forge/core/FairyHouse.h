// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "forge/core/Body.h"
#include "forge/core/FairyHouseSpec.h"
#include "forge/core/Mesh.h"

#include <array>
#include <optional>
#include <string>
#include <utility>
#include <vector>

// Forge3D Scenery's fairy house designer (slice 131): tree-stump, toadstool, snail-shell,
// hollow-log and hill houses, from real sizes at the model's scale. Hollow, with a floor;
// doors and windows placed by clicking on them; the roof (a thatch, a cap, shingles) its own
// piece to lift off if wished.
namespace forge {

class CommandStack;
class Document;

namespace fairy {

FairyHouseSpec defaults(FairyKind k, const FairyHouseSpec& from = {});
const char* title(FairyKind k);
const char* title(FairyPlan p);
// A cottage with this drawn outline (slice 138): anticlockwise, its width and depth kept to it.
FairyHouseSpec withOutline(const FairyHouseSpec& s, std::vector<OutlinePoint> o);
// A cottage with another plan; Drawn begins as the plan it was.
FairyHouseSpec withPlan(const FairyHouseSpec& s, FairyPlan p);
// How thick its walls are (real mm).
double wallThickness(const FairyHouseSpec& s);
const char* title(FairyRoof r);
const char* title(FairyShape s);
// The roofs a kind can have (a snail, a log and a hill: none).
std::vector<FairyRoof> roofsFor(FairyKind k);
// Throws std::invalid_argument, in plain words, if it can't be made.
void check(const FairyHouseSpec& s);
// The inside floor's height (real mm): where a door stands.
double floorLevel(const FairyHouseSpec& s);

struct Made {
    Mesh house;
    std::vector<std::pair<std::string, Mesh>> pieces;  // "roof"
    std::vector<std::string> notes;
};
// In model mm: centred on X = Y = 0, standing on Z = 0; the front faces -Y. `quick`: coarser
// and plainer, for a preview.
Made make(const FairyHouseSpec& s, bool quick = false);

// Where a ray (model mm, the house's coordinates) meets `made`'s surface: its angle round
// the house (degrees) and height (real mm).
struct Spot {
    double angle = 0.0, up = 0.0;
};
std::optional<Spot> spotAt(const FairyHouseSpec& s, const Mesh& made, const std::array<double, 3>& origin,
                           const std::array<double, 3>& direction);
// A door (on the floor) or window, its middle at the spot.
FairyOpening openingAt(const FairyHouseSpec& s, bool door, const Spot& spot);
// The opening under the spot, if any.
std::optional<std::size_t> pickedOpening(const FairyHouseSpec& s, const Spot& spot);
// A thin outline standing out from the house where the opening is (model mm), to show it picked.
Mesh openingMarker(const FairyHouseSpec& s, const FairyOpening& o);

std::uint32_t colour(const FairyHouseSpec& s);
std::uint32_t roofColour(const FairyHouseSpec& s);
inline constexpr std::uint32_t mossColour = 0x4E7A2E;  // the moss piece's (slice 134)
inline constexpr std::uint32_t ivyColour = 0x3F6B2A;   // the ivy piece's (slice 136)
Body body(const FairyHouseSpec& s, const Mesh& made, const std::string& name, double x, double y);
ObjectId add(CommandStack& stack, Document& doc, FairyHouseSpec s, const std::string& name, double x, double y);
void update(CommandStack& stack, Document& doc, ObjectId id, FairyHouseSpec s);

}  // namespace fairy
}  // namespace forge
