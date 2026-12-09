// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "forge/core/Body.h"
#include "forge/core/Mesh.h"
#include "forge/core/Transform.h"

#include <array>
#include <map>
#include <optional>
#include <vector>

namespace forge {

class Document;

// A ray in plate coordinates (millimetres). direction need not be normalised.
struct Ray {
    std::array<double, 3> origin{0.0, 0.0, 0.0};
    std::array<double, 3> direction{0.0, 0.0, -1.0};
};

struct PickHit {
    ObjectId id = kInvalidId;
    double distance = 0.0;  // along the normalised ray, in mm
    std::array<double, 3> point{0.0, 0.0, 0.0};
};

// Part of the scene left out of picking (a section view's hidden side): hits where
// dot(normal, point) > offset don't count, on every body or just on `only`.
struct PickClip {
    std::array<double, 3> normal{0.0, 0.0, 1.0};
    double offset = 0.0;
    std::vector<ObjectId> only;  // empty: every body
};

// The body whose surface the ray hits first, if any. Tests every triangle of
// every body (fine for hundreds of bodies; a BVH comes with sculpting).
// `posed`: bodies shown moved (Pose Test), by how much on top of where they are.
std::optional<PickHit> pick(const Document& doc, const Ray& ray, const PickClip* clip = nullptr,
                            const std::map<ObjectId, Transform>* posed = nullptr);

// Where the ray first meets this mesh's surface (either face), if it does (slice 163).
std::optional<std::array<double, 3>> firstHit(const Mesh& mesh, const Ray& ray);

}  // namespace forge
