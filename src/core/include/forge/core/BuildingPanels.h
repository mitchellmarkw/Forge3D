// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "forge/core/BuildingSpec.h"
#include "forge/core/Document.h"
#include "forge/core/Mesh.h"
#include "forge/core/MeshKernel.h"

#include <string>
#include <vector>

// A building printed as flat wall panels (Forge3D Scenery, slice 143): each wall cut from the
// rest along the lines where its corners meet (mitred, so the panels glue back square and the
// joins sit on the corners' edges), turned to lie flat on its inside face, its outside (bricks,
// frames) up, so it prints with no supports. Towers, floors and anything else inside are left
// as one piece of their own.
namespace forge {

class CommandStack;

namespace building {

// Why a building can't be laid out as panels ("" when it can): log walls (their ends cross at
// the corners), curved walls, no walls.
std::string panelProblem(const BuildingSpec& s);

struct Panel {
    Mesh mesh;          // model mm, lying flat: its inside face down at Z = 0
    std::string name;   // "front wall"...
};
struct Panels {
    std::vector<Panel> panels;
    Mesh rest;  // what's left (towers, floors...), where it was (the building's own coordinates); may be empty
};
// `walls`: the building's walls as made (model mm, the building's own coordinates, as `make`
// gives them).
Panels panels(const BuildingSpec& s, const MeshSolid& walls);

struct PanelsMade {
    std::vector<ObjectId> panels;
    ObjectId rest = kInvalidId;
};
// The building's walls shape `id` replaced by its panels (and the rest), as commands on
// `stack` (the caller makes one undo step of them). The panels are put beside each other
// on the plate; laying them out is the caller's.
PanelsMade layFlat(CommandStack& stack, Document& doc, ObjectId id);

}  // namespace building
}  // namespace forge
