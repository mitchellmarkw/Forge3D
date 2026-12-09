// SPDX-License-Identifier: GPL-3.0-or-later
#include "forge/core/Transform.h"
#include "forge/core/Building.h"
#include "forge/core/CastleTrim.h"

#include "forge/core/CommandStack.h"
#include "forge/core/Commands.h"
#include "forge/core/Document.h"
#include "forge/core/Hinge.h"
#include "forge/core/MeshKernel.h"
#include "forge/core/Outline.h"
#include "forge/core/RoofCover.h"
#include "forge/core/Thatch.h"

#include "LatheMesh.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <random>
#include <stdexcept>

namespace forge::building {

namespace {

using V3 = std::array<double, 3>;
constexpr double kPi = 3.14159265358979323846;

V3 add(const V3& a, const V3& b) { return {a[0] + b[0], a[1] + b[1], a[2] + b[2]}; }
V3 mul(const V3& a, double k) { return {a[0] * k, a[1] * k, a[2] * k}; }
V3 cross(const V3& a, const V3& b)
{
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}
double dot(const V3& a, const V3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

std::string mm(double v)
{
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.2f mm", v);
    return buf;
}

// A convex outline (counter-clockwise in u, v) run from `a` along `axis` (its length the
// run's): a closed solid. u x v must be the axis's way.
MeshSolid prism(const std::vector<std::array<double, 2>>& outline, const V3& a, const V3& axis, const V3& u,
                const V3& v)
{
    Mesh m;
    const std::size_t n = outline.size();
    for (int end = 0; end < 2; ++end)
        for (const auto& p : outline) {
            const V3 q = add(add(a, mul(axis, end)), add(mul(u, p[0]), mul(v, p[1])));
            for (double c : q)
                m.positions.push_back(float(c));
        }
    const auto at = [n](int end, std::size_t i) { return std::uint32_t(std::size_t(end) * n + i % n); };
    for (std::size_t i = 1; i + 1 < n; ++i) {
        for (std::uint32_t k : {at(1, 0), at(1, i), at(1, i + 1)})  // the far end, facing out along the axis
            m.indices.push_back(k);
        for (std::uint32_t k : {at(0, 0), at(0, i + 1), at(0, i)})
            m.indices.push_back(k);
    }
    for (std::size_t i = 0; i < n; ++i)
        for (std::uint32_t k : {at(0, i), at(0, i + 1), at(1, i + 1), at(0, i), at(1, i + 1), at(1, i)})
            m.indices.push_back(k);
    return meshkernel::fromTriangles(m.positions, m.indices);
}

MeshSolid box(const V3& lo, const V3& hi)
{
    return prism({{lo[0], lo[1]}, {hi[0], lo[1]}, {hi[0], hi[1]}, {lo[0], hi[1]}}, {0, 0, lo[2]}, {0, 0, hi[2] - lo[2]},
                 {1, 0, 0}, {0, 1, 0});
}

// A box in a wall's terms: from a to b along it, z0 to z1 up, out0 to out1 out of its
// outside face.
MeshSolid wallBox(const Face& f, double a, double b, double z0, double z1, double out0, double out1)
{
    const V3 along{f.along[0], f.along[1], f.along[2]}, out{f.out[0], f.out[1], f.out[2]};
    const V3 start{f.start[0], f.start[1], f.start[2]};
    // u = along, v = out: u x v = along x out = -up for every wall (out is along x up
    // turned): so run it downwards from z1.
    const V3 axisWay = cross(along, out);  // straight down or up
    const double from = axisWay[2] < 0 ? z1 : z0;
    return prism({{a, out0}, {b, out0}, {b, out1}, {a, out1}}, add(start, {0, 0, from}), mul(axisWay, z1 - z0), along,
                 out);
}

// A shape drawn on a wall's face (`outline`: along, up; anticlockwise, convex), from `out0` to
// `out1` out of the face (slice 121).
MeshSolid faceShape(const Face& f, const std::vector<std::array<double, 2>>& outline, double out0, double out1)
{
    const V3 along{f.along[0], f.along[1], f.along[2]}, out{f.out[0], f.out[1], f.out[2]};
    const V3 start{f.start[0], f.start[1], f.start[2]};
    // u = along, v = up: u x v = along x up = out.
    return prism(outline, add(start, mul(out, out0)), mul(out, out1 - out0), along, {0, 0, 1});
}

// A rod along a wall (slice 125): from x0 to x1 along it, round (`up`, `out`) of radius r.
MeshSolid rod(const Face& f, double x0, double x1, double up, double out, double r)
{
    const V3 along{f.along[0], f.along[1], f.along[2]}, o{f.out[0], f.out[1], f.out[2]};
    const V3 start{f.start[0], f.start[1], f.start[2]};
    std::vector<std::array<double, 2>> c;
    const int n = 28;
    for (int i = 0; i < n; ++i)
        c.push_back({up + r * std::cos(2 * kPi * i / n), out + r * std::sin(2 * kPi * i / n)});
    // u = up, v = out: up x out = along.
    return prism(c, add(start, mul(along, x0)), mul(along, x1 - x0), {0, 0, 1}, o);
}

// A chain of oval links, `d` thick, from a to b (model mm): each link turned a quarter to the
// last, linked through it.
MeshSolid chain(const V3& a, const V3& b, double d)
{
    V3 dir{b[0] - a[0], b[1] - a[1], b[2] - a[2]};
    const double length = std::sqrt(dot(dir, dir));
    if (length < 1e-6)
        return MeshSolid{};
    dir = mul(dir, 1.0 / length);
    V3 p1 = cross(dir, {0, 0, 1});
    if (dot(p1, p1) < 1e-9)
        p1 = {1, 0, 0};
    p1 = mul(p1, 1.0 / std::sqrt(dot(p1, p1)));
    const V3 p2 = cross(dir, p1);
    const double half = 1.6 * d, longer = 5.0 * d, pitch = longer - 2.4 * d;
    const int n = std::max(1, int(std::ceil((length - longer) / pitch)) + 1);
    const double step = n > 1 ? (length - longer) / (n - 1) : 0.0;
    const auto stadium = [](double l, double r) {
        std::vector<std::array<double, 2>> s;
        const double c = l / 2 - r;
        for (int i = 0; i <= 10; ++i) {
            const double t = -kPi / 2 + kPi * i / 10;
            s.push_back({c + r * std::cos(t), r * std::sin(t)});
        }
        for (int i = 0; i <= 10; ++i) {
            const double t = kPi / 2 + kPi * i / 10;
            s.push_back({-c + r * std::cos(t), r * std::sin(t)});
        }
        return s;
    };
    std::vector<MeshSolid> links;
    for (int i = 0; i < n; ++i) {
        const V3 v = i % 2 == 0 ? p1 : p2;
        const V3 normal = cross(dir, v);
        const V3 mid = add(a, mul(dir, longer / 2 + i * step));
        const MeshSolid outer = prism(stadium(longer, half), add(mid, mul(normal, -d / 2)), mul(normal, d), dir, v);
        const MeshSolid inner = prism(stadium(longer - 2 * d, half - d), add(mid, mul(normal, -d)), mul(normal, 2 * d), dir, v);
        links.push_back(meshkernel::subtracted(outer, {inner}));
    }
    return meshkernel::merged(links);
}

// An opening's top, from its right springer (a1, spring) over to its left (a0, spring) (along,
// up): a flat lintel's line, a round, pointed or segmental arch rising `rise`.
std::vector<std::array<double, 2>> archTop(ArchShape shape, double a0, double a1, double spring, double rise)
{
    std::vector<std::array<double, 2>> p;
    const double w = a1 - a0, c = (a0 + a1) / 2;
    if (shape == ArchShape::Flat || rise <= 1e-9 || w <= 1e-9) {
        p.push_back({a1, spring + rise});
        p.push_back({a0, spring + rise});
        return p;
    }
    const int n = 24;
    switch (shape) {
    case ArchShape::Round: {
        const double sy = rise / (w / 2);
        for (int i = 0; i <= n; ++i) {
            const double t = kPi * i / n;
            p.push_back({c + w / 2 * std::cos(t), spring + w / 2 * std::sin(t) * sy});
        }
        break;
    }
    case ArchShape::Pointed: {
        // Two arcs of radius w, each centred on the other springer, meeting at the top.
        const double sy = rise / (w * std::sqrt(3.0) / 2);
        for (int i = 0; i <= n / 2; ++i) {
            const double t = kPi / 3 * i / (n / 2);
            p.push_back({a0 + w * std::cos(t), spring + w * std::sin(t) * sy});
        }
        for (int i = 1; i <= n / 2; ++i) {
            const double t = 2 * kPi / 3 + kPi / 3 * i / (n / 2);
            p.push_back({a1 + w * std::cos(t), spring + w * std::sin(t) * sy});
        }
        break;
    }
    case ArchShape::Segmental: {
        const double R = (w * w / 4 + rise * rise) / (2 * rise), cy = spring + rise - R;
        const double half = std::asin(std::clamp(w / 2 / R, 0.0, 1.0));
        for (int i = 0; i <= n; ++i) {
            const double t = kPi / 2 - half + 2 * half * i / n;
            p.push_back({c + R * std::cos(t), cy + R * std::sin(t)});
        }
        p.front() = {a1, spring};
        p.back() = {a0, spring};
        break;
    }
    case ArchShape::Flat: break;
    }
    return p;
}

// The whole opening's outline (along, up), anticlockwise from its bottom left.
std::vector<std::array<double, 2>> archOutline(ArchShape shape, double a0, double a1, double bottom, double spring,
                                               double rise)
{
    std::vector<std::array<double, 2>> p{{a0, bottom}, {a1, bottom}};
    for (const auto& q : archTop(shape, a0, a1, spring, rise))
        p.push_back(q);
    return p;
}

// Voussoirs (slice 121): wedge stones `depth` deep fanned round `top` (an arch's line, right to
// left), an odd number with a keystone in the middle, `gap` apart; standing `proud` out of the
// face. A flat top's stones splay out like a jack arch's.
void voussoirs(std::vector<MeshSolid>& into, const Face& f, std::vector<std::array<double, 2>> top, bool flat,
               double depth, double gap, double back, double proud, double keyProud)
{
    // Even spacing along it.
    std::vector<double> at{0.0};
    for (std::size_t i = 1; i < top.size(); ++i)
        at.push_back(at.back() + std::hypot(top[i][0] - top[i - 1][0], top[i][1] - top[i - 1][1]));
    const double length = at.back();
    if (length <= 1e-9)
        return;
    const int M = 96;
    std::vector<std::array<double, 2>> p;
    for (int i = 0, j = 0; i <= M; ++i) {
        const double d = length * i / M;
        while (j + 2 < int(at.size()) && at[std::size_t(j) + 1] < d)
            ++j;
        const double t = std::clamp((d - at[std::size_t(j)]) / std::max(1e-12, at[std::size_t(j) + 1] - at[std::size_t(j)]), 0.0, 1.0);
        p.push_back({top[std::size_t(j)][0] + (top[std::size_t(j) + 1][0] - top[std::size_t(j)][0]) * t,
                     top[std::size_t(j)][1] + (top[std::size_t(j) + 1][1] - top[std::size_t(j)][1]) * t});
    }
    const double c = (top.front()[0] + top.back()[0]) / 2, half = std::abs(top.front()[0] - top.back()[0]) / 2;
    std::vector<std::array<double, 2>> nrm;
    for (int i = 0; i <= M; ++i) {
        const auto& a = p[std::size_t(std::max(0, i - 1))];
        const auto& b = p[std::size_t(std::min(M, i + 1))];
        double tx = b[0] - a[0], ty = b[1] - a[1];
        const double l = std::max(1e-12, std::hypot(tx, ty));
        nrm.push_back({ty / l, -tx / l});  // to the right of its way round: outwards
    }
    const auto outer = [&](int i, double d) {
        std::array<double, 2> q{p[std::size_t(i)][0] + nrm[std::size_t(i)][0] * d, p[std::size_t(i)][1] + nrm[std::size_t(i)][1] * d};
        if (flat && half > 1e-9)
            q[0] = c + (q[0] - c) * (1.0 + 0.6 * depth / half);
        return q;
    };
    // As many stones as fit along its middle line, each about as wide as 3/4 of its depth.
    double middle = 0;
    for (int i = 1; i <= M; ++i) {
        const auto a = outer(i - 1, depth / 2), b = outer(i, depth / 2);
        middle += std::hypot(b[0] - a[0], b[1] - a[1]);
    }
    int n = std::max(3, int(std::lround(middle / std::max(1e-9, 0.75 * depth))));
    if (n % 2 == 0)
        ++n;
    for (int s = 0; s < n; ++s) {
        const int j0 = int(std::lround(double(s) * M / n)), j1 = int(std::lround(double(s + 1) * M / n));
        const bool key = s == n / 2;
        const double d = key ? depth * 1.15 : depth;
        std::array<double, 2> p0 = p[std::size_t(j0)], p1 = p[std::size_t(j1)];
        // Its inner edge a chord: out by the curve's sag, so it stays off the opening.
        const auto& m = p[std::size_t((j0 + j1) / 2)];
        const double cx = p1[0] - p0[0], cy = p1[1] - p0[1], cl = std::max(1e-12, std::hypot(cx, cy));
        const double sag = std::max(0.0, ((m[0] - p0[0]) * cy - (m[1] - p0[1]) * cx) / cl);
        p0 = {p0[0] + nrm[std::size_t(j0)][0] * sag, p0[1] + nrm[std::size_t(j0)][1] * sag};
        p1 = {p1[0] + nrm[std::size_t(j1)][0] * sag, p1[1] + nrm[std::size_t(j1)][1] * sag};
        std::array<double, 2> q0 = outer(j0, d), q1 = outer(j1, d);
        // The joints: each end drawn in by half the gap.
        const auto in = [&](std::array<double, 2>& a, const std::array<double, 2>& b) {
            const double ex = b[0] - a[0], ey = b[1] - a[1], el = std::hypot(ex, ey);
            if (el > gap)
                a = {a[0] + ex / el * gap / 2, a[1] + ey / el * gap / 2};
        };
        if (s > 0) {
            in(p0, p1);
            in(q0, q1);
        }
        if (s < n - 1) {
            in(p1, p0);
            in(q1, q0);
        }
        std::vector<std::array<double, 2>> quad{p0, p1, q1, q0};
        double area = 0;
        for (std::size_t i = 0; i < 4; ++i)
            area += quad[i][0] * quad[(i + 1) % 4][1] - quad[(i + 1) % 4][0] * quad[i][1];
        if (std::abs(area) < 1e-12)
            continue;
        if (area < 0)
            std::reverse(quad.begin(), quad.end());
        into.push_back(faceShape(f, quad, back, key ? keyProud : proud));
    }
}

// A wall's face made rough (slice 116): a slab from `back` (out of the face; negative: in
// it) to `out(u, v)` (model mm out of the face), u from -e0 to the length + e1, v from 0 to
// `height`, on a grid `step` apart.
MeshSolid faceSkin(const Face& f, double e0, double e1, double height, double back, double step,
                   const std::function<double(double, double)>& out)
{
    const int nu = std::max(1, int(std::ceil((f.length + e0 + e1) / step)));
    const int nv = std::max(1, int(std::ceil(height / step)));
    const double du = (f.length + e0 + e1) / nu, dv = height / nv;
    const V3 along{f.along[0], f.along[1], f.along[2]}, outWay{f.out[0], f.out[1], f.out[2]};
    const V3 start{f.start[0], f.start[1], f.start[2]};
    Mesh m;
    const auto put = [&](double u, double v, double w) {
        const V3 p = add(add(start, mul(along, u)), add(V3{0, 0, v}, mul(outWay, w)));
        for (double c : p)
            m.positions.push_back(float(c));
        return std::uint32_t(m.positions.size() / 3 - 1);
    };
    std::vector<std::uint32_t> front, rear;
    for (int j = 0; j <= nv; ++j)
        for (int i = 0; i <= nu; ++i) {
            const double u = -e0 + i * du, v = j * dv;
            front.push_back(put(u, v, std::max(out(u, v), back + 0.05)));
            rear.push_back(put(u, v, back));
        }
    const auto at = [nu](const std::vector<std::uint32_t>& g, int i, int j) { return g[std::size_t(j * (nu + 1) + i)]; };
    const auto pos = [&](std::uint32_t i) { return V3{m.positions[3 * i], m.positions[3 * i + 1], m.positions[3 * i + 2]}; };
    // Two triangles for a quad, turned to face `facing`.
    const auto quad = [&](std::uint32_t a, std::uint32_t b, std::uint32_t c, std::uint32_t d, const V3& facing) {
        const V3 pa = pos(a), pb = pos(b), pc = pos(c);
        const V3 n = cross({pb[0] - pa[0], pb[1] - pa[1], pb[2] - pa[2]}, {pc[0] - pa[0], pc[1] - pa[1], pc[2] - pa[2]});
        if (dot(n, facing) < 0)
            std::swap(b, d);
        for (std::uint32_t k : {a, b, c, a, c, d})
            m.indices.push_back(k);
    };
    const V3 up{0, 0, 1}, down{0, 0, -1}, left = mul(along, -1), in = mul(outWay, -1);
    for (int j = 0; j < nv; ++j)
        for (int i = 0; i < nu; ++i) {
            quad(at(front, i, j), at(front, i + 1, j), at(front, i + 1, j + 1), at(front, i, j + 1), outWay);
            quad(at(rear, i, j), at(rear, i + 1, j), at(rear, i + 1, j + 1), at(rear, i, j + 1), in);
        }
    for (int i = 0; i < nu; ++i) {
        quad(at(front, i, 0), at(front, i + 1, 0), at(rear, i + 1, 0), at(rear, i, 0), down);
        quad(at(front, i, nv), at(front, i + 1, nv), at(rear, i + 1, nv), at(rear, i, nv), up);
    }
    for (int j = 0; j < nv; ++j) {
        quad(at(front, 0, j), at(front, 0, j + 1), at(rear, 0, j + 1), at(rear, 0, j), left);
        quad(at(front, nu, j), at(front, nu, j + 1), at(rear, nu, j + 1), at(rear, nu, j), along);
    }
    return meshkernel::fromTriangles(m.positions, m.indices);
}

// A round tower's face made rough (slice 118): a ring from `back` (in from its face) out to
// `out(u, v)` (u round it, model mm of girth; v up), on a grid `step` apart.
MeshSolid roundSkin(double cx, double cy, double R, double height, double back, double step,
                    const std::function<double(double, double)>& out)
{
    const double girth = 2 * kPi * R;
    const int nu = std::max(12, int(std::ceil(girth / step)));
    const int nv = std::max(1, int(std::ceil(height / step)));
    const double du = girth / nu, dv = height / nv;
    Mesh m;
    const auto put = [&](double u, double v, double w) {
        const double a = u / R;
        for (double c : {cx + (R + w) * std::cos(a), cy + (R + w) * std::sin(a), v})
            m.positions.push_back(float(c));
    };
    for (int j = 0; j <= nv; ++j)
        for (int i = 0; i < nu; ++i)
            put(i * du, j * dv, std::max(out(i * du, j * dv), back + 0.05));
    for (int j = 0; j <= nv; ++j)
        for (int i = 0; i < nu; ++i)
            put(i * du, j * dv, back);
    const auto f = [nu](int i, int j) { return std::uint32_t(j * nu + ((i % nu) + nu) % nu); };
    const auto r = [nu, nv](int i, int j) { return std::uint32_t((nv + 1) * nu + j * nu + ((i % nu) + nu) % nu); };
    const auto tri = [&](std::uint32_t a, std::uint32_t b, std::uint32_t c) {
        m.indices.push_back(a);
        m.indices.push_back(b);
        m.indices.push_back(c);
    };
    // u runs counter-clockwise seen from above, v up: (u, v) quads face out.
    for (int j = 0; j < nv; ++j)
        for (int i = 0; i < nu; ++i) {
            tri(f(i, j), f(i + 1, j), f(i + 1, j + 1));
            tri(f(i, j), f(i + 1, j + 1), f(i, j + 1));
            tri(r(i, j), r(i + 1, j + 1), r(i + 1, j));
            tri(r(i, j), r(i, j + 1), r(i + 1, j + 1));
        }
    for (int i = 0; i < nu; ++i) {
        // The bottom (facing down) and the top (facing up), between the faces.
        tri(f(i, 0), r(i, 0), r(i + 1, 0));
        tri(f(i, 0), r(i + 1, 0), f(i + 1, 0));
        tri(f(i, nv), f(i + 1, nv), r(i + 1, nv));
        tri(f(i, nv), r(i + 1, nv), r(i, nv));
    }
    return meshkernel::fromTriangles(m.positions, m.indices);
}

// Hashed noise in 2D, -1..1, smooth.
double noise2(double x, double y, std::uint32_t seed)
{
    const auto h = [seed](int i, int j) {
        std::uint32_t v = std::uint32_t(i) * 374761393u + std::uint32_t(j) * 668265263u + seed * 2246822519u;
        v = (v ^ (v >> 13)) * 1274126177u;
        return double((v ^ (v >> 16)) & 0xFFFF) / 32767.5 - 1.0;
    };
    const int i = int(std::floor(x)), j = int(std::floor(y));
    const double fx = x - i, fy = y - j, sx = fx * fx * (3 - 2 * fx), sy = fy * fy * (3 - 2 * fy);
    const double a = h(i, j) + (h(i + 1, j) - h(i, j)) * sx, b = h(i, j + 1) + (h(i + 1, j + 1) - h(i, j + 1)) * sx;
    return a + (b - a) * sy;
}

Mesh meshOf(const MeshSolid& s)
{
    Mesh m;
    meshkernel::triangles(s, m.positions, m.indices);
    return m;
}

double thicknessOf(const BuildingSpec& s)
{
    return s.material == WallMaterial::Logs ? s.unitHeight : s.wallThickness;
}

using P2 = std::array<double, 2>;
using Ring = std::vector<P2>;

// A ring moved in towards its material (on its left) by d: each side moved, the corners where
// the moved sides meet.
Ring offsetRing(const Ring& r, double d)
{
    const std::size_t n = r.size();
    Ring out(n);
    for (std::size_t i = 0; i < n; ++i) {
        const P2 prev = r[(i + n - 1) % n], cur = r[i], next = r[(i + 1) % n];
        const auto unit2 = [](P2 v) {
            const double l = std::hypot(v[0], v[1]);
            return l > 1e-12 ? P2{v[0] / l, v[1] / l} : P2{1, 0};
        };
        const P2 e1 = unit2({cur[0] - prev[0], cur[1] - prev[1]}), e2 = unit2({next[0] - cur[0], next[1] - cur[1]});
        const P2 n1{-e1[1], e1[0]}, n2{-e2[1], e2[0]};  // their left: the material's side
        const double c1 = n1[0] * prev[0] + n1[1] * prev[1] + d, c2 = n2[0] * cur[0] + n2[1] * cur[1] + d;
        const double det = n1[0] * n2[1] - n1[1] * n2[0];
        out[i] = std::abs(det) < 1e-12 ? P2{cur[0] + n1[0] * d, cur[1] + n1[1] * d}
                                       : P2{(c1 * n2[1] - c2 * n1[1]) / det, (n1[0] * c2 - n2[0] * c1) / det};
    }
    return out;
}

// A ring with each side i (from point i to i+1) moved in towards its material by d[i] (out, if
// negative), the corners where the moved sides meet (slice 152: a jettied storey's).
Ring offsetEach(const Ring& r, const std::vector<double>& d)
{
    const std::size_t n = r.size();
    Ring out(n);
    for (std::size_t i = 0; i < n; ++i) {
        const P2 prev = r[(i + n - 1) % n], cur = r[i], next = r[(i + 1) % n];
        const auto unit2 = [](P2 v) {
            const double l = std::hypot(v[0], v[1]);
            return l > 1e-12 ? P2{v[0] / l, v[1] / l} : P2{1, 0};
        };
        const double d1 = d[(i + n - 1) % n], d2 = d[i];
        const P2 e1 = unit2({cur[0] - prev[0], cur[1] - prev[1]}), e2 = unit2({next[0] - cur[0], next[1] - cur[1]});
        const P2 n1{-e1[1], e1[0]}, n2{-e2[1], e2[0]};
        const double c1 = n1[0] * prev[0] + n1[1] * prev[1] + d1, c2 = n2[0] * cur[0] + n2[1] * cur[1] + d2;
        const double det = n1[0] * n2[1] - n1[1] * n2[0];
        out[i] = std::abs(det) < 1e-12 ? P2{cur[0] + n2[0] * d2, cur[1] + n2[1] * d2}
                                       : P2{(c1 * n2[1] - c2 * n1[1]) / det, (n1[0] * c2 - n2[0] * c1) / det};
    }
    return out;
}

// What's inside the rings (even-odd; their sides along X or Y) as rectangles: x0, y0, x1, y1.
std::vector<std::array<double, 4>> rectsOf(const std::vector<Ring>& rings)
{
    std::vector<double> xs;
    for (const Ring& r : rings)
        for (const P2& p : r)
            xs.push_back(p[0]);
    std::sort(xs.begin(), xs.end());
    xs.erase(std::unique(xs.begin(), xs.end(), [](double a, double b) { return std::abs(a - b) < 1e-9; }), xs.end());
    std::vector<std::array<double, 4>> out;
    std::vector<double> lastYs;
    for (std::size_t i = 0; i + 1 < xs.size(); ++i) {
        const double xm = (xs[i] + xs[i + 1]) / 2;
        std::vector<double> ys;
        for (const Ring& r : rings)
            for (std::size_t j = 0; j < r.size(); ++j) {
                const P2 a = r[j], b = r[(j + 1) % r.size()];
                if (std::abs(a[1] - b[1]) < 1e-9 && std::min(a[0], b[0]) < xm && xm < std::max(a[0], b[0]))
                    ys.push_back(a[1]);
            }
        std::sort(ys.begin(), ys.end());
        // The same as the slab before: widen its rectangles.
        const bool same = ys.size() == lastYs.size() &&
                          std::equal(ys.begin(), ys.end(), lastYs.begin(), [](double a, double b) { return std::abs(a - b) < 1e-9; });
        if (same && !ys.empty()) {
            for (std::size_t k = out.size() - ys.size() / 2; k < out.size(); ++k)
                out[k][2] = xs[i + 1];
        } else {
            for (std::size_t k = 0; k + 1 < ys.size(); k += 2)
                out.push_back({xs[i], ys[k], xs[i + 1], ys[k + 1]});
        }
        lastYs = ys;
    }
    return out;
}

MeshSolid regionOf(const std::vector<Ring>& rings, double z0, double z1)
{
    // Sides not along X or Y (a drawn outline, slice 137): run up as they are.
    for (const Ring& r : rings)
        for (std::size_t i = 0; i < r.size(); ++i) {
            const P2 a = r[i], b = r[(i + 1) % r.size()];
            if (std::abs(a[0] - b[0]) > 1e-9 && std::abs(a[1] - b[1]) > 1e-9)
                return meshkernel::extruded(rings, z0, z1);
        }
    std::vector<MeshSolid> boxes;
    for (const auto& r : rectsOf(rings))
        boxes.push_back(box({r[0], r[1], z0}, {r[2], r[3], z1}));
    return boxes.size() == 1 ? boxes[0] : meshkernel::merged(boxes);
}

// A wall: its face, whether its ends are outside corners (a turn to the left, walking the
// outline) or inside ones, and whether it runs along X.
struct Wall {
    Face f;
    bool convexStart = true, convexEnd = true, alongX = true;
    // The walls either side's way out (for mitring), and how much further than square a skin
    // must reach past an outside corner to meet the next (1: a square corner; more, sharper).
    V3 outPrev{0, 0, 0}, outNext{0, 0, 0};
    double reachStart = 1.0, reachEnd = 1.0;
};

std::vector<Ring> modelRings(const BuildingSpec& s)
{
    std::vector<Ring> rings = outlines(s);
    for (Ring& r : rings)
        for (P2& p : r)
            p = {p[0] / s.scale, p[1] / s.scale};
    return rings;
}

std::vector<Wall> wallsOf(const BuildingSpec& s, const std::vector<Ring>& rings);
std::vector<Wall> wallsOf(const BuildingSpec& s)
{
    return wallsOf(s, modelRings(s));
}

// Which of the outline's outside walls jetty (1) or not (0), by their way out (slice 152).
std::vector<double> jettyWalls(const BuildingSpec& s, const Ring& r)
{
    std::vector<double> d(r.size(), 0.0);
    for (std::size_t i = 0; i < r.size(); ++i) {
        const P2 a = r[i], b = r[(i + 1) % r.size()];
        const double len = std::hypot(b[0] - a[0], b[1] - a[1]);
        if (len <= 0)
            continue;
        const double outY = -(b[0] - a[0]) / len;  // (out: along turned right)
        d[i] = s.jettySides == JettySides::AllRound                                   ? 1.0
               : s.jettySides == JettySides::FrontAndBack ? (std::abs(outY) > 0.7 ? 1.0 : 0.0)
                                                          : (outY < -0.7 ? 1.0 : 0.0);
    }
    return d;
}

// The footprint's rings (model mm) at storey n: a jettied building's outside ring moved out
// n jetties on its jettied walls.
std::vector<Ring> ringsAt(const BuildingSpec& s, int n)
{
    std::vector<Ring> rings = modelRings(s);
    if (n <= 0 || rings.empty() || !jettied(s))
        return rings;
    std::vector<double> d = jettyWalls(s, rings[0]);
    for (double& v : d)
        v *= -n * s.jetty / s.scale;
    rings[0] = offsetEach(rings[0], d);
    return rings;
}

// How far out (model mm) a wall's face is at height z (model mm): its storey's jetties.
double jettyAt(const BuildingSpec& s, int wall, double z)
{
    if (!jettied(s) || wall < 0 || wall >= kTowerWall)
        return 0.0;
    const std::vector<Ring> rings = modelRings(s);
    if (rings.empty() || wall >= int(rings[0].size()))
        return 0.0;
    const int n = storeys(s);
    const double st = s.height / s.scale / n;
    const int at = std::clamp(int(std::floor(z / st + 1e-9)), 0, n - 1);
    return jettyWalls(s, rings[0])[std::size_t(wall)] * at * s.jetty / s.scale;
}

std::vector<Wall> wallsOf(const BuildingSpec& s, const std::vector<Ring>& rings)
{
    std::vector<Wall> out;
    // A drawn outline's walls are along or across its first wall (for bonding), not X and Y.
    V3 ref{1, 0, 0};
    if (s.shape == BuildingShape::Drawn && !rings.empty() && rings[0].size() >= 2) {
        const Ring r0 = rings[0];
        const double l = std::hypot(r0[1][0] - r0[0][0], r0[1][1] - r0[0][1]);
        if (l > 0)
            ref = {(r0[1][0] - r0[0][0]) / l, (r0[1][1] - r0[0][1]) / l, 0};
    }
    // Battlements: the walls carried up past the roof's level as a parapet.
    const double H = (s.height + (s.battlements ? s.parapetHeight : 0.0)) / s.scale;
    for (const Ring& r : rings) {
        const std::size_t n = r.size();
        for (std::size_t i = 0; i < n; ++i) {
            const P2 prev = r[(i + n - 1) % n], a = r[i], b = r[(i + 1) % n], next = r[(i + 2) % n];
            const double len = std::hypot(b[0] - a[0], b[1] - a[1]);
            const V3 along{(b[0] - a[0]) / len, (b[1] - a[1]) / len, 0};
            Wall w;
            w.f.start = {a[0], a[1], 0};
            w.f.along = along;
            w.f.out = {along[1], -along[0], 0};
            w.f.length = len;
            w.f.height = H;
            const auto turn = [](P2 p, P2 q, P2 r2) {
                return (q[0] - p[0]) * (r2[1] - q[1]) - (q[1] - p[1]) * (r2[0] - q[0]);
            };
            w.convexStart = turn(prev, a, b) > 1e-9;
            w.convexEnd = turn(a, b, next) > 1e-9;
            w.alongX = std::abs(dot(along, ref)) >= std::abs(along[0] * ref[1] - along[1] * ref[0]);
            const auto outOf = [](P2 p, P2 q) {
                const double l = std::hypot(q[0] - p[0], q[1] - p[1]);
                return l > 0 ? V3{(q[1] - p[1]) / l, -(q[0] - p[0]) / l, 0} : V3{0, 0, 0};
            };
            w.outPrev = outOf(prev, a);
            w.outNext = outOf(b, next);
            // An outside corner's angle inside: the skin must reach 1/tan(half of it) as far.
            const auto reach = [&](const V3& o1) {
                const double c = std::clamp(-dot(o1, w.f.out), -1.0, 1.0);  // cos of the angle inside
                const double half = std::acos(c) / 2;
                return std::clamp(1.0 / std::tan(std::max(half, 0.1)), 1.0, 4.0);
            };
            w.reachStart = w.convexStart ? reach(w.outPrev) : 1.0;
            w.reachEnd = w.convexEnd ? reach(w.outNext) : 1.0;
            out.push_back(w);
        }
    }
    return out;
}

}  // namespace

const char* title(BuildingShape s)
{
    switch (s) {
    case BuildingShape::Rectangle: return "Rectangle";
    case BuildingShape::L: return "L-shape";
    case BuildingShape::T: return "T-shape";
    case BuildingShape::U: return "U-shape";
    case BuildingShape::Courtyard: return "Courtyard (wings all round)";
    case BuildingShape::Drawn: return "Drawn (your own outline)";
    }
    return "";
}

std::vector<std::vector<std::array<double, 2>>> outlines(const BuildingSpec& s)
{
    const double w = s.width / 2, d = s.depth / 2, a = s.wingDepth, b = s.wingWidth;
    switch (s.shape) {
    case BuildingShape::Rectangle: break;
    case BuildingShape::L: return {{{-w, -d}, {w, -d}, {w, -d + a}, {-w + b, -d + a}, {-w + b, d}, {-w, d}}};
    case BuildingShape::T:
        return {{{-b / 2, -d}, {b / 2, -d}, {b / 2, d - a}, {w, d - a}, {w, d}, {-w, d}, {-w, d - a}, {-b / 2, d - a}}};
    case BuildingShape::U:
        return {{{-w, -d}, {-w + b, -d}, {-w + b, d - a}, {w - b, d - a}, {w - b, -d}, {w, -d}, {w, d}, {-w, d}}};
    case BuildingShape::Courtyard:
        return {{{-w, -d}, {w, -d}, {w, d}, {-w, d}}, {{-w + b, -d + a}, {-w + b, d - a}, {w - b, d - a}, {w - b, -d + a}}};
    case BuildingShape::Drawn:
        if (s.outline.size() >= 3)
            return {outline::polygon(s.outline)};
        break;
    }
    return {{{-w, -d}, {w, -d}, {w, d}, {-w, d}}};
}

int wallCount(const BuildingSpec& s)
{
    int n = 0;
    for (const auto& r : outlines(s))
        n += int(r.size());
    return n;
}

std::string wallName(const BuildingSpec& s, int wall)
{
    const auto rings = outlines(s);
    int i = wall;
    for (std::size_t ring = 0; ring < rings.size(); ++ring) {
        const int n = int(rings[ring].size());
        if (i < n) {
            const P2 a = rings[ring][std::size_t(i)], b = rings[ring][std::size_t((i + 1) % n)];
            // Which way its outside faces.
            const double ox = b[1] - a[1], oy = -(b[0] - a[0]);
            const char* side = std::abs(ox) > std::abs(oy) ? (ox > 0 ? "right" : "left") : (oy > 0 ? "back" : "front");
            std::string name = ring > 0 ? std::string("inner ") + side : std::string(side);
            if (s.shape != BuildingShape::Rectangle)
                name += " (" + std::to_string(wall + 1) + ")";
            return name;
        }
        i -= n;
    }
    return "?";
}

std::vector<std::array<double, 4>> wings(const BuildingSpec& s)
{
    const double w = s.width / 2, d = s.depth / 2, a = s.wingDepth, b = s.wingWidth;
    switch (s.shape) {
    case BuildingShape::Rectangle: break;
    case BuildingShape::L: return {{-w, -d, w, -d + a}, {-w, -d, -w + b, d}};
    case BuildingShape::T: return {{-w, d - a, w, d}, {-b / 2, -d, b / 2, d}};
    case BuildingShape::U: return {{-w, d - a, w, d}, {-w, -d, -w + b, d}, {w - b, -d, w, d}};
    case BuildingShape::Courtyard: return {{-w, -d, w, -d + a}, {-w, d - a, w, d}, {-w, -d, -w + b, d}, {w - b, -d, w, d}};
    case BuildingShape::Drawn: {
        double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
        for (const auto& p : std::vector<std::array<double, 2>>(outlines(s).front()))
            x0 = std::min(x0, p[0]), y0 = std::min(y0, p[1]), x1 = std::max(x1, p[0]), y1 = std::max(y1, p[1]);
        return {{x0, y0, x1, y1}};
    }
    }
    return {{-w, -d, w, d}};
}

BuildingSpec kept(BuildingSpec s)
{
    const double least = 2.5 * thicknessOf(s), open = 500.0;
    const auto keep = [](double v, double lo, double hi) { return lo > hi ? lo : std::clamp(v, lo, hi); };
    switch (s.shape) {
    case BuildingShape::Rectangle: break;
    case BuildingShape::L:
        s.wingDepth = keep(s.wingDepth, least, s.depth - least);
        s.wingWidth = keep(s.wingWidth, least, s.width - least);
        break;
    case BuildingShape::T:
        s.wingDepth = keep(s.wingDepth, least, s.depth - least);
        s.wingWidth = keep(s.wingWidth, least, s.width - 2 * least);
        break;
    case BuildingShape::U:
        s.wingDepth = keep(s.wingDepth, least, s.depth - least);
        s.wingWidth = keep(s.wingWidth, least, (s.width - open) / 2);
        break;
    case BuildingShape::Courtyard:
        s.wingDepth = keep(s.wingDepth, least, (s.depth - open) / 2);
        s.wingWidth = keep(s.wingWidth, least, (s.width - open) / 2);
        break;
    case BuildingShape::Drawn:
        if (s.outline.size() >= 3) {
            s.outline = outline::anticlockwise(s.outline);
            double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
            for (const auto& p : outline::polygon(s.outline))
                x0 = std::min(x0, p[0]), y0 = std::min(y0, p[1]), x1 = std::max(x1, p[0]), y1 = std::max(y1, p[1]);
            s.width = std::round(x1 - x0), s.depth = std::round(y1 - y0);
        }
        break;
    }
    const int walls = wallCount(s);
    const int towers = int(s.towers.size());
    std::erase_if(s.openings, [walls, towers](const BuildingOpening& o) {
        return o.wall < 0 || (o.wall >= walls && o.wall < kTowerWall) || o.wall >= kTowerWall + towers;
    });
    return s;
}

BuildingSpec gatehouse(const BuildingSpec& from)
{
    BuildingSpec s = from;
    if (s.material == WallMaterial::Brick || s.material == WallMaterial::Logs || s.material == WallMaterial::Planks ||
        s.material == WallMaterial::Rendered || s.material == WallMaterial::ConcreteBlock)
        s = defaults(WallMaterial::Stone, s);  // a stone gatehouse, unless it's stone of some kind already
    s.scale = from.scale;
    s.seed = from.seed;
    s.smallest = from.smallest;
    s.shape = BuildingShape::Rectangle;
    s.width = 6000;
    s.depth = 5000;
    s.height = 4500;
    s.roof = RoofKind::None;
    s.battlements = true;
    s.openings.clear();
    s.towers.clear();
    // The gateway on the front wall, through to the back.
    int front = 0;
    for (int w = 0; w < wallCount(s); ++w)
        if (wallName(s, w) == "front")
            front = w;
    BuildingOpening g;
    g.kind = OpeningKind::Gateway;
    g.wall = front;
    g.along = face(s, front).length * s.scale / 2;
    g.bottom = 0;
    g.width = 2800;
    g.height = 3600;
    g.arch = ArchShape::Round;
    g.voussoirs = true;
    g.passage = true;
    g.portcullis = Portcullis::Lowered;
    s.openings.push_back(keptIn(s, g));
    // Round towers at the front corners, taller than the walls.
    for (double x : {-s.width / 2, s.width / 2}) {
        BuildingTower t = tower(s, TowerShape::Round, x, -s.depth / 2);
        t.size = 3000;
        t.height = 6500;
        t.top = TowerTop::Battlements;
        const auto at = snapTower(s, t.size, x, -s.depth / 2);
        t.x = at[0];
        t.y = at[1];
        s.towers.push_back(t);
    }
    return s;
}

std::string placeName(const BuildingSpec& s, int wall)
{
    if (wall >= kTowerWall)
        return "tower " + std::to_string(wall - kTowerWall + 1);
    return wallName(s, wall) + " wall";
}

BuildingSpec withoutTower(const BuildingSpec& from, std::size_t i)
{
    BuildingSpec s = from;
    if (i >= s.towers.size())
        return s;
    s.towers.erase(s.towers.begin() + std::ptrdiff_t(i));
    const int gone = kTowerWall + int(i);
    std::erase_if(s.openings, [gone](const BuildingOpening& o) { return o.wall == gone; });
    for (BuildingOpening& o : s.openings)
        if (o.wall > gone)
            --o.wall;
    return s;
}

BuildingSpec withShape(const BuildingSpec& from, BuildingShape shape)
{
    BuildingSpec s = from;
    s.shape = shape;
    const auto r = [](double v) { return std::round(v / 100.0) * 100.0; };
    switch (shape) {
    case BuildingShape::Rectangle: break;
    case BuildingShape::L: s.wingDepth = r(s.depth * 0.45), s.wingWidth = r(s.width * 0.4); break;
    case BuildingShape::T: s.wingDepth = r(s.depth * 0.4), s.wingWidth = r(s.width * 0.35); break;
    case BuildingShape::U: s.wingDepth = r(s.depth * 0.35), s.wingWidth = r(s.width * 0.3); break;
    case BuildingShape::Courtyard: s.wingDepth = r(s.depth * 0.3), s.wingWidth = r(s.width * 0.3); break;
    case BuildingShape::Drawn:
        // To begin with, the shape it was (its outside), to reshape or draw over.
        if (from.shape != BuildingShape::Drawn || s.outline.size() < 3) {
            s.outline.clear();
            BuildingSpec was = from;
            if (was.shape == BuildingShape::Drawn)
                was.shape = BuildingShape::Rectangle;
            for (const auto& p : std::vector<std::array<double, 2>>(outlines(was).front()))
                s.outline.push_back({p[0], p[1], 0.0});
        }
        break;
    }
    if (shape != from.shape)
        s.openings.clear();  // the walls are others now
    return kept(s);
}

const char* title(TowerShape t)
{
    switch (t) {
    case TowerShape::Round: return "Round";
    case TowerShape::Square: return "Square";
    case TowerShape::Hexagonal: return "Six-sided";
    case TowerShape::Octagonal: return "Eight-sided";
    }
    return "Round";
}

const char* title(TowerFloors f)
{
    return f == TowerFloors::Open ? "Open to the top" : "Drop-in floors (on legs)";
}

const char* title(TowerStairs s)
{
    switch (s) {
    case TowerStairs::Spiral: return "Spiral stair";
    case TowerStairs::Ladders: return "Ladders through hatches";
    case TowerStairs::Hatches: return "Hatches only";
    }
    return "";
}

const char* title(Drawbridge d)
{
    switch (d) {
    case Drawbridge::None: return "None";
    case Drawbridge::Down: return "Down (fixed)";
    case Drawbridge::Up: return "Up (fixed)";
    case Drawbridge::Separate: return "Its own piece (hinged)";
    }
    return "";
}

const char* title(Hinge h)
{
    switch (h) {
    case Hinge::FilamentPin: return "Hole for 1.75 mm filament (or wire)";
    case Hinge::PrintedPin: return "Printed pin";
    case Hinge::SnapPegs: return "Snap-in pegs (drop in from above)";
    }
    return "";
}

const char* title(RoofCovering c)
{
    switch (c) {
    case RoofCovering::Plain: return "Plain (smooth)";
    case RoofCovering::Thatch: return "Thatch";
    case RoofCovering::Tiles: return "Clay tiles";
    case RoofCovering::Slates: return "Slates";
    case RoofCovering::Metal: return "Corrugated metal";
    }
    return "";
}

const char* title(FloorMaterial m)
{
    switch (m) {
    case FloorMaterial::Planks: return "Wood planks";
    case FloorMaterial::Stone: return "Stone flags";
    case FloorMaterial::RoughStone: return "Rough stone";
    case FloorMaterial::Fieldstone: return "Fieldstone (crazy paving)";
    case FloorMaterial::Brick: return "Brick";
    case FloorMaterial::Smooth: return "Smooth (no texture)";
    }
    return "";
}

const char* title(WindowFit f)
{
    switch (f) {
    case WindowFit::FrameAndBars: return "Frame and bars (stiles and rails)";
    case WindowFit::FrameOnly: return "Frame, no bars";
    case WindowFit::Opening: return "Just the opening (no frame or sill)";
    }
    return "";
}

const char* title(Chains c)
{
    switch (c) {
    case Chains::None: return "None";
    case Chains::Holes: return "Holes for real chain or thread";
    case Chains::Modelled: return "Modelled links (fixed bridges)";
    }
    return "";
}

const char* title(Portcullis p)
{
    switch (p) {
    case Portcullis::None: return "None";
    case Portcullis::Raised: return "Raised (fixed)";
    case Portcullis::Lowered: return "Lowered (fixed)";
    case Portcullis::Separate: return "Its own piece (slides in a slot)";
    }
    return "";
}

const char* title(OpeningKind k)
{
    switch (k) {
    case OpeningKind::Door: return "Door";
    case OpeningKind::Window: return "Window";
    case OpeningKind::ArrowSlit: return "Arrow slit";
    case OpeningKind::CrossSlit: return "Cross slit";
    case OpeningKind::Gateway: return "Gateway";
    case OpeningKind::Dormer: return "Dormer";
    case OpeningKind::ShopFront: return "Shop front";
    case OpeningKind::LoadingDoor: return "Loading door";
    }
    return "";
}

const char* title(PorchKind p)
{
    switch (p) {
    case PorchKind::None: return "None";
    case PorchKind::Hood: return "Hood on brackets";
    case PorchKind::Gabled: return "Gabled porch on posts";
    }
    return "";
}

const char* title(ArchShape a)
{
    switch (a) {
    case ArchShape::Flat: return "Flat (lintel)";
    case ArchShape::Round: return "Round arch";
    case ArchShape::Pointed: return "Pointed (Gothic) arch";
    case ArchShape::Segmental: return "Segmental (shallow) arch";
    }
    return "";
}

double archRise(const BuildingOpening& o)
{
    double r = 0;
    switch (o.arch) {
    case ArchShape::Flat: r = 0; break;
    case ArchShape::Round: r = o.width / 2; break;
    case ArchShape::Pointed: r = o.width * std::sqrt(3.0) / 2; break;
    case ArchShape::Segmental: r = o.width / 6; break;
    }
    return std::min(r, 0.75 * o.height);  // a squat opening's arch flattened to fit
}

const char* title(TowerTop t)
{
    switch (t) {
    case TowerTop::Flat: return "Flat";
    case TowerTop::Battlements: return "Battlements";
    case TowerTop::Roof: return "Roof (cone or pyramid)";
    }
    return "";
}

std::array<double, 2> snapTower(const BuildingSpec& s, double size, double x, double y)
{
    // A corner of the footprint, near enough.
    double best = 0.75 * size;
    std::array<double, 2> at{x, y};
    bool snapped = false;
    for (const auto& c : corners(s))
        if (const double d = std::hypot(c[0] - x, c[1] - y); d < best) {
            best = d;
            at = c;
            snapped = true;
        }
    if (snapped)
        return at;
    // Else a wall's middle line.
    const double T = thicknessOf(s);
    best = 0.6 * size;
    for (const auto& r : outlines(s))
        for (std::size_t i = 0; i < r.size(); ++i) {
            const auto a = r[i], b = r[(i + 1) % r.size()];
            const double len = std::hypot(b[0] - a[0], b[1] - a[1]);
            const double ux = (b[0] - a[0]) / len, uy = (b[1] - a[1]) / len;
            const double nx = -uy, ny = ux;  // in, to the material
            const double ax = a[0] + nx * T / 2, ay = a[1] + ny * T / 2;
            const double t = std::clamp((x - ax) * ux + (y - ay) * uy, 0.0, len);
            const double px = ax + ux * t, py = ay + uy * t;
            if (const double d = std::hypot(px - x, py - y); d < best) {
                best = d;
                at = {px, py};
            }
        }
    return at;
}

BuildingSpec timberHouse(double scale)
{
    // Two storeys of 2.7 m, the upper jettied 450 mm over the front; braced framing on a plinth;
    // a steep gable roof; a door and two windows below, three windows above, one in each end.
    BuildingSpec s = defaults(WallMaterial::Timbered);
    s.scale = scale;
    s.width = 7000;
    s.depth = 5000;
    s.height = 5400;
    s.storey = 2700;
    s.timberPattern = TimberPattern::Braced;
    s.timberSpacing = 1200;
    s.jetty = 450;
    s.jettySides = JettySides::Front;
    s.roof = RoofKind::Gable;
    s.pitch = 50;
    s.overhang = 350;
    s.openings.clear();
    const auto add = [&](OpeningKind kind, int wall, double along, double bottom, double width, double height) {
        BuildingOpening o;
        o.kind = kind;
        o.wall = wall;
        o.along = along;
        o.bottom = bottom;
        o.width = width;
        o.height = height;
        s.openings.push_back(keptIn(s, o));
    };
    add(OpeningKind::Door, 0, 3500, 0, 1000, 2100);
    add(OpeningKind::Window, 0, 1500, 900, 1000, 1100);
    add(OpeningKind::Window, 0, 5500, 900, 1000, 1100);
    for (const double a : {1500.0, 3500.0, 5500.0})
        add(OpeningKind::Window, 0, a, 3550, 900, 1000);
    add(OpeningKind::Window, 1, 2500, 3550, 900, 1000);
    add(OpeningKind::Window, 3, 2500, 3550, 900, 1000);
    return s;
}

BuildingSpec chapel(double scale)
{
    BuildingSpec s = defaults(WallMaterial::Stone);
    s.scale = scale;
    s.width = 6500;
    s.depth = 13000;  // (its ridge front to back: the gable end's the front)
    s.height = 5000;
    s.wallThickness = 750;
    s.roof = RoofKind::Gable;
    s.pitch = 52;
    s.roofCovering = RoofCovering::Slates;
    s.bellCote = true;
    s.openings.clear();
    const auto add = [&](OpeningKind kind, int wall, double along, double bottom, double width, double height) {
        BuildingOpening o;
        o.kind = kind;
        o.wall = wall;
        o.along = along;
        o.bottom = bottom;
        o.width = width;
        o.height = height;
        o.arch = ArchShape::Pointed;
        o.voussoirs = true;
        s.openings.push_back(keptIn(s, o));
    };
    add(OpeningKind::Door, 0, s.width / 2, 0, 1500, 3000);
    for (const int w : {1, 3})
        for (const double f : {0.22, 0.5, 0.78})
            add(OpeningKind::Window, w, s.depth * f, 1600, 750, 2600);
    add(OpeningKind::Window, 2, s.width / 2, 1300, 2000, 3200);
    return s;
}

BuildingSpec keep(double scale)
{
    // A great tower (slice 150): square, three storeys of stone, battlemented, square turrets at
    // its corners rising above it, arrow slits up its walls, a door at its foot.
    BuildingSpec s = defaults(WallMaterial::Stone);
    s.scale = scale;
    s.width = s.depth = 12000;
    s.height = 13000;
    s.wallThickness = 1200;
    s.roof = RoofKind::Flat;
    s.battlements = true;
    s.parapetHeight = 1100;
    s.openings.clear();
    for (const double x : {-s.width / 2, s.width / 2})
        for (const double y : {-s.depth / 2, s.depth / 2}) {
            BuildingTower t = tower(s, TowerShape::Square, x, y);
            t.size = 3600;
            t.height = s.height + 3000;
            t.top = TowerTop::Battlements;
            s.towers.push_back(t);
        }
    for (int w = 0; w < 4; ++w)
        for (const double bottom : {3500.0, 7500.0, 10500.0}) {
            BuildingOpening o;
            o.kind = OpeningKind::ArrowSlit;
            o.wall = w;
            o.along = face(s, w).length * s.scale / 2;
            o.bottom = bottom;
            o.width = 600;
            o.height = 1600;
            s.openings.push_back(keptIn(s, o));
        }
    BuildingOpening door;
    door.kind = OpeningKind::Door;
    door.wall = 0;
    door.along = face(s, 0).length * s.scale / 2;
    door.bottom = 0;
    door.width = 1400;
    door.height = 2600;
    door.arch = ArchShape::Round;
    door.voussoirs = true;
    s.openings.push_back(keptIn(s, door));
    // The slits' door-level one makes way for the door.
    s.openings.erase(std::remove_if(s.openings.begin(), s.openings.end(),
                                    [](const BuildingOpening& o) { return o.wall == 0 && o.kind == OpeningKind::ArrowSlit && o.bottom < 4000; }),
                     s.openings.end());
    s.gallery = Gallery::Machicolations;
    return s;
}

BuildingTower tower(const BuildingSpec& s, TowerShape shape, double x, double y)
{
    BuildingTower t;
    t.shape = shape;
    t.size = std::round(std::clamp(0.5 * std::min(s.width, s.depth), 3.0 * thicknessOf(s), 5000.0) / 100.0) * 100.0;
    t.height = std::round((s.height + (s.battlements ? s.parapetHeight : 0.0)) * 1.5 / 100.0) * 100.0;
    t.top = TowerTop::Battlements;
    const auto at = snapTower(s, t.size, x, y);
    t.x = at[0];
    t.y = at[1];
    return t;
}

std::optional<std::size_t> pickedTower(const BuildingSpec& s, const std::array<double, 3>& o,
                                       const std::array<double, 3>& d, double* height)
{
    const double k = 1.0 / s.scale;
    std::optional<std::size_t> best;
    double bestT = 1e300;
    for (std::size_t i = 0; i < s.towers.size(); ++i) {
        const BuildingTower& t = s.towers[i];
        const double cx = t.x * k, cy = t.y * k, R = t.size * k / 2 * 1.05;
        const double top = (t.height + s.parapetHeight + (t.top == TowerTop::Roof ? 0.9 * t.size : 0.0)) * k;
        // Where the ray enters the upright cylinder round it.
        const double ox = o[0] - cx, oy = o[1] - cy;
        const double A = d[0] * d[0] + d[1] * d[1], Bq = 2 * (ox * d[0] + oy * d[1]), C = ox * ox + oy * oy - R * R;
        double tt;
        if (A < 1e-12) {
            if (C > 0)
                continue;
            tt = (top - o[2]) / d[2];
        } else {
            const double disc = Bq * Bq - 4 * A * C;
            if (disc < 0)
                continue;
            tt = (-Bq - std::sqrt(disc)) / (2 * A);
            if (tt < 0)
                tt = (-Bq + std::sqrt(disc)) / (2 * A);
            const double z = o[2] + d[2] * tt;
            if (z > top && d[2] < 0)  // in through the top
                tt = (top - o[2]) / d[2];
        }
        const double z = o[2] + d[2] * tt, px = ox + d[0] * tt, py = oy + d[1] * tt;
        if (tt < 0 || z < -1e-6 || z > top + 1e-6 || px * px + py * py > R * R * 1.0001 || tt >= bestT)
            continue;
        bestT = tt;
        best = i;
        if (height)
            *height = z;
    }
    return best;
}

int sidesOf(TowerShape s)
{
    switch (s) {
    case TowerShape::Round: return 0;
    case TowerShape::Square: return 4;
    case TowerShape::Hexagonal: return 6;
    case TowerShape::Octagonal: return 8;
    }
    return 4;
}

double towerSide(const BuildingTower& t)
{
    const int n = sidesOf(t.shape);
    return n == 0 ? kPi * t.size : t.size * std::tan(kPi / n);
}

std::vector<std::array<double, 2>> towerRing(double cx, double cy, double r, int sides)
{
    // Corners at angles 2 pi (i + 1/2) / n - pi/2, out r / cos(pi / n): its first flat faces -Y
    // (a square's from (-r, -r) to (r, -r), as before).
    std::vector<std::array<double, 2>> pts;
    const double R = r / std::cos(kPi / sides);
    for (int i = 0; i < sides; ++i) {
        const double a = 2 * kPi * (i - 0.5) / sides - kPi / 2;
        pts.push_back({cx + R * std::cos(a), cy + R * std::sin(a)});
    }
    return pts;
}

Mesh towerMarker(const BuildingSpec& s, std::size_t i)
{
    if (i >= s.towers.size())
        return {};
    const BuildingTower& t = s.towers[i];
    const double k = 1.0 / s.scale, R = t.size * k / 2 + std::max(0.6, 2 * s.smallest);
    const double top = (t.height + s.parapetHeight + (t.top == TowerTop::Roof ? 0.9 * t.size : 0.0)) * k + 1.0;
    std::vector<std::array<double, 2>> ring;
    if (t.shape != TowerShape::Round) {
        ring = towerRing(0, 0, R, sidesOf(t.shape));
    } else {
        for (int j = 0; j < 40; ++j)
            ring.push_back({R * std::cos(2 * kPi * j / 40), R * std::sin(2 * kPi * j / 40)});
    }
    return meshOf(prism(ring, {t.x * k, t.y * k, -0.2}, {0, 0, top + 0.2}, {1, 0, 0}, {0, 1, 0}));
}

std::vector<std::array<double, 2>> corners(const BuildingSpec& s)
{
    const double w = s.width / 2, d = s.depth / 2, a = s.wingDepth, b = s.wingWidth;
    if (s.shape == BuildingShape::Drawn) {
        std::vector<std::array<double, 2>> c;
        for (const OutlinePoint& p : s.outline)
            c.push_back({p.x, p.y});
        return c;
    }
    std::vector<std::array<double, 2>> c{{-w, -d}, {w, -d}, {w, d}, {-w, d}};
    switch (s.shape) {
    case BuildingShape::Rectangle: break;
    case BuildingShape::L: c.push_back({-w + b, -d + a}); break;
    case BuildingShape::T: c.push_back({-b / 2, d - a}), c.push_back({b / 2, d - a}); break;
    case BuildingShape::U: c.push_back({-w + b, d - a}), c.push_back({w - b, d - a}); break;
    case BuildingShape::Courtyard:
        c.push_back({-w + b, -d + a}), c.push_back({w - b, -d + a}), c.push_back({w - b, d - a}),
            c.push_back({-w + b, d - a});
        break;
    case BuildingShape::Drawn: break;
    }
    return c;
}

BuildingSpec movedCorner(const BuildingSpec& from, std::size_t i, double x, double y)
{
    BuildingSpec s = from;
    const auto r = [](double v) { return std::round(v / 10.0) * 10.0; };
    const double least = 2.5 * thicknessOf(s);
    if (s.shape == BuildingShape::Drawn) {
        if (i >= s.outline.size())
            return s;
        std::vector<OutlinePoint> o = s.outline;
        o[i].x = r(x), o[i].y = r(y);
        if (outline::problem(o, thicknessOf(s)))
            return s;  // kept as it was: it'd cross itself, or be too narrow
        return withOutline(s, o);
    }
    if (i < 4) {  // the outside: wider or narrower, deeper or shallower (about the middle)
        s.width = std::clamp(r(2 * std::abs(x)), std::max(500.0, least), 200000.0);
        s.depth = std::clamp(r(2 * std::abs(y)), std::max(500.0, least), 200000.0);
    } else {
        const double w = s.width / 2, d = s.depth / 2;
        switch (s.shape) {
        case BuildingShape::Rectangle: break;
        case BuildingShape::L: s.wingWidth = r(x + w), s.wingDepth = r(y + d); break;
        case BuildingShape::T: s.wingWidth = r(2 * std::abs(x)), s.wingDepth = r(d - y); break;
        case BuildingShape::U: s.wingWidth = r(w - std::abs(x)), s.wingDepth = r(d - y); break;
        case BuildingShape::Courtyard: s.wingWidth = r(w - std::abs(x)), s.wingDepth = r(d - std::abs(y)); break;
        case BuildingShape::Drawn: break;
        }
    }
    return kept(s);
}

namespace {

int sawTeeth(const BuildingSpec& s, double depth)
{
    (void)s;
    return std::max(2, int(std::lround(depth / 4500.0)));  // (teeth about 4.5 m across)
}

double roofTopOf(const BuildingSpec& s)
{
    const double k = 1.0 / s.scale;
    double top = (s.height + (s.battlements ? s.parapetHeight : 0.0)) * k + std::max(150.0 * k, 2 * s.smallest);
    if (s.roof == RoofKind::Gable || s.roof == RoofKind::Hip) {
        double span = 0;
        if (s.shape == BuildingShape::Drawn)
            span = outline::inradius(outlines(s).front()) + s.overhang;
        else
            for (const auto& w : wings(s))
                span = std::max(span, std::min(w[2] - w[0], w[3] - w[1]) / 2 + s.overhang);
        top += span * k * std::tan(s.pitch * kPi / 180.0);
    } else if (s.roof == RoofKind::LeanTo || s.roof == RoofKind::Sawtooth || s.roof == RoofKind::Dome) {
        // (slice 155) A lean-to's back; a sawtooth's teeth; a dome and its finial.
        double rise = 0;
        for (const auto& w : wings(s)) {
            const double d = w[3] - w[1] + 2 * s.overhang, inside = std::min(w[2] - w[0], w[3] - w[1]) / 2;
            rise = std::max(rise, s.roof == RoofKind::LeanTo   ? d
                                  : s.roof == RoofKind::Sawtooth ? d / sawTeeth(s, w[3] - w[1])
                                                                 : 0.92 * inside);
        }
        top += rise * k * std::tan(s.pitch * kPi / 180.0) + (s.roof == RoofKind::Dome ? 0.5 * rise * k : 0.0);
    }
    return top;
}

double postSize(const BuildingSpec& s)
{
    return std::max(0.8, 0.012 * std::max(s.width, s.depth) / s.scale);
}

}  // namespace

bool cornerUnderTower(const BuildingSpec& s, std::size_t i)
{
    const auto c = corners(s);
    if (i >= c.size())
        return false;
    for (const BuildingTower& t : s.towers) {
        const double dx = std::abs(c[i][0] - t.x), dy = std::abs(c[i][1] - t.y), r = t.size / 2;
        if (t.shape == TowerShape::Round ? std::hypot(dx, dy) < r : std::max(dx, dy) < r)
            return true;
    }
    return false;
}

BuildingSpec withOutline(const BuildingSpec& from, std::vector<OutlinePoint> o)
{
    BuildingSpec s = from;
    s.shape = BuildingShape::Drawn;
    s.outline = outline::anticlockwise(std::move(o));
    // Each door and window to the same place on the nearest wall of the new outline.
    const auto before = outlines(from), after = outlines(s);
    if (!before.empty() && !after.empty()) {
        const auto& wa = before.front();
        const auto& wb = after.front();
        for (BuildingOpening& op : s.openings) {
            if (op.wall < 0 || op.wall >= int(wa.size()))
                continue;
            const auto a = wa[std::size_t(op.wall)], b = wa[std::size_t(op.wall + 1) % wa.size()];
            const double l = std::hypot(b[0] - a[0], b[1] - a[1]);
            if (l <= 0)
                continue;
            const P2 at{a[0] + (b[0] - a[0]) / l * op.along, a[1] + (b[1] - a[1]) / l * op.along};
            double best = 1e300;
            for (std::size_t i = 0; i < wb.size(); ++i) {
                const auto p = wb[i], q = wb[(i + 1) % wb.size()];
                const double L = std::hypot(q[0] - p[0], q[1] - p[1]);
                if (L <= 0)
                    continue;
                const double t = std::clamp(((at[0] - p[0]) * (q[0] - p[0]) + (at[1] - p[1]) * (q[1] - p[1])) / L, 0.0, L);
                const double d = std::hypot(p[0] + (q[0] - p[0]) / L * t - at[0], p[1] + (q[1] - p[1]) / L * t - at[1]);
                if (d < best) {
                    best = d;
                    op.wall = int(i);
                    op.along = t;
                }
            }
        }
    }
    s = kept(s);
    for (BuildingOpening& op : s.openings)
        if (op.wall < kTowerWall)
            op = keptIn(s, op);
    return s;
}

int outlineWall(const BuildingSpec& s, int wall)
{
    if (s.shape != BuildingShape::Drawn)
        return wall;
    std::vector<int> from;
    outline::polygon(s.outline, &from);
    return wall >= 0 && wall < int(from.size()) ? from[std::size_t(wall)] : -1;
}

Mesh bendMarker(const BuildingSpec& s, std::size_t i)
{
    if (s.shape != BuildingShape::Drawn || i >= s.outline.size())
        return {};
    const double k = 1.0 / s.scale, r = postSize(s) * 0.9;
    const auto m = outline::wallMiddle(s.outline, i);
    std::vector<std::array<double, 2>> ring;
    for (int j = 0; j < 16; ++j)
        ring.push_back({r * std::cos(2 * kPi * j / 16), r * std::sin(2 * kPi * j / 16)});
    return meshOf(prism(ring, {m[0] * k, m[1] * k, 0}, {0, 0, roofTopOf(s) + 2 * r}, {1, 0, 0}, {0, 1, 0}));
}

std::optional<std::size_t> pickedBend(const BuildingSpec& s, const std::array<double, 3>& o, const std::array<double, 3>& d,
                                      double* height)
{
    if (s.shape != BuildingShape::Drawn)
        return std::nullopt;
    const double k = 1.0 / s.scale, r = postSize(s) * 2.0, top = roofTopOf(s) + 2 * postSize(s);
    std::optional<std::size_t> best;
    double bestT = 1e300;
    const double dd = d[0] * d[0] + d[1] * d[1];
    for (std::size_t i = 0; i < s.outline.size(); ++i) {
        const auto m = outline::wallMiddle(s.outline, i);
        const double cx = m[0] * k, cy = m[1] * k;
        const double t = dd > 1e-12 ? ((cx - o[0]) * d[0] + (cy - o[1]) * d[1]) / dd : 0.0;
        const double px = o[0] + d[0] * t, py = o[1] + d[1] * t, z = dd > 1e-12 ? o[2] + d[2] * t : top;
        if (t < 0 || std::hypot(px - cx, py - cy) > r || z < 0 || z > top || t >= bestT)
            continue;
        bestT = t;
        best = i;
        if (height)
            *height = std::clamp(z, 0.0, top);
    }
    return best;
}

BuildingSpec bent(const BuildingSpec& from, std::size_t i, double x, double y)
{
    if (from.shape != BuildingShape::Drawn || i >= from.outline.size())
        return from;
    std::vector<OutlinePoint> o = from.outline;
    o[i].bulge = outline::bulgeThrough(o, i, {x, y});
    if (outline::problem(o, thicknessOf(from)))
        return from;
    return withOutline(from, o);
}

Mesh cornerMarker(const BuildingSpec& s, std::size_t i)
{
    const auto c = corners(s);
    if (i >= c.size() || cornerUnderTower(s, i))
        return {};
    const double k = 1.0 / s.scale, r = postSize(s);
    const double x = c[i][0] * k, y = c[i][1] * k;
    return meshOf(box({x - r, y - r, 0}, {x + r, y + r, roofTopOf(s) + 3 * r}));
}

std::optional<std::size_t> pickedCorner(const BuildingSpec& s, const std::array<double, 3>& o,
                                        const std::array<double, 3>& d, double* height)
{
    const auto c = corners(s);
    const double k = 1.0 / s.scale, r = postSize(s) * 2.0, top = roofTopOf(s) + 3 * postSize(s);
    std::optional<std::size_t> best;
    double bestT = 1e300;
    const double dd = d[0] * d[0] + d[1] * d[1];
    for (std::size_t i = 0; i < c.size(); ++i) {
        const double cx = c[i][0] * k, cy = c[i][1] * k;
        // Where the ray passes nearest the post's line, seen from above.
        const double t = dd > 1e-12 ? ((cx - o[0]) * d[0] + (cy - o[1]) * d[1]) / dd : 0.0;
        const double px = o[0] + d[0] * t, py = o[1] + d[1] * t, z = o[2] + d[2] * t;
        double near = std::hypot(px - cx, py - cy), zz = z;
        if (dd <= 1e-12)
            zz = top;
        if (t < 0 || near > r || zz < 0 || zz > top || t >= bestT || cornerUnderTower(s, i))
            continue;
        bestT = t;
        best = i;
        if (height)
            *height = std::clamp(zz, 0.0, top);
    }
    return best;
}

const char* title(WallMaterial m)
{
    switch (m) {
    case WallMaterial::Brick: return "Brick";
    case WallMaterial::Stone: return "Stone blocks";
    case WallMaterial::Logs: return "Logs";
    case WallMaterial::Planks: return "Wood planks";
    case WallMaterial::RoughStone: return "Rough-hewn stone";
    case WallMaterial::Fieldstone: return "Fieldstone (irregular)";
    case WallMaterial::Timbered: return "Timber framed";
    case WallMaterial::Rendered: return "Plaster or render";
    case WallMaterial::ConcreteBlock: return "Concrete blocks";
    }
    return "";
}

const char* title(TimberPattern p)
{
    switch (p) {
    case TimberPattern::Square: return "Square panels";
    case TimberPattern::Close: return "Close studding";
    case TimberPattern::Braced: return "Braced";
    case TimberPattern::Crossed: return "Crossed (St Andrew's)";
    }
    return "";
}

const char* title(JettySides j)
{
    switch (j) {
    case JettySides::Front: return "Front";
    case JettySides::FrontAndBack: return "Front and back";
    case JettySides::AllRound: return "All round";
    }
    return "";
}

int storeys(const BuildingSpec& s)
{
    if (s.material != WallMaterial::Timbered || !(s.storey > 0))
        return 1;
    return std::clamp(int(std::lround(s.height / s.storey)), 1, 20);
}

bool ruined(const BuildingSpec& s)
{
    return s.ruin > 0 || s.missing > 0 || s.shellHoles > 0;
}

bool jettied(const BuildingSpec& s)
{
    return s.material == WallMaterial::Timbered && s.jetty > 0 && storeys(s) > 1 && !s.battlements && !s.playset && !s.solid;
}

const char* title(RoofKind r)
{
    switch (r) {
    case RoofKind::None: return "None (open)";
    case RoofKind::Flat: return "Flat";
    case RoofKind::Gable: return "Gable (two slopes)";
    case RoofKind::Hip: return "Hip (four slopes)";
    case RoofKind::LeanTo: return "Lean-to (one slope)";
    case RoofKind::Sawtooth: return "Sawtooth (north lights)";
    case RoofKind::Dome: return "Dome";
    }
    return "";
}

BuildingSpec defaults(WallMaterial m, const BuildingSpec& from)
{
    BuildingSpec s = from;
    s.material = m;
    switch (m) {
    case WallMaterial::Brick:  // a standard brick, 194 x 92 x 57 mm, 10 mm joints
        s.unitLength = 194, s.unitHeight = 57, s.unitDepth = 92, s.joint = 10, s.wallThickness = 230, s.mortar = true;
        break;
    case WallMaterial::Stone:  // cut stone blocks
        s.unitLength = 450, s.unitHeight = 300, s.unitDepth = 300, s.joint = 15, s.wallThickness = 450, s.mortar = true;
        break;
    case WallMaterial::Logs:  // 250 mm logs
        s.unitLength = 0, s.unitHeight = 250, s.unitDepth = 250, s.joint = 0, s.wallThickness = 250, s.mortar = false;
        break;
    case WallMaterial::Planks:  // 150 mm showing, on a 150 mm wall
        s.unitLength = 0, s.unitHeight = 150, s.unitDepth = 25, s.joint = 0, s.wallThickness = 150, s.mortar = false;
        break;
    case WallMaterial::RoughStone:  // roughly squared stones, rock-faced, courses of varying height
        s.unitLength = 550, s.unitHeight = 320, s.unitDepth = 350, s.joint = 30, s.wallThickness = 450, s.mortar = true;
        break;
    case WallMaterial::Fieldstone:  // rounded stones of every shape, wide mortar: a "giraffe" stone house
        s.unitLength = 400, s.unitHeight = 400, s.unitDepth = 300, s.joint = 40, s.wallThickness = 450, s.mortar = true;
        break;
    case WallMaterial::Timbered:  // 200 mm oak timbers on a 200 mm wall, plastered between
        s.unitLength = 0, s.unitHeight = 200, s.unitDepth = 40, s.joint = 0, s.wallThickness = 200, s.mortar = false;
        if (s.storey > s.height)
            s.storey = std::max(1500.0, s.height);
        break;
    case WallMaterial::Rendered:  // render on a 250 mm wall; its quoins 450 x 300 mm stones
        s.unitLength = 450, s.unitHeight = 300, s.unitDepth = 30, s.joint = 10, s.wallThickness = 250, s.mortar = false;
        break;
    case WallMaterial::ConcreteBlock:  // 440 x 215 x 100 mm blocks, 10 mm joints, on a 215 mm wall
        s.unitLength = 440, s.unitHeight = 215, s.unitDepth = 100, s.joint = 10, s.wallThickness = 215, s.mortar = true;
        break;
    }
    return s;
}

void check(const BuildingSpec& s)
{
    if (!(s.scale >= 1.0 && s.scale <= 1000.0))
        throw std::invalid_argument("The scale must be from 1:1 to 1:1000.");
    if (s.solid) {
        if (!(s.width >= 20 && s.depth >= 20 && s.width <= 200000 && s.depth <= 20000))
            throw std::invalid_argument("A wall must be at least 20 mm long and thick.");
    } else if (!(s.width >= 500 && s.depth >= 500 && s.width <= 200000 && s.depth <= 200000))
        throw std::invalid_argument("The building must be from 0.5 to 200 m wide and deep.");
    if (!(s.height >= 300 && s.height <= 100000))
        throw std::invalid_argument("The walls must be from 0.3 to 100 m high.");
    const double t = thicknessOf(s);
    if (!(t >= 10 && (s.solid ? 2 * t <= std::min(s.width, s.depth) + 1e-6 : t >= 20 && 2.5 * t <= std::min(s.width, s.depth))))
        throw std::invalid_argument("The walls are too thick for the building's size (or thinner than 20 mm).");
    if (!(s.unitHeight >= 10))
        throw std::invalid_argument("The units (bricks, blocks, logs or planks) must be at least 10 mm high.");
    if ((s.material == WallMaterial::Brick || s.material == WallMaterial::Stone || s.material == WallMaterial::ConcreteBlock ||
         s.material == WallMaterial::RoughStone || s.material == WallMaterial::Fieldstone || s.material == WallMaterial::Rendered) &&
        !(s.unitLength >= 20))
        throw std::invalid_argument("The bricks or blocks must be at least 20 mm long.");
    if (!(s.joint >= 0 && s.joint <= 100))
        throw std::invalid_argument("The joint must be from 0 to 100 mm.");
    if (!(s.pitch >= 5 && s.pitch <= 75))
        throw std::invalid_argument("The roof's pitch must be from 5 to 75 degrees.");
    if (!(s.overhang >= 0 && s.overhang <= 3000))
        throw std::invalid_argument("The roof's overhang must be from 0 to 3 m.");
    if (!(s.ruin >= 0 && s.ruin <= 100) || !(s.missing >= 0 && s.missing <= 100))
        throw std::invalid_argument("A ruin's broken-down and missing amounts must be from 0 to 100%.");
    if (s.shellHoles < 0 || s.shellHoles > 30)
        throw std::invalid_argument("A ruin can have from 0 to 30 shell holes.");
    if (s.material == WallMaterial::Timbered) {
        if (!(s.timberSpacing >= 300 && s.timberSpacing <= 6000))
            throw std::invalid_argument("The posts must be from 0.3 to 6 m apart.");
        if (!(s.jetty >= 0 && s.jetty <= 1500))
            throw std::invalid_argument("A jetty must be from 0 to 1.5 m.");
        if (!(s.storey >= 1500 && s.storey <= 20000))
            throw std::invalid_argument("A storey must be from 1.5 to 20 m high.");
    }
    if (!(s.smallest >= 0.02 && s.smallest <= 2))
        throw std::invalid_argument("The smallest detail must be from 0.02 to 2 mm.");
    if (s.shape == BuildingShape::Drawn) {
        if (const auto bad = outline::problem(s.outline, thicknessOf(s)))
            throw std::invalid_argument(*bad);
    } else if (s.shape != BuildingShape::Rectangle) {
        const BuildingSpec k = kept(s);
        if (std::abs(k.wingDepth - s.wingDepth) > 0.5 || std::abs(k.wingWidth - s.wingWidth) > 0.5)
            throw std::invalid_argument("The wings don't fit: each at least 2.5 times the wall's thickness, and an open "
                                        "middle at least 500 mm across. Make the building bigger, or change the wings.");
    }
    if (s.battlements && !(s.parapetHeight >= 300 && s.parapetHeight <= 5000 && s.merlonWidth >= 100 &&
                           s.crenelWidth >= 100 && s.merlonWidth <= 10000 && s.crenelWidth <= 10000))
        throw std::invalid_argument("Battlements: the parapet 300 to 5000 mm high, merlons and crenels at least 100 mm.");
    if (s.towers.size() > 40)
        throw std::invalid_argument("A building can have at most 40 towers.");
    for (const BuildingTower& t : s.towers)
        if (!(t.size >= 2.5 * thicknessOf(s) && t.size <= 50000 && t.height >= 1000 && t.height <= 200000))
            throw std::invalid_argument("A tower must be at least 2.5 times the wall's thickness across (and at most 50 m), "
                                        "and from 1 to 200 m high.");
    const int walls = wallCount(s);
    for (const auto& o : s.openings)
        if (o.wall < 0 || (o.wall >= walls && o.wall < kTowerWall) || o.wall >= kTowerWall + int(s.towers.size()) ||
            !(o.width >= 100) || !(o.height >= 100))
            throw std::invalid_argument("A door or window is too small (under 100 mm) or on no wall.");
}

Face face(const BuildingSpec& s, int wall)
{
    const std::vector<Wall> walls = wallsOf(s);
    return walls[std::size_t(std::clamp(wall, 0, int(walls.size()) - 1))].f;
}

namespace {
// Where on tower ti an opening `along` its outside (real mm) is (model mm): a face there (a
// round tower's: its tangent plane, `c` 0), the opening's middle `c` along it.
struct TowerSpot {
    Face f;
    double c = 0;
    bool round = true;
    double cx = 0, cy = 0, R = 0;
};

double wrapped(double a, double girth)
{
    if (!(girth > 0))
        return a;
    a = std::fmod(a, girth);
    return a < 0 ? a + girth : a;
}

TowerSpot towerSpot(const BuildingSpec& s, std::size_t ti, double along)
{
    const double k = 1.0 / s.scale;
    const BuildingTower& t = s.towers[ti];
    TowerSpot ts;
    ts.round = t.shape == TowerShape::Round;
    ts.cx = t.x * k, ts.cy = t.y * k, ts.R = t.size * k / 2;
    ts.f.height = t.height * k;
    if (ts.round) {
        const double a = wrapped(along, kPi * t.size) / (t.size / 2);
        const V3 out{std::cos(a), std::sin(a), 0};
        ts.f.out = out;
        ts.f.along = {-out[1], out[0], 0};
        ts.f.start = {ts.cx + out[0] * ts.R, ts.cy + out[1] * ts.R, 0};
        ts.f.length = 2 * ts.R;
        ts.c = 0;
    } else {
        // Its flat sides (slice 167: four, six or eight), each `side` long.
        const int n = sidesOf(t.shape);
        const double side = towerSide(t);
        const double a = wrapped(along, n * side);
        const int i = std::clamp(int(a / side), 0, n - 1);
        const auto c = towerRing(ts.cx, ts.cy, ts.R, n);
        const auto p = c[std::size_t(i)], q = c[std::size_t((i + 1) % n)];
        const double len = std::hypot(q[0] - p[0], q[1] - p[1]);
        ts.f.start = {p[0], p[1], 0};
        ts.f.length = len;
        ts.f.along = {(q[0] - p[0]) / len, (q[1] - p[1]) / len, 0};
        ts.f.out = {ts.f.along[1], -ts.f.along[0], 0};
        ts.c = (a - i * side) * k;
    }
    return ts;
}
}  // namespace

std::optional<Spot> spotAt(const BuildingSpec& s, const std::array<double, 3>& origin,
                           const std::array<double, 3>& direction)
{
    std::optional<Spot> best;
    double bestT = 1e300;
    const std::vector<Wall> walls = wallsOf(s);
    const double T = thicknessOf(s) / s.scale;
    for (int w = 0; w < int(walls.size()); ++w) {
        if (openWall(s, w))
            continue;  // not there
        const Face& f = walls[std::size_t(w)].f;
        const double facing = dot(direction, f.out);
        // From outside onto its face; or, a playset's, from inside (through its open back) onto
        // its inside face.
        const bool fromInside = s.playset && !s.solid && facing > 1e-9;
        if (facing >= -1e-9 && !fromInside)
            continue;  // from inside, or along it
        double back = fromInside ? T : 0.0;
        const auto meet = [&] {
            const V3 rel{f.start[0] - f.out[0] * back - origin[0], f.start[1] - f.out[1] * back - origin[1], f.start[2] - origin[2]};
            return dot(rel, f.out) / facing;
        };
        double t = meet();
        if (jettied(s)) {
            // A jettied storey's face stands out: met there (from outside, slice 152), its jetty's
            // by the height it's met at (twice, settling on the storey).
            for (int pass = 0; pass < 2; ++pass)
                back = -jettyAt(s, w, origin[2] + direction[2] * t), t = meet();
        }
        if (t < 0 || t >= bestT)
            continue;
        const V3 p = add(origin, mul(direction, t));
        const V3 q{p[0] - f.start[0], p[1] - f.start[1], p[2] - f.start[2]};
        const double a = dot(q, f.along), up = p[2];
        const double reach = jettied(s) ? std::abs(back) * 2 + 1e-6 : 0.0;  // (a side wall runs on under a jetty either side)
        if (a < -reach || a > f.length + reach || up < 0 || up > f.height)
            continue;
        bestT = t;
        best = Spot{w, a * s.scale, up * s.scale};
    }
    // Towers' outsides (slice 122).
    const double k = 1.0 / s.scale;
    for (std::size_t ti = 0; ti < s.towers.size(); ++ti) {
        const BuildingTower& tw = s.towers[ti];
        const double cx = tw.x * k, cy = tw.y * k, R = tw.size * k / 2, top = tw.height * k;
        if (tw.shape == TowerShape::Round) {
            const double ox = origin[0] - cx, oy = origin[1] - cy, dx = direction[0], dy = direction[1];
            const double a = dx * dx + dy * dy, b = 2 * (ox * dx + oy * dy), c = ox * ox + oy * oy - R * R;
            const double disc = b * b - 4 * a * c;
            if (a < 1e-12 || disc < 0)
                continue;
            const double t = (-b - std::sqrt(disc)) / (2 * a);
            if (t < 0 || t >= bestT)
                continue;
            const V3 p = add(origin, mul(direction, t));
            if (p[2] < 0 || p[2] > top || (tw.hollow && tw.playset && p[1] > cy))
                continue;  // (a playset tower's back half isn't there)
            bestT = t;
            best = Spot{kTowerWall + int(ti), wrapped(std::atan2(p[1] - cy, p[0] - cx), 2 * kPi) * tw.size / 2, p[2] * s.scale};
        } else {
            const int n = sidesOf(tw.shape);
            const double sideLen = towerSide(tw);
            for (int side = 0; side < n; ++side) {
                const TowerSpot ts = towerSpot(s, ti, (side + 0.5) * sideLen);
                const Face& f = ts.f;
                const double facing = dot(direction, f.out);
                if (facing >= -1e-9)
                    continue;
                const V3 rel{f.start[0] - origin[0], f.start[1] - origin[1], f.start[2] - origin[2]};
                const double t = dot(rel, f.out) / facing;
                if (t < 0 || t >= bestT)
                    continue;
                const V3 p = add(origin, mul(direction, t));
                const V3 q{p[0] - f.start[0], p[1] - f.start[1], p[2] - f.start[2]};
                const double along = dot(q, f.along);
                if (along < 0 || along > f.length || p[2] < 0 || p[2] > top || (tw.hollow && tw.playset && p[1] > cy + 1e-6))
                    continue;
                bestT = t;
                best = Spot{kTowerWall + int(ti), side * sideLen + along * s.scale, p[2] * s.scale};
            }
        }
    }
    return best;
}

bool openWall(const BuildingSpec& s, int wall)
{
    if (!s.playset || s.solid || wall < 0 || wall >= kTowerWall)
        return false;
    const auto rings = outlines(s);
    if (rings.empty() || wall >= int(rings[0].size()))
        return false;
    const auto a = rings[0][std::size_t(wall)], b = rings[0][std::size_t(wall + 1) % rings[0].size()];
    const double len = std::hypot(b[0] - a[0], b[1] - a[1]);
    return len > 0 && -(b[0] - a[0]) / len > 0.5;  // its outside (along turned right) faces +Y
}

BuildingOpening keptIn(const BuildingSpec& s, BuildingOpening o)
{
    double top = s.height;
    if (onTower(o)) {
        const std::size_t ti = std::size_t(o.wall - kTowerWall);
        if (ti >= s.towers.size())
            return o;
        const BuildingTower& t = s.towers[ti];
        top = t.height;
        if (t.shape == TowerShape::Round) {
            o.width = std::clamp(o.width, 100.0, std::max(100.0, 0.6 * t.size));
            o.along = wrapped(o.along, kPi * t.size);
        } else {
            const int n = sidesOf(t.shape);
            const double sideLen = towerSide(t);
            const double margin = std::min(150.0, 0.1 * sideLen);
            o.width = std::clamp(o.width, 100.0, std::max(100.0, sideLen - 2 * margin));
            const double a = wrapped(o.along, n * sideLen);
            const int side = std::clamp(int(a / sideLen), 0, n - 1);
            const double lo = margin + o.width / 2, hi = std::max(lo, sideLen - margin - o.width / 2);
            o.along = side * sideLen + std::clamp(a - side * sideLen, lo, hi);
        }
    } else if (o.kind == OpeningKind::Dormer) {
        // A dormer (slice 153): its window's width and height, how far back it stands; its
        // cheeks clear of the wall's ends.
        const double length = face(s, o.wall).length * s.scale;
        const double margin = thicknessOf(s) + 300.0;
        o.width = std::clamp(o.width, 300.0, std::clamp(length - 2 * margin - 500.0, 300.0, 3000.0));
        o.along = std::clamp(o.along, margin + o.width / 2 + 250, std::max(margin + o.width / 2 + 250, length - margin - o.width / 2 - 250));
        o.height = std::clamp(o.height, 300.0, 2500.0);
        o.bottom = std::clamp(o.bottom, 0.0, 3000.0);
        return o;
    } else {
        const double length = face(s, o.wall).length * s.scale;
        const double margin = thicknessOf(s) + 120.0;  // clear of the corner, its frame too
        o.width = std::clamp(o.width, 100.0, std::max(100.0, length - 2 * margin));
        o.along = std::clamp(o.along, margin + o.width / 2, std::max(margin + o.width / 2, length - margin - o.width / 2));
    }
    if (fromFloor(o.kind)) {
        o.bottom = 0;
        o.height = std::clamp(o.height, 100.0, std::max(100.0, top - (o.kind == OpeningKind::Gateway    ? 400.0
                                                                       : o.kind == OpeningKind::ShopFront ? 600.0  // (its fascia)
                                                                                                          : 150.0)));
    } else {
        o.height = std::clamp(o.height, 100.0, std::max(100.0, top - 300.0));
        o.bottom = std::clamp(o.bottom, 150.0, std::max(150.0, top - o.height - 150.0));
    }
    return o;
}

BuildingOpening openingAt(const BuildingSpec& s, OpeningKind kind, const Spot& spot)
{
    BuildingOpening o;
    o.kind = kind;
    o.wall = spot.wall;
    o.along = spot.along;
    if (kind == OpeningKind::Door) {
        o.width = 900, o.height = 2000, o.bottom = 0;
    } else if (kind == OpeningKind::Gateway) {
        o.width = 3000, o.height = std::min(4000.0, std::max(1500.0, s.height - 800.0)), o.bottom = 0;
        o.arch = ArchShape::Round;
        o.voussoirs = true;
    } else if (kind == OpeningKind::Dormer) {
        o.width = 900, o.height = 900, o.bottom = 300;  // (its window; 300 back from the wall's face)
    } else if (kind == OpeningKind::ShopFront) {
        o.width = 3000, o.height = 2400, o.bottom = 0;
    } else if (kind == OpeningKind::LoadingDoor) {
        // An upper floor's: a storey up if there's room, else where it was clicked.
        o.width = 1200, o.height = 2000;
        o.bottom = s.height - 2700 >= 2000 ? std::min(s.storey > 0 ? s.storey : 3000.0, s.height - 2700) : spot.up - o.height / 2;
    } else if (kind == OpeningKind::ArrowSlit || kind == OpeningKind::CrossSlit) {
        o.width = 120, o.height = 1500;
        o.bottom = spot.up - o.height / 2;
    } else {
        o.width = 900, o.height = 1200;
        o.bottom = spot.up - o.height / 2;
    }
    return keptIn(s, o);
}

namespace {
// A wing's rectangle (real mm in) at the model scale, its sides on a jettied wall's line out with
// the top storey (slice 152).
std::array<double, 4> roofWing(const BuildingSpec& s, std::array<double, 4> wg)
{
    const double k = 1.0 / s.scale;
    for (double& v : wg)
        v *= k;
    const std::vector<Ring> rings = modelRings(s);
    if (!jettied(s) || rings.empty())
        return wg;
    const Ring& r = rings[0];
    const std::vector<double> jets = jettyWalls(s, r);
    const double D = (storeys(s) - 1) * s.jetty * k;
    std::array<double, 4> out = wg;
    for (std::size_t i = 0; i < r.size(); ++i) {
        if (jets[i] < 0.5)
            continue;
        const P2 a = r[i], b = r[(i + 1) % r.size()];
        const bool alongX = std::abs(a[1] - b[1]) < 1e-9, alongY = std::abs(a[0] - b[0]) < 1e-9;
        if (alongX && b[0] > a[0] && std::abs(a[1] - wg[1]) < 1e-6)
            out[1] = wg[1] - D;  // its front (out -Y)
        else if (alongX && b[0] < a[0] && std::abs(a[1] - wg[3]) < 1e-6)
            out[3] = wg[3] + D;  // its back
        else if (alongY && b[1] > a[1] && std::abs(a[0] - wg[2]) < 1e-6)
            out[2] = wg[2] + D;  // its right
        else if (alongY && b[1] < a[1] && std::abs(a[0] - wg[0]) < 1e-6)
            out[0] = wg[0] - D;  // its left
    }
    return out;
}

// Prism, its outline's winding (and the axis's way) put right whichever way they came.
MeshSolid solidPrism(std::vector<std::array<double, 2>> outline, const V3& a, const V3& axis, const V3& u, const V3& v)
{
    double area = 0;
    for (std::size_t i = 0; i < outline.size(); ++i) {
        const auto& p = outline[i];
        const auto& q = outline[(i + 1) % outline.size()];
        area += p[0] * q[1] - q[0] * p[1];
    }
    if (area * dot(axis, cross(u, v)) < 0)
        std::reverse(outline.begin(), outline.end());
    return prism(outline, a, axis, u, v);
}

// Where a dormer stands on the roof (model mm), or why it can't.
struct DormerPlan {
    std::string why;  // empty: it stands
    Face f;           // the top storey's face of its wall (out of the roof's slope)
    double c = 0, u0 = 0, u1 = 0;  // its middle along; how far in its front and back are
    double W = 0, sill = 0, head = 0, eaves = 0, ridge = 0;  // across its cheeks; up
    double over = 0;  // its roof's overhang
};

DormerPlan dormerPlan(const BuildingSpec& s, const BuildingOpening& raw)
{
    DormerPlan p;
    const BuildingOpening o = keptIn(s, raw);
    if (onTower(o) || o.wall >= wallCount(s)) {
        p.why = "is on a tower: a dormer goes on a wall under the roof's slope.";
        return p;
    }
    if ((s.roof != RoofKind::Gable && s.roof != RoofKind::Hip) || s.shape == BuildingShape::Drawn || s.battlements) {
        p.why = "needs a gable or hip roof over a shaped building (not drawn, not battlemented).";
        return p;
    }
    if (s.roofCovering == RoofCovering::Thatch) {
        p.why = "can't go in thatch.";
        return p;
    }
    const double k = 1.0 / s.scale, sm = s.smallest, top = s.height * k, oh = s.overhang * k;
    const double e = std::max(150.0 * k, 2 * sm), t = std::tan(s.pitch * kPi / 180.0);
    const int n = storeys(s);
    const Face base = face(s, o.wall);
    const std::vector<Wall> ws = wallsOf(s, ringsAt(s, n - 1));
    if (std::size_t(o.wall) >= ws.size()) {
        p.why = "is on no wall.";
        return p;
    }
    p.f = ws[std::size_t(o.wall)].f;
    const V3 along{p.f.along[0], p.f.along[1], 0}, out{p.f.out[0], p.f.out[1], 0};
    p.c = o.along * k + dot(V3{base.start[0] - p.f.start[0], base.start[1] - p.f.start[1], 0}, along);
    // The roof slope rising from this wall: a wing's side on its line, the slope up to its ridge.
    const P2 mid{p.f.start[0] + along[0] * p.c, p.f.start[1] + along[1] * p.c};
    double toRidge = -1;
    for (const auto& real : wings(s)) {
        const std::array<double, 4> wg = roofWing(s, real);
        const double X = (wg[2] - wg[0]) / 2, Y = (wg[3] - wg[1]) / 2;
        const bool alongX = X >= Y, hip = s.roof == RoofKind::Hip;
        // Its sides: out, where (along out), how far to the ridge, and their span across.
        const struct { V3 out; double at, ridge, lo, hi, across; } sides[] = {
            {{0, -1, 0}, -wg[1], Y, wg[0], wg[2], mid[0]}, {{0, 1, 0}, wg[3], Y, wg[0], wg[2], mid[0]},
            {{-1, 0, 0}, -wg[0], X, wg[1], wg[3], mid[1]}, {{1, 0, 0}, wg[2], X, wg[1], wg[3], mid[1]}};
        for (int i = 0; i < 4; ++i) {
            const bool slope = hip || (alongX ? i < 2 : i >= 2);
            if (!slope || dot(out, sides[i].out) < 0.99)
                continue;
            const double plane = dot(V3{p.f.start[0], p.f.start[1], 0}, sides[i].out);
            if (std::abs(plane - sides[i].at) > 1e-4 || sides[i].across < sides[i].lo || sides[i].across > sides[i].hi)
                continue;
            toRidge = std::max(toRidge, sides[i].ridge);
        }
    }
    if (toRidge <= 0) {
        p.why = "isn't under a slope of the roof (put it on a wall the roof slopes up from).";
        return p;
    }
    const auto surface = [&](double u) { return top + e + (u + oh) * t; };  // the roof's top, u in from the wall
    const double cheek = std::max(250.0 * k, 2.5 * sm);
    p.u0 = o.bottom * k;
    p.W = o.width * k + 2 * cheek;
    p.over = std::min(std::max(oh, sm), std::max(150.0 * k, sm));
    p.sill = surface(p.u0) + std::max(150.0 * k, 2 * sm);
    p.head = p.sill + o.height * k;
    p.eaves = p.head + std::max(250.0 * k, 2 * sm);
    p.ridge = p.eaves + e + (p.W / 2 + p.over) * t;
    if (p.ridge > surface(toRidge) - 0.5 * e || p.u0 >= toRidge) {
        p.why = "stands higher than the roof's ridge: make it lower or narrower, or the roof steeper.";
        return p;
    }
    p.u1 = std::min(toRidge, (p.ridge - top - e) / t - oh + 0.5);
    return p;
}
}  // namespace

Mesh openingMarker(const BuildingSpec& s, const BuildingOpening& raw)
{
    const BuildingOpening o = keptIn(s, raw);
    const double k = 1.0 / s.scale;
    if (o.kind == OpeningKind::Dormer) {
        // Round its front, up on the roof (or along the wall's top, if it can't stand there).
        const DormerPlan p = dormerPlan(s, o);
        const double m = 70.0 * k, out = std::max(60.0 * k, 0.6);
        if (!p.why.empty()) {
            const Face f = face(s, o.wall);
            const double top = s.height * k;
            return meshOf(wallBox(f, o.along * k - o.width * k / 2 - m, o.along * k + o.width * k / 2 + m, top, top + o.height * k, out, out + 0.3));
        }
        return meshOf(wallBox(p.f, p.c - p.W / 2 - m, p.c + p.W / 2 + m, p.sill - m, p.eaves + m, out - p.u0, out - p.u0 + 0.3));
    }
    Face f;
    double c = o.along * k;
    if (onTower(o) && std::size_t(o.wall - kTowerWall) < s.towers.size()) {
        const TowerSpot ts = towerSpot(s, std::size_t(o.wall - kTowerWall), o.along);
        f = ts.f;
        c = ts.c;
    } else {
        f = face(s, o.wall);
        const double j = jettyAt(s, o.wall, (o.bottom + o.height / 2) * k);  // (on a jettied storey: out with it)
        for (int i = 0; i < 3; ++i)
            f.start[std::size_t(i)] += f.out[std::size_t(i)] * j;
    }
    const double w = o.width * k, b = o.bottom * k, h = o.height * k, m = 70.0 * k;
    const double out = std::max(60.0 * k, 0.6) + (s.material == WallMaterial::Planks ? 25.0 * k : 0.0) +
                       (s.material == WallMaterial::Timbered ? std::max({50.0 * k, 0.75 * s.smallest, 0.3}) : 0.0);
    return meshOf(wallBox(f, c - w / 2 - m, c + w / 2 + m, std::max(0.0, b - m), b + h + m, out, out + 0.3));
}

namespace {
// How far apart two places along a wall are (round a round tower: the shorter way).
double apart(const BuildingSpec& s, int wall, double a, double b)
{
    double d = std::abs(a - b);
    if (wall >= kTowerWall && std::size_t(wall - kTowerWall) < s.towers.size()) {
        const BuildingTower& t = s.towers[std::size_t(wall - kTowerWall)];
        const double girth = t.shape == TowerShape::Round ? kPi * t.size : 4 * t.size;
        d = wrapped(d, girth);
        d = std::min(d, girth - d);
    }
    return d;
}
}  // namespace

bool clashes(const BuildingSpec& s, const BuildingOpening& raw, std::optional<std::size_t> skip)
{
    const BuildingOpening o = keptIn(s, raw);
    const double frame = 2 * 70.0 + 20.0;  // both frames, a little apart
    for (std::size_t i = 0; i < s.openings.size(); ++i) {
        if (skip && *skip == i)
            continue;
        const BuildingOpening p = keptIn(s, s.openings[i]);
        if (p.wall != o.wall || (p.kind == OpeningKind::Dormer) != (o.kind == OpeningKind::Dormer))
            continue;  // (a dormer's up on the roof: only another dormer can be in its way)
        if (o.kind == OpeningKind::Dormer) {
            if (apart(s, o.wall, p.along, o.along) < (p.width + o.width) / 2 + 2 * 250.0 + 100.0)
                return true;
            continue;
        }
        const bool across = apart(s, o.wall, p.along, o.along) < (p.width + o.width) / 2 + frame;
        const bool up = o.bottom < p.bottom + p.height + frame && p.bottom < o.bottom + o.height + frame;
        if (across && up)
            return true;
    }
    return false;
}

std::optional<std::size_t> pickedOpening(const BuildingSpec& s, const Spot& spot)
{
    for (std::size_t i = 0; i < s.openings.size(); ++i) {
        const BuildingOpening o = keptIn(s, s.openings[i]);
        if (o.kind == OpeningKind::Dormer)
            continue;  // (up on the roof: picked in the list)
        if (o.wall == spot.wall && apart(s, o.wall, spot.along, o.along) <= o.width / 2 + 70 && spot.up >= o.bottom - 70 &&
            spot.up <= o.bottom + o.height + 70)
            return i;
    }
    return std::nullopt;
}

Made make(const BuildingSpec& s, bool quick)
{
    check(s);
    Made made;
    const double k = 1.0 / s.scale;
    const double roofLevel = s.height * k;
    const double ph = s.battlements ? s.parapetHeight * k : 0.0;
    const double H = roofLevel + ph;  // the walls' top: past the roof's level by a parapet
    const double sm = s.smallest;
    const double T = thicknessOf(s) * k;
    const double ul = s.unitLength * k, uh = s.unitHeight * k;
    std::vector<MeshSolid> parts;     // merged into the walls
    std::vector<MeshSolid> units;     // bricks, blocks: apart from each other, merged as one
    double top = H;                   // the walls' top
    double faceOut = 0;               // how far the face's detail stands out (planks)

    const std::vector<Ring> rings = modelRings(s);
    const std::vector<Wall> wallList = wallsOf(s);
    // A playset (slice 128): which walls are left off.
    const bool playset = s.playset && !s.solid;
    const std::size_t outerWalls = rings.empty() ? 0 : rings[0].size();
    const auto opened = [&](std::size_t i) { return playset && i < outerWalls && openWall(s, int(i)); };
    const double bft = std::max({150.0 * k, 2 * sm, 1.2}), blw = std::max({100.0 * k, 2 * sm, 1.5}), bcl = 0.3;
    // The walls' plain shell: the footprint less the inside, each face set in by `inset`.
    // Timber framed (slice 152): in storeys, each (jettied) out past the one below, a floor
    // under each jetty joining it to the storey below.
    const int nStoreys = storeys(s);
    const bool jetty = jettied(s);
    const double storeyH = roofLevel / nStoreys, jettyFloor = std::max({220.0 * k, 2 * sm, 1.0});
    const auto shells = [&](double inset) {
        if (jetty) {
            std::vector<MeshSolid> out;
            std::vector<Ring> innerBelow;
            for (int n = 0; n < nStoreys; ++n) {
                std::vector<Ring> outer, inner;
                for (const Ring& r : ringsAt(s, n)) {
                    outer.push_back(offsetRing(r, inset));
                    inner.push_back(offsetRing(r, T - inset));
                }
                const double z0 = n * storeyH, z1 = n + 1 == nStoreys ? top : (n + 1) * storeyH;
                out.push_back(meshkernel::subtracted(regionOf(outer, z0, z1), {regionOf(inner, z0 - 1.0, z1 + 1.0)}));
                if (n > 0)
                    out.push_back(meshkernel::subtracted(regionOf(outer, z0 - jettyFloor, z0 + 0.01),
                                                         {regionOf(innerBelow, z0 - jettyFloor - 1.0, z0 + 1.0)}));
                innerBelow = inner;
            }
            return std::vector<MeshSolid>{meshkernel::merged(out)};
        }
        std::vector<Ring> outer, inner;
        for (const Ring& r : rings) {
            outer.push_back(offsetRing(r, inset));
            inner.push_back(offsetRing(r, T - inset));
        }
        if (s.solid)
            return std::vector<MeshSolid>{regionOf(outer, 0, top)};
        return std::vector<MeshSolid>{meshkernel::subtracted(regionOf(outer, 0, top), {regionOf(inner, -1.0, top + 1.0)})};
    };

    // Towers (slice 117): a solid core to the walkway, a parapet ring above it if battlemented.
    struct TowerGeo {
        const BuildingTower* t;
        double cx, cy, R, walk, topZ, wall;  // model mm; topZ: its walls' top (the parapet's)
        bool round;
        int sides = 0;  // its flat sides (0: round; slice 167)
    };
    std::vector<TowerGeo> towerGeo;
    for (const BuildingTower& t : s.towers) {
        TowerGeo g{&t, t.x * k, t.y * k, t.size * k / 2, t.height * k, t.height * k, 0, t.shape == TowerShape::Round, sidesOf(t.shape)};
        g.wall = std::min(T, 0.4 * g.R);
        if (t.top == TowerTop::Battlements)
            g.topZ = g.walk + std::max(s.parapetHeight * k, 3 * sm);
        towerGeo.push_back(g);
    }
    // A tower's outline (`sides` flat ones; 0: round).
    const auto ringOf = [&](double cx, double cy, double r, int sides) {
        std::vector<std::array<double, 2>> pts;
        if (sides > 0)
            return towerRing(cx, cy, r, sides);
        const int n = std::clamp(int(2 * kPi * r / std::max(0.6, 1.5 * sm)), 16, 96);
        for (int i = 0; i < n; ++i)
            pts.push_back({cx + r * std::cos(2 * kPi * i / n), cy + r * std::sin(2 * kPi * i / n)});
        return pts;
    };
    const auto column = [&](double cx, double cy, double r, int sides, double z0, double z1) {
        return prism(ringOf(0, 0, r, sides), {cx, cy, z0}, {0, 0, z1 - z0}, {1, 0, 0}, {0, 1, 0});
    };
    // A tower's plain body, its face set in by `inset`.
    const auto towerCore = [&](const TowerGeo& g, double inset) {
        MeshSolid core = column(g.cx, g.cy, g.R - inset, g.sides, 0, g.walk);
        if (g.topZ > g.walk)
            core = meshkernel::merged({core, meshkernel::subtracted(column(g.cx, g.cy, g.R - inset, g.sides, g.walk - 0.01, g.topZ),
                                                                    {column(g.cx, g.cy, g.R - g.wall, g.sides, g.walk, g.topZ + 1)})});
        return core;
    };
    // A square (or six- or eight-sided) tower's faces, laid like walls (outside corners all round).
    const auto squareFaces = [&](const TowerGeo& g) {
        std::vector<Wall> faces;
        const auto c = towerRing(g.cx, g.cy, g.R, g.sides);
        for (int i = 0; i < g.sides; ++i) {
            const auto a = c[std::size_t(i)], b = c[std::size_t((i + 1) % g.sides)];
            Wall w;
            w.f.start = {a[0], a[1], 0};
            w.f.length = std::hypot(b[0] - a[0], b[1] - a[1]);
            w.f.along = {(b[0] - a[0]) / w.f.length, (b[1] - a[1]) / w.f.length, 0};
            w.f.out = {w.f.along[1], -w.f.along[0], 0};
            w.f.height = g.topZ;
            w.alongX = std::abs(w.f.along[0]) >= std::abs(w.f.along[1]);
            faces.push_back(w);
        }
        return faces;
    };
    // Bricks or blocks laid course by course along walls, bonded at outside corners.
    // A ruin's missing bricks or stones (slice 156): left out, a pocket cut where each was; more
    // of them higher up.
    std::vector<MeshSolid> pockets;
    std::uint32_t laidCount = 0;
    const auto missingHere = [&](double z, double tallest) {
        if (s.missing <= 0)
            return false;
        std::uint32_t h = (laidCount++ + 0x9E3779B9u) ^ (s.seed * 0x85EBCA6Bu);
        h ^= h >> 16, h *= 0x7FEB352Du, h ^= h >> 15, h *= 0x846CA68Bu, h ^= h >> 16;
        const double chance = 0.35 * s.missing / 100.0 * (0.25 + 0.75 * std::clamp(z / std::max(tallest, 1e-6), 0.0, 1.0));
        return (h & 0xFFFFFF) / double(0x1000000) < chance;
    };
    const auto layCourses = [&](const std::vector<Wall>& walls, bool vary, double ul, double uh, double jw,
                                std::uint32_t seed) {
        std::mt19937 rng(seed);
        std::uniform_real_distribution<double> lengths(0.6, 1.4);
        double tallest = 0;
        for (const Wall& wl : walls)
            tallest = std::max(tallest, wl.f.height);
        for (int course = 0;; ++course) {
            const double z0 = course * (uh + jw);
            if (z0 >= tallest - sm)
                break;
            for (const Wall& wl : walls) {
                const Face& f = wl.f;
                if (z0 >= f.height - sm)
                    continue;
                const double z1 = std::min(z0 + uh, f.height);
                // Outside corners bonded: walls along X run to the corners on even courses,
                // those along Y on odd ones; the other stops a joint short of them. At an
                // inside corner each runs to the corner.
                const bool full = wl.alongX == (course % 2 == 0);
                const double a0 = wl.convexStart && !full ? T + jw : 0.0;
                const double a1 = wl.convexEnd && !full ? f.length - T - jw : f.length;
                double a = a0 - (course % 2) * (ul + jw) / 2;
                while (a < a1) {
                    const double len = vary ? ul * lengths(rng) : ul;
                    const double b0 = std::max(a, a0), b1 = std::min(a + len, a1);
                    if (b1 - b0 >= sm) {
                        if (missingHere(z0, tallest))
                            pockets.push_back(wallBox(f, b0 + 0.01, b1 - 0.01, z0 + 0.01, z1 - 0.01, -0.4 * T, 1.0));
                        else
                            units.push_back(wallBox(f, b0, b1, z0, z1, -T, 0));
                    }
                    a += len + jw;
                }
            }
        }
    };
    // Blocks round a round tower, course by course (staggered).
    const auto roundCourses = [&](const TowerGeo& g, bool vary, double ul, double uh, double jw, std::uint32_t seed) {
        std::mt19937 rng(seed);
        std::uniform_real_distribution<double> v(0.7, 1.3);
        for (int course = 0;; ++course) {
            const double z0 = course * (uh + jw);
            if (z0 >= g.topZ - sm)
                break;
            const double z1 = std::min(z0 + uh, g.topZ);
            const int n = std::max(6, int(std::lround(2 * kPi * g.R / (ul + jw))));
            double a = (course % 2) * 0.5 * (2 * kPi / n);
            const double endA = a + 2 * kPi;
            while (a < endA - 1e-9) {
                const double step = std::min(2 * kPi / n * (vary ? v(rng) : 1.0), endA - a);
                const double half = std::max(g.R * std::tan(step / 2) - jw / 2, 0.0);
                if (half * 2 >= sm) {
                    const double mid = a + step / 2;
                    const V3 r{std::cos(mid), std::sin(mid), 0}, tg{-std::sin(mid), std::cos(mid), 0};
                    if (missingHere(z0, g.topZ))
                        pockets.push_back(prism({{g.R - 0.4 * T, -half}, {g.R + 1, -half}, {g.R + 1, half}, {g.R - 0.4 * T, half}},
                                                {g.cx, g.cy, z0 + 0.01}, {0, 0, z1 - z0 - 0.02}, r, tg));
                    else
                        units.push_back(prism({{g.R - T, -half}, {g.R, -half}, {g.R, half}, {g.R - T, half}},
                                              {g.cx, g.cy, z0}, {0, 0, z1 - z0}, r, tg));
                }
                a += step;
            }
        }
    };
    // A rough or fieldstone face's height (model mm out of the face) at (u along, v up): the
    // mortar set back, each stone domed and rough. `period`: a round tower's girth (the
    // stones meet round it), else 0.
    const auto stoneFace = [&](bool field, double ul, double uh, double jw, double relief, double recess, double length,
                               double height, std::uint32_t seed, double period) -> std::function<double(double, double)> {
        const double size = field ? ul : std::min(ul, uh);
        std::function<double(double, double)> inside;
        if (field) {
            // Irregular stones: the cells round points scattered a stone apart.
            const int cells = period > 0 ? std::max(3, int(std::lround(period / size))) : 0;
            const double su = period > 0 ? period / cells : size;
            inside = [=](double u, double v) {
                const double cu = u / su, cv = v / size;
                const int i0 = int(std::floor(cu)), j0 = int(std::floor(cv));
                double f1 = 1e9, f2 = 1e9;
                for (int j = j0 - 1; j <= j0 + 1; ++j)
                    for (int i = i0 - 1; i <= i0 + 1; ++i) {
                        const int im = cells > 0 ? ((i % cells) + cells) % cells : i;
                        const double px = i + 0.5 + 0.42 * noise2(im * 1.7, j * 1.3, seed),
                                     py = j + 0.5 + 0.42 * noise2(im * 1.1 + 9.0, j * 1.9, seed + 1);
                        const double d = std::hypot((cu - px) * su / size, (cv - py) * 1.15);
                        if (d < f1)
                            f2 = f1, f1 = d;
                        else if (d < f2)
                            f2 = d;
                    }
                return (f2 - f1) / 2 * size - jw / 2;
            };
        } else {
            // Courses of varying height; stones of varying length in each.
            std::vector<double> courses{0.0};
            std::mt19937 rng(seed);
            std::uniform_real_distribution<double> vary(0.0, 1.0);
            while (courses.back() < height)
                courses.push_back(courses.back() + uh * (0.7 + 0.6 * vary(rng)));
            std::vector<std::vector<double>> joints(courses.size());
            std::vector<double> turn(courses.size(), 0.0);  // round a tower: each course turned
            for (std::size_t c = 0; c + 1 < courses.size(); ++c) {
                double a = period > 0 ? 0.0 : -T - ul * vary(rng);
                joints[c].push_back(a);
                const double end = period > 0 ? period : length + T + ul;
                while (a < end) {
                    double next = a + ul * (0.55 + 0.9 * vary(rng));
                    if (period > 0 && end - next < 0.5 * ul)
                        next = end;  // the last stone meets the first
                    joints[c].push_back(next);
                    a = next;
                }
                if (period > 0)
                    turn[c] = period * vary(rng);
            }
            inside = [courses, joints, turn, jw, period](double u, double v) {
                const auto c = std::size_t(std::max<std::ptrdiff_t>(
                    0, std::upper_bound(courses.begin(), courses.end(), v) - courses.begin() - 1));
                if (c + 1 >= courses.size())
                    return -1.0;
                if (period > 0)
                    u = std::fmod(u + turn[c], period);
                const auto& js = joints[c];
                const auto b = std::upper_bound(js.begin(), js.end(), u);
                if (b == js.begin() || b == js.end())
                    return -1.0;
                const double u0 = *(b - 1), u1 = *b;
                return std::min({u - u0, u1 - u, v - courses[c], courses[c + 1] - v}) - jw / 2;
            };
        }
        const double ramp = 0.3 * size;
        return [=](double u, double v) {
            const double d = inside(u, v);
            if (d <= 0)
                return -recess;  // the mortar
            const double dome = std::sqrt(std::clamp(d / ramp, 0.0, 1.0));  // rounded at its edges
            const double rough = 0.5 * noise2(u / (0.18 * size), v / (0.18 * size), seed + 7) +
                                 0.25 * noise2(u / (0.07 * size), v / (0.07 * size), seed + 8);
            return -recess + (recess + relief) * dome * (0.8 + (field ? 0.25 : 0.45) * rough);
        };
    };
    // Quoins (slice 123 fix): squared corner stones at a face's outside corners, long and short
    // by turns (the next face's the other way), so a corner is stone all round, not the flat
    // end of the face's skin. Their face stands `q` out: as far as each skin runs past the corner,
    // so the one face's end meets the other's quoins flush.
    const auto quoined = [&](std::function<double(double, double)> base, double length, bool atStart, bool atEnd,
                             double uh, double jw, double q, double recess, double size) -> std::function<double(double, double)> {
        if (!atStart && !atEnd)
            return base;
        const double qh = uh;
        const double longer = std::min(1.7 * std::max(qh, 0.8 * size), 0.45 * length), shorter = std::min(qh * 0.95, 0.3 * length);
        const double ramp = 0.3 * std::min(qh, shorter);
        return [=](double u, double v) {
            const int n = int(std::floor(v / qh));
            const double vb = n * qh, vt = vb + qh;
            for (int side = 0; side < 2; ++side) {
                if (side == 0 ? !atStart : !atEnd)
                    continue;
                const double d = side == 0 ? u : length - u;  // from that corner, along the face (< 0: past it)
                const bool isLong = ((n + (side == 0 ? 1 : 0)) % 2 + 2) % 2 == 0;
                const double lq = isLong ? longer : shorter;
                if (d > lq + jw / 2)
                    continue;
                const double edge = std::min({v - vb, vt - v, lq - d}) - jw / 2;
                if (edge <= 0)
                    return -recess;  // the joints round it
                // Rock-faced like the rest, but smooth along the arris itself, where the two
                // faces' corner stones meet.
                const double blend = std::clamp(d / (0.3 * qh), 0.0, 1.0);
                const double rough = 0.5 * noise2(u / (0.18 * size), v / (0.18 * size), 31u) +
                                     0.25 * noise2(u / (0.07 * size), v / (0.07 * size), 37u);
                return -recess + (recess + q) * std::sqrt(std::clamp(edge / ramp, 0.0, 1.0)) * (1.0 + blend * 0.35 * rough);
            }
            return base(u, v);
        };
    };
    // A face's skin mitred at its outside corners (square ones): it keeps to its side of the
    // diagonal, the next face's skin to the other, so they meet stone to stone.
    // (Any angle, slice 137: on the line halving the corner, between this face's way out and the
    // other's; `outPrev`/`outNext` none: a square corner.)
    const auto mitred = [&](MeshSolid skin, const Face& f, bool atStart, bool atEnd, V3 outPrev = {0, 0, 0},
                            V3 outNext = {0, 0, 0}) {
        const V3 along{f.along[0], f.along[1], f.along[2]}, out{f.out[0], f.out[1], f.out[2]};
        const V3 start{f.start[0], f.start[1], f.start[2]};
        const bool given = dot(outPrev, outPrev) > 0.5 && dot(outNext, outNext) > 0.5;
        if (atStart)
            skin = meshkernel::trimmed(skin, start, given ? add(out, mul(outPrev, -1.0)) : add(out, along));
        if (atEnd)
            skin = meshkernel::trimmed(skin, add(start, mul(along, f.length)),
                                       given ? add(out, mul(outNext, -1.0)) : add(out, mul(along, -1.0)));
        return skin;
    };
    // How a material's faces are laid at this scale (with notes for the building's own).
    struct Laying {
        bool pattern = false;
        double jw = 0, recess = 0, relief = 0, step = 0;
    };
    const auto layingOf = [&](const BuildingSpec& m, std::vector<std::string>* notes) {
        Laying l;
        const double mul = m.unitLength * k, muh = m.unitHeight * k;
        l.pattern = !quick;
        switch (m.material) {
        case WallMaterial::Brick:
        case WallMaterial::Stone:
        case WallMaterial::ConcreteBlock:
            if (m.mortar) {
                l.jw = std::max(m.joint * k, sm);
                if (notes && m.joint * k < sm)
                    notes->push_back("Mortar joints widened to " + mm(l.jw) + " so they print.");
                l.recess = std::clamp(std::max(0.5 * l.jw, 0.5 * sm), 0.0, 0.2 * T);
            } else {
                l.jw = 0.5 * sm;
                l.recess = 0.5 * sm;
                if (notes)
                    notes->push_back("Laid without mortar: the joints are shown as fine lines.");
            }
            if (muh < 2.5 * sm || mul < 2.5 * sm) {
                l.pattern = false;
                if (notes) {
                    char buf[160];
                    std::snprintf(buf, sizeof buf, "The %s are too small to print at 1:%g (%.2f mm high): plain walls.",
                                  m.material == WallMaterial::Brick ? "bricks" : "blocks", m.scale, muh);
                    notes->push_back(buf);
                }
            }
            break;
        case WallMaterial::RoughStone:
        case WallMaterial::Fieldstone: {
            const double size = m.material == WallMaterial::Fieldstone ? mul : std::min(mul, muh);
            l.step = std::max(0.75 * sm, size / 12.0);
            l.jw = m.mortar ? std::max(m.joint * k, sm) : 0.6 * sm;
            if (m.mortar && l.jw < 1.6 * l.step) {
                l.jw = 1.6 * l.step;
                if (notes)
                    notes->push_back("Mortar joints widened to " + mm(l.jw) + " so they print.");
            }
            l.relief = std::clamp(0.14 * size, sm, 0.25 * T);
            l.recess = m.mortar ? std::clamp(0.4 * l.relief, 0.5 * sm, 0.15 * T) : 0.0;
            if (size < 4 * sm) {
                l.pattern = false;
                if (notes) {
                    char buf[160];
                    std::snprintf(buf, sizeof buf, "The stones are too small to print at 1:%g (%.2f mm): plain walls.",
                                  m.scale, size);
                    notes->push_back(buf);
                }
            }
            if (notes && l.pattern && !m.mortar)
                notes->push_back("Laid dry (no mortar): the stones touch, the joints shown as fine lines.");
            break;
        }
        case WallMaterial::Logs:
        case WallMaterial::Planks:
        case WallMaterial::Timbered:
        case WallMaterial::Rendered:
            break;
        }
        return l;
    };

    bool pattern = !quick;
    switch (s.material) {
    case WallMaterial::Brick:
    case WallMaterial::Stone:
    case WallMaterial::ConcreteBlock: {
        const Laying l = layingOf(s, &made.notes);
        pattern = l.pattern;
        if (!pattern) {
            for (auto& p : shells(0))
                parts.push_back(std::move(p));
            break;
        }
        for (auto& p : shells(l.recess))
            parts.push_back(meshkernel::faceted(p, std::max(25.0, 12 * ul)));
        layCourses(wallList, s.material == WallMaterial::Stone, ul, uh, l.jw, s.seed);
        if (s.shape == BuildingShape::Drawn && !units.empty()) {
            // Corners at any angle: the bricks run on past them, cut back to the walls.
            const MeshSolid laid = meshkernel::together(units);
            units = {meshkernel::intersected({laid, shells(0).front()})};
        }
        break;
    }
    case WallMaterial::RoughStone:
    case WallMaterial::Fieldstone: {
        // Stones standing out of the mortar, each domed and rough: the wall's face as a
        // height field, a skin over the plain shell.
        const bool field = s.material == WallMaterial::Fieldstone;
        const Laying l = layingOf(s, &made.notes);
        pattern = l.pattern;
        if (!pattern) {
            for (auto& p : shells(0))
                parts.push_back(std::move(p));
            break;
        }
        for (auto& p : shells(l.recess))
            parts.push_back(std::move(p));
        int wallNo = 0;
        for (const Wall& wl : wallList) {
            const Face& f = wl.f;
            const std::uint32_t seed = s.seed * 7919u + std::uint32_t(wallNo++) * 104729u;
            const double q = 0.9 * l.relief, e = 1.5 * l.relief + l.recess;
            parts.push_back(mitred(faceSkin(f, wl.convexStart ? e * wl.reachStart : 0.0, wl.convexEnd ? e * wl.reachEnd : 0.0, f.height,
                                            -std::min(0.5 * T, 2 * l.relief + l.recess), l.step,
                                            quoined(stoneFace(field, ul, uh, l.jw, l.relief, l.recess, f.length, f.height, seed, 0.0),
                                                    f.length, wl.convexStart, wl.convexEnd, uh, l.jw, q, l.recess, ul)),
                                   f, wl.convexStart, wl.convexEnd, wl.outPrev, wl.outNext));
        }
        break;
    }
    case WallMaterial::Logs: {
        const double d = T;
        if (d < 3 * sm) {
            pattern = false;
            made.notes.push_back("The logs are too small to print at this scale: plain walls.");
        }
        if (!pattern) {
            for (auto& p : shells(0))
                parts.push_back(std::move(p));
            break;
        }
        const double pitch = 0.85 * d, ext = 0.5 * d;
        const int sides = std::clamp(int(d / std::max(0.2, sm) * 2), 12, 32);
        std::vector<std::array<double, 2>> circle;
        for (int i = 0; i < sides; ++i) {
            const double t = 2 * kPi * i / sides;
            circle.push_back({d / 2 * std::cos(t), d / 2 * std::sin(t)});
        }
        double logTop = 0;
        for (int course = 0;; ++course) {
            bool any = false;
            // Front and back logs, then the sides' half a log higher.
            const double zf = d / 2 + course * pitch, zs = d / 2 + (course + 0.5) * pitch;
            // Walls along X take the lower logs, those along Y half a log higher; the logs
            // cross past outside corners, and meet the other wall's logs at inside ones.
            for (const Wall& wl : wallList) {
                const double z = wl.alongX ? zf : zs;
                if (z + d / 2 > H + 0.1 * d)
                    continue;
                any = true;
                const Face& f = wl.f;
                const double e0 = wl.convexStart ? ext : d / 2, e1 = wl.convexEnd ? ext : d / 2;
                const V3 along = f.along, out = f.out;
                const V3 a = add(add(f.start, mul(along, -e0)), add(mul(out, -d / 2), {0, 0, z}));
                parts.push_back(prism(circle, a, mul(along, f.length + e0 + e1), cross({0, 0, 1}, along), {0, 0, 1}));
                logTop = std::max(logTop, z + d / 2);
            }
            if (!any)
                break;
        }
        // The chinking between them, and up to the top log's middle.
        top = std::max(logTop - d / 2, d);
        for (auto& p : shells(0.2 * d))
            parts.push_back(std::move(p));
        top = logTop;
        break;
    }
    case WallMaterial::Timbered: {
        // Timber framed (slice 152): smooth plaster, oak timbers standing proud of it: each
        // storey's sole plate and wall plate, posts, a middle rail; braces or crosses; jambs, a
        // head and a sill round each opening; on a low plinth. Under a jetty, a bressumer and the
        // joists' ends.
        for (auto& p : shells(0))
            parts.push_back(std::move(p));
        const double tw = std::max(s.unitHeight * k, 2.5 * sm), tp = std::max({50.0 * k, 0.75 * sm, 0.3});
        if (!pattern)
            break;
        faceOut = tp;
        const double pt = 0.8 * tw, plinth = std::min(450.0 * k, 0.2 * storeyH);
        std::vector<MeshSolid> timbers;
        const auto bar = [&](const Face& f, double u0, double u1, double z0, double z1) {
            if (u1 - u0 > 1e-6 && z1 - z0 > 1e-6)
                timbers.push_back(wallBox(f, u0, u1, z0, z1, -0.05, tp));
        };
        // A straight timber from p to q (along, up) on the face, trimmed to the panel.
        const auto brace = [&](const Face& f, P2 p, P2 q, std::array<double, 4> panel) {
            const double l = std::hypot(q[0] - p[0], q[1] - p[1]);
            if (l < 2 * tw)
                return;
            const double h = 0.4 * tw, nx = -(q[1] - p[1]) / l * h, nz = (q[0] - p[0]) / l * h;
            std::vector<P2> quad{{p[0] - nx, p[1] - nz}, {q[0] - nx, q[1] - nz}, {q[0] + nx, q[1] + nz}, {p[0] + nx, p[1] + nz}};
            double area = 0;
            for (std::size_t i = 0; i < 4; ++i)
                area += quad[i][0] * quad[(i + 1) % 4][1] - quad[(i + 1) % 4][0] * quad[i][1];
            if (area < 0)
                std::reverse(quad.begin(), quad.end());
            timbers.push_back(meshkernel::intersected(
                {faceShape(f, quad, -0.05, tp), wallBox(f, panel[0], panel[1], panel[2], panel[3], -0.1, tp + 0.1)}));
        };
        const std::size_t outerN = rings.empty() ? 0 : rings[0].size();
        const std::vector<double> jets = rings.empty() ? std::vector<double>{} : jettyWalls(s, rings[0]);
        std::vector<Wall> below;
        for (int n = 0; n < nStoreys; ++n) {
            const std::vector<Wall> ws = wallsOf(s, jetty ? ringsAt(s, n) : rings);
            const double z0 = n * storeyH + (n == 0 ? plinth : 0.0), z1 = (n + 1) * storeyH;
            for (std::size_t i = 0; i < ws.size(); ++i) {
                const Wall& wl = ws[i];
                const Face& f = wl.f;
                const double L = f.length, e0 = wl.convexStart ? tp : 0.0, e1 = wl.convexEnd ? tp : 0.0;
                // Its openings in this storey: their spans along it (frame and all) and up it.
                // (A side wall's start moves with a jetty on the walls either side: along from
                // the storey's own start.)
                const double shift = (jetty && n > 0) ? dot(V3{wallList[i].f.start[0] - f.start[0], wallList[i].f.start[1] - f.start[1], 0}, f.along) : 0.0;
                std::vector<std::array<double, 4>> holesHere;  // u0, u1, b, top
                for (const BuildingOpening& raw : s.openings) {
                    if (raw.wall != int(i) || raw.kind == OpeningKind::Dormer)
                        continue;
                    const BuildingOpening o = keptIn(s, raw);
                    const double c = o.along * k + shift, w = o.width * k, b = o.bottom * k, h = o.height * k;
                    if (b + h <= z0 || b >= z1)
                        continue;
                    holesHere.push_back({c - w / 2, c + w / 2, b, b + h});
                }
                const auto clear = [&](double u0, double u1, double za, double zb) {
                    for (const auto& o : holesHere)
                        if (u1 > o[0] - tw && u0 < o[1] + tw && zb > o[2] - pt && za < o[3] + pt)
                            return false;
                    return true;
                };
                if (n == 0)
                    timbers.push_back(wallBox(f, -e0, L + e1, 0, plinth, -0.05, tp));  // the plinth
                bar(f, -e0, L + e1, z0, z0 + pt);  // sole plate
                bar(f, -e0, L + e1, z1 - pt, z1);  // wall plate
                // Posts, evenly; corner posts at its ends.
                const int m = std::max(1, int(std::lround(L / (s.timberSpacing * k))));
                std::vector<double> posts;
                for (int j = 0; j <= m; ++j)
                    posts.push_back(j * L / m);
                for (int j = 0; j <= m; ++j) {
                    const double u = posts[std::size_t(j)];
                    const double u0 = j == 0 ? -e0 : j == m ? L - tw : u - tw / 2, u1 = j == 0 ? tw : j == m ? L + e1 : u + tw / 2;
                    if (j == 0 || j == m || clear(u0, u1, z0, z1))
                        bar(f, u0, u1, z0, z1);
                }
                const double zm = z0 + 0.5 * (z1 - z0);
                bar(f, tw, L - tw, zm - pt / 2, zm + pt / 2);  // middle rail
                if (s.timberPattern == TimberPattern::Close) {
                    // Studs between the posts, as far apart as they're wide.
                    for (int j = 0; j < m; ++j) {
                        const double a = posts[std::size_t(j)] + tw / 2, b = posts[std::size_t(j + 1)] - tw / 2;
                        const int studs = int(std::floor((b - a) / (2 * tw)));
                        for (int q = 1; q < studs; ++q) {
                            const double u = a + (b - a) * q / studs;
                            if (clear(u - tw / 2, u + tw / 2, z0, z1))
                                bar(f, u - tw / 2, u + tw / 2, z0 + pt, z1 - pt);
                        }
                    }
                }
                for (int j = 0; j < m; ++j) {
                    const double a = posts[std::size_t(j)] + (j == 0 ? tw : tw / 2), b = posts[std::size_t(j + 1)] - (j + 1 == m ? tw : tw / 2);
                    if (b - a < 2 * tw)
                        continue;
                    if (s.timberPattern == TimberPattern::Braced && (j == 0 || j + 1 == m)) {
                        // From the corner post's head down to the middle rail at the next post.
                        const std::array<double, 4> panel{a, b, zm + pt / 2, z1 - pt};
                        if (clear(a, b, panel[2], panel[3]))
                            brace(f, j == 0 ? P2{a, z1 - pt} : P2{b, z1 - pt}, j == 0 ? P2{b, zm + pt / 2} : P2{a, zm + pt / 2}, panel);
                        if (j == 0 && m == 1 && clear(a, b, panel[2], panel[3]))
                            brace(f, P2{b, z1 - pt}, P2{a, zm + pt / 2}, panel);  // (one panel: both ends')
                    } else if (s.timberPattern == TimberPattern::Crossed) {
                        const std::array<double, 4> panel{a, b, z0 + pt, zm - pt / 2};
                        if (clear(a, b, panel[2], panel[3])) {
                            brace(f, P2{a, panel[2]}, P2{b, panel[3]}, panel);
                            brace(f, P2{a, panel[3]}, P2{b, panel[2]}, panel);
                        }
                    }
                }
                // Round each opening: jambs, a head; a window's sill.
                for (const auto& o : holesHere) {
                    bar(f, o[0] - tw, o[0], z0, z1);
                    bar(f, o[1], o[1] + tw, z0, z1);
                    if (o[3] + pt < z1 - pt + 1e-6)
                        bar(f, o[0] - tw, o[1] + tw, o[3], o[3] + pt);
                    if (o[2] - pt > z0 + pt - 1e-6)
                        bar(f, o[0] - tw, o[1] + tw, o[2] - pt, o[2]);
                }
                // Under a jetty: the bressumer along the floor's face, the joists' ends below it.
                if (jetty && n > 0 && i < outerN && jets[i] > 0.5 && i < below.size()) {
                    bar(f, -e0, L + e1, z0 - jettyFloor, z0);
                    const Face& fb = below[i].f;
                    const double jw = std::max(120.0 * k, 1.5 * sm), J = s.jetty * k;
                    const int nj = std::max(1, int(std::floor((fb.length - jw) / std::max(3 * jw, 450.0 * k))));
                    for (int q = 0; q <= nj; ++q) {
                        const double u = jw / 2 + (fb.length - jw) * q / nj;
                        timbers.push_back(wallBox(fb, u - jw / 2, u + jw / 2, z0 - jettyFloor - jw, z0 - jettyFloor + 0.01, -0.05, J));
                    }
                }
            }
            below = ws;
        }
        if (!timbers.empty())
            parts.push_back(meshkernel::merged(timbers));
        break;
    }
    case WallMaterial::Rendered: {
        // Plaster or render (slice 166): smooth walls; a plinth along the foot; stone quoins at the
        // outside corners, long and short in turn (each corner's two faces' in step, so they
        // interlock round it).
        for (auto& p : shells(0))
            parts.push_back(std::move(p));
        if (!pattern)
            break;
        const double tp = std::max({30.0 * k, 0.75 * sm, 0.3});
        faceOut = tp;
        const double plinth = std::min(450.0 * k, 0.15 * H), gap = std::max(s.joint * k, 0.6 * sm);
        const double qh = std::max(uh, 3 * sm), ql = std::max(ul, 2 * qh), qs = 0.5 * ql;
        std::vector<MeshSolid> dressing;
        for (const Wall& wl : wallList) {
            const Face& f = wl.f;
            const double e0 = wl.convexStart ? tp : 0.0, e1 = wl.convexEnd ? tp : 0.0;
            if (plinth >= 2 * sm)
                dressing.push_back(wallBox(f, -e0, f.length + e1, 0, plinth, -0.05, tp));
            if (!s.quoins || qh < 2.5 * sm || ql > 0.45 * f.length)
                continue;
            int n = 0;
            for (double z = plinth; z + qh <= H - 0.5 * qh; z += qh, ++n) {
                const double z0 = z + gap / 2, z1 = z + qh - gap / 2;
                // At its start the long stone on even courses; at its end on odd ones.
                if (wl.convexStart)
                    dressing.push_back(wallBox(f, -tp, (n % 2 == 0 ? ql : qs), z0, z1, -0.05, tp));
                if (wl.convexEnd)
                    dressing.push_back(wallBox(f, f.length - (n % 2 == 1 ? ql : qs), f.length + tp, z0, z1, -0.05, tp));
            }
        }
        if (!dressing.empty())
            parts.push_back(meshkernel::merged(dressing));
        break;
    }
    case WallMaterial::Planks: {
        for (auto& p : shells(0))
            parts.push_back(std::move(p));
        const double e = uh;
        // Each plank's lower edge stands out its full thickness; it tapers to almost
        // nothing at its top, under the next one's edge: the shadow line between them.
        const double thick = std::max(25.0 * k, sm), thin = std::min(0.15 * thick, 0.1);
        if (e < 2.5 * sm) {
            made.notes.push_back("The planks are too narrow to print at this scale: plain walls.");
            break;
        }
        if (!pattern)
            break;
        faceOut = thick;
        for (int course = 0;; ++course) {
            const double z0 = course * e;
            if (z0 >= H - sm)
                break;
            const double z1 = std::min(z0 + e, H);
            for (const Wall& wl : wallList) {
                const Face& f = wl.f;
                const V3 along{f.along[0], f.along[1], f.along[2]}, out{f.out[0], f.out[1], f.out[2]};
                // Its edge on: thick at the bottom, thin at the top; run along the wall,
                // past outside corners to meet the next wall's.
                const double e0 = wl.convexStart ? thick : 0.0, e1 = wl.convexEnd ? thick : 0.0;
                const V3 axisWay = cross(out, V3{0, 0, 1});  // the run's way (out x up)
                const double sign = dot(axisWay, along) > 0 ? 1.0 : -1.0;
                const V3 a = add(V3{f.start[0], f.start[1], 0}, mul(along, sign > 0 ? -e0 : f.length + e1));
                parts.push_back(prism({{0, z0}, {thick, z0}, {thin, z1}, {0, z1}}, a,
                                      mul(along, sign * (f.length + e0 + e1)), out, {0, 0, 1}));
            }
        }
        // Corner boards over the planks' ends, at the outside corners: on the face of the
        // wall that ends there, in from the corner and round it; and on the next one's.
        const double cb = std::max(100.0 * k, 2 * sm), ct = thick + std::max(5.0 * k, 0.5 * sm);
        for (std::size_t i = 0, base = 0; i < rings.size(); base += rings[i].size(), ++i) {
            const std::size_t n = rings[i].size();
            for (std::size_t j = 0; j < n; ++j) {
                const Wall& ends = wallList[base + j];
                const Wall& next = wallList[base + (j + 1) % n];
                if (!ends.convexEnd)
                    continue;
                parts.push_back(wallBox(ends.f, ends.f.length - cb, ends.f.length + ct, 0, H, 0, ct));
                parts.push_back(wallBox(next.f, -ct, cb, 0, H, 0, ct));
            }
        }
        break;
    }
    }
    // A playset's open walls (slice 130 fix): taken off the walls before the towers are joined
    // on, so a tower standing on one keeps its own face where the wall met it.
    MeshSolid awayCut;
    bool anyAway = false;
    if (playset) {
        std::vector<MeshSolid> away;
        for (std::size_t i = 0; i < wallList.size(); ++i)
            if (opened(i)) {
                const Wall& wl = wallList[i];
                const double a = wl.convexStart ? T : 0.0, b = wl.convexEnd ? wl.f.length - T : wl.f.length;
                away.push_back(wallBox(wl.f, a, b, -1.0, H + 1.0, -T - 0.01, faceOut + 3.0));
            }
        if (!away.empty()) {
            awayCut = meshkernel::merged(away);
            anyAway = true;
        }
    }
    const std::size_t wallParts = parts.size(), wallUnits = units.size();
    // The inside's floor, z0 to z1, `gap` in from the walls (and out to where a playset's open
    // walls were).
    const auto floorRegion = [&](double z0, double z1, double gap) {
        std::vector<Ring> in;
        for (const Ring& r : rings)
            in.push_back(offsetRing(r, T + gap));
        std::vector<MeshSolid> fl{regionOf(in, z0, z1)};
        for (std::size_t i = 0; i < wallList.size(); ++i)
            if (opened(i)) {
                const Wall& wl = wallList[i];
                const double a = wl.convexStart ? T + gap : gap, b = wl.convexEnd ? wl.f.length - T - gap : wl.f.length - gap;
                fl.push_back(wallBox(wl.f, a, b, z0, z1, -T - gap - 0.01, 0.0));
            }
        return fl.size() == 1 ? fl[0] : meshkernel::merged(fl);
    };
    // Towers, each in its own material (the building's unless it says), its unit sizes that
    // material's usual ones when it isn't the building's.
    for (std::size_t ti = 0; ti < towerGeo.size(); ++ti) {
        const TowerGeo& g = towerGeo[ti];
        BuildingSpec m = s;
        if (g.t->material && *g.t->material != s.material)
            m = defaults(*g.t->material, s);
        const Laying l = layingOf(m, nullptr);
        const double mul = m.unitLength * k, muh = m.unitHeight * k;
        const std::uint32_t seed = s.seed * 131u + std::uint32_t(ti) * 7907u;
        const bool laidUp = l.pattern && (m.material == WallMaterial::Brick || m.material == WallMaterial::Stone ||
                                           m.material == WallMaterial::ConcreteBlock);
        const bool skinned = l.pattern && (m.material == WallMaterial::RoughStone || m.material == WallMaterial::Fieldstone);
        parts.push_back(laidUp ? meshkernel::faceted(towerCore(g, l.recess), std::max(25.0, 12 * mul)) : towerCore(g, skinned ? l.recess : 0.0));
        if (laidUp) {
            if (g.round)
                roundCourses(g, m.material == WallMaterial::Stone, mul, muh, l.jw, seed);
            else
                layCourses(squareFaces(g), m.material == WallMaterial::Stone, mul, muh, l.jw, seed);
        } else if (skinned) {
            const bool field = m.material == WallMaterial::Fieldstone;
            const double back = -std::min(0.5 * g.wall, 2 * l.relief + l.recess);
            if (g.round) {
                const double girth = 2 * kPi * g.R;
                parts.push_back(roundSkin(g.cx, g.cy, g.R, g.topZ, back, l.step,
                                          stoneFace(field, mul, muh, l.jw, l.relief, l.recess, girth, g.topZ, seed, girth)));
            } else {
                int faceNo = 0;
                for (const Wall& w : squareFaces(g))
                    parts.push_back(mitred(faceSkin(w.f, 1.5 * l.relief + l.recess, 1.5 * l.relief + l.recess, g.topZ, back, l.step,
                                                    quoined(stoneFace(field, mul, muh, l.jw, l.relief, l.recess, w.f.length, g.topZ,
                                                                      seed + std::uint32_t(faceNo++) * 17u, 0.0),
                                                            w.f.length, true, true, muh, l.jw, 0.9 * l.relief, l.recess, mul)),
                                           w.f, true, true));
            }
        }
    }
    if (anyAway) {
        std::vector<MeshSolid> own(parts.begin(), parts.begin() + std::ptrdiff_t(wallParts));
        if (wallUnits > 0)
            own.push_back(meshkernel::together(std::vector<MeshSolid>(units.begin(), units.begin() + std::ptrdiff_t(wallUnits))));
        std::vector<MeshSolid> rest{meshkernel::subtracted(meshkernel::merged(own), {awayCut})};
        rest.insert(rest.end(), parts.begin() + std::ptrdiff_t(wallParts), parts.end());
        parts = std::move(rest);
        units.erase(units.begin(), units.begin() + std::ptrdiff_t(wallUnits));
    }
    if (!units.empty())
        parts.push_back(meshkernel::together(units));
    MeshSolid walls = meshkernel::merged(parts);

    // Doors and windows: cut through, then their frames (and a window's sill and bars, a
    // door's leaf) on the outside.
    std::vector<MeshSolid> holes, fittings;
    std::vector<MeshSolid> lateHoles, portcullises, drawbridges, pins;  // cut after the fittings (a slot, hinge holes); pieces
    const double fw = std::max(70.0 * k, 1.5 * sm), fp = std::max(30.0 * k, sm) + faceOut;
    const double inside = T;
    for (const BuildingOpening& raw : s.openings) {
        if (openWall(s, raw.wall) || raw.kind == OpeningKind::Dormer)
            continue;  // a playset's wall left off: nothing to put it in (it's kept, for if it's closed again); a dormer's on the roof
        const BuildingOpening o = keptIn(s, raw);
        const double w = o.width * k, b = o.bottom * k, h = o.height * k;
        const bool slit = o.kind == OpeningKind::ArrowSlit || o.kind == OpeningKind::CrossSlit;
        const double vd = o.voussoirs ? std::max((slit ? std::clamp(o.width, 100.0, 250.0) : std::clamp(0.28 * o.width, 250.0, 600.0)) * k, 3 * sm)
                                      : 0.0;
        // Where it is: a wall's face, or a tower's (slice 122). A tower is solid: an opening in
        // it is a recess as deep as its wall. On a round one the face is the chord plane behind
        // the opening's edges (out `ext` at its middle), and what stands proud is then cut to
        // the tower's curve.
        Face f;
        double c = 0, in = inside, ext = 0, extS = 0, top = H;
        const TowerGeo* tg = nullptr;
        if (onTower(o)) {
            const std::size_t ti = std::size_t(o.wall - kTowerWall);
            if (ti >= towerGeo.size())
                continue;
            tg = &towerGeo[ti];
            const TowerSpot ts = towerSpot(s, ti, o.along);
            f = ts.f;
            c = ts.c;
            in = tg->wall;
            top = tg->topZ;
            if (tg->round) {
                const auto sag = [&](double half) {
                    half = std::min(half, 0.95 * tg->R);
                    return tg->R - std::sqrt(tg->R * tg->R - half * half);
                };
                ext = sag(w / 2 + fw);
                extS = sag(w / 2 + fw + vd);  // the stones' outer ends: further round, further back
                for (int i = 0; i < 3; ++i)
                    f.start[std::size_t(i)] -= f.out[std::size_t(i)] * ext;
            }
        } else {
            f = face(s, o.wall);
            c = o.along * k;
            const double j = jettyAt(s, o.wall, b + h / 2);  // (on a jettied storey: out with it, slice 152)
            for (int i = 0; i < 3; ++i)
                f.start[std::size_t(i)] += f.out[std::size_t(i)] * j;
        }
        const double fi = 0.5 * in, fp2 = fp + ext;
        const double a0 = c - w / 2, a1 = c + w / 2;
        const double rise = archRise(o) * k, spring = b + h - rise;
        const auto shape = archOutline(o.arch, a0, a1, b, spring, rise);
        std::vector<MeshSolid> frames, sills, stones;
        // The stones' line: round the frame's outside (a slit has none: round the slit).
        std::vector<std::array<double, 2>> stoneLine;
        if (o.kind == OpeningKind::Gateway) {
            // A gateway (slice 124): a big arch through, no frame or door.
            stoneLine = archTop(o.arch, a0, a1, spring, rise);
            double D = 0;  // how far through to the far wall's outside, if it's tunnelled
            if (o.passage && !tg) {
                const V3 along{f.along[0], f.along[1], f.along[2]}, out{f.out[0], f.out[1], f.out[2]};
                const V3 P = add(V3{f.start[0], f.start[1], b + h / 2}, mul(along, c));
                double best = 1e300;
                for (const Wall& wl : wallList) {
                    const V3 go{wl.f.out[0], wl.f.out[1], wl.f.out[2]};
                    const double facing = -dot(out, go);
                    if (facing < 0.99)
                        continue;  // not facing back at it
                    const V3 rel{wl.f.start[0] - P[0], wl.f.start[1] - P[1], 0};
                    const double t = dot(rel, go) / facing;
                    if (t <= 1.5 * in || t >= best)
                        continue;
                    const V3 hit = add(P, mul(out, -t));
                    const double a = dot(V3{hit[0] - wl.f.start[0], hit[1] - wl.f.start[1], 0}, V3{wl.f.along[0], wl.f.along[1], 0});
                    if (a < -0.01 || a > wl.f.length + 0.01)
                        continue;
                    best = t;
                }
                if (best < 1e299)
                    D = best;
            }
            // Past both faces by half a wall: clear of rough stone's faces standing proud of them
            // (on the far wall's too, at the passage's end).
            const double clear = std::max(1.0, 0.5 * in) + fp2;
            holes.push_back(faceShape(f, shape, (D > 0 ? -D : -in) - clear, clear));
            if (D > 0) {
                // The passage's walls and vault, from this wall's inside to the far wall's.
                const double topOf = o.arch == ArchShape::Flat ? 0.0 : rise + in;
                std::vector<std::array<double, 2>> outer =
                    o.arch == ArchShape::Flat ? std::vector<std::array<double, 2>>{{a0 - in, b}, {a1 + in, b}, {a1 + in, b + h + in}, {a0 - in, b + h + in}}
                                              : archOutline(o.arch, a0 - in, a1 + in, b, spring, topOf);
                fittings.push_back(meshkernel::trimmed(
                    meshkernel::subtracted(faceShape(f, outer, -D + 0.5 * in, -0.5 * in), {faceShape(f, shape, -D - 1.0, fp2 + 1.0)}),
                    {0, 0, roofLevel}, {0, 0, -1}));
            }
            if (o.portcullis != Portcullis::None) {
                // A grid of bars, spiked at the foot, in a plane a third of the way into the wall.
                const double pb = std::max(80.0 * k, 2 * sm), gs = std::max(350.0 * k, 3 * pb), tip = 1.2 * pb;
                const double sd = -0.35 * in, lip = std::min(0.25 * in, std::max(100.0 * k, 2 * sm)), cl = 0.25;
                const auto grid = [&](double xl, double xr, double yb, double yt, bool rail) {
                    std::vector<MeshSolid> bars;
                    const int nv = std::max(2, int(std::lround((xr - xl) / gs)) + 1);
                    for (int i = 0; i < nv; ++i) {
                        const double x = xl + pb / 2 + i * (xr - xl - pb) / (nv - 1);
                        bars.push_back(faceShape(f, {{x - pb / 2, yb + tip}, {x, yb}, {x + pb / 2, yb + tip}, {x + pb / 2, yt}, {x - pb / 2, yt}},
                                                 sd - pb / 2, sd + pb / 2));
                    }
                    for (double y = yb + tip + gs * 0.6; y + pb / 2 < yt; y += gs)
                        bars.push_back(faceShape(f, {{xl, y - pb / 2}, {xr, y - pb / 2}, {xr, y + pb / 2}, {xl, y + pb / 2}}, sd - pb / 2, sd + pb / 2));
                    if (rail)
                        bars.push_back(faceShape(f, {{xl, yt - 1.5 * pb}, {xr, yt - 1.5 * pb}, {xr, yt}, {xl, yt}}, sd - pb / 2, sd + pb / 2));
                    return meshkernel::merged(bars);
                };
                const double crown = spring + rise;
                if (o.portcullis == Portcullis::Separate) {
                    // Its slot: up through the wall's top, a little wider and thicker than it.
                    lateHoles.push_back(faceShape(f, {{a0 - lip - cl, b - 1.0}, {a1 + lip + cl, b - 1.0}, {a1 + lip + cl, H + 1000.0}, {a0 - lip - cl, H + 1000.0}},
                                                  sd - pb / 2 - cl, sd + pb / 2 + cl));
                    portcullises.push_back(grid(a0 - lip, a1 + lip, b, std::min(H - sm, crown + lip + gs), true));
                } else {
                    // Fixed: held in the jambs and under the arch, raised or lowered.
                    std::vector<std::array<double, 2>> grown =
                        o.arch == ArchShape::Flat ? std::vector<std::array<double, 2>>{{a0 - lip, b}, {a1 + lip, b}, {a1 + lip, b + h + lip}, {a0 - lip, b + h + lip}}
                                                  : archOutline(o.arch, a0 - lip, a1 + lip, b, spring, rise + lip);
                    const double lift = o.portcullis == Portcullis::Raised ? std::max(0.0, crown - b - std::max(1.5 * gs, 0.25 * h)) : 0.0;
                    fittings.push_back(meshkernel::intersected({grid(a0 - lip, a1 + lip, b + lift, crown + lip + lift, false),
                                                                faceShape(f, grown, sd - pb, sd + pb)}));
                }
            }
            if (o.drawbridge != Drawbridge::None && !tg) {
                // A drawbridge (slice 125): planked, as long as the gateway's tall and a little
                // wider than it, hinged at its foot.
                const double ov = std::max(150.0 * k, 2 * sm);  // past the gateway's sides
                double x0 = a0 - ov, x1 = a1 + ov;
                const double L = h + ov;
                const double cl = 0.3;  // the hinge's clearances, for printing (mm)
                const double plank = std::max(250.0 * k, 4 * sm), gw = std::max(15.0 * k, sm);
                Chains chains = o.chains;
                if (o.drawbridge == Drawbridge::Separate && chains == Chains::Modelled) {
                    chains = Chains::Holes;
                    made.notes.push_back("Modelled chains need a fixed drawbridge: holes for real chain instead.");
                }
                const double eye = std::max(0.9, 0.75 * sm);       // a chain hole's radius (mm)
                const double inset = std::max(0.08 * (x1 - x0), 3 * eye);
                const double anchor = std::min(H - 3 * eye - sm, b + L + 0.12 * h);  // the chains' holes up the wall
                if (o.drawbridge == Drawbridge::Separate) {
                    // Its hinge: a knuckle along its near edge between two on the wall, each side.
                    const double hole = o.hinge == Hinge::FilamentPin ? 1.75 + 0.35 : 2.4 + 0.4;  // diameter (mm)
                    const double rk = std::max({o.hinge == Hinge::SnapPegs ? 2.4 : hole / 2 + 1.2, 100.0 * k, 1.5 * sm});
                    const double t = 2 * rk;            // as thick as its knuckle: it swings clear of the wall
                    const double ax = rk + cl;          // the hinge's line, out from the wall's face
                    const double kw = std::max(3 * rk, 150.0 * k);
                    // Clear of towers either side (a gatehouse's): where one stands in its way
                    // along the wall's foot, the bridge stops short of it and the pin goes into
                    // the tower, which holds it as the wall's knuckle would.
                    {
                        const V3 along{f.along[0], f.along[1], 0}, out{f.out[0], f.out[1], 0};
                        const double oA = -0.3 * in, oB = ax + rk + cl;
                        for (const TowerGeo& g2 : towerGeo) {
                            const V3 rel{g2.cx - f.start[0], g2.cy - f.start[1], 0};
                            const double ta = dot(rel, along), to = dot(rel, out);
                            const double d = to < oA ? oA - to : to > oB ? to - oB : 0.0;
                            if (d >= g2.R)
                                continue;
                            const double half = g2.round ? std::sqrt(g2.R * g2.R - d * d) : g2.R;
                            if (ta + half <= c)
                                x0 = std::max(x0, ta + half + cl);
                            else if (ta - half >= c)
                                x1 = std::min(x1, ta - half - cl);
                        }
                        x0 = std::min(x0, a0);  // never narrower than the gateway
                        x1 = std::max(x1, a1);
                    }
                    std::vector<MeshSolid> bridge{wallBox(f, x0, x1, 0, t, ax, ax + L), rod(f, x0, x1, rk, ax, rk)};
                    std::vector<MeshSolid> cuts;
                    for (double x = x0 + plank; x < x1 - plank / 2; x += plank)
                        cuts.push_back(wallBox(f, x - gw / 2, x + gw / 2, t - std::min(0.3 * t, std::max(sm, 20.0 * k)), t + 1, ax + rk + cl, ax + L + 1));
                    // The wall's knuckles: on brackets into the jambs.
                    for (const auto& [k0, k1] : {std::pair{x0 - cl - kw, x0 - cl}, std::pair{x1 + cl, x1 + cl + kw}}) {
                        fittings.push_back(wallBox(f, k0, k1, 0, 2 * rk, -0.3 * in, ax));
                        fittings.push_back(rod(f, k0, k1, rk, ax, rk));
                    }
                    if (o.hinge == Hinge::SnapPegs) {
                        // Pegs on the bridge's ends drop into the wall's knuckles from above: each
                        // socket a slot open at the top, funnelled in, then a little narrower than the
                        // peg just above its round hole, so the peg clicks past and stays (the knuckle's
                        // sides give 0.15 mm each), and turns in the hole.
                        const double pr = 1.2, depth = 0.6 * kw;
                        const double throat = 2 * pr - 0.3, mouth = 2 * pr + 0.5, catchUp = rk + pr + 0.6;
                        bridge.push_back(rod(f, x0 - cl - depth, x0 + 0.01, rk, ax, pr));
                        bridge.push_back(rod(f, x1 - 0.01, x1 + cl + depth, rk, ax, pr));
                        const V3 along{f.along[0], f.along[1], f.along[2]}, outV{f.out[0], f.out[1], f.out[2]};
                        const V3 start{f.start[0], f.start[1], f.start[2]};
                        std::vector<std::array<double, 2>> slot{{rk, ax - throat / 2}, {rk, ax + throat / 2},
                                                                {catchUp, ax + throat / 2}, {2 * rk + 1.0, ax + mouth / 2},
                                                                {2 * rk + 1.0, ax - mouth / 2}, {catchUp, ax - throat / 2}};
                        double area = 0;
                        for (std::size_t i = 0; i < slot.size(); ++i)
                            area += slot[i][0] * slot[(i + 1) % slot.size()][1] - slot[(i + 1) % slot.size()][0] * slot[i][1];
                        if (area < 0)
                            std::reverse(slot.begin(), slot.end());
                        for (const auto& [s0, s1] : {std::pair{x0 - cl - depth - 0.4, x0 - cl + 0.01}, std::pair{x1 + cl - 0.01, x1 + cl + depth + 0.4}}) {
                            lateHoles.push_back(rod(f, s0, s1, rk, ax, pr + 0.15));
                            // u = up, v = out: up x out = along.
                            lateHoles.push_back(prism(slot, add(start, mul(along, s0)), mul(along, s1 - s0), {0, 0, 1}, outV));
                        }
                    } else {
                        // A hole right through, for the pin.
                        const MeshSolid through = rod(f, x0 - cl - kw - 1, x1 + cl + kw + 1, rk, ax, hole / 2);
                        cuts.push_back(through);
                        lateHoles.push_back(through);
                        if (o.hinge == Hinge::PrintedPin) {
                            const double pin = 2.4 / 2, head = std::max(2.0 * pin, rk * 0.8);
                            pins.push_back(meshkernel::merged({rod(f, x0 - cl - kw + 0.2, x1 + cl + kw + 0.6, rk, ax, pin),
                                                               rod(f, x1 + cl + kw + 0.6, x1 + cl + kw + 1.6, rk, ax, head)}));
                        }
                    }
                    if (chains != Chains::None) {
                        for (double x : {x0 + inset, x1 - inset}) {
                            const V3 at = add(V3{f.start[0], f.start[1], 0}, add(mul(V3{f.along[0], f.along[1], 0}, x),
                                                                                 mul(V3{f.out[0], f.out[1], 0}, ax + L - inset)));
                            cuts.push_back(column(at[0], at[1], eye, 0, -1.0, t + 1.0));
                        }
                    }
                    MeshSolid piece = meshkernel::merged(bridge);
                    if (!cuts.empty())
                        piece = meshkernel::subtracted(piece, {meshkernel::together(cuts)});
                    drawbridges.push_back(piece);
                } else {
                    // Fixed: held into the gateway's foot or against the wall's face.
                    const double t = std::max(200.0 * k, 2 * sm);
                    const bool down = o.drawbridge == Drawbridge::Down;
                    MeshSolid slab = down ? wallBox(f, x0, x1, 0, t, -0.3 * in, L) : wallBox(f, x0, x1, 0, L, -std::min(0.2 * in, 1.0), t);
                    std::vector<MeshSolid> cuts;
                    for (double x = x0 + plank; x < x1 - plank / 2; x += plank)
                        cuts.push_back(down ? wallBox(f, x - gw / 2, x + gw / 2, t - std::min(0.3 * t, std::max(sm, 20.0 * k)), t + 1, 0, L + 1)
                                            : wallBox(f, x - gw / 2, x + gw / 2, -1, L + 1, t - std::min(0.3 * t, std::max(sm, 20.0 * k)), t + 1));
                    if (chains == Chains::Holes)
                        for (double x : {x0 + inset, x1 - inset}) {
                            if (down) {
                                const V3 at = add(V3{f.start[0], f.start[1], 0}, add(mul(V3{f.along[0], f.along[1], 0}, x),
                                                                                     mul(V3{f.out[0], f.out[1], 0}, L - inset)));
                                cuts.push_back(column(at[0], at[1], eye, 0, -1.0, t + 1.0));
                            } else {
                                cuts.push_back(faceShape(f, {{x - eye, L - inset - eye}, {x + eye, L - inset - eye}, {x + eye, L - inset + eye}, {x - eye, L - inset + eye}},
                                                         -1.0, t + 1.0));
                            }
                        }
                    slab = cuts.empty() ? slab : meshkernel::subtracted(slab, {meshkernel::together(cuts)});
                    fittings.push_back(slab);
                    if (chains == Chains::Modelled) {
                        const double d = std::max(sm, 0.6);
                        for (double x : {x0 + inset, x1 - inset}) {
                            const V3 along{f.along[0], f.along[1], 0}, out{f.out[0], f.out[1], 0};
                            const V3 base{f.start[0], f.start[1], 0};
                            const V3 from = add(add(base, mul(along, x)), add(mul(out, -d), V3{0, 0, anchor}));
                            const V3 to = down ? add(add(base, mul(along, x)), add(mul(out, L - inset), V3{0, 0, t}))
                                               : add(add(base, mul(along, x)), add(mul(out, t), V3{0, 0, L - inset}));
                            fittings.push_back(chain(from, to, d));
                        }
                    }
                }
                if (chains == Chains::Holes)
                    for (double x : {x0 + inset, x1 - inset})
                        lateHoles.push_back(faceShape(f, {{x - eye, anchor - eye}, {x + eye, anchor - eye}, {x + eye, anchor + eye}, {x - eye, anchor + eye}},
                                                      -in - 1.0, fp2 + 1.0));
            }
        } else if (slit) {
            // Narrow outside; inside, a wide embrasure (splayed in a step) to shoot from. Not in
            // a tower: it's solid, so the slit is a recess.
            const bool solidTower = tg && !tg->t->hollow;  // a hollow one's slit opens out inside, as a wall's
            const double cut = solidTower ? -in - 1.0 : -0.4 * in;
            holes.push_back(faceShape(f, shape, cut - 0.01, fp2 + 1.0));
            double arm = 0;
            if (o.kind == OpeningKind::CrossSlit) {
                arm = std::min(0.45 * h, std::max(4 * w, 450.0 * k));
                const double z = b + 0.62 * (h - rise);
                holes.push_back(faceShape(f, {{c - arm / 2, z - w / 2}, {c + arm / 2, z - w / 2}, {c + arm / 2, z + w / 2}, {c - arm / 2, z + w / 2}},
                                          cut - 0.01, fp2 + 1.0));
            }
            if (!solidTower) {
                const double W = std::max({3 * w, arm + w, 500.0 * k});
                BuildingOpening wide = o;
                wide.width = W * s.scale;
                const double er = archRise(wide) * k;
                const double eb = std::max(0.0, b - 0.1 * h);
                holes.push_back(faceShape(f, archOutline(o.arch, c - W / 2, c + W / 2, eb, b + h - er + 0.05 * h, er), -in - 1.0, cut));
            }
            stoneLine = archTop(o.arch, a0, a1, spring, rise);
        } else if (o.kind == OpeningKind::ShopFront) {
            // A shop front (slice 166): the opening from the ground; pilasters either side and a
            // fascia over it (its sign board, a raised panel on it, a cornice on top), standing
            // proud of the wall; inside the opening, a stall riser under a stall board, then the
            // glass divided by mullions and a transom, set back.
            holes.push_back(faceShape(f, shape, -in - 1.0, fp2 + 1.0));
            const double pw = std::max(150.0 * k, 2 * sm), out = fp2 + std::max(40.0 * k, sm);
            const double fasciaTop = std::min(top - sm, b + h + std::clamp(0.18 * h, 3 * sm, 600.0 * k));
            const double ch = std::max(40.0 * k, sm);
            for (const double x : {a0 - pw, a1})
                frames.push_back(wallBox(f, x, x + pw, 0, fasciaTop, -0.01, out));
            frames.push_back(wallBox(f, a0 - pw, a1 + pw, b + h, fasciaTop, -0.01, out));
            if (fasciaTop + ch <= top + 1e-6)
                frames.push_back(wallBox(f, a0 - pw - ch, a1 + pw + ch, fasciaTop, fasciaTop + ch, -0.01, out + ch));
            const double fasciaH = fasciaTop - (b + h);
            if (fasciaH > 5 * sm)
                frames.push_back(wallBox(f, a0 + 0.3 * pw, a1 - 0.3 * pw, b + h + 0.22 * fasciaH, fasciaTop - 0.22 * fasciaH,
                                         out - 0.01, out + std::max(12.0 * k, 0.5 * sm)));
            const double back = std::min(0.3 * in, 60.0 * k), riser = std::clamp(0.22 * h, 3 * sm, 700.0 * k);
            const double bar = std::max(40.0 * k, sm), sb = std::max(40.0 * k, sm);
            fittings.push_back(wallBox(f, a0, a1, b, b + riser, -0.5 * in, -back));
            sills.push_back(wallBox(f, a0, a1, b + riser, b + riser + sb, -0.5 * in, std::max(0.0, fp2 - 0.01)));
            const double g0 = -back - bar, g1 = -back;
            const double glass0 = b + riser + sb, glass1 = b + h;
            for (const double x : {a0, a1 - bar})  // the frame round the glass
                fittings.push_back(wallBox(f, x, x + bar, glass0, glass1, g0, g1));
            fittings.push_back(wallBox(f, a0, a1, glass1 - bar, glass1, g0, g1));
            const int panes = std::max(2, int(std::lround(w / std::max(900.0 * k, 6 * bar))));
            for (int i = 1; i < panes; ++i) {
                const double x = a0 + w * i / panes;
                fittings.push_back(wallBox(f, x - bar / 2, x + bar / 2, glass0, glass1, g0, g1));
            }
            const double tz = glass0 + 0.75 * (glass1 - glass0);  // the transom: small lights over the big panes
            fittings.push_back(wallBox(f, a0, a1, tz - bar / 2, tz + bar / 2, g0, g1));
        } else {
            holes.push_back(faceShape(f, shape, -in - 1.0, fp2 + 1.0));
            // The frame: the opening's shape grown by the frame's width, less the opening.
            const double fb = o.kind == OpeningKind::Door ? b : b - fw;
            const double gr = o.arch == ArchShape::Flat ? 0.0 : rise + fw;
            auto outline = archOutline(o.arch, a0 - fw, a1 + fw, fb, spring, gr);
            stoneLine = archTop(o.arch, a0 - fw, a1 + fw, spring, gr);
            if (o.arch == ArchShape::Flat) {
                for (auto& q : stoneLine)
                    q[1] = b + h + fw;
                outline = {{a0 - fw, fb}, {a1 + fw, fb}, {a1 + fw, b + h + fw}, {a0 - fw, b + h + fw}};
            }
            const bool bare = o.kind == OpeningKind::Window && o.fit == WindowFit::Opening;
            if (bare) {
                stoneLine = archTop(o.arch, a0, a1, spring, rise);  // the stones straight round the hole
                if (o.arch == ArchShape::Flat)
                    for (auto& q : stoneLine)
                        q[1] = b + h;
            } else {
                frames.push_back(meshkernel::subtracted(faceShape(f, outline, -fi, fp2), {faceShape(f, shape, -fi - 1.0, fp2 + 1.0)}));
            }
            if (bare) {
                // nothing more: a plain hole
            } else if (o.kind == OpeningKind::Window) {
                const double sillH = std::max(50.0 * k, sm), sillOut = fp2 + std::max(50.0 * k, sm);
                const double se = std::max(40.0 * k, sm);
                sills.push_back(wallBox(f, a0 - fw - se, a1 + fw + se, b - fw - sillH, b - fw + 0.01, -fi, sillOut));
                const double bar = 30.0 * k;
                if (bar >= sm && o.fit == WindowFit::FrameAndBars) {
                    const double g0 = -std::min(0.5 * in, 80.0 * k) - bar, g1 = g0 + bar;
                    fittings.push_back(wallBox(f, c - bar / 2, c + bar / 2, b, b + h, g0, g1));
                    const double z = std::min(b + h / 2, spring);
                    fittings.push_back(wallBox(f, a0, a1, z - bar / 2, z + bar / 2, g0, g1));
                }
            } else if (o.kind == OpeningKind::LoadingDoor) {
                // A loading door (slice 166): two planked leaves, ledges across each, and a hoist beam
                // out over it, a block hanging from its end.
                const double inset = std::min(50.0 * k, 0.3 * in), leaf = std::min(std::max(40.0 * k, 2 * sm), in - inset);
                const double split = std::max(sm, 10.0 * k) / 2;
                fittings.push_back(wallBox(f, a0, c - split, b, b + h, -inset - leaf, -inset));
                fittings.push_back(wallBox(f, c + split, a1, b, b + h, -inset - leaf, -inset));
                const double lh = std::max(100.0 * k, 1.5 * sm), lp = std::max(25.0 * k, 0.5 * sm), lm = std::max(60.0 * k, sm);
                for (const double z : {b + 0.15 * h, b + 0.5 * h, b + 0.85 * h})
                    for (const auto& [u0, u1] : {std::pair{a0 + lm, c - split - lm}, std::pair{c + split + lm, a1 - lm}})
                        if (u1 - u0 > lh)
                            fittings.push_back(wallBox(f, u0, u1, z - lh / 2, z + lh / 2, -inset - 0.01, -inset + lp));
                const double bw = std::max(150.0 * k, 2 * sm), bh = std::max(200.0 * k, 2 * sm), reach = std::max(1000.0 * k, 4 * bw);
                const double z0 = b + h + fw + std::max(150.0 * k, sm);
                if (z0 + bh <= top - sm) {
                    fittings.push_back(wallBox(f, c - bw / 2, c + bw / 2, z0, z0 + bh, -0.5 * in, fp2 + reach));
                    const double blk = std::max(120.0 * k, 1.5 * sm);
                    fittings.push_back(wallBox(f, c - blk / 2, c + blk / 2, z0 - 2.2 * blk, z0 + 0.01,
                                               fp2 + reach - 1.6 * bw, fp2 + reach - 1.6 * bw + blk));
                } else {
                    made.notes.push_back("A loading door's hoist beam needs room over it, under the eaves: none there.");
                }
            } else {
                const double inset = std::min(50.0 * k, 0.3 * in), leaf = std::min(std::max(40.0 * k, 2 * sm), in - inset);
                fittings.push_back(faceShape(f, shape, -inset - leaf, -inset));
            }
        }
        const double proud = fp + std::max(20.0 * k, 0.5 * sm);
        if (o.voussoirs) {
            const double gap = std::max(s.mortar ? s.joint * k : 0.0, sm);
            const double keyProud = proud + std::max(20.0 * k, 0.5 * sm);
            voussoirs(stones, f, stoneLine, o.arch == ArchShape::Flat, vd, gap, -fi - (extS - ext), proud + ext, keyProud + ext);
        }
        // Onto the tower's curve: each part cut to its reach out from it.
        const auto curved = [&](MeshSolid m, double reach) {
            if (!tg || !tg->round)
                return m;
            return meshkernel::intersected({m, column(tg->cx, tg->cy, tg->R + reach, 0, -1.0, tg->topZ + 1000.0)});
        };
        for (MeshSolid& m : frames)
            fittings.push_back(curved(std::move(m), fp));
        for (MeshSolid& m : sills)
            fittings.push_back(curved(std::move(m), fp + std::max(50.0 * k, sm)));
        if (!stones.empty())
            fittings.push_back(curved(meshkernel::trimmed(meshkernel::merged(stones), {0, 0, top}, {0, 0, -1}),
                                      proud + std::max(20.0 * k, 0.5 * sm)));
    }
    // Crenels: notches along the parapets' tops, merlons at the corners.
    {
        const double mw = s.merlonWidth * k, cw = s.crenelWidth * k;
        const double reach = (s.solid ? 2 * T : T) + 2.0;  // through the wall and anything on its face
        const auto notch = [&](std::vector<MeshSolid>& into, const Face& f, double wallTop, double depth) {
            const double cd = std::min(0.5 * depth, std::max(0.45 * depth, 3 * sm));
            const int n = int(std::floor((f.length - mw) / (mw + cw)));
            if (n < 1)
                return;
            const double gap = (f.length - (n + 1) * mw) / n;  // the crenels stretched to fit
            for (int i = 0; i < n; ++i) {
                const double a0 = mw + i * (mw + gap);
                into.push_back(wallBox(f, a0, a0 + gap, wallTop - cd, wallTop + 1.0, -reach, reach));
            }
        };
        if (s.battlements && mw >= sm && cw >= sm) {
            std::vector<MeshSolid> wallNotches;
            for (const Wall& wl : wallList)
                notch(wallNotches, wl.f, H, ph);
            // Not into the towers standing on the walls (slice 118 fix): the notches stop at them.
            if (!wallNotches.empty()) {
                MeshSolid cut = meshkernel::merged(wallNotches);  // (a solid wall's from both faces overlap: a true union)
                if (!towerGeo.empty()) {
                    std::vector<MeshSolid> towers;
                    for (const TowerGeo& g : towerGeo)
                        towers.push_back(column(g.cx, g.cy, g.R + std::max(0.3 * T, sm), g.sides, -1.0, g.topZ + 1000.0));
                    cut = meshkernel::subtracted(cut, {meshkernel::merged(towers)});
                }
                holes.push_back(cut);
            }
        }
        for (const TowerGeo& g : towerGeo) {
            if (g.t->top != TowerTop::Battlements)
                continue;
            const double depth = g.topZ - g.walk;
            const double cd = std::min(0.5 * depth, std::max(0.45 * depth, 3 * sm));
            if (g.round) {
                const int n = std::max(4, int(std::lround(2 * kPi * g.R / (mw + cw))));
                const double half = std::min(kPi * g.R / n * cw / (mw + cw), 0.45 * g.R);
                for (int i = 0; i < n; ++i) {
                    const double a = 2 * kPi * (i + 0.5) / n;
                    const V3 r{std::cos(a), std::sin(a), 0}, tg{-std::sin(a), std::cos(a), 0};
                    holes.push_back(prism({{g.R - g.wall - 1.0, -half}, {g.R + 2.0, -half}, {g.R + 2.0, half}, {g.R - g.wall - 1.0, half}},
                                          {g.cx, g.cy, g.topZ - cd}, {0, 0, cd + 1.0}, r, tg));
                }
            } else {
                for (const Wall& w : squareFaces(g))
                    notch(holes, w.f, g.topZ, depth);
            }
        }
    }
    // A playset (slice 128): the outside walls facing the back (+Y) taken away (below, after
    // everything's cut), floors at each storey sliding in from behind onto ledges along the
    // walls left (stepped under, to print).
    std::vector<double> storeys;
    if (playset) {
        const double st = std::max(s.storey * k, 6 * bft);
        for (double z = st; z < roofLevel - 0.5 * st; z += st)
            storeys.push_back(z);
        std::vector<MeshSolid> ledges;
        for (std::size_t i = 0; i < wallList.size(); ++i) {
            if (opened(i))
                continue;
            const Wall& wl = wallList[i];
            const double a = wl.convexStart ? T : -T, b = wl.convexEnd ? wl.f.length - T : wl.f.length + T;
            for (double z : storeys) {
                const double zt = z - bft;
                ledges.push_back(wallBox(wl.f, a, b, zt - 0.5 * blw, zt, -T - blw, -T + 0.05));
                ledges.push_back(wallBox(wl.f, a, b, zt - blw, zt - 0.5 * blw + 0.01, -T - 0.5 * blw, -T + 0.05));
            }
        }
        if (!ledges.empty())
            walls = meshkernel::merged({walls, meshkernel::merged(ledges)});
    }
    // Porches (slice 153): over a door, a hood on brackets, or a gabled porch on two posts.
    for (const BuildingOpening& raw : s.openings) {
        if (raw.kind != OpeningKind::Door || raw.porch == PorchKind::None || onTower(raw) || openWall(s, raw.wall))
            continue;
        const BuildingOpening o = keptIn(s, raw);
        const Face f = face(s, o.wall);
        const V3 along{f.along[0], f.along[1], 0}, out{f.out[0], f.out[1], 0}, start{f.start[0], f.start[1], f.start[2]};
        const double c = o.along * k, w = o.width * k, b = o.bottom * k, h = o.height * k;
        const double e = std::max(120.0 * k, 1.5 * sm), post = std::max(150.0 * k, 2 * sm), front = faceOut;
        if (o.porch == PorchKind::Hood) {
            // A lean-to hood, sloping down from the wall, on two brackets.
            const double pw = w + 2 * std::max(300.0 * k, 3 * sm), pd = std::max(700.0 * k, 4 * sm) + front;
            const double drop = std::tan(25.0 * kPi / 180.0), zb = b + h + std::max(450.0 * k, 3 * sm), zf = zb - pd * drop;
            fittings.push_back(solidPrism({{-0.1, zb}, {pd, zf}, {pd, zf + e}, {-0.1, zb + e}}, add(start, mul(along, c - pw / 2)),
                                          mul(along, pw), out, {0, 0, 1}));
            for (const double a : {c - pw / 2 + 0.6 * post, c + pw / 2 - 0.6 * post}) {
                const double reach = 0.85 * pd;
                fittings.push_back(solidPrism({{-0.1, zb - 0.7 * pd}, {-0.1, zb + 0.01}, {reach, zb - reach * drop + 0.01}},
                                              add(start, mul(along, a - post / 2)), mul(along, post), out, {0, 0, 1}));
            }
        } else {
            // A gabled porch: two posts at its front, a tie beam and plates on them, a gable roof
            // (no steeper than 35°) running back to the wall.
            const double pw = w + 2 * std::max(500.0 * k, 4 * sm), pd = std::max(1400.0 * k, 6 * sm) + front;
            const double ze = b + h + std::max(200.0 * k, 2 * sm), ov = std::max(150.0 * k, sm);
            // (shallower, down to 15°, to keep its ridge under the roof's eaves)
            const double room = (std::min(roofLevel, jettied(s) ? storeyH - jettyFloor : roofLevel) - 0.2 - ze - e) / (pw / 2 + ov);
            const double tp = std::clamp(room, std::tan(15.0 * kPi / 180.0), std::tan(std::min(s.pitch, 35.0) * kPi / 180.0));
            for (const double a : {c - pw / 2 + post / 2, c + pw / 2 - post / 2}) {
                fittings.push_back(wallBox(f, a - post / 2, a + post / 2, 0, ze, pd - post, pd));
                fittings.push_back(wallBox(f, a - post / 2, a + post / 2, ze - post, ze, -0.1, pd));
            }
            fittings.push_back(wallBox(f, c - pw / 2, c + pw / 2, ze - post, ze, pd - post, pd));
            fittings.push_back(solidPrism({{c - pw / 2 - ov, ze}, {c + pw / 2 + ov, ze}, {c + pw / 2 + ov, ze + e},
                                           {c, ze + e + (pw / 2 + ov) * tp}, {c - pw / 2 - ov, ze + e}},
                                          add(start, mul(out, pd + ov)), mul(out, -(pd + ov + 0.1)), along, {0, 0, 1}));
        }
    }
    // A ruin's shell holes (slice 156): a rough ball blasted into a wall, some right through;
    // its missing bricks' pockets.
    struct Blast {
        V3 at;
        double r;
    };
    std::vector<Blast> blasts;
    if (s.shellHoles > 0 && !wallList.empty()) {
        // (on the walls or the towers, by how much of each there is)
        std::mt19937 rng(s.seed * 2654435761u + 17u);
        std::uniform_real_distribution<double> u01(0.0, 1.0);
        double wallRun = 0, towerRun = 0;
        for (const Wall& wl : wallList)
            wallRun += wl.f.length;
        for (const TowerGeo& g : towerGeo)
            towerRun += g.round ? 2 * kPi * g.R : 2 * g.sides * g.R * std::tan(kPi / g.sides);
        for (int i = 0; i < s.shellHoles; ++i) {
            const double r = std::max(350.0 * k + 450.0 * k * u01(rng), 3 * sm);
            const std::uint32_t seed = std::uint32_t(rng());
            V3 at{};
            if (!towerGeo.empty() && u01(rng) * (wallRun + towerRun) >= wallRun) {
                const TowerGeo& g = towerGeo[std::size_t(rng() % towerGeo.size())];
                const double wall = g.wall > 0 ? g.wall : T;
                const bool through = u01(rng) < 0.5 && r > 0.7 * wall;
                const double ang = 2 * kPi * u01(rng), d = through ? g.R - wall / 2 : g.R + 0.45 * r;
                const double z = std::clamp(g.topZ * (0.2 + 0.65 * u01(rng)), r, std::max(r, g.topZ - 0.5 * r));
                if (g.round)
                    at = {g.cx + d * std::cos(ang), g.cy + d * std::sin(ang), z};
                else {
                    const int side = int(rng() % std::uint32_t(g.sides));
                    const double na = 2 * kPi * side / g.sides - kPi / 2;  // its flat's way out
                    const double nx = std::cos(na), ny = std::sin(na);
                    const double along = (u01(rng) - 0.5) * 1.2 * std::max(0.0, g.R * std::tan(kPi / g.sides) - r);
                    at = {g.cx + nx * d - ny * along, g.cy + ny * d + nx * along, z};
                }
            } else {
                const Wall& wl = wallList[std::size_t(rng() % wallList.size())];
                const Face& f = wl.f;
                const bool through = u01(rng) < 0.5 && r > 0.7 * T;
                const double a = std::clamp(f.length * u01(rng), r, std::max(r, f.length - r));
                const double z = std::clamp(roofLevel * (0.2 + 0.65 * u01(rng)), r, std::max(r, roofLevel - 0.5 * r));
                const double depth = through ? -T / 2 : 0.45 * r;  // (its middle: in the wall, or out of its face)
                at = {f.start[0] + f.along[0] * a + f.out[0] * depth, f.start[1] + f.along[1] * a + f.out[1] * depth, z};
            }
            holes.push_back(blastBall({at[0], at[1], at[2]}, r, seed));
            blasts.push_back({at, r});
        }
    }
    if (s.missing > 0 && (s.material == WallMaterial::RoughStone || s.material == WallMaterial::Fieldstone)) {
        // Rough or fieldstone (slice 157): stones gone, scattered over the walls and towers (more
        // higher up), a pocket where each was.
        std::mt19937 rng(s.seed * 97u + 5u);
        std::uniform_real_distribution<double> u01(0.0, 1.0);
        const double su = std::max(ul, 3 * sm), sv = std::max(uh, 3 * sm);
        for (const Wall& wl : wallList) {
            const int n = std::min(400, int(0.35 * s.missing / 100.0 * wl.f.length * wl.f.height / (su * sv)));
            for (int i = 0; i < n; ++i) {
                const double z = wl.f.height * std::sqrt(u01(rng));  // (more higher up)
                const double a = wl.f.length * u01(rng), w = su * (0.6 + 0.5 * u01(rng)), h = sv * (0.6 + 0.5 * u01(rng));
                pockets.push_back(wallBox(wl.f, a - w / 2, a + w / 2, z - h / 2, z + h / 2, -0.4 * T, 1.0));
            }
        }
        for (const TowerGeo& g : towerGeo) {
            const double wall = g.wall > 0 ? g.wall : T;
            const int n = std::min(200, int(0.35 * s.missing / 100.0 * 2 * kPi * g.R * g.topZ / (su * sv)));
            for (int i = 0; i < n; ++i) {
                const double z = g.topZ * std::sqrt(u01(rng)), ang = 2 * kPi * u01(rng), half = su * (0.3 + 0.25 * u01(rng));
                const V3 r{std::cos(ang), std::sin(ang), 0}, tg{-std::sin(ang), std::cos(ang), 0};
                pockets.push_back(prism({{g.R - 0.4 * wall, -half}, {g.R + 1, -half}, {g.R + 1, half}, {g.R - 0.4 * wall, half}},
                                        {g.cx, g.cy, z - sv / 2}, {0, 0, sv * (0.6 + 0.5 * u01(rng))}, r, tg));
            }
        }
    }
    if (!pockets.empty())
        holes.push_back(meshkernel::together(pockets));
    if (!holes.empty())
        walls = meshkernel::subtracted(walls, {meshkernel::merged(holes)});
    if (!fittings.empty()) {
        std::vector<MeshSolid> all{walls};
        for (auto& f : fittings)
            all.push_back(std::move(f));
        walls = meshkernel::merged(all);
    }
    // Hollow towers (slice 127): emptied above a floor slab at the foot, with drop-in floors
    // (each its own piece, on legs), and a spiral stair, or ladders up through hatches.
    for (std::size_t ti = 0; ti < towerGeo.size(); ++ti) {
        const TowerGeo& g = towerGeo[ti];
        const BuildingTower& t = *g.t;
        if (!t.hollow)
            continue;
        const double Ri = g.R - g.wall, cl = 0.3;
        const double ft = std::max({150.0 * k, 2 * sm, 1.2});      // a floor's thickness
        const double lw = std::max({2 * sm, 1.2});  // the hatches' margin from the wall
        const double storey = std::max(t.storey * k, 6 * ft);
        const std::string tower = "tower" + std::to_string(ti + 1);
        const auto at = [&](double r, double a) { return std::array<double, 2>{g.cx + r * std::cos(a), g.cy + r * std::sin(a)}; };
        // Round the inside: how far out the wall is that way (a square's is further at its corners).
        const auto wallAt = [&](double a) {
            if (g.round)
                return Ri;
            const double sector = 2 * kPi / g.sides;  // (its flats face -pi/2 + j sector)
            const double off = std::remainder(a + kPi / 2, sector);
            return Ri / std::cos(off);
        };
        const auto plan = [&](std::vector<std::array<double, 2>> pts, double z0, double z1) {
            double area = 0;
            for (std::size_t i = 0; i < pts.size(); ++i)
                area += pts[i][0] * pts[(i + 1) % pts.size()][1] - pts[(i + 1) % pts.size()][0] * pts[i][1];
            if (area < 0)
                std::reverse(pts.begin(), pts.end());
            return prism(pts, {0, 0, z0}, {0, 0, z1 - z0}, {1, 0, 0}, {0, 1, 0});
        };
        // A box turned to face along `a` (radially), centred at (x, y).
        const auto turned = [&](double x, double y, double a, double radial, double across, double z0, double z1) {
            const double c = std::cos(a), sn = std::sin(a);
            std::vector<std::array<double, 2>> p;
            for (const auto& [u, v] : {std::pair{-radial / 2, -across / 2}, std::pair{radial / 2, -across / 2}, std::pair{radial / 2, across / 2}, std::pair{-radial / 2, across / 2}})
                p.push_back({x + u * c - v * sn, y + u * sn + v * c});
            return plan(p, z0, z1);
        };
        walls = meshkernel::subtracted(walls, {column(g.cx, g.cy, Ri, g.sides, ft, g.topZ + 1.0)});
        // Its floors' tops: each storey, then the walkway (under a roof, the loft) when they drop in.
        std::vector<double> levels;
        if (t.floors == TowerFloors::DropIn) {
            for (double z = ft + storey; z < g.walk - 0.5 * storey; z += storey)
                levels.push_back(z);
            levels.push_back(g.walk);
        }
        std::vector<MeshSolid> inside;
        // The way up starts over toward the building, if it's beside one.
        const double toward = (std::abs(g.cx) + std::abs(g.cy) > 1e-6) ? std::atan2(-g.cy, -g.cx) : kPi / 2;
        // A playset (slice 128): the back half (past the middle, +Y) cut away; everything inside kept
        // to the front half, floors sliding in from behind.
        const bool play = t.playset;
        const auto frontHalf = [&](const MeshSolid& m) {
            return meshkernel::intersected({m, box({g.cx - g.R - 5, g.cy - g.R - 5, -2}, {g.cx + g.R + 5, g.cy, g.topZ + 5})});
        };
        // Spiral: steps up the wall, each resting half on the one below, from the foot to the top.
        struct Step { double a, top; };
        std::vector<Step> steps;
        const double sw = std::min(0.5 * Ri, std::max({900.0 * k, 4 * sm, 3.0}));
        const double rise = std::max({200.0 * k, 2 * sm, 0.8});
        const double turn = 2 * kPi / 16;
        // A step: a wedge from the middle, kept to the band round the inside wall (`grow`: that much
        // bigger all round, to cut a floor clear of it).
        const auto stepAt = [&](double a, double top, double grow) {
            const double z0 = std::max(ft - 0.01, top - 3 * rise), far = 3 * Ri;
            const double a0 = a - grow / Ri, a1 = a + 1.5 * turn + grow / Ri;
            const MeshSolid wedge = plan({{g.cx, g.cy}, at(far, a0), at(far, (a0 + a1) / 2), at(far, a1)}, z0, top);
            const MeshSolid band = meshkernel::subtracted(column(g.cx, g.cy, Ri + 0.05, g.sides, z0 - 1, top + 1),
                                                          {column(g.cx, g.cy, Ri - sw - grow, g.sides, z0 - 2, top + 2)});
            return meshkernel::intersected({wedge, band});
        };
        if (t.stairs == TowerStairs::Spiral && play) {
            // A playset's stair can't go round: flights along the front half's wall, one a storey,
            // there and back (a switchback), from the foot to the walkway.
            std::vector<double> marks{ft};
            for (double z = ft + storey; z < g.walk - 0.5 * storey; z += storey)
                marks.push_back(z);
            marks.push_back(g.walk);
            for (std::size_t f = 0; f + 1 < marks.size(); ++f) {
                const double z0 = marks[f], z1 = marks[f + 1];
                const int n = std::clamp(int(std::lround((z1 - z0) / rise)), 8, 16);
                const double r = (z1 - z0) / n, pitch = kPi / n;
                for (int i = 1; i <= n; ++i) {
                    const double p = f % 2 == 0 ? kPi + (i - 0.5) * pitch : 2 * kPi - (i - 0.5) * pitch;
                    const double top = z0 + i * r, a0 = p - 0.75 * pitch, a1 = p + 0.75 * pitch, far = 3 * Ri;
                    const double zb = std::max(ft - 0.01, top - 3 * r);
                    const MeshSolid wedge = plan({{g.cx, g.cy}, at(far, a0), at(far, p), at(far, a1)}, zb, top);
                    const MeshSolid band = meshkernel::subtracted(column(g.cx, g.cy, Ri + 0.05, g.sides, zb - 1, top + 1),
                                                                  {column(g.cx, g.cy, Ri - sw, g.sides, zb - 2, top + 2)});
                    inside.push_back(meshkernel::intersected({wedge, band}));
                }
            }
        } else if (t.stairs == TowerStairs::Spiral) {
            for (int j = 1; ft + j * rise <= g.walk + 1e-6; ++j)
                steps.push_back({toward + j * turn, ft + j * rise});
            for (const Step& st : steps)
                inside.push_back(stepAt(st.a, st.top, 0.0));
        }
        // Hatches, by turns on one side and the other (toward the building, then away), so each
        // floor's ladder stands on it, clear of its own hatch, and goes up through the next.
        const double hs = std::clamp(700.0 * k, 4.0, std::max(4.0, 0.6 * Ri));
        const double hr = Ri - lw - cl - hs / 2 - 0.5;
        const auto hatchWay = [&](std::size_t level) {
            if (play)  // both in the front half, to the left and right of the middle
                return -kPi / 2 + (level % 2 == 0 ? -kPi / 4 : kPi / 4);
            return toward + (level % 2 == 0 ? 0.0 : kPi);
        };
        const double rb = std::max({50.0 * k, 1.5 * sm, 1.0}), lwidth = 0.6 * hs;
        // The ladder up to `level`'s hatch.
        const auto ladder = [&](double z0, double z1, std::size_t level) {
            std::vector<MeshSolid> l;
            const double way = hatchWay(level);
            const auto hatch = at(hr, way);
            const double c = std::cos(way), sn = std::sin(way), off = hs / 2 - rb / 2 - 2 * cl;
            const double x = hatch[0] + off * c, y = hatch[1] + off * sn;
            for (double side : {-1.0, 1.0}) {
                const double v = side * (lwidth / 2 - rb / 2);
                l.push_back(turned(x - v * sn, y + v * c, way, rb, rb, z0, z1));
            }
            const double gap = std::max(300.0 * k, 3 * rb);
            for (double z = z0 + gap; z + rb < z1 - 0.5 * gap; z += gap)
                l.push_back(turned(x, y, way, rb, lwidth - rb, z, z + rb));
            return meshkernel::merged(l);
        };
        // (A playset's floors slide in sideways: its ladders stop under the hatches, not up through them.)
        const double ladderShort = play ? ft + 0.3 : 0.0;
        if (t.stairs == TowerStairs::Ladders && !levels.empty())
            inside.push_back(ladder(ft - 0.01, levels.front() - ladderShort, 0));
        // A playset's floors rest on ledges round the wall (stepped under, to print), clear of the
        // hatches (they're `lw` in from the wall).
        if (play && t.stairs != TowerStairs::Spiral)
            for (double z : levels) {
                const double zt = z - ft;
                for (const auto& [w, z0] : {std::pair{lw, zt - 0.5 * lw}, std::pair{0.5 * lw, zt - lw}})
                    inside.push_back(meshkernel::subtracted(column(g.cx, g.cy, Ri + 0.05, g.sides, z0, w == lw ? zt : zt - 0.5 * lw + 0.01),
                                                            {column(g.cx, g.cy, Ri - w, g.sides, z0 - 1, zt + 1)}));
            }
        if (!inside.empty())
            walls = meshkernel::merged({walls, meshkernel::merged(inside)});
        // The floors, each its own piece, planked: a little smaller than the inside (in the stair's
        // well, with a spiral), so each drops in from the top past everything; standing on three
        // legs on the floor below (or the slab at the foot), clear of the hatches and ladders.
        const double fr = t.stairs == TowerStairs::Spiral ? Ri - sw - cl : Ri - cl;
        const double leg = std::max({150.0 * k, 2 * sm, 1.5});
        for (std::size_t li = 0; li < levels.size(); ++li) {
            const double z = levels[li], below = li == 0 ? ft : levels[li - 1];
            MeshSolid floor = column(g.cx, g.cy, fr, g.sides, z - ft, z);
            std::vector<MeshSolid> cuts;
            const double pw = std::max(250.0 * k, 4 * sm), gw = std::max(15.0 * k, sm), gd = std::min(0.3 * ft, std::max(sm, 20.0 * k));
            for (double x = -fr + pw; x < fr - pw / 2; x += pw)
                cuts.push_back(plan({{g.cx + x - gw / 2, g.cy - fr}, {g.cx + x + gw / 2, g.cy - fr}, {g.cx + x + gw / 2, g.cy + fr}, {g.cx + x - gw / 2, g.cy + fr}}, z - gd, z + 1));
            if (t.stairs != TowerStairs::Spiral) {
                const auto hatch = at(hr, hatchWay(li));
                cuts.push_back(turned(hatch[0], hatch[1], hatchWay(li), hs, hs, z - ft - 1, z + 1));
            }
            floor = meshkernel::subtracted(floor, {meshkernel::merged(cuts)});
            if (play)
                floor = frontHalf(floor);
            std::vector<MeshSolid> parts{floor};
            // Its legs: across the tower from side to side of the hatches' line, and in the middle;
            // with a spiral, three round the well.
            std::vector<std::array<double, 2>> legs;
            if (play && t.stairs != TowerStairs::Spiral) {
                // on the ledges instead
            } else if (play) {
                for (double a : {-kPi / 6, -kPi / 2, -5 * kPi / 6})
                    legs.push_back(at(0.55 * fr, a));
            } else if (t.stairs == TowerStairs::Spiral) {
                for (int i = 0; i < 3; ++i)
                    legs.push_back(at(0.55 * fr, toward + kPi / 6 + 2 * kPi * i / 3));
            } else {
                legs = {at(0.55 * fr, toward + kPi / 2), at(0.55 * fr, toward - kPi / 2), {g.cx, g.cy}};
            }
            for (const auto& p : legs)
                parts.push_back(turned(p[0], p[1], toward, leg, leg, below, z - ft + 0.01));
            if (t.stairs == TowerStairs::Ladders && li + 1 < levels.size())
                parts.push_back(ladder(z - 0.01, levels[li + 1] - ladderShort, li + 1));
            made.pieces.push_back({tower + "-floor" + std::to_string(li + 1), meshOf(meshkernel::merged(parts))});
        }
        if (play) {
            // Cut its back half away (but not the building's walls running through it).
            MeshSolid cut = meshkernel::intersected({column(g.cx, g.cy, g.R + faceOut + 3.0, g.sides, -1.0, g.topZ + 2.0),
                                                     box({g.cx - g.R - 10, g.cy, -2}, {g.cx + g.R + 10, g.cy + g.R + 10, g.topZ + 3})});
            if (!s.solid)
                cut = meshkernel::subtracted(cut, {anyAway ? meshkernel::subtracted(shells(0)[0], {awayCut}) : shells(0)[0]});
            walls = meshkernel::subtracted(walls, {cut});
        }
    }

    // (Cuts can overlap one another: a true union of them, or the cut goes wrong.)
    const MeshSolid lateCut = lateHoles.empty() ? MeshSolid{} : meshkernel::merged(lateHoles);
    if (!lateHoles.empty()) {
        walls = meshkernel::subtracted(walls, {lateCut});
        made.cuts = meshOf(lateCut);
    }
    if (playset) {
        // Where a tower stands, the building is left alone (it's the tower's to open, or not).
        std::vector<MeshSolid> towerCols;
        for (const TowerGeo& g : towerGeo)
            towerCols.push_back(column(g.cx, g.cy, g.R + 0.05, g.sides, -2.0, g.topZ + 2.0));
        // (Again, for what was added since: fittings reaching there, a passage's vault.)
        if (anyAway) {
            MeshSolid cut = awayCut;
            if (!towerCols.empty())
                cut = meshkernel::subtracted(cut, {meshkernel::merged(towerCols)});
            walls = meshkernel::subtracted(walls, {cut});
        }
        // The floors: the inside, out to where the back walls were, round the towers. A floor
        // slides in from behind, so where a tower stands in its way the part in front of the
        // tower is its own piece (an infill, slice 130): in first, from behind beside the tower
        // and across; its lip then rests on the floor's rebated edge either side.
        const double pw = std::max(250.0 * k, 4 * sm), gw = std::max(15.0 * k, sm), gd = std::min(0.3 * bft, std::max(sm, 20.0 * k));
        const double halfW = s.width * k / 2, halfD = s.depth * k / 2, lip = std::max({2 * sm, 1.5, 60.0 * k});
        for (std::size_t li = 0; li < storeys.size(); ++li) {
            const double z = storeys[li], zm = z - bft / 2;
            const MeshSolid base = floorRegion(z - bft, z, bcl);
            const Bounds bb = meshOf(base).bounds();
            std::vector<MeshSolid> mainCut;
            std::vector<MeshSolid> fills;
            for (std::size_t ti = 0; ti < towerGeo.size(); ++ti) {
                const TowerGeo& g = towerGeo[ti];
                const double bx0 = g.cx - g.R - bcl, bx1 = g.cx + g.R + bcl, far = g.cy - 10000.0, front = g.cy - g.R - bcl;
                mainCut.push_back(column(g.cx, g.cy, g.R + bcl, g.sides, z - bft - 1, z + 1));
                mainCut.push_back(box({bx0, far, z - bft - 1}, {bx1, g.cy, z + 1}));
                const MeshSolid f0 = meshkernel::intersected({base, box({bx0 + bcl, far, z - bft - 1}, {bx1 - bcl, front, z + 1})});
                if (meshkernel::volume(f0) < 1e-3)
                    continue;  // nothing of the floor in front of it (a tower at the front)
                const MeshSolid lips = meshkernel::intersected(
                    {base, meshkernel::merged({box({bx0 - lip, far, zm}, {bx0 + bcl + 0.01, front, z + 1}),
                                               box({bx1 - bcl - 0.01, far, zm}, {bx1 + lip, front, z + 1})})});
                MeshSolid fill = meshkernel::merged({f0, lips});
                // Room beside the tower to bring it in from behind?
                const Bounds fb = meshOf(fill).bounds();
                const bool left = fb.min[0] - (fb.max[0] - bx0) >= bb.min[0] - 0.01;
                const bool right = fb.max[0] + (bx1 - fb.min[0]) <= bb.max[0] + 0.01;
                if (!left && !right) {
                    made.notes.push_back("A floor's part in front of tower " + std::to_string(ti + 1) +
                                         " is left out: there's no room beside the tower to slide it in from behind.");
                    continue;
                }
                // The floor's edges either side rebated (their top half off) under its lips.
                mainCut.push_back(box({bx0 - lip - bcl, far, zm}, {bx0 + 0.01, g.cy - g.R, z + 1}));
                mainCut.push_back(box({bx1 - 0.01, far, zm}, {bx1 + lip + bcl, g.cy - g.R, z + 1}));
                fills.push_back(fill);
            }
            std::vector<MeshSolid> grooves;
            for (double x = -halfW + pw; x < halfW - pw / 2; x += pw)
                grooves.push_back(box({x - gw / 2, -halfD - 1, z - gd}, {x + gw / 2, halfD + 1, z + 1}));
            const MeshSolid groove = meshkernel::merged(grooves);
            MeshSolid floor = mainCut.empty() ? base : meshkernel::subtracted(base, {meshkernel::merged(mainCut)});
            floor = meshkernel::subtracted(floor, {groove});
            made.pieces.push_back({"floor" + std::to_string(li + 1), meshOf(floor)});
            for (std::size_t fi = 0; fi < fills.size(); ++fi)
                made.pieces.push_back({"floor" + std::to_string(li + 1) + "-fill" + std::to_string(fi + 1),
                                       meshOf(meshkernel::subtracted(fills[fi], {groove}))});
            if (!fills.empty() && li == 0)
                made.notes.push_back("Each floor's infill (in front of a tower) goes in first: in from behind beside the "
                                     "tower, then across into place; then slide the floor in under its lip.");
        }
    }
    // A floor at the foot (slice 130), part of the walls: its top laid as planks, flags, cobbles,
    // crazy paving or bricks, the joints engraved.
    if (s.floor && !s.solid) {
        const double ft = bft, top = ft;
        MeshSolid floor = floorRegion(0.0, ft, -0.05);  // just into the walls, to join them
        const Bounds fb = meshOf(floor).bounds();
        const double x0 = fb.min[0], x1 = fb.max[0], y0 = fb.min[1], y1 = fb.max[1];
        const double gd = std::min(0.4 * ft, std::max(sm, 25.0 * k));
        std::uint32_t rng = s.seed * 2654435761u + 977u;
        const auto rand01 = [&rng] {
            rng = rng * 1664525u + 1013904223u;
            return double(rng >> 8) / double(1u << 24);
        };
        std::vector<MeshSolid> joints;
        // A joint from a to b (plan), `w` wide.
        const auto joint = [&](std::array<double, 2> a, std::array<double, 2> b, double w) {
            const double dx = b[0] - a[0], dy = b[1] - a[1], l = std::hypot(dx, dy);
            if (l < 1e-6)
                return;
            const double nx = -dy / l * w / 2, ny = dx / l * w / 2;
            joints.push_back(prism({{a[0] - nx, a[1] - ny}, {b[0] - nx, b[1] - ny}, {b[0] + nx, b[1] + ny}, {a[0] + nx, a[1] + ny}},
                                   {0, 0, top - gd}, {0, 0, gd + 1.0}, {1, 0, 0}, {0, 1, 0}));
        };
        // Rows along X, each `rowH` deep, of pieces `len()` long, every other row half a piece on.
        const auto courses = [&](double rowH, const std::function<double()>& len, double w, bool stagger) {
            int row = 0;
            for (double y = y0; y < y1; y += rowH, ++row) {
                if (y > y0)
                    joint({x0 - 1, y}, {x1 + 1, y}, w);
                double x = x0 - (stagger && row % 2 ? 0.5 : 0.0) * len();
                while ((x += len()) < x1)
                    joint({x, y}, {x, std::min(y1, y + rowH)}, w);
            }
        };
        switch (s.floorMaterial) {
        case FloorMaterial::Planks: {
            const double bw = std::max(200.0 * k, 4 * sm), w = std::max(15.0 * k, sm);
            courses(bw, [&] { return std::max(1500.0 * k + rand01() * 1500.0 * k, 10 * bw); }, w, false);
            break;
        }
        case FloorMaterial::Brick: {
            const double bh = std::max(100.0 * k, 3 * sm), w = std::max(10.0 * k, sm);
            courses(bh, [&] { return 2 * bh; }, w, true);
            break;
        }
        case FloorMaterial::Stone: {
            const double rh = std::max(500.0 * k, 4 * sm), w = std::max(15.0 * k, sm);
            courses(rh, [&] { return 1.3 * rh; }, w, true);
            break;
        }
        case FloorMaterial::RoughStone: {
            const double w = std::max(30.0 * k, 1.5 * sm);
            int row = 0;
            double y = y0;
            while (y < y1) {
                const double rh = std::max((350.0 + rand01() * 300.0) * k, 4 * sm);
                if (y > y0)
                    joint({x0 - 1, y}, {x1 + 1, y}, w);
                double x = x0 - (row++ % 2 ? 0.4 * rh : 0.0);
                while ((x += std::max((400.0 + rand01() * 500.0) * k, 4 * sm)) < x1)
                    joint({x, y}, {x, std::min(y1, y + rh)}, w);
                y += rh;
            }
            break;
        }
        case FloorMaterial::Fieldstone: {
            // Crazy paving: a grid of points, each nudged at random, joined to its neighbours.
            const double cell = std::max(450.0 * k, 5 * sm), w = std::max(30.0 * k, 1.5 * sm);
            const int nx = int((x1 - x0) / cell) + 3, ny = int((y1 - y0) / cell) + 3;
            std::vector<std::array<double, 2>> pt(std::size_t(nx * ny));
            for (int j = 0; j < ny; ++j)
                for (int i = 0; i < nx; ++i)
                    pt[std::size_t(j * nx + i)] = {x0 + (i - 1 + (rand01() - 0.5) * 0.6) * cell,
                                                   y0 + (j - 1 + (rand01() - 0.5) * 0.6) * cell};
            for (int j = 0; j < ny; ++j)
                for (int i = 0; i < nx; ++i) {
                    const auto& p = pt[std::size_t(j * nx + i)];
                    if (i + 1 < nx)
                        joint(p, pt[std::size_t(j * nx + i + 1)], w);
                    if (j + 1 < ny)
                        joint(p, pt[std::size_t((j + 1) * nx + i)], w);
                }
            break;
        }
        case FloorMaterial::Smooth: break;
        }
        if (!joints.empty())
            floor = meshkernel::subtracted(floor, {meshkernel::merged(joints)});
        walls = meshkernel::merged({walls, floor});
    }
    if (!portcullises.empty())
        made.pieces.push_back({"portcullis", meshOf(meshkernel::merged(portcullises))});
    if (!drawbridges.empty())
        made.pieces.push_back({"drawbridge", meshOf(meshkernel::merged(drawbridges))});
    if (!pins.empty())
        made.pieces.push_back({"pin", meshOf(meshkernel::merged(pins))});

    // A ruin (slice 156): its walls' tops broken down, jagged course by course (deeper in some
    // places than others); fallen blocks heaped at their foot; no roof.
    if (s.ruin > 0 && !quick) {
        const double unit = ul > 0 ? ul : 400.0 * k, course = (uh > 0 ? uh : 200.0 * k) + std::max(0.0, layingOf(s, nullptr).jw);
        std::vector<RuinTower> towers;
        for (const TowerGeo& g : towerGeo)
            towers.push_back({g.cx, g.cy, g.R, g.topZ, g.round});
        walls = brokenDown(walls, H, s.ruin, unit, course, s.seed, towers);
        if (s.roof != RoofKind::None)
            made.notes.push_back("A ruin has no roof: it's fallen in.");
    }
    if (ruined(s) && s.rubble && !quick && !wallList.empty()) {
        // Heaps of fallen blocks against the walls (outside and in) and towers, one under each
        // shell hole.
        std::mt19937 rng(s.seed * 40503u + 91u);
        std::uniform_real_distribution<double> u01(0.0, 1.0);
        std::vector<std::array<double, 2>> spots;
        const int many = int(std::lround(s.ruin / 100.0 * 1.5 * wallList.size() + s.missing / 100.0 * wallList.size()));
        for (int i = 0; i < many; ++i) {
            const Wall& wl = wallList[std::size_t(rng() % wallList.size())];
            const double a = wl.f.length * (0.1 + 0.8 * u01(rng)), outside = u01(rng) < 0.6;
            const double out = outside ? 0.1 : -T - 0.1;
            spots.push_back({wl.f.start[0] + wl.f.along[0] * a + wl.f.out[0] * out, wl.f.start[1] + wl.f.along[1] * a + wl.f.out[1] * out});
        }
        for (const TowerGeo& g : towerGeo)
            if (s.ruin > 0) {
                const double ang = 2 * kPi * u01(rng);
                spots.push_back({g.cx + (g.R + 0.1) * std::cos(ang), g.cy + (g.R + 0.1) * std::sin(ang)});
            }
        for (const Blast& b : blasts)
            spots.push_back({b.at[0], b.at[1]});
        if (!spots.empty()) {
            const MeshSolid heaps = rubbleHeaps(spots, 0.4 * H, ul > 0 ? ul : 400.0 * k, uh > 0 ? uh : 200.0 * k, k, sm, s.seed);
            walls = meshkernel::merged({walls, heaps});
        }
    }
    if (ruined(s) && !quick)
        walls = standingOnly(walls);  // (nothing left hanging)

    // The roof, on the walls' top (inside the parapet, with battlements).
    std::vector<MeshSolid> roofParts;
    if (s.roof != RoofKind::None && !(s.ruin > 0)) {
        const double o = s.battlements ? -T : s.overhang * k, e = std::max(150.0 * k, 2 * sm);
        if (s.battlements)
            top = roofLevel;
        const double t = std::tan(s.pitch * kPi / 180.0);
        // A roof over each wing, joined: where wings meet, their roofs cross.
        std::vector<MeshSolid> roofs;
        if (s.shape == BuildingShape::Drawn) {
            // A drawn outline (slice 137): flat, or hipped all round, its faces meeting in hips
            // and valleys wherever its walls turn.
            const std::vector<P2> eaves = outline::offset(ringsAt(s, nStoreys - 1).front(), o);  // (the top storey's)
            if (s.roof == RoofKind::Flat)
                roofs.push_back(meshkernel::extruded({eaves}, top, top + e));
            else if (s.roof == RoofKind::Dome) {
                // (slice 155) On a flat roof, round the point farthest inside.
                roofs.push_back(meshkernel::extruded({eaves}, top, top + e));
                P2 at{0, 0};
                const double R = 0.92 * outline::innermostRadius(outline::offset(eaves, -o), &at);
                const RoofCovering c = s.roofCovering == RoofCovering::Thatch ? RoofCovering::Plain : s.roofCovering;
                const double rise = R * t;
                const Mesh d = cover::dome(c, at[0], at[1], top, R, e, rise, k, sm, s.seed, quick);
                const Mesh f = cover::finial(at[0], at[1], top + e + rise, R, sm);
                roofs.push_back(meshkernel::merged({meshkernel::fromTriangles(d.positions, d.indices), meshkernel::fromTriangles(f.positions, f.indices)}));
            } else if (s.roofCovering == RoofCovering::Thatch) {
                // Thatch all round (slice 138): its courses and straw on every face.
                const double k = 1.0 / s.scale, sm = s.smallest;
                const double ceiling = top + 2 * thatch::thickness(k, sm) + t * (outline::inradius(eaves) + 1) + 2;
                roofs.push_back(outline::styledRoof(eaves, top, ceiling, thatch::cell(k, sm, quick),
                                                    [&](std::size_t, double d, double along, double) {
                                                        return thatch::surface(d, along, t, k, sm, s.seed, quick);
                                                    }));
            } else if (cover::laid(s.roofCovering)) {
                // Tiles, slates or corrugated metal all round (slice 154).
                const double ceiling = top + e + t * (outline::inradius(eaves) + 1) + 4;
                roofs.push_back(outline::styledRoof(eaves, top, ceiling, cover::cell(s.roofCovering, k, sm, quick),
                                                    [&](std::size_t, double d, double along, double) {
                                                        return e + d * t + cover::relief(s.roofCovering, d, along, k, sm, s.seed, quick);
                                                    }));
            } else
                roofs.push_back(outline::hipRoof(eaves, top, e, t));
            if (s.roof == RoofKind::Gable)
                made.notes.push_back("A drawn outline's roof is hipped all round (it has no gable ends).");
            if (s.roof == RoofKind::LeanTo || s.roof == RoofKind::Sawtooth)
                made.notes.push_back("A drawn outline's roof is hipped all round (a lean-to or sawtooth needs a shaped building).");
        }
        // A jettied building's top storey stands out on its jettied walls: a wing's sides on
        // their lines out with them (slice 152).
        const auto jettiedWing = [&](const std::array<double, 4>& wg) { return roofWing(s, wg); };
        // Timber framed (slice 153): a gable roof's ends over outside walls are framed walls (in
        // `gableWalls`), the roof running out over them as a thin verge. Returns what to cut from
        // the roof: under its slab past the walls.
        std::vector<MeshSolid> gableWalls;
        const auto framedGables = [&](const std::array<double, 4>& wg, bool ridgeX) {
            std::vector<MeshSolid> cut;
            const double tw = std::max(s.unitHeight * k, 2.5 * sm), tpr = std::max({50.0 * k, 0.75 * sm, 0.3}), pt = 0.8 * tw;
            for (int end = 0; end < 2; ++end) {
                Face f;
                if (ridgeX)
                    f = end ? Face{{wg[2], wg[1], 0}, {0, 1, 0}, {1, 0, 0}, wg[3] - wg[1], 0}
                            : Face{{wg[0], wg[3], 0}, {0, -1, 0}, {-1, 0, 0}, wg[3] - wg[1], 0};
                else
                    f = end ? Face{{wg[2], wg[3], 0}, {-1, 0, 0}, {0, 1, 0}, wg[2] - wg[0], 0}
                            : Face{{wg[0], wg[1], 0}, {1, 0, 0}, {0, -1, 0}, wg[2] - wg[0], 0};
                const double L = f.length, Yf = L / 2 + o;
                // An outside wall's end? (an outline side on its plane, facing its way)
                bool outside = false;
                const Ring topRing = ringsAt(s, nStoreys - 1)[0];  // (the top storey's: out with its jetties)
                for (std::size_t i = 0; i < topRing.size() && !outside; ++i) {
                    const P2 a = topRing[i], b = topRing[(i + 1) % topRing.size()];
                    const double len = std::hypot(b[0] - a[0], b[1] - a[1]);
                    if (len <= 0)
                        continue;
                    const P2 ow{(b[1] - a[1]) / len, -(b[0] - a[0]) / len};
                    outside = ow[0] * f.out[0] + ow[1] * f.out[1] > 0.99 &&
                              std::abs((a[0] - f.start[0]) * f.out[0] + (a[1] - f.start[1]) * f.out[1]) < 1e-4;
                }
                if (!outside)
                    continue;
                const double peak = top + Yf * t, eave = top + o * t;
                cut.push_back(faceShape(f, {{-o - 0.01, top - 0.5}, {L + o + 0.01, top - 0.5}, {L + o + 0.01, top}, {L / 2, peak}, {-o - 0.01, top}},
                                        0.0, o + 1.0));
                const std::vector<std::array<double, 2>> gable{{0, top - 0.01}, {L, top - 0.01}, {L, eave}, {L / 2, peak}, {0, eave}};
                gableWalls.push_back(faceShape(f, gable, -T, 0.0));
                // Its timbers: posts on from the storey's, a collar, along its slopes.
                std::vector<MeshSolid> tim;
                const int m = std::max(1, int(std::lround(L / (s.timberSpacing * k))));
                const int per = s.timberPattern == TimberPattern::Close ? std::max(1, int(std::floor(L / m / (2 * tw)))) : 1;
                for (int j = 1; j < m * per; ++j) {
                    const double u = j * L / (m * per);
                    tim.push_back(wallBox(f, u - tw / 2, u + tw / 2, top - 0.01, peak, -0.05, tpr));
                }
                const double collar = top + 0.45 * (peak - top);
                tim.push_back(wallBox(f, 0, L, collar - pt / 2, collar + pt / 2, -0.05, tpr));
                for (const int side : {0, 1}) {
                    const P2 a{side ? L : 0.0, eave}, b{L / 2, peak};
                    const double l = std::hypot(b[0] - a[0], b[1] - a[1]), nx = -(b[1] - a[1]) / l, nz = (b[0] - a[0]) / l;
                    const double sgn = side ? -1.0 : 1.0;  // (inward: down, under the slope)
                    std::vector<std::array<double, 2>> strip{{a[0], a[1]}, {b[0], b[1]}, {b[0] - sgn * nx * pt * 1.4, b[1] - sgn * nz * pt * 1.4},
                                                             {a[0] - sgn * nx * pt * 1.4, a[1] - sgn * nz * pt * 1.4}};
                    double area = 0;
                    for (std::size_t q = 0; q < 4; ++q)
                        area += strip[q][0] * strip[(q + 1) % 4][1] - strip[(q + 1) % 4][0] * strip[q][1];
                    if (area < 0)
                        std::reverse(strip.begin(), strip.end());
                    tim.push_back(faceShape(f, strip, -0.05, tpr));
                }
                gableWalls.push_back(meshkernel::intersected({meshkernel::merged(tim), faceShape(f, gable, -0.1, tpr + 0.1)}));
            }
            return cut;
        };
        // Slice 155: a sawtooth's glazing (cut in after) and its glazing bars; a dome on the biggest wing.
        std::vector<MeshSolid> shapeCuts, shapeBits;
        const std::vector<std::array<double, 4>> wingList = s.shape == BuildingShape::Drawn ? std::vector<std::array<double, 4>>{} : wings(s);
        std::size_t biggest = 0;
        for (std::size_t i = 0; i < wingList.size(); ++i)
            if ((wingList[i][2] - wingList[i][0]) * (wingList[i][3] - wingList[i][1]) >
                (wingList[biggest][2] - wingList[biggest][0]) * (wingList[biggest][3] - wingList[biggest][1]))
                biggest = i;
        if ((s.roof == RoofKind::Sawtooth || s.roof == RoofKind::Dome) && s.roofCovering == RoofCovering::Thatch)
            made.notes.push_back("Thatch can't cover a sawtooth or a dome: it's plain.");
        for (std::size_t wi = 0; wi < wingList.size(); ++wi) {
            const std::array<double, 4>& wgReal = wingList[wi];
            const std::array<double, 4> wg = jettiedWing(wgReal);  // (model mm)
            const double cx = (wg[0] + wg[2]) / 2, cy = (wg[1] + wg[3]) / 2;
            const double X = (wg[2] - wg[0]) / 2 + o, Y = (wg[3] - wg[1]) / 2 + o;
            if (X <= 0 || Y <= 0)
                continue;
            if (s.roof == RoofKind::Flat || (s.roof == RoofKind::Dome && wi != biggest)) {
                roofs.push_back(box({cx - X, cy - Y, top}, {cx + X, cy + Y, top + e}));
                continue;
            }
            const RoofCovering cov = s.roofCovering;
            const auto covered = [&](const std::function<double(double, double)>& h) {
                const Mesh m = cover::field(cx - X, cy - Y, cx + X, cy + Y, top, cover::grid(cov, k, sm, quick), h);
                return meshkernel::fromTriangles(m.positions, m.indices);
            };
            if (s.roof == RoofKind::LeanTo) {
                // One slope, falling to the front.
                if (cov == RoofCovering::Plain)
                    roofs.push_back(prism({{cy - Y, top}, {cy + Y, top}, {cy + Y, top + e + 2 * Y * t}, {cy - Y, top + e}},
                                          {cx - X, 0, 0}, {2 * X, 0, 0}, {0, 1, 0}, {0, 0, 1}));
                else
                    roofs.push_back(covered([&](double x, double y) {
                        return cover::surface(cov, y - (cy - Y), x - cx, e, t, k, sm, s.seed, quick);
                    }));
                continue;
            }
            if (s.roof == RoofKind::Sawtooth) {
                // Teeth across the depth, each a slope rising to the back and dropping upright
                // there, glazed (north lights: their glass facing the back).
                const int n = sawTeeth(s, wgReal[3] - wgReal[1]);
                const double W = 2 * Y / n, high = top + e + W * t;
                if (cov == RoofCovering::Plain || cov == RoofCovering::Thatch)
                    for (int i = 0; i < n; ++i) {
                        const double a = cy - Y + i * W, b = a + W;
                        roofs.push_back(prism({{a, top}, {b, top}, {b, high}, {a, top + e}}, {cx - X, 0, 0}, {2 * X, 0, 0}, {0, 1, 0}, {0, 0, 1}));
                    }
                else
                    roofs.push_back(covered([&](double x, double y) {
                        const double u = std::clamp(y - (cy - Y), 0.0, 2 * Y - 1e-9);
                        return cover::surface(cov, u - W * std::floor(u / W), x - cx, e, t, k, sm, s.seed, quick);
                    }));
                const double fr = std::max(80.0 * k, sm), gd = std::min(0.3 * W, std::max(300.0 * k, 1.5));
                const double bw = std::max(60.0 * k, 1.2 * sm), x0 = cx - X + o + fr, x1 = cx + X - o - fr;
                const double z0 = top + e + fr + (cover::laid(cov) ? 0.6 : 0.0), z1 = high - fr;
                if (z1 - z0 > 2 * sm && x1 > x0)
                    for (int i = 1; i <= n; ++i) {  // (the last at the back, too)
                        const double b = cy - Y + i * W;
                        shapeCuts.push_back(box({x0, b - gd, z0}, {x1, b + 0.05, z1}));
                        const int bars = std::max(1, int(std::lround((x1 - x0) / std::max(1200.0 * k, 6 * sm))));
                        for (int j = 1; j < bars; ++j) {
                            const double xm = x0 + (x1 - x0) * j / bars;
                            shapeBits.push_back(box({xm - bw / 2, b - gd, z0}, {xm + bw / 2, b - 0.3, z1}));
                        }
                    }
                continue;
            }
            if (s.roof == RoofKind::Dome) {
                // On a flat roof over the wing, round its middle: its shape by the pitch (45°: a
                // half sphere), a finial on top.
                roofs.push_back(box({cx - X, cy - Y, top}, {cx + X, cy + Y, top + e}));
                const double R = 0.92 * std::min(X, Y) - 0.92 * o;
                const double rise = R * t;
                const RoofCovering c = cov == RoofCovering::Thatch ? RoofCovering::Plain : cov;
                const Mesh d = cover::dome(c, cx, cy, top, R, e, rise, k, sm, s.seed, quick);
                const Mesh f = cover::finial(cx, cy, top + e + rise, R, sm);
                roofs.push_back(meshkernel::fromTriangles(d.positions, d.indices));
                roofs.push_back(meshkernel::fromTriangles(f.positions, f.indices));
                continue;
            }
            // A gable along X (its slopes to the front and back), one along Y; a hip roof
            // is where both are.
            const auto gableX = [&] {
                return prism({{cy - Y, top}, {cy + Y, top}, {cy + Y, top + e}, {cy, top + e + Y * t}, {cy - Y, top + e}},
                             {cx - X, 0, 0}, {2 * X, 0, 0}, {0, 1, 0}, {0, 0, 1});
            };
            const auto gableY = [&] {
                return prism({{-cx - X, top}, {-cx + X, top}, {-cx + X, top + e}, {-cx, top + e + X * t}, {-cx - X, top + e}},
                             {0, cy - Y, 0}, {0, 2 * Y, 0}, {-1, 0, 0}, {0, 0, 1});
            };
            if (s.roofCovering == RoofCovering::Thatch) {
                // Thatch (slice 131): thick, laid in courses, rounded at its eaves and ridge.
                const Mesh th = thatch::roof(cx, cy, X, Y, top, t, X >= Y, s.roof == RoofKind::Hip, k, sm,
                                             s.seed, quick);
                roofs.push_back(meshkernel::fromTriangles(th.positions, th.indices));
            } else if (cover::laid(s.roofCovering)) {
                // Tiles, slates or corrugated metal (slice 154), capped along the ridge.
                const Mesh m = cover::roof(s.roofCovering, cx, cy, X, Y, top, e, t, X >= Y, s.roof == RoofKind::Hip, k, sm, s.seed, quick);
                MeshSolid g = meshkernel::fromTriangles(m.positions, m.indices);
                if (s.roof == RoofKind::Gable && s.material == WallMaterial::Timbered && !rings.empty())
                    if (const std::vector<MeshSolid> cut = framedGables(wg, X >= Y); !cut.empty())
                        g = meshkernel::subtracted(g, cut);
                roofs.push_back(g);
            } else if (s.roof == RoofKind::Gable) {
                MeshSolid g = X >= Y ? gableX() : gableY();  // the ridge along the longer side
                if (s.material == WallMaterial::Timbered && !rings.empty())
                    if (const std::vector<MeshSolid> cut = framedGables(wg, X >= Y); !cut.empty())
                        g = meshkernel::subtracted(g, cut);
                roofs.push_back(g);
            } else
                roofs.push_back(meshkernel::intersected({gableX(), gableY()}));
        }
        // Dormers (slice 153): each a box out of the slope, its own gable roof running back into
        // the roof, a window in its front.
        std::vector<MeshSolid> recesses = shapeCuts, dormerBits = shapeBits;
        for (std::size_t oi = 0; oi < s.openings.size(); ++oi) {
            const BuildingOpening& raw = s.openings[oi];
            if (raw.kind != OpeningKind::Dormer)
                continue;
            const DormerPlan p = dormerPlan(s, raw);
            if (!p.why.empty()) {
                made.notes.push_back("The dormer on wall " + std::to_string(raw.wall + 1) + " " + p.why);
                continue;
            }
            const BuildingOpening o = keptIn(s, raw);
            const Face& f = p.f;
            const V3 along{f.along[0], f.along[1], 0}, out{f.out[0], f.out[1], 0}, start{f.start[0], f.start[1], f.start[2]};
            const double c = p.c, W = p.W, ov = p.over;
            roofs.push_back(wallBox(f, c - W / 2, c + W / 2, top - 0.01, p.eaves + 0.01, -p.u1, -p.u0));
            roofs.push_back(solidPrism({{c - W / 2 - ov, p.eaves}, {c + W / 2 + ov, p.eaves}, {c + W / 2 + ov, p.eaves + e},
                                        {c, p.ridge}, {c - W / 2 - ov, p.eaves + e}},
                                       add(start, mul(out, ov - p.u0)), mul(out, -(p.u1 - p.u0 + ov)), along, {0, 0, 1}));
            const double ww = o.width * k, dr = std::min(0.5 * (p.u1 - p.u0), std::max(T, 1.0));
            const double bw = std::max(40.0 * k, 0.8 * sm), fwd = std::max(70.0 * k, 1.5 * sm);
            recesses.push_back(wallBox(f, c - ww / 2, c + ww / 2, p.sill, p.head, -p.u0 - dr, -p.u0 + 0.1));
            // Its glazing bars (a cross), set in a little; a sill under it.
            dormerBits.push_back(wallBox(f, c - bw / 2, c + bw / 2, p.sill, p.head, -p.u0 - dr, -p.u0 - 0.3));
            const double zt = p.sill + 0.6 * (p.head - p.sill);
            dormerBits.push_back(wallBox(f, c - ww / 2, c + ww / 2, zt - bw / 2, zt + bw / 2, -p.u0 - dr, -p.u0 - 0.3));
            dormerBits.push_back(wallBox(f, c - ww / 2 - fwd, c + ww / 2 + fwd, p.sill - 0.7 * fwd, p.sill, -p.u0 - 0.1,
                                         -p.u0 + std::max(60.0 * k, 0.5)));
            if (s.material == WallMaterial::Timbered) {
                // Timbered: its corner posts and a head rail, proud of its front.
                const double tw = std::min(std::max(s.unitHeight * k, 2.5 * sm), std::max(250.0 * k, 2.5 * sm));
                const double tpr = std::max({50.0 * k, 0.75 * sm, 0.3}), foot = p.sill - std::max(150.0 * k, 2 * sm);
                for (const double a : {c - W / 2, c + W / 2 - tw})
                    dormerBits.push_back(wallBox(f, a, a + tw, foot, p.eaves, -p.u0 - 0.05, -p.u0 + tpr));
                dormerBits.push_back(wallBox(f, c - W / 2, c + W / 2, p.head, std::min(p.head + 0.8 * tw, p.eaves), -p.u0 - 0.05, -p.u0 + tpr));
            }
        }
        // A bell cote (slice 167) on the front gable's top: a stone slab standing up out of the
        // gable, a pointed opening through it with a bell hung in it, under a little gable cap.
        if (s.bellCote && s.roof == RoofKind::Gable && s.shape == BuildingShape::Rectangle && !roofs.empty()) {
            const bool ridgeY = s.depth > s.width;  // (the ridge along the longer side: its gable ends across it)
            const double half = (ridgeY ? s.width : s.depth) / 2 * k + std::max(0.0, o);
            const double apex = top + e + half * t;
            const double cw = std::min(1400.0 * k, 0.8 * half), cd = std::max(T, 400.0 * k), ch = std::max(2000.0 * k, 1.5 * cw);
            const double z0 = apex - (cw / 2) * t - e - std::max(sm, 50.0 * k);
            std::vector<MeshSolid> cote;
            // In its own frame: across the gable along X, through it along Y, the gable's middle at (0, 0).
            cote.push_back(box({-cw / 2, -cd / 2, z0}, {cw / 2, cd / 2, apex + ch}));
            const double over = std::max(80.0 * k, sm), capT = std::max(120.0 * k, 1.5 * sm);
            cote.push_back(prism({{-cw / 2 - over, apex + ch}, {cw / 2 + over, apex + ch}, {cw / 2 + over, apex + ch + capT},
                                  {0, apex + ch + capT + (cw / 2 + over)}, {-cw / 2 - over, apex + ch + capT}},
                                 {0, cd / 2 + over, 0}, {0, -cd - 2 * over, 0}, {1, 0, 0}, {0, 0, 1}));
            const double ow = 0.5 * cw, zb = apex + 0.15 * ch, zt = apex + 0.85 * ch;
            const double rise = ow / 2 * 1.2;
            const MeshSolid opening = prism(archOutline(ArchShape::Pointed, -ow / 2, ow / 2, zb, zt - rise, rise), {0, cd / 2 + 1, 0},
                                            {0, -cd - 2, 0}, {1, 0, 0}, {0, 0, 1});
            MeshSolid body = meshkernel::subtracted(meshkernel::merged(cote), {opening});
            // Its bell, on a beam across the opening's head.
            const double bar = std::max(60.0 * k, sm), hang = zt - rise - bar;
            std::vector<MeshSolid> bell{box({-ow / 2 - 0.01, -bar / 2, hang}, {ow / 2 + 0.01, bar / 2, hang + bar})};
            const double bh = std::min(0.5 * (hang - zb), 0.9 * ow), br = 0.42 * ow;
            const Mesh b = lathe::turned(6, 24, [&](int i, double) {
                static const double rr[] = {0.0, 1.0, 0.7, 0.55, 0.45, 0.0}, zz[] = {0.0, 0.0, 0.35, 0.7, 1.0, 1.0};
                return std::array<double, 2>{std::max(1e-3, rr[i] * br), hang - bh + zz[i] * bh};
            });
            bell.push_back(meshkernel::fromTriangles(b.positions, b.indices));
            body = meshkernel::merged({body, meshkernel::merged(bell)});
            // Onto the front gable (its wall's middle line), or the left one if the ridge runs across.
            const double wy = -s.depth / 2 * k + T / 2, wx = -s.width / 2 * k + T / 2;
            roofs.push_back(meshkernel::transformed(body, ridgeY ? Transform::translation({0, wy, 0})
                                                                 : Transform::translation({wx, 0, 0}) * Transform::rotationXYZ(0, 0, 90)));
        } else if (s.bellCote && !quick) {
            made.notes.push_back("A bell cote stands on a gable: it needs a gable roof on a rectangular building.");
        }
        if (!roofs.empty()) {
            MeshSolid r = roofs.size() == 1 ? roofs[0] : meshkernel::merged(roofs);
            if (!recesses.empty())
                r = meshkernel::subtracted(r, {meshkernel::merged(recesses)});
            if (!dormerBits.empty())
                r = meshkernel::merged({r, meshkernel::merged(dormerBits)});
            roofParts.push_back(r);
        }
        if (!gableWalls.empty()) {
            // The framed gables are the walls'; the roof (if it lifts off) fits over them.
            const MeshSolid gw = meshkernel::merged(gableWalls);
            walls = meshkernel::merged({walls, gw});
            if (!roofParts.empty())
                roofParts[0] = meshkernel::subtracted(roofParts[0], {gw});
        }
    }
    // The towers through the building's roof; their own roofs (a cone, a pyramid) on top.
    if (!roofParts.empty() && !towerGeo.empty()) {
        std::vector<MeshSolid> cuts;
        for (const TowerGeo& g : towerGeo)
            cuts.push_back(column(g.cx, g.cy, g.R - 0.01, g.sides, -1.0, g.topZ + 1000.0));
        roofParts[0] = meshkernel::subtracted(roofParts[0], {meshkernel::merged(cuts)});
    }
    for (const TowerGeo& g : towerGeo) {
        if (g.t->top != TowerTop::Roof || s.ruin > 0)  // (a ruin's towers have lost theirs)
            continue;
        const double over = std::max(0.12 * g.R, sm), rise = g.round ? 1.8 * g.R : 1.4 * g.R;
        const auto base = ringOf(0, 0, g.R + over, g.sides);
        Mesh cone;
        if (g.sides > 4) {
            // (six or eight sides: a plain spire)
        } else if (s.roofCovering == RoofCovering::Thatch) {
            const double te = thatch::thickness(k, sm);
            cone = thatch::cone(g.cx, g.cy, g.walk, g.R + over, std::max(0.5 * rise, rise - te), g.round, k, sm,
                                s.seed + std::uint32_t(&g - towerGeo.data()), quick);
        } else if (cover::laid(s.roofCovering)) {
            const double ce = std::max(120.0 * k, 1.5 * sm);
            cone = cover::cone(s.roofCovering, g.cx, g.cy, g.walk, g.R + over, ce, std::max(0.5 * rise, rise - ce), g.round, k, sm,
                               s.seed + std::uint32_t(&g - towerGeo.data()), quick);
        }
        for (const auto& p : cone.indices.empty() ? base : decltype(base){})
            for (double c : {g.cx + p[0], g.cy + p[1], g.walk})
                cone.positions.push_back(float(c));
        if (cone.indices.empty()) {
            for (double c : {g.cx, g.cy, g.walk + rise})
                cone.positions.push_back(float(c));
            const auto n = std::uint32_t(base.size());
            for (std::uint32_t i = 1; i + 1 < n; ++i)
                for (std::uint32_t v : {0u, i + 1, i})
                    cone.indices.push_back(v);
            for (std::uint32_t i = 0; i < n; ++i)
                for (std::uint32_t v : {i, (i + 1) % n, n})
                    cone.indices.push_back(v);
        }
        if (g.t->hollow) {
            // A hollow tower's roof lifts off (slice 127): it couldn't print over the open inside.
            std::size_t ti = 0;
            while (ti < towerGeo.size() && &towerGeo[ti] != &g)
                ++ti;
            if (g.t->playset)
                cone = meshOf(meshkernel::trimmed(meshkernel::fromTriangles(cone.positions, cone.indices), {g.cx, g.cy, 0}, {0, -1, 0}));
            made.pieces.push_back({"tower" + std::to_string(ti + 1) + "-roof", cone});
            continue;
        }
        roofParts.push_back(meshkernel::fromTriangles(cone.positions, cone.indices));
    }
    if (!roofParts.empty()) {
        MeshSolid roof = roofParts.size() == 1 ? roofParts[0] : meshkernel::merged(roofParts);
        if (!lateHoles.empty())
            roof = meshkernel::subtracted(roof, {lateCut});  // a portcullis's slot on up through it
        if (s.roofSeparate)
            made.roof = meshOf(roof);
        else
            walls = meshkernel::merged({walls, roof});
    }
    // Over the battlements (slice 150): machicolations or hoardings, round the walls and towers.
    if (s.gallery != Gallery::None) {
        const bool hoard = s.gallery == Gallery::Hoardings;
        castle::Sizes z;
        z.out = (hoard ? 1100.0 : 450.0) * k;
        z.spacing = std::max((hoard ? 1500.0 : 1100.0) * k, 6 * sm);
        z.smallest = sm;
        std::vector<MeshSolid> trims;
        const auto add = [&](const std::vector<std::array<double, 2>>& ring, double walk, double parapet) {
            z.walk = walk;
            z.parapet = parapet;
            const auto edges = castle::ringEdges(ring);
            trims.push_back(hoard ? castle::hoardings(edges, z) : castle::machicolations(edges, z));
        };
        if (s.battlements && !s.solid)
            for (auto ring : outlines(s)) {
                for (auto& p : ring)
                    p = {p[0] * k, p[1] * k};
                add(ring, s.height * k, s.parapetHeight * k);
            }
        for (const TowerGeo& g : towerGeo)
            if (g.t->top == TowerTop::Battlements)
                add(ringOf(g.cx, g.cy, g.R, g.sides), g.walk, g.topZ - g.walk);
        if (!trims.empty())
            walls = meshkernel::merged({walls, meshkernel::merged(trims)});
    }
    made.walls = meshOf(walls);
    return made;
}

std::uint32_t colourOf(WallMaterial m)
{
    // The material's own colour (bricks red, stone grey, logs and planks wood, timber framing's
    // plaster, render cream, concrete grey).
    static const std::uint32_t colours[] = {0xB5563A, 0x9C978F, 0x8B5A2B, 0xC9B48C, 0x8F8579,
                                            0x86735F, 0xE6DCC6, 0xE8DFC8, 0xA3A39C};
    return colours[std::clamp(int(m), 0, int(std::size(colours)) - 1)];
}

std::vector<Body> bodies(const BuildingSpec& spec, const Made& made, const std::string& name, double x, double y)
{
    std::vector<Body> out;
    BuildingSpec s = spec;
    Body walls = hinge::pieceBody(made.walls, name);
    s.offset = {walls.placement.x, walls.placement.y, walls.placement.z};
    walls.building = s;
    // The material's own colour (bricks red, stone grey, logs and planks wood, timber framing's plaster).
    walls.colour = colourOf(s.material);
    walls.placement.x += x;
    walls.placement.y += y;
    out.push_back(std::move(walls));
    if (!made.roof.indices.empty()) {
        Body roof = hinge::pieceBody(made.roof, name + " roof");
        roof.colour = s.roofCovering == RoofCovering::Thatch   ? 0xC9A45C
                      : s.roofCovering == RoofCovering::Tiles  ? 0xA4553A  // (terracotta)
                      : s.roofCovering == RoofCovering::Slates ? 0x4F5660  // (blue-grey)
                      : s.roofCovering == RoofCovering::Metal  ? 0x8E979C  // (galvanised)
                                                               : 0x6E5A52;
        roof.placement.x += x;
        roof.placement.y += y;
        out.push_back(std::move(roof));
    }
    for (const auto& [role, mesh] : made.pieces) {
        if (mesh.indices.empty())
            continue;
        Body piece = hinge::pieceBody(mesh, name + " " + role);
        piece.colour = 0x5A4632;  // oak and iron
        piece.placement.x += x;
        piece.placement.y += y;
        out.push_back(std::move(piece));
    }
    return out;
}

ObjectId add(CommandStack& stack, Document& doc, BuildingSpec s, const std::string& name, double x, double y)
{
    const Made made = make(s);
    std::vector<Body> list = bodies(s, made, doc.uniqueName(name), x, y);
    stack.beginMacro("Add Building");
    ObjectId walls = kInvalidId;
    try {
        for (std::size_t i = 0; i < list.size(); ++i) {
            list[i].id = doc.allocateId();
            if (i == 0)
                walls = list[i].id;
            else
                list[i].roofOf = walls;
            stack.execute(std::make_unique<AddBodyCommand>(std::move(list[i])));
        }
    } catch (...) {
        stack.abortMacro();
        throw;
    }
    stack.endMacro();
    return walls;
}

void update(CommandStack& stack, Document& doc, ObjectId wallsId, BuildingSpec s)
{
    const Body* old = doc.find(wallsId);
    if (!old || !old->building)
        throw std::invalid_argument("That shape isn't a building.");
    // Where the building's own middle is on the plate, and how it's turned (kept: slice 161).
    const Transform frame = designFrame(*old, old->building->offset);
    const Made made = make(s);
    std::vector<Body> list = bodies(s, made, old->name, 0.0, 0.0);
    const Body before = *old;
    // Its other pieces now (the roof, a portcullis...), each known by its name's last word.
    std::vector<ObjectId> oldPieces;
    for (ObjectId id : doc.topLevelIds())
        if (const Body* b = doc.find(id); b && b->roofOf == wallsId)
            oldPieces.push_back(id);
    const auto roleOf = [](const std::string& name) {
        const auto sp = name.rfind(' ');
        return sp == std::string::npos ? name : name.substr(sp + 1);
    };
    stack.beginMacro("Change Building");
    try {
        Body after = list[0];
        after.id = wallsId;
        if (before.building && before.building->material == s.material)
            after.colour = before.colour;  // its own colour, unless it's built of something else now
        placeIn(after, frame);
        stack.execute(std::make_unique<EditBodyCommand>(before, after, "Change Building"));
        std::vector<ObjectId> kept;
        for (std::size_t i = 1; i < list.size(); ++i) {
            Body piece = list[i];
            piece.roofOf = wallsId;
            placeIn(piece, frame);
            ObjectId match = kInvalidId;
            for (ObjectId id : oldPieces)
                if (std::find(kept.begin(), kept.end(), id) == kept.end() && roleOf(doc.find(id)->name) == roleOf(piece.name))
                    match = id;
            if (match != kInvalidId) {
                const Body oldPiece = *doc.find(match);
                piece.id = match;
                piece.name = oldPiece.name;
                piece.colour = oldPiece.colour;
                kept.push_back(match);
                stack.execute(std::make_unique<EditBodyCommand>(oldPiece, piece, "Change Building"));
            } else {
                piece.id = doc.allocateId();
                stack.execute(std::make_unique<AddBodyCommand>(std::move(piece)));
            }
        }
        for (ObjectId id : oldPieces)
            if (std::find(kept.begin(), kept.end(), id) == kept.end())
                stack.execute(std::make_unique<RemoveBodyCommand>(id));
    } catch (...) {
        stack.abortMacro();
        throw;
    }
    stack.endMacro();
}

}  // namespace forge::building
