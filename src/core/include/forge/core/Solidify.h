// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "forge/core/Mesh.h"
#include "forge/core/MeshKernel.h"
#include "forge/core/Transform.h"

#include <functional>
#include <optional>

// Make Solid (slice 178): a scan that's hollow (an inner wall, the inside empty, open at the bottom
// or closed) or just an open surface, filled in so it's solid all through.
namespace forge::solidify {

inline constexpr int kCells = 200;  // across the shape's longest side

// Seal gaps up to `gap` mm across (0: only cracks finer than the grid, about 0.5% of its longest side). The surface needn't be
// closed or welded. `underneath`: also fill what's closed in all round and above but open
// underneath (-Z), as a hollow bust's inside (a cup the right way up isn't filled either way). `closed`: the same shape as a solid, if it is one (its surface is kept exactly,
// the inside filled; without one, the surface is made again at the grid's resolution).
// Throws std::invalid_argument when there's nothing to fill.
MeshSolid solidified(const Mesh& surface, double gap, const std::optional<MeshSolid>& closed, bool underneath = true);

// What's nearer the chosen part of a surface than the rest (slice 178, long hair painted on a
// figure): a rough solid round the chosen surface, `depth` mm in and out of it at most, at `edge`
// mm. Intersect it with the shape for that part of the shape's volume. Empty if none is chosen.
MeshSolid nearestTo(const Mesh& surface, const std::function<bool(const Vec3&)>& chosen, double depth, double edge);

}  // namespace forge::solidify
