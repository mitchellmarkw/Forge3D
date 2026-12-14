// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The mesh engine: solids made of triangles (imported meshes, and anything combined
// with them), using the Manifold library. Much faster than the B-rep engine on
// meshes with many triangles. Manifold stays hidden behind this header.

#include "forge/core/Body.h"
#include "forge/core/Mesh.h"
#include "forge/core/Transform.h"

#include <functional>
#include <memory>
#include <stdexcept>
#include <vector>

namespace forge {

struct MeshSolidImpl;
// A watertight triangle solid. Immutable and cheap to share.
using MeshSolid = std::shared_ptr<const MeshSolidImpl>;

class MeshEngineError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

namespace meshkernel {

// From an imported mesh, stretched by scale. Throws MeshEngineError if it isn't a
// clean closed surface.
MeshSolid fromMeshData(const MeshData& data, const Vec3& scale);
// From welded triangles (e.g. a tessellated B-rep shape).
MeshSolid fromTriangles(const std::vector<float>& positions, const std::vector<std::uint32_t>& indices);

MeshSolid transformed(const MeshSolid& solid, const Transform& t);
MeshSolid merged(const std::vector<MeshSolid>& solids);
MeshSolid subtracted(const MeshSolid& from, const std::vector<MeshSolid>& tools);
MeshSolid intersected(const std::vector<MeshSolid>& solids);
// Keeps the side `normal` points to.
MeshSolid trimmed(const MeshSolid& solid, const Vec3& point, const Vec3& normal);
MeshSolid mirrored(const MeshSolid& solid, const Vec3& point, const Vec3& normal);
// Outlines (anticlockwise; holes clockwise) run straight up from z0 to z1 (slice 137).
MeshSolid extruded(const std::vector<std::vector<std::array<double, 2>>>& outlines, double z0, double z1);
// Its separate pieces (slice 140).
std::vector<MeshSolid> pieces(const MeshSolid& solid);
// Edges shorter than `tolerance` collapsed (needles and slivers gone) (slice 138).
MeshSolid simplified(const MeshSolid& solid, double tolerance);
// Its faces cut into triangles no longer than `length`, each tracked as a face of its own, so a
// later boolean retriangulates small pieces (slice 151: a laid wall's face, otherwise one huge
// face full of brick-shaped holes, could triangulate wrongly and cover a slit over).
MeshSolid faceted(const MeshSolid& solid, double length);
// A simple polygon's triangles (indices into it, anticlockwise) (slice 138).
std::vector<std::array<int, 3>> triangulated(const std::vector<std::array<double, 2>>& polygon);
// Side by side, not merged (a group).
MeshSolid together(const std::vector<MeshSolid>& solids);

bool isEmpty(const MeshSolid& solid);
// Slice 188: the same solid kept as just its triangles (about a tenth of the memory); its bounds, triangles,
// volume and drawing come straight from them, and the engine's solid is made again from them (once, then
// kept) only when something needs it (a boolean, moving it, ...).
MeshSolid compacted(const MeshSolid& solid);
// Kept as triangles only, its solid not made again (yet).
bool isCompact(const MeshSolid& solid);
// Made by compacted (whether or not its solid has been made again since).
bool keptAsTriangles(const MeshSolid& solid);
// The closed surface where `field` equals `level` (field higher inside), sampled every
// `edge` mm within `box`. Empty if the field never gets above the level.
MeshSolid levelSet(const std::function<double(const Vec3&)>& field, const Bounds& box, double edge, double level);
double volume(const MeshSolid& solid);
std::size_t triangleCount(const MeshSolid& solid);
// Bounds after moving by t.
Bounds bounds(const MeshSolid& solid, const Transform& t = Transform::identity());
// Flat-shaded triangles for drawing.
Mesh displayMesh(const MeshSolid& solid);
// Shared-point triangles (for export).
void triangles(const MeshSolid& solid, std::vector<float>& positions, std::vector<std::uint32_t>& indices);

}  // namespace meshkernel
}  // namespace forge
