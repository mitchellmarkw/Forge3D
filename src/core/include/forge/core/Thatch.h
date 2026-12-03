// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "forge/core/Mesh.h"

#include <cstdint>

// Thatched and shingled roofs (slice 131), for buildings, towers and fairy houses: thick, with
// rounded eaves and ridge, laid in courses, the straw running down the slope. Model mm;
// `k` = 1 / scale (to size the courses and straw from real ones), `sm` the finest detail.
namespace forge::thatch {

// How thick thatch is at its eave's top (model mm).
double thickness(double k, double sm);

// A cone (a square pyramid if not `round`), its eave reaching `R` out from (cx, cy) at `baseZ`,
// rising `rise` above its eave's top to a rounded top knot.
Mesh cone(double cx, double cy, double baseZ, double R, double rise, bool round, double k, double sm, std::uint32_t seed,
          bool quick);
// The same in rows of scalloped shingles.
Mesh shingleCone(double cx, double cy, double baseZ, double R, double rise, bool round, double k, double sm,
                 std::uint32_t seed, bool quick);
// The same in rows of big overlapping leaves, pointed, each with a rib down it (slice 136).
Mesh leafCone(double cx, double cy, double baseZ, double R, double rise, double k, double sm, std::uint32_t seed, bool quick);
// A gable roof over cx ± X, cy ± Y (its ridge along X if `alongX`), or a hip roof, from `top`,
// rising `t` per mm in from the eave.
Mesh roof(double cx, double cy, double X, double Y, double top, double t, bool alongX, bool hip, double k, double sm,
          std::uint32_t seed, bool quick);

// Thatch's height above its eave's base, s in from the eave and `along` it, rising t per mm (for
// a roof over any plan, slice 138); the grid it wants.
double surface(double s, double along, double t, double k, double sm, std::uint32_t seed, bool quick);
double cell(double k, double sm, bool quick);

}  // namespace forge::thatch
