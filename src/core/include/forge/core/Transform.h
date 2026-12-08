// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "forge/core/Body.h"

#include <array>

namespace forge {

using Vec3 = std::array<double, 3>;

// A rigid transform (rotation + translation): p' = R p + t.
// Row-major 3x4: m[row][0..2] is the rotation row, m[row][3] the translation.
struct Transform {
    std::array<std::array<double, 4>, 3> m{{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}}};

    static Transform identity() { return {}; }
    static Transform translation(const Vec3& t);
    // Degrees, about the fixed X, Y and Z axes, applied X first, then Y, then Z
    // (R = Rz * Ry * Rx; the same convention as FreeCAD's roll / pitch / yaw).
    static Transform rotationXYZ(double degX, double degY, double degZ);

    Vec3 apply(const Vec3& p) const;
    Vec3 applyDirection(const Vec3& d) const;  // rotation only
    Transform inverse() const;                 // valid because R is a pure rotation
    Transform operator*(const Transform& rhs) const;  // (this * rhs)(p) = this(rhs(p))
};

// Half the size of a primitive's bounding box along X, Y and Z (body coordinates).
Vec3 halfExtents(const PrimitiveSpec& spec);

// The point a body turns around, in its own coordinates: the centre of its
// bounding box (every primitive is centred on X/Y with its base at Z = 0).
Vec3 pivotOf(const PrimitiveSpec& spec);
// The same for any body: a primitive's centre, or a combine result's stored pivot.
Vec3 pivotOf(const Body& body);

// Body coordinates -> plate coordinates:
//   move to (x, y, z), then rotate about the pivot.
// With all angles zero this is a plain move, so (x, y, z) is where the centre
// of the body's base sits.
Transform placementTransform(const Placement& placement, const PrimitiveSpec& spec);
Transform placementTransform(const Placement& placement, const Vec3& pivot);

// The placement that reproduces transform t for a body turning about `pivot`
// (the inverse of placementTransform).
Placement placementFromTransform(const Transform& t, const Vec3& pivot);

// A parametric shape's own frame (slice 161): where its design's origin is on the plate, turned
// as the shape is. `offset`: where the body's own origin was in the design (its spec's offset).
Transform designFrame(const Body& body, const std::array<double, 3>& offset);
// A body made at the design's origin (as `add` makes it at 0, 0) put into that frame.
void placeIn(Body& body, const Transform& frame);

// The X, Y and Z angles (degrees) that rebuild the rotation part of t with
// rotationXYZ(). When Y is exactly +/-90 degrees the split between X and Z is
// ambiguous; Z is then reported as 0.
Vec3 eulerXYZ(const Transform& t);

// ---- Gizmo edits ----------------------------------------------------------------

// The placement after turning the body by `degrees` about a plate axis
// (0 = X, 1 = Y, 2 = Z) through the body's centre. The centre does not move.
Placement rotatedAboutPlateAxis(const Body& body, int axis, double degrees);
// The same, turning about `centre` (a point in the body's own coordinates) instead
// of the body's pivot. That point stays where it is on the plate. Combined shapes
// use the centre of their visible solid (Document::visibleCentre).
Placement rotatedAboutPlateAxis(const Body& body, int axis, double degrees, const Vec3& centre);
// For a part inside a combined shape: `parentWorld` maps the parent's coordinates
// to the plate (Document::worldTransform of the parent). The turn is still about a
// plate axis; the result is the part's placement inside its parent.
Placement rotatedAboutPlateAxis(const Body& body, int axis, double degrees, const Vec3& centre,
                                const Transform& parentWorld);
// The placement after moving the body by `plateDelta` (plate coordinates); for a
// part, parentWorld turns that into its parent's coordinates.
Placement movedOnPlate(const Body& body, const Vec3& plateDelta, const Transform& parentWorld = Transform::identity());
// The placement with these X / Y / Z angles (degrees), chosen so that `centre`
// (body coordinates) stays where it is on the plate. Used for typed angles.
Placement withRotation(const Body& body, const Vec3& anglesDeg, const Vec3& centre);

// The value a face handle changes. Axis 2: the full height. Axes 0 / 1: the full
// width / depth of a box or wedge; the radius (along that axis) of a round shape
// (cylinder radius X / Y, sphere radius, a cone's wider radius, a torus's outer
// radius, a tube's outer radius).
double dimension(const PrimitiveSpec& spec, int axis);

struct ResizeOptions {
    // Scale every size by the same factor (keeps proportions).
    bool uniform = false;
    // Round shapes (cylinder, sphere, cone, torus, tube): a handle changes the X and
    // Y radii together (a sphere: all three), so the shape stays round.
    // Off: it changes only that axis's radius (oval shapes).
    bool keepRound = true;
    // No size goes below this (mm).
    double minValue = 0.1;
};

// The body after its face handle (axis 0..2 in the body's own frame, side +1 or -1)
// is dragged so that dimension(axis) becomes newValue.
// What stays still on the plate:
//   - top / bottom handle: the opposite end;
//   - box side handle: the opposite side, at base level;
//   - cylinder side handle: the centre line at the base (radii grow evenly).
// So an untilted body keeps its base on the plate, even with uniform scaling.
Body resizedFace(const Body& body, int axis, int side, double newValue, const ResizeOptions& options = {});

}  // namespace forge
