// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Closed meshes made without booleans (slice 131): a shape turned round an upright axis (each
// ring's radius and height chosen per angle, so bark, straw, spots and grass are pushed in and
// out of it as it's made), and a solid under a height field (a thatched roof). Both closed,
// outward-facing, ready for meshkernel::fromTriangles.

#include "forge/core/Mesh.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <vector>

namespace forge::lathe {

inline constexpr double kPi = 3.14159265358979323846;

// Rings 0..rings-1 round (cx, cy), `around` points each: `at(ring, angle)` gives its radius and
// height. The first ring is closed by a fan to the axis at its height (it should be the bottom,
// or start at the axis), the last likewise (the top). `square`: the radius reaches a square's
// edge (a square tower's cone).
inline Mesh turned(int rings, int around, const std::function<std::array<double, 2>(int, double)>& at, double cx = 0,
                   double cy = 0, bool square = false)
{
    Mesh m;
    const auto put = [&m](double x, double y, double z) {
        m.positions.push_back(float(x));
        m.positions.push_back(float(y));
        m.positions.push_back(float(z));
        return std::uint32_t(m.positions.size() / 3 - 1);
    };
    double z0 = 0, z1 = 0;
    for (int i = 0; i < rings; ++i)
        for (int j = 0; j < around; ++j) {
            const double a = 2 * kPi * j / around;
            auto [r, z] = at(i, a);
            r = std::max(r, 1e-4);
            const double sq = square ? 1.0 / std::max(std::abs(std::cos(a)), std::abs(std::sin(a))) : 1.0;
            put(cx + r * sq * std::cos(a), cy + r * sq * std::sin(a), z);
            if (j == 0 && i == 0)
                z0 = z;
            if (j == 0 && i == rings - 1)
                z1 = z;
        }
    // The caps' middles: each ring's mean height.
    double m0 = 0, m1 = 0;
    for (int j = 0; j < around; ++j) {
        m0 += m.positions[std::size_t(3 * j + 2)];
        m1 += m.positions[std::size_t(3 * ((rings - 1) * around + j) + 2)];
    }
    (void)z0;
    (void)z1;
    const std::uint32_t c0 = put(cx, cy, m0 / around), c1 = put(cx, cy, m1 / around);
    const auto v = [around](int i, int j) { return std::uint32_t(i * around + (j % around)); };
    const auto tri = [&m](std::uint32_t a, std::uint32_t b, std::uint32_t c) {
        m.indices.push_back(a);
        m.indices.push_back(b);
        m.indices.push_back(c);
    };
    for (int i = 0; i + 1 < rings; ++i)
        for (int j = 0; j < around; ++j) {
            tri(v(i, j), v(i, j + 1), v(i + 1, j + 1));
            tri(v(i, j), v(i + 1, j + 1), v(i + 1, j));
        }
    for (int j = 0; j < around; ++j) {
        tri(c0, v(0, j + 1), v(0, j));
        tri(c1, v(rings - 1, j), v(rings - 1, j + 1));
    }
    return m;
}

// Rings 0..rings-1 of `around` points each, `at(ring, point)` giving each (anticlockwise seen
// from above, the rings going up), closed by fans to `bottom` and `top` (points each ring can
// see all of: the plan's star-shaped about them).
inline Mesh rings(int rings, int around, const std::function<std::array<double, 3>(int, int)>& at,
                  const std::array<double, 3>& bottom, const std::array<double, 3>& top)
{
    Mesh m;
    const auto put = [&m](const std::array<double, 3>& p) {
        for (double c : p)
            m.positions.push_back(float(c));
        return std::uint32_t(m.positions.size() / 3 - 1);
    };
    for (int i = 0; i < rings; ++i)
        for (int j = 0; j < around; ++j)
            put(at(i, j));
    const std::uint32_t c0 = put(bottom), c1 = put(top);
    const auto v = [around](int i, int j) { return std::uint32_t(i * around + (j % around)); };
    const auto tri = [&m](std::uint32_t a, std::uint32_t b, std::uint32_t c) {
        m.indices.push_back(a);
        m.indices.push_back(b);
        m.indices.push_back(c);
    };
    for (int i = 0; i + 1 < rings; ++i)
        for (int j = 0; j < around; ++j) {
            tri(v(i, j), v(i, j + 1), v(i + 1, j + 1));
            tri(v(i, j), v(i + 1, j + 1), v(i + 1, j));
        }
    for (int j = 0; j < around; ++j) {
        tri(c0, v(0, j + 1), v(0, j));
        tri(c1, v(rings - 1, j), v(rings - 1, j + 1));
    }
    return m;
}

// A solid from z = zb up to h(x, y) over the rectangle, nx by ny cells.
inline Mesh heightField(double x0, double y0, double x1, double y1, int nx, int ny, double zb,
                        const std::function<double(double, double)>& h)
{
    Mesh m;
    const auto put = [&m](double x, double y, double z) {
        m.positions.push_back(float(x));
        m.positions.push_back(float(y));
        m.positions.push_back(float(z));
        return std::uint32_t(m.positions.size() / 3 - 1);
    };
    const auto tri = [&m](std::uint32_t a, std::uint32_t b, std::uint32_t c) {
        m.indices.push_back(a);
        m.indices.push_back(b);
        m.indices.push_back(c);
    };
    const auto X = [&](int i) { return x0 + (x1 - x0) * i / nx; };
    const auto Y = [&](int j) { return y0 + (y1 - y0) * j / ny; };
    for (int j = 0; j <= ny; ++j)
        for (int i = 0; i <= nx; ++i)
            put(X(i), Y(j), std::max(h(X(i), Y(j)), zb + 1e-3));
    const auto top = [nx](int i, int j) { return std::uint32_t(j * (nx + 1) + i); };
    for (int j = 0; j < ny; ++j)
        for (int i = 0; i < nx; ++i) {
            tri(top(i, j), top(i + 1, j), top(i + 1, j + 1));
            tri(top(i, j), top(i + 1, j + 1), top(i, j + 1));
        }
    // Round the edge anticlockwise (seen from above), each top point with one below it.
    std::vector<std::uint32_t> ring;
    for (int i = 0; i < nx; ++i)
        ring.push_back(top(i, 0));
    for (int j = 0; j < ny; ++j)
        ring.push_back(top(nx, j));
    for (int i = nx; i > 0; --i)
        ring.push_back(top(i, ny));
    for (int j = ny; j > 0; --j)
        ring.push_back(top(0, j));
    std::vector<std::uint32_t> below;
    for (std::uint32_t t : ring)
        below.push_back(put(m.positions[3 * t], m.positions[3 * t + 1], zb));
    const std::uint32_t mid = put((x0 + x1) / 2, (y0 + y1) / 2, zb);
    const std::size_t n = ring.size();
    for (std::size_t k = 0; k < n; ++k) {
        const std::size_t k1 = (k + 1) % n;
        tri(below[k], below[k1], ring[k1]);
        tri(below[k], ring[k1], ring[k]);
        tri(mid, below[k1], below[k]);
    }
    return m;
}

// A little hash: 0..1 from an integer and a seed.
inline double hash01(std::uint32_t a, std::uint32_t seed)
{
    std::uint32_t h = a * 2654435761u ^ (seed * 2246822519u + 3266489917u);
    h ^= h >> 15;
    h *= 2246822519u;
    h ^= h >> 13;
    return double(h & 0xFFFFFF) / double(0x1000000);
}

}  // namespace forge::lathe
