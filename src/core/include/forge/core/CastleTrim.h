// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "forge/core/MeshKernel.h"

#include <array>
#include <vector>

// Galleries over a castle's battlements (Forge3D Scenery, slice 150): machicolations (a corbelled
// ledge standing out under the parapet, slots in its floor between the corbels) or hoardings (a
// timber gallery built out round the parapet's top, planked, under a lean-to roof, on beams).
// For buildings' walls and towers, and curtain walls' outsides.
namespace forge::castle {

// A stretch of a wall's outer face (model mm): from a to b, `out` the unit way out of it.
struct Edge {
    std::array<double, 2> a, b, out;
};
// A closed ring's edges (its points anticlockwise, seen from above: `out` to each side's right).
std::vector<Edge> ringEdges(const std::vector<std::array<double, 2>>& ring);

// Sizes (model mm): how far it stands out, `walk` the walkway's height (the parapet's foot), the
// parapet's height, a corbel's (or beam's) spacing, the smallest detail.
struct Sizes {
    double out = 1.0, walk = 0.0, parapet = 1.0, spacing = 3.0, smallest = 0.4;
};
MeshSolid machicolations(const std::vector<Edge>& edges, const Sizes& z);
MeshSolid hoardings(const std::vector<Edge>& edges, const Sizes& z);

}  // namespace forge::castle
