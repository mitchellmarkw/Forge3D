// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "forge/core/Body.h"
#include "forge/core/Mesh.h"
#include "forge/core/TreeSpec.h"

#include <string>

// Forge3D Scenery's tree designer (slice 114): broadleaf, conifer, dead and palm trees from
// real sizes at the model's scale, each one different (its seed), with lumpy foliage
// clumps (printable) and flared roots cut flat to stand on.
namespace forge {

class CommandStack;
class Document;

namespace tree {

TreeSpec defaults(TreeKind k, const TreeSpec& from = {});
const char* title(TreeKind k);
const char* title(AlienStyle a);
const char* title(PalmStyle p);
// Throws std::invalid_argument, in plain words, if it can't be made.
void check(const TreeSpec& s);

// The thinnest branch made (model mm across): thinner ones are thickened to it, or left off.
double thinnest(const TreeSpec& s);

// In model mm: the trunk's foot at X = Y = 0, standing on Z = 0. `quick`: the parts
// overlapping, not joined (for a preview), and simpler.
Mesh make(const TreeSpec& s, bool quick = false);
// Slice 158: its wood (trunk, branches, roots, a rock) and its foliage (clumps, fruit, flowers,
// crystals, a coral's tips) apart, the foliage clear of the wood.
struct Made {
    Mesh wood, foliage;
    Mesh fruit;  // (slice 172) clear of both
};
Made makeParts(const TreeSpec& s, bool quick = false);
// Its wood's and its foliage's colours.
std::uint32_t woodColour(const TreeSpec& s);
std::uint32_t foliageColour(const TreeSpec& s);
std::uint32_t fruitColour(const TreeSpec& s);
// Its peg's or base's diameter and its peg's length or base's thickness (model mm), as made.
std::array<double, 2> footOf(const TreeSpec& s);
const char* title(TreeFoot f);
// Has it fruit (as made: a fruit tree's, a coconut or date palm's, an eyestalk's pupils)?
bool fruiting(const TreeSpec& s);

Body body(const TreeSpec& s, const Mesh& made, const std::string& name, double x, double y);
ObjectId add(CommandStack& stack, Document& doc, TreeSpec s, const std::string& name, double x, double y);
void update(CommandStack& stack, Document& doc, ObjectId id, TreeSpec s);

}  // namespace tree
}  // namespace forge
