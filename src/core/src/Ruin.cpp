// SPDX-License-Identifier: GPL-3.0-or-later
// Ruins (slices 156, 157): broken-down tops, rubble heaps, shell holes; shared by buildings and
// walls.
#include "forge/core/Building.h"
#include "forge/core/MeshKernel.h"
#include "forge/core/Transform.h"

#include "LatheMesh.h"

#include <algorithm>
#include <cmath>
#include <random>

namespace forge::building {
namespace {

using lathe::kPi;

double smoothNoise(double x, double y, double cell, std::uint32_t salt, std::uint32_t seed)
{
    const auto at = [&](int i, int j) { return lathe::hash01(std::uint32_t(i * 73856093) ^ std::uint32_t(j * 19349663) ^ salt, seed); };
    const double fx = x / cell, fy = y / cell;
    const int i = int(std::floor(fx)), j = int(std::floor(fy));
    const double tx = fx - i, ty = fy - j, sx = tx * tx * (3 - 2 * tx), sy = ty * ty * (3 - 2 * ty);
    const double a = at(i, j), b = at(i + 1, j), c = at(i, j + 1), d = at(i + 1, j + 1);
    const double lo = a + (b - a) * sx, hi = c + (d - c) * sx;
    return lo + (hi - lo) * sy;
}

// The same round a loop: `period` long.
double loopNoise(double u, double period, double cell, std::uint32_t salt, std::uint32_t seed)
{
    const int n = std::max(3, int(std::lround(period / cell)));
    const double f = u / period * n;
    const int i = int(std::floor(f));
    const double t = f - i, st = t * t * (3 - 2 * t);
    const auto at = [&](int q) { return lathe::hash01(std::uint32_t(((q % n) + n) % n) * 2654435761u ^ salt, seed); };
    return at(i) + (at(i + 1) - at(i)) * st;
}

MeshSolid boxOf(double x0, double y0, double z0, double x1, double y1, double z1)
{
    return meshkernel::extruded({{{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}}, z0, z1);
}

}  // namespace

MeshSolid brokenDown(const MeshSolid& walls, double wallTop, double ruin, double unit, double course, std::uint32_t seed,
                     const std::vector<RuinTower>& towers)
{
    if (ruin <= 0)
        return walls;
    const Bounds wb = meshkernel::bounds(walls);
    const double ztop = wallTop;
    const double big = std::max(0.22 * std::max(wb.max[0] - wb.min[0], wb.max[1] - wb.min[1]), 12 * unit), small = 2.5 * unit;
    const double drop = 0.85 * ruin / 100.0, floorZ = std::max(2 * course, 0.12 * ztop);
    const auto stepped = [&](double h) { return std::floor(std::max(floorZ, h) / course) * course + 0.01; };
    (void)wb;
    // Each tower: lower on one side (a way of its own), its break jagged round it, block by block.
    struct Break {
        RuinTower t;
        double lowSide, depth;
        std::uint32_t salt;
    };
    std::vector<Break> breaks;
    for (std::size_t i = 0; i < towers.size(); ++i) {
        const std::uint32_t salt = 7919u * std::uint32_t(i + 1);
        breaks.push_back({towers[i], 2 * kPi * lathe::hash01(salt, seed), drop * (0.6 + 0.4 * lathe::hash01(salt + 1, seed)), salt});
    }
    const auto keep = [&](double x, double y) {
        for (const Break& b : breaks) {
            const double dx = x - b.t.cx, dy = y - b.t.cy;
            const double reach = b.t.round ? std::hypot(dx, dy) : std::max(std::abs(dx), std::abs(dy));
            if (reach > b.t.R + 0.6)
                continue;
            // Broken across on a slant (a plane, lower toward its low side); jagged round its rim,
            // stepped by its blocks.
            const double ang = std::atan2(dy, dx), girth = 2 * kPi * b.t.R;
            const double along = (ang + kPi) / (2 * kPi) * girth, blocks = std::max(unit / 2, 0.3);
            const double u = (std::floor(along / blocks) + 0.5) * blocks;
            const double across = std::clamp((dx * std::cos(b.lowSide) + dy * std::sin(b.lowSide)) / b.t.R, -1.0, 1.0);
            const double lean = 0.5 + 0.5 * across;  // (1: its low side)
            const double rim = std::clamp((reach - (b.t.R - 2.5 * unit)) / (2.5 * unit), 0.0, 1.0);
            const double jag = 0.65 * (loopNoise(u, girth, 4 * unit, b.salt + 3, seed) - 0.5) + 0.35 * (loopNoise(u, girth, 1.5 * unit, b.salt + 5, seed) - 0.5);
            const double h = b.t.top * (1 - b.depth * (0.15 + 0.85 * lean)) + rim * jag * std::min(6 * course, 0.18 * b.t.top);
            return stepped(h);
        }
        // The walls: stepped along by half a unit, up by a course.
        const double q = unit / 2, xq = (std::floor(x / q) + 0.5) * q, yq = (std::floor(y / q) + 0.5) * q;
        const double n = std::clamp(1.8 * (0.45 * smoothNoise(xq, yq, big, 11u, seed) + 0.35 * smoothNoise(xq, yq, 8 * unit, 17u, seed) +
                                           0.2 * smoothNoise(xq, yq, small, 23u, seed)) - 0.4, 0.0, 1.0);
        return stepped(ztop * (1 - drop * n));
    };
    const double cell = std::clamp(std::min(course, unit / 2) / 2, 0.3, 1.0), m = 2.0;
    const int nx = std::clamp(int((wb.max[0] - wb.min[0] + 2 * m) / cell), 8, 900);
    const int ny = std::clamp(int((wb.max[1] - wb.min[1] + 2 * m) / cell), 8, 900);
    const Mesh kept = lathe::heightField(wb.min[0] - m, wb.min[1] - m, wb.max[0] + m, wb.max[1] + m, nx, ny, wb.min[2] - 1.0, keep);
    return meshkernel::intersected({walls, meshkernel::fromTriangles(kept.positions, kept.indices)});
}

MeshSolid rubbleHeaps(const std::vector<std::array<double, 2>>& spots, double reach, double block, double blockHeight, double k,
                      double sm, std::uint32_t seed)
{
    std::mt19937 rng(seed * 40503u + 91u);
    std::uniform_real_distribution<double> u01(0.0, 1.0);
    const double most = std::max(reach, 6 * sm);
    const double bl = std::max(std::min({block, 300.0 * k, most / 4}), 2 * sm), bh = std::max(std::min({blockHeight, 200.0 * k, most / 5}), 1.5 * sm);
    std::vector<MeshSolid> parts;
    for (const auto& at : spots) {
        // A low mound, its edge gently wavy; blocks tumbled all over it, smaller ones too.
        const double R = std::min(std::max((400.0 + 450.0 * u01(rng)) * k, 4 * bl), most * (0.7 + 0.3 * u01(rng)));
        const double H = R * (0.14 + 0.1 * u01(rng));
        const double p1 = 2 * kPi * u01(rng), p2 = 2 * kPi * u01(rng);
        const Mesh mound = lathe::turned(12, 40, [&](int ring, double ang) -> std::array<double, 2> {
            const double a = 0.5 * kPi * ring / 11.0, w = 1 + 0.16 * std::sin(2 * ang + p1) + 0.1 * std::sin(3 * ang + p2);
            return {std::max(1e-3, R * w * std::cos(a)), H * std::sin(a) * (0.9 + 0.1 * w)};
        }, at[0], at[1], false);
        parts.push_back(meshkernel::fromTriangles(mound.positions, mound.indices));
        const int blocks = std::clamp(int(1.6 * R * R / (bl * bl)), 12, 90);
        for (int q = 0; q < blocks; ++q) {
            const double ang = 2 * kPi * u01(rng), rr = 0.85 * R * std::sqrt(u01(rng)), sz = 0.45 + 0.55 * u01(rng);
            const double x = at[0] + rr * std::cos(ang), y = at[1] + rr * std::sin(ang);
            const double z = H * std::sqrt(std::max(0.0, 1 - (rr / R) * (rr / R)));
            const double sx = bl * sz * (0.8 + 0.4 * u01(rng)), sy = std::max(bh, 0.5 * bl) * sz * (0.7 + 0.5 * u01(rng)), sh = bh * sz;
            const MeshSolid b = boxOf(-sx / 2, -sy / 2, -sh / 2, sx / 2, sy / 2, sh / 2);
            const Transform t = Transform::translation({x, y, z}) * Transform::rotationXYZ(60 * (u01(rng) - 0.5), 60 * (u01(rng) - 0.5), 360 * u01(rng));
            parts.push_back(meshkernel::transformed(b, t));
        }
    }
    if (parts.empty())
        return boxOf(0, 0, 0, 0.01, 0.01, 0.01);  // (callers give it spots)
    const MeshSolid all = meshkernel::merged(parts);
    const Bounds b = meshkernel::bounds(all);
    return meshkernel::intersected({all, boxOf(b.min[0] - 1, b.min[1] - 1, 0.0, b.max[0] + 1, b.max[1] + 1, b.max[2] + 1)});
}

MeshSolid blastBall(const std::array<double, 3>& at, double r, std::uint32_t seed)
{
    const Mesh ball = lathe::turned(14, 28, [&](int ring, double ang) -> std::array<double, 2> {
        const double lat = -0.5 * kPi + kPi * ring / 13.0;
        const double rr = r * (0.75 + 0.5 * lathe::hash01(std::uint32_t(ring * 131 + int(ang * 40)), seed));
        return {std::max(1e-3, rr * std::cos(lat)), at[2] + rr * 0.85 * std::sin(lat)};
    }, at[0], at[1], false);
    return meshkernel::fromTriangles(ball.positions, ball.indices);
}

MeshSolid standingOnly(const MeshSolid& m)
{
    std::vector<MeshSolid> standing;
    const auto parts = meshkernel::pieces(m);
    for (const MeshSolid& p : parts)
        if (meshkernel::bounds(p).min[2] < 0.05)
            standing.push_back(p);
    if (standing.empty() || standing.size() == parts.size())
        return m;
    return meshkernel::together(standing);
}

}  // namespace forge::building
