// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "forge/core/Mesh.h"
#include "forge/core/Transform.h"

#include <QMatrix4x4>

#include <memory>

// A cutting plane drawn in the view (Split, Split to Fit): a square, its arrow, and where
// to put them. Shared by Forge3D and Forge3D Scenery (slice 141).
namespace forge::app {

// A 2 x 2 square in the XY plane, centred, facing both ways.
std::shared_ptr<const Mesh> splitPlaneMesh();
// The plane's arrow, 1 unit long along +Z: a thin shaft (or its cone tip).
std::shared_ptr<const Mesh> splitArrowMesh(bool head);
// Places a unit-sized model at `point`, turned so its +Z faces `normal`, scaled by s.
QMatrix4x4 planeFrame(const Vec3& point, const Vec3& normal, float s);

}  // namespace forge::app
