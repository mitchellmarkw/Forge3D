// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "forge/core/MeshKernel.h"
#include "forge/core/OutlinePoint.h"

#include <array>
#include <functional>
#include <optional>
#include <string>
#include <vector>

// A drawn outline (slice 137): a house's own shape, drawn on the plate corner by corner (some
// walls bent into arcs) or freehand. Real mm.
namespace forge {

namespace outline {

using P2 = std::array<double, 2>;

// A curved wall is this many straight ones.
inline constexpr int kArcWalls = 10;

// Its corners in order, curved walls as kArcWalls straight ones each (`from`, if given: for each
// straight wall, the outline's wall it's part of).
std::vector<P2> polygon(const std::vector<OutlinePoint>& o, std::vector<int>* from = nullptr);
double area(const std::vector<P2>& p);  // signed: anticlockwise positive
// The same outline running anticlockwise (its bulges the same way out).
std::vector<OutlinePoint> anticlockwise(std::vector<OutlinePoint> o);
// Whether two of its sides cross (or touch, not at a shared corner).
bool crosses(const std::vector<P2>& p);
// What's wrong with it as walls `thickness` thick (none if fine).
std::optional<std::string> problem(const std::vector<OutlinePoint>& o, double thickness);
// A freehand path as corners: points closer than `tolerance` to a straight line between
// others dropped (and nearly straight corners), at most `most` left.
std::vector<OutlinePoint> simplified(const std::vector<P2>& path, double tolerance, std::size_t most = 60);
// Where a corner clicked at p goes: on the `grid`, and (`square`) turned to square with the
// last wall or lined up with the first corner, when near.
P2 snapped(P2 p, const std::vector<OutlinePoint>& sofar, double grid, bool square);
// A wall's middle as it's bent (its arc's top), and the bulge that puts it at m.
P2 wallMiddle(const std::vector<OutlinePoint>& o, std::size_t i);
double bulgeThrough(const std::vector<OutlinePoint>& o, std::size_t i, P2 m);
// A corner put in on wall i at p (an arc split in two arcs), or corner i taken out.
std::vector<OutlinePoint> withCorner(const std::vector<OutlinePoint>& o, std::size_t i, P2 p);
std::vector<OutlinePoint> withoutCorner(const std::vector<OutlinePoint>& o, std::size_t i);
// The widest any part of it is: twice the biggest circle inside (about).
double inradius(const std::vector<P2>& p);
// A hipped roof over the (anticlockwise) plan: eaves `eave` thick at z0, every face rising
// `slope` (rise over run) from its side, valleys and hips where they meet.
MeshSolid hipRoof(const std::vector<P2>& plan, double z0, double eave, double slope);
// A roof of any style over the plan the same way: each face's height above z0 at d in from its
// side, `along` from the side's middle (half of it `half`) — rising as d does. Reaches cut to
// the plan's box; `cell` the grid; `ceiling` above it all.
using Surface = std::function<double(std::size_t side, double d, double along, double half)>;
MeshSolid styledRoof(const std::vector<P2>& plan, double z0, double ceiling, double cell, const Surface& h);
// The point inside farthest from its sides (about), and that distance.
P2 innermost(const std::vector<P2>& p);
double innermostRadius(const std::vector<P2>& p, P2* where);
// The outline's wall nearest p (not the straight pieces of a curve), and the nearest point on it.
std::size_t nearestWall(const std::vector<OutlinePoint>& o, P2 p, P2* at = nullptr);
// Round posts at points (radius r, up to top), for a display; which one a ray passes.
Mesh posts(const std::vector<P2>& at, double r, double top);
std::optional<std::size_t> pickedPost(const std::vector<P2>& at, double r, double top, const std::array<double, 3>& origin,
                                      const std::array<double, 3>& direction, double* height = nullptr,
                                      double* distance = nullptr);
// The plan moved out by d (in: negative), its corners mitred.
std::vector<P2> offset(const std::vector<P2>& p, double d);

}  // namespace outline
}  // namespace forge
