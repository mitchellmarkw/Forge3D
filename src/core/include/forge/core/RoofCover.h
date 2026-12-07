// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "forge/core/BuildingSpec.h"
#include "forge/core/Mesh.h"

#include <cstdint>

// Laid roof coverings (slice 154): clay tiles, slates and corrugated metal, as relief on a roof's
// slopes (courses stepping down at each one's foot, joints between the tiles or slates, a
// corrugated sheet's waves running down the slope), with a capping along the ridge. Model mm;
// `k` = 1 / scale (sizes from real ones), `sm` the finest detail printed.
namespace forge::cover {

// Whether it's one of these (tiles, slates, corrugated metal).
bool laid(RoofCovering c);

// Its relief above a smooth slope, `s` up the slope from the eave (along its fall, in plan) and
// `along` across it; how fine a grid it wants.
double relief(RoofCovering c, double s, double along, double k, double sm, std::uint32_t seed, bool quick);
double cell(RoofCovering c, double k, double sm, bool quick);

// A gable roof over cx ± X, cy ± Y (its ridge along X if `alongX`), or a hip roof: from `top`,
// its eave `e` thick, rising `t` per mm in from the eave; capped along the ridge.
Mesh roof(RoofCovering c, double cx, double cy, double X, double Y, double top, double e, double t, bool alongX, bool hip,
          double k, double sm, std::uint32_t seed, bool quick);

// A cone (a square pyramid if not `round`) the same: its eave R out from (cx, cy) at baseZ,
// `e` thick, rising `rise` above the eave's top.
Mesh cone(RoofCovering c, double cx, double cy, double baseZ, double R, double e, double rise, bool round, double k, double sm,
          std::uint32_t seed, bool quick);

}  // namespace forge::cover
