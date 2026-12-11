// SPDX-License-Identifier: GPL-3.0-or-later
#include "forge/core/Transform.h"
#include "forge/core/Tree.h"

#include "forge/core/CommandStack.h"
#include "forge/core/Commands.h"
#include "forge/core/Document.h"
#include "forge/core/Hinge.h"
#include "forge/core/MeshKernel.h"
#include "LatheMesh.h"
#include "RockField.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <mutex>
#include <random>
#include <stdexcept>

namespace forge::tree {

namespace {

using namespace rockfield;

Vec3 operator+(const Vec3& a, const Vec3& b) { return {a[0] + b[0], a[1] + b[1], a[2] + b[2]}; }
Vec3 operator-(const Vec3& a, const Vec3& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
Vec3 operator*(const Vec3& a, double t) { return {a[0] * t, a[1] * t, a[2] * t}; }
double dot(const Vec3& a, const Vec3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
Vec3 cross(const Vec3& a, const Vec3& b)
{
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}
Vec3 unit(const Vec3& a)
{
    const double l = std::sqrt(dot(a, a));
    return l > 1e-12 ? a * (1.0 / l) : Vec3{0, 0, 1};
}
// Two directions square to d, u x v = d.
void frame(const Vec3& d, Vec3& u, Vec3& v)
{
    const Vec3 other = std::abs(d[2]) < 0.9 ? Vec3{0, 0, 1} : Vec3{1, 0, 0};
    u = unit(cross(other, d));
    v = cross(d, u);
}
// d turned by `angle` away from itself, towards the side `around` (radians) picks.
Vec3 turned(const Vec3& d, double angle, double around)
{
    Vec3 u, v;
    frame(d, u, v);
    const Vec3 side = u * std::cos(around) + v * std::sin(around);
    return unit(d * std::cos(angle) + side * std::sin(angle));
}

// A unit sphere made of triangles (an icosahedron, its faces split `level` times).
const Mesh& unitSphere(int level)
{
    static std::map<int, Mesh> made;
    static std::mutex lock;
    std::lock_guard<std::mutex> hold(lock);
    if (const auto it = made.find(level); it != made.end())
        return it->second;
    const double t = (1.0 + std::sqrt(5.0)) / 2.0;
    std::vector<Vec3> p = {{-1, t, 0}, {1, t, 0}, {-1, -t, 0}, {1, -t, 0}, {0, -1, t}, {0, 1, t},
                           {0, -1, -t}, {0, 1, -t}, {t, 0, -1}, {t, 0, 1}, {-t, 0, -1}, {-t, 0, 1}};
    for (Vec3& q : p)
        q = unit(q);
    std::vector<std::array<std::uint32_t, 3>> f = {{0, 11, 5}, {0, 5, 1},  {0, 1, 7},   {0, 7, 10}, {0, 10, 11},
                                                   {1, 5, 9},  {5, 11, 4}, {11, 10, 2}, {10, 7, 6}, {7, 1, 8},
                                                   {3, 9, 4},  {3, 4, 2},  {3, 2, 6},   {3, 6, 8},  {3, 8, 9},
                                                   {4, 9, 5},  {2, 4, 11}, {6, 2, 10},  {8, 6, 7},  {9, 8, 1}};
    for (int l = 0; l < level; ++l) {
        std::map<std::pair<std::uint32_t, std::uint32_t>, std::uint32_t> mid;
        const auto middle = [&](std::uint32_t a, std::uint32_t b) {
            const auto key = std::minmax(a, b);
            if (const auto it = mid.find(key); it != mid.end())
                return it->second;
            p.push_back(unit((p[a] + p[b]) * 0.5));
            return mid[key] = std::uint32_t(p.size() - 1);
        };
        std::vector<std::array<std::uint32_t, 3>> next;
        for (const auto& [a, b, c] : f) {
            const std::uint32_t ab = middle(a, b), bc = middle(b, c), ca = middle(c, a);
            next.push_back({a, ab, ca});
            next.push_back({b, bc, ab});
            next.push_back({c, ca, bc});
            next.push_back({ab, bc, ca});
        }
        f = std::move(next);
    }
    Mesh m;
    for (const Vec3& q : p)
        for (int c = 0; c < 3; ++c)
            m.positions.push_back(float(q[c]));
    for (const auto& tri : f)
        for (std::uint32_t i : tri)
            m.indices.push_back(i);
    return made[level] = m;
}

struct Segment {
    Vec3 a, b;
    double ra, rb;
    int ribs = 0;  // (slice 158) a cactus's: fluted round
};
// A crystal (slice 158): six-sided, from its foot a to its point b, r across its faces.
struct Crystal {
    Vec3 a, b;
    double r;
};
struct Clump {
    Vec3 c;
    Vec3 e1, e2, e3;  // its axes (right-handed)
    double a, b, h;   // half sizes along them
    double lumpy;     // how lumpy (share of its size)
};

struct Tree {
    std::vector<Segment> wood;
    std::vector<Clump> leaves;
    std::vector<Crystal> crystals;  // (slice 158; with the foliage)
    std::vector<Clump> lumps;       // (slice 158; with the wood: a crystal tree's rock)
    std::vector<Clump> fruit;       // (slice 172; its own: coconuts, dates, fruit, pupils)
    double crownBottom = -1.0;  // where a rounded crown starts (none: below 0)
};

Clump round(const Vec3& c, double r, double squash = 1.0)
{
    return {c, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}, r, r, r * squash, 0.28};
}

// Branching, for broadleaf and dead trees: a branch from p along d, then its children.
struct Grower {
    const TreeSpec& s;
    Tree& t;
    std::mt19937& rng;
    double minR;
    int levels;
    double clumpR;
    bool dead;
    std::uniform_real_distribution<double> uni{0.0, 1.0};

    void grow(Vec3 p, Vec3 d, double length, double r, int level)
    {
        const int pieces = 3;
        const double end = r * 0.72;
        std::vector<Vec3> points{p};
        std::vector<double> radii{r};
        for (int i = 0; i < pieces; ++i) {
            const double wander = dead ? 0.45 : 0.22;
            d = unit(turned(d, wander * (uni(rng) - 0.3), uni(rng) * 2 * kPi) + Vec3{0, 0, dead ? -0.02 : 0.03});
            p = p + d * (length / pieces);
            points.push_back(p);
            radii.push_back(r + (end - r) * (i + 1.0) / pieces);
        }
        for (int i = 0; i < pieces; ++i)
            t.wood.push_back({points[std::size_t(i)], points[std::size_t(i) + 1], radii[std::size_t(i)],
                              radii[std::size_t(i) + 1]});
        const double childR = end * 0.68;
        if (level >= levels || childR < minR * 0.45) {
            if (s.leaves && !dead)
                t.leaves.push_back(round(p, clumpR * (0.8 + 0.4 * uni(rng)), 0.8));
            return;
        }
        const int children = 2 + int(std::lround(s.branches * 2.0)) - (dead && uni(rng) < 0.4 ? 1 : 0);
        for (int c = 0; c < children; ++c) {
            const double at = c == 0 ? 1.0 : 0.45 + 0.5 * uni(rng);
            const std::size_t i = std::min<std::size_t>(std::size_t(at * pieces), std::size_t(pieces));
            const Vec3 from = points[i];
            const Vec3 along = i > 0 ? unit(points[i] - points[i - 1]) : d;
            const Vec3 dir = turned(along, (c == 0 ? 0.2 : 0.6) + 0.4 * uni(rng), c * 2.4 + uni(rng));
            double len = length * (0.62 + 0.15 * uni(rng));
            if (dead && uni(rng) < 0.3)
                len *= 0.4;  // broken off
            grow(from, dir, len, childR * (c == 0 ? 1.0 : 0.85), level + 1);
        }
        // Inner foliage, so the crown isn't hollow.
        if (s.leaves && !dead && level >= levels - 1)
            t.leaves.push_back(round(points[std::size_t(pieces / 2 + 1)], clumpR * 0.85, 0.8));
    }
};

Tree skeleton(const TreeSpec& s, double minR)
{
    const double k = 1.0 / s.scale;
    const double H = s.height * k, W = s.crownWidth * k, R0 = std::max(s.trunkDiameter * k / 2, minR);
    std::mt19937 rng(s.seed * 2654435761u + std::uint32_t(s.kind) * 97u);
    std::uniform_real_distribution<double> uni(0.0, 1.0);
    Tree t;
    const double foliage = 0.7 + 0.6 * s.foliage;
    switch (s.kind) {
    case TreeKind::Broadleaf:
    case TreeKind::Dead: {
        const bool dead = s.kind == TreeKind::Dead;
        const double trunkTop = H * (dead ? 0.42 : 0.36);
        t.crownBottom = trunkTop;
        Vec3 p{0, 0, -0.4 * R0};
        for (int i = 0; i < 3; ++i) {
            const Vec3 q = Vec3{(uni(rng) - 0.5) * R0 * 0.6, (uni(rng) - 0.5) * R0 * 0.6, trunkTop * (i + 1) / 3.0};
            t.wood.push_back({p, q, R0 * (1.0 - 0.08 * i), R0 * (0.92 - 0.08 * i)});
            p = q;
        }
        Grower g{s, t, rng, minR, 2 + int(std::lround(s.branches * 1.4)), W * (0.075 + 0.05 * s.foliage), dead};
        const int mains = 3 + int(std::lround(s.branches * 3.0));
        const double r = R0 * 0.72 * 0.6;
        for (int i = 0; i < mains; ++i) {
            const double az = i * 2 * kPi / mains + uni(rng) * 0.6;
            const double up = dead ? 0.3 + 0.9 * uni(rng) : 0.25 + 0.55 * uni(rng);
            const Vec3 d = unit({std::cos(az), std::sin(az), up});
            g.grow(p, d, W * 0.36, r, 1);
        }
        g.grow(p, {0, 0, 1}, (H - trunkTop) * 0.35, r * 1.1, 1);  // the leader
        break;
    }
    case TreeKind::Conifer: {
        const int pieces = 8;
        const double tip = s.leaves ? 0.95 * H : H;  // under the top clump
        for (int i = 0; i < pieces; ++i) {
            const double z0 = -0.4 * R0 + (tip + 0.4 * R0) * i / pieces, z1 = -0.4 * R0 + (tip + 0.4 * R0) * (i + 1) / pieces;
            t.wood.push_back({{0, 0, z0}, {0, 0, z1}, std::max(R0 * (1.0 - double(i) / pieces), minR),
                              std::max(R0 * (1.0 - double(i + 1) / pieces), minR)});
        }
        const int tiers = 9 + int(std::lround(s.branches * 10.0));
        for (int i = 0; i < tiers; ++i) {
            const double f = double(i) / (tiers - 1);
            const double z = H * (0.16 + 0.76 * f);
            const double reach = (W / 2) * std::pow(1.0 - f, 0.9) * (0.85 + 0.25 * uni(rng)) + 0.04 * W;
            const int around = 5 + int(uni(rng) * 3);
            const double trunkR = std::max(R0 * (1.0 - z / H), minR);
            for (int b = 0; b < around; ++b) {
                const double az = b * 2 * kPi / around + uni(rng) * 0.7 + i * 0.9;
                Vec3 d = unit({std::cos(az), std::sin(az), -0.15 - 0.15 * uni(rng)});
                Vec3 p{0, 0, z};
                const double r = std::max(trunkR * 0.4, minR);
                for (int j = 0; j < 2; ++j) {
                    const Vec3 q = p + d * (reach / 2);
                    t.wood.push_back({p, q, j == 0 ? r : r * 0.75, j == 0 ? r * 0.75 : r * 0.5});
                    p = q;
                    d = unit(d + Vec3{0, 0, -0.2});
                }
                if (s.leaves) {
                    const double cr = std::max(reach * 0.36, W * 0.065) * foliage;
                    const Vec3 tip = p;
                    for (double at : {0.45, 0.78, 1.0}) {
                        const Vec3 c = Vec3{tip[0] * at, tip[1] * at, z + (tip[2] - z) * at};
                        t.leaves.push_back(round(c, cr * (1.15 - 0.35 * at), 0.65));
                    }
                }
            }
        }
        if (s.leaves) {
            Clump top = round({0, 0, H * 0.92}, W * 0.07 * foliage, 1.9);
            t.leaves.push_back(top);
        }
        break;
    }
    case TreeKind::Palm: {
        const PalmStyle style = s.palm;
        const double Ht = H * (style == PalmStyle::Coconut ? 0.84 : 0.8);
        const double bend = style == PalmStyle::Coconut ? H * 0.12 * (0.5 + uni(rng)) : H * 0.015 * uni(rng);
        const double az = uni(rng) * 2 * kPi;
        const auto at = [&](double f) {
            return Vec3{std::cos(az) * bend * f * f, std::sin(az) * bend * f * f, -0.4 * R0 + (Ht + 0.4 * R0) * f};
        };
        const int pieces = 10;
        for (int i = 0; i < pieces; ++i) {
            const double f0 = double(i) / pieces, f1 = double(i + 1) / pieces;
            t.wood.push_back({at(f0), at(f1), R0 * (1.0 - 0.3 * f0 + (i == 0 ? 0.25 : 0.0)), R0 * (1.0 - 0.3 * f1)});
        }
        const Vec3 top = at(1.0);
        t.leaves.push_back(round(top, R0 * 1.15, 1.2));
        if (style == PalmStyle::Date) {
            // Old leaf bases up the trunk in a criss-cross (slice 175): short stubs, each slanting up one
            // way or the other round the trunk, every other row half a stub along, so they cross in a
            // diamond lattice; each stands out from the trunk, its top edge proud.
            const int rows = std::clamp(int(Ht / (0.7 * R0)), 12, 90), round = 8;
            for (int i = 1; i < rows; ++i) {
                const double f = double(i) / rows;
                const Vec3 c = at(f);
                const double rr = R0 * (1.0 - 0.3 * f);
                for (int j = 0; j < round; ++j) {
                    const double a = (j + 0.5 * (i % 2)) * 2 * kPi / round;
                    const Vec3 out{std::cos(a), std::sin(a), 0}, round_{-std::sin(a), std::cos(a), 0};
                    const double lean = (j % 2 == 0) == (i % 2 == 0) ? 1.0 : -1.0;
                    const Vec3 along = unit(round_ * lean + Vec3{0, 0, 1.0});  // (45 degrees, one way or the other)
                    const Vec3 across = cross(out, along);
                    Clump stub{c + out * (rr * 0.95), along, across, out, std::max(rr * 0.7, minR), std::max(rr * 0.2, minR),
                               std::max(rr * 0.22, minR), 0.1};
                    t.lumps.push_back(stub);
                }
            }
        }
        if (style == PalmStyle::Fan) {
            // Fan leaves: long stalks out from the top, a round pleated fan at each end.
            const int leaves = 12 + int(std::lround(s.branches * 8.0));
            const double reach = W / 2 * 0.62;
            for (int i = 0; i < leaves; ++i) {
                const double a = i * 2.39996 + uni(rng) * 0.3;  // (the golden angle: spread round)
                const double up = 1.1 - 1.5 * uni(rng);
                const Vec3 d = unit({std::cos(a), std::sin(a), up});
                const Vec3 end = top + d * (reach * (0.75 + 0.3 * uni(rng)));
                t.wood.push_back({top, end, std::max(R0 * 0.12, minR), std::max(R0 * 0.08, minR)});
                if (s.leaves) {
                    // The fan faces out along its stalk, standing up from the stalk's end, tipped back.
                    const Vec3 side = unit(cross({0, 0, 1}, std::abs(d[2]) > 0.95 ? Vec3{1, 0, 0} : d));
                    const Vec3 face = unit(d + Vec3{0, 0, -0.35});
                    const Vec3 rise = cross(face, side);
                    const double fanR = W * 0.12 * foliage;
                    Clump fan{end + rise * (fanR * 0.55), side, rise, face, fanR * 1.1, fanR, std::max(minR * 1.1, fanR * 0.1), 0.2};
                    t.leaves.push_back(fan);
                }
            }
            break;
        }
        if (s.fruit && s.leaves) {
            // Coconuts in a cluster under the crown; dates in hanging bunches.
            const int bunches = style == PalmStyle::Coconut ? 1 : 4;
            const double nut = style == PalmStyle::Coconut ? std::max(110.0 * k, minR * 1.4) : std::max(18.0 * k, minR * 1.3);
            for (int b = 0; b < bunches; ++b) {
                const double a = b * 2 * kPi / bunches + uni(rng);
                if (style == PalmStyle::Coconut) {
                    const int n = 5 + int(uni(rng) * 4);
                    for (int j = 0; j < n; ++j) {
                        const double aj = j * 2 * kPi / n + uni(rng) * 0.4;
                        const Vec3 c = top + Vec3{std::cos(aj) * (R0 * 0.9 + nut * 0.8), std::sin(aj) * (R0 * 0.9 + nut * 0.8),
                                                  -R0 * 0.5 - nut * (0.4 + 0.8 * (j % 2))};
                        Clump ball = round(c, nut, 1.1);
                        ball.lumpy = 0.04;
                        t.fruit.push_back(ball);
                    }
                } else {
                    // A bunch: a strand hanging from under the crown, dates round its lower half.
                    const Vec3 from = top + Vec3{std::cos(a) * R0 * 0.8, std::sin(a) * R0 * 0.8, -R0 * 0.2};
                    const Vec3 to = from + Vec3{std::cos(a) * R0 * 1.6, std::sin(a) * R0 * 1.6, -R0 * 3.2};
                    t.wood.push_back({from, to, std::max(nut * 0.35, minR), std::max(nut * 0.3, minR)});
                    for (int j = 0; j < 14; ++j) {
                        const double f = 0.35 + 0.65 * uni(rng), aj = uni(rng) * 2 * kPi;
                        const Vec3 on = from + (to - from) * f;
                        const Vec3 c = on + Vec3{std::cos(aj) * nut * 1.4, std::sin(aj) * nut * 1.4, -nut * 0.5};
                        Clump date = round(c, nut, 1.5);
                        date.lumpy = 0.0;
                        t.fruit.push_back(date);
                    }
                }
            }
        }
        const int fronds = (style == PalmStyle::Date ? 14 : 8) + int(std::lround(s.branches * (style == PalmStyle::Date ? 10.0 : 6.0)));
        const double length = W / 2 * (style == PalmStyle::Date ? 0.95 : 1.05);
        const double droop = style == PalmStyle::Date ? 0.14 : 0.28;
        for (int i = 0; i < fronds; ++i) {
            const double a = i * 2 * kPi / fronds + uni(rng) * 0.4;
            Vec3 d = unit({std::cos(a), std::sin(a), (style == PalmStyle::Date ? 1.4 : 0.9) - (style == PalmStyle::Date ? 1.1 : 0.7) * uni(rng)});
            Vec3 p = top;
            const int steps = 8;
            const double step = length / steps;
            for (int j = 0; j < steps; ++j) {
                const Vec3 q = p + d * step;
                const double f = (j + 0.5) / steps;
                t.wood.push_back({p, q, std::max(R0 * 0.14 * (1 - f), minR), std::max(R0 * 0.14 * (1 - f - 1.0 / steps), minR)});
                if (s.leaves && j >= 1) {
                    const Vec3 e1 = unit(q - p);
                    const Vec3 e2 = unit(cross({0, 0, 1}, e1));
                    const Vec3 e3 = cross(e1, e2);
                    const double w = W * 0.07 * std::sin(kPi * f) * foliage + minR;
                    t.leaves.push_back({(p + q) * 0.5, e1, e2, e3, step * 0.62, w, std::max(minR * 1.1, w * 0.16), 0.12});
                }
                p = q;
                d = unit(d + Vec3{0, 0, -droop});
            }
        }
        break;
    }
    // ---- Slice 120: more kinds ----
    case TreeKind::Willow: {
        // A short trunk; arching boughs; long strands hanging nearly to the ground.
        const double trunkTop = H * 0.32;
        Vec3 p{0, 0, -0.4 * R0};
        const Vec3 top{(uni(rng) - 0.5) * R0, (uni(rng) - 0.5) * R0, trunkTop};
        t.wood.push_back({p, top, R0, R0 * 0.85});
        const int boughs = 4 + int(std::lround(s.branches * 3));
        for (int i = 0; i < boughs; ++i) {
            const double az = i * 2 * kPi / boughs + uni(rng) * 0.5;
            Vec3 d = unit({std::cos(az), std::sin(az), 1.1});
            Vec3 q = top;
            double r = R0 * 0.55;
            std::vector<Vec3> along{q};
            for (int j = 0; j < 3; ++j) {
                const Vec3 n = q + d * (W * 0.16);
                t.wood.push_back({q, n, r, r * 0.75});
                q = n;
                r *= 0.75;
                d = unit(d + Vec3{0, 0, -0.35});  // arching over
                along.push_back(q);
            }
            const int strands = 5 + int(std::lround(s.branches * 7));
            for (int k2 = 0; k2 < strands; ++k2) {
                // From somewhere on the bough's outer part, out a little, then down.
                const double at = 0.4 + 0.6 * uni(rng);
                const std::size_t seg = std::min<std::size_t>(std::size_t(at * 3), 2);
                const Vec3 from = along[seg] + (along[seg + 1] - along[seg]) * (at * 3 - double(seg));
                const Vec3 out = unit({from[0] + (uni(rng) - 0.5) * W * 0.1, from[1] + (uni(rng) - 0.5) * W * 0.1, 0});
                const double drop = from[2] - H * (0.08 + 0.15 * uni(rng));
                Vec3 a = from;
                const int pieces = 6;
                for (int j = 1; j <= pieces; ++j) {
                    const double f = double(j) / pieces;
                    const Vec3 b = from + out * (W * 0.07 * std::sqrt(f)) + Vec3{0, 0, -drop * f * f * 0.6 - drop * f * 0.4};
                    t.wood.push_back({a, b, minR, minR});
                    if (s.leaves) {
                        const Vec3 e1 = unit(b - a);
                        Vec3 side = cross({0, 0, 1}, e1);
                        if (dot(side, side) < 1e-12)
                            side = {1, 0, 0};
                        const Vec3 e2 = unit(side);
                        const double w = std::max(W * 0.022 * foliage, minR * 1.4);
                        t.leaves.push_back({(a + b) * 0.5, e1, e2, cross(e1, e2), std::hypot(b[0] - a[0], b[1] - a[1], b[2] - a[2]) * 0.65, w, w, 0.15});
                    }
                    a = b;
                }
            }
        }
        break;
    }
    case TreeKind::Birch: {
        // One or two slender trunks; short branches climbing them; a narrow oval crown.
        const int trunks = uni(rng) < 0.4 ? 2 : 1;
        for (int tr = 0; tr < trunks; ++tr) {
            const double az = uni(rng) * 2 * kPi, lean = trunks == 2 ? 0.08 : 0.02;
            const Vec3 dir = unit({std::cos(az) * lean, std::sin(az) * lean, 1});
            const double r0 = R0 * (trunks == 2 ? 0.8 : 1.0);
            const Vec3 foot{std::cos(az) * r0 * (trunks - 1), std::sin(az) * r0 * (trunks - 1), -0.4 * R0};
            const int pieces = 6;
            Vec3 a = foot;
            for (int j = 1; j <= pieces; ++j) {
                const Vec3 b = foot + dir * (H * 0.93 * j / pieces) + Vec3{(uni(rng) - 0.5) * r0 * 0.6, (uni(rng) - 0.5) * r0 * 0.6, 0};
                t.wood.push_back({a, b, r0 * (1 - 0.8 * (j - 1.0) / pieces), r0 * (1 - 0.8 * double(j) / pieces)});
                // Branches up the trunk's top two thirds, shorter higher up.
                if (j >= 2) {
                    const int n = 2 + int(std::lround(s.branches * 3));
                    for (int bi = 0; bi < n; ++bi) {
                        const double f = double(j) / pieces;
                        const double len = W * 0.42 * (1.15 - f) * (0.7 + 0.5 * uni(rng));
                        const Vec3 from = a + (b - a) * uni(rng);
                        const Vec3 d = turned({0, 0, 1}, 0.45 + 0.35 * uni(rng), uni(rng) * 2 * kPi);
                        const Vec3 end = from + d * len;
                        t.wood.push_back({from, end, std::max(r0 * 0.25, minR), minR});
                        if (s.leaves) {
                            const double cr = W * (0.07 + 0.04 * s.foliage);
                            t.leaves.push_back(round(end, cr * (0.8 + 0.4 * uni(rng)), 1.1));
                            t.leaves.push_back(round(from + (end - from) * 0.55, cr * 0.75, 1.1));
                        }
                    }
                }
                a = b;
            }
            if (s.leaves)
                t.leaves.push_back(round(a, W * 0.08 * foliage, 1.3));
        }
        break;
    }
    case TreeKind::Cypress: {
        // A flame-shaped column of foliage round a straight trunk.
        const double tip = s.leaves ? 0.9 * H : H;
        const int pieces = 6;
        for (int i = 0; i < pieces; ++i) {
            const double z0 = -0.4 * R0 + (tip + 0.4 * R0) * i / pieces, z1 = -0.4 * R0 + (tip + 0.4 * R0) * (i + 1) / pieces;
            t.wood.push_back({{0, 0, z0}, {0, 0, z1}, std::max(R0 * (1.0 - double(i) / pieces), minR),
                              std::max(R0 * (1.0 - double(i + 1) / pieces), minR)});
        }
        const double base = H * 0.06;
        const int layers = 10 + int(std::lround(s.branches * 10));
        for (int i = 0; i < layers; ++i) {
            const double f = (i + 0.5) / layers;
            const double z = base + (H - base) * f;
            const double rr = (W / 2) * (f < 0.3 ? 0.75 + 0.8 * f : (1.0 - f) / 0.7) * (0.9 + 0.2 * uni(rng));
            const double cr = std::max(rr * 0.7, W * 0.05) * (0.8 + 0.3 * s.foliage);
            // Short branches out to the clumps, so they hold on.
            const int around = 3 + int(uni(rng) * 2);
            for (int b = 0; b < around; ++b) {
                const double az = b * 2 * kPi / around + uni(rng) + i * 1.3;
                const Vec3 c{std::cos(az) * rr * 0.45, std::sin(az) * rr * 0.45, z};
                t.wood.push_back({{0, 0, z - rr * 0.3}, c, minR * 1.5, minR});
                if (s.leaves)
                    t.leaves.push_back(round(c, cr, 1.6));
            }
        }
        if (s.leaves)
            t.leaves.push_back(round({0, 0, H * 0.96}, W * 0.05 * foliage, 2.0));
        break;
    }
    case TreeKind::Fruit: {
        // A short trunk and a broad round crown, fruit hanging from it.
        const double trunkTop = H * 0.38;
        t.crownBottom = trunkTop;
        Vec3 p{0, 0, -0.4 * R0};
        for (int i = 0; i < 2; ++i) {
            const Vec3 q{(uni(rng) - 0.5) * R0 * 0.8, (uni(rng) - 0.5) * R0 * 0.8, trunkTop * (i + 1) / 2.0};
            t.wood.push_back({p, q, R0 * (1.0 - 0.1 * i), R0 * (0.9 - 0.1 * i)});
            p = q;
        }
        Grower g{s, t, rng, minR, 2 + int(std::lround(s.branches)), W * (0.09 + 0.05 * s.foliage), false};
        const int mains = 4 + int(std::lround(s.branches * 2.0));
        for (int i = 0; i < mains; ++i) {
            const double az = i * 2 * kPi / mains + uni(rng) * 0.6;
            g.grow(p, unit({std::cos(az), std::sin(az), 0.55 + 0.4 * uni(rng)}), W * 0.36, R0 * 0.45, 1);
        }
        break;
    }
    case TreeKind::Bush: {
        // No trunk: stems from the ground, foliage heaped over them.
        t.crownBottom = 0.0;
        const int stems = 5 + int(std::lround(s.branches * 5));
        for (int i = 0; i < stems; ++i) {
            const double az = i * 2 * kPi / stems + uni(rng) * 0.7;
            const Vec3 d = unit({std::cos(az) * (0.4 + 0.5 * uni(rng)), std::sin(az) * (0.4 + 0.5 * uni(rng)), 1});
            const Vec3 a{0, 0, -0.2 * R0};
            const Vec3 b = a + d * (H * (0.55 + 0.25 * uni(rng)));
            t.wood.push_back({a, b, R0, minR});
            if (s.leaves) {
                const double cr = W * (0.16 + 0.08 * s.foliage);
                t.leaves.push_back(round(b, cr * (0.8 + 0.3 * uni(rng)), 0.85));
                t.leaves.push_back(round(a + (b - a) * 0.5, cr * 0.85, 0.85));
            }
        }
        break;
    }
    // ---- Slice 158: bamboo, cactus, pine ----
    case TreeKind::Bamboo: {
        // Canes from a clump at the foot, leaning out a little, jointed every 300 mm or so; twigs
        // from the upper joints, a spray of leaves on each, and one at each cane's tip.
        const int canes = 5 + int(std::lround(s.branches * 10));
        const double spread = W * 0.12, node = std::max(300.0 * k, 4 * minR);
        for (int i = 0; i < canes; ++i) {
            const double az = 2 * kPi * uni(rng), at = spread * std::sqrt(uni(rng));
            const double tall = H * (0.62 + 0.38 * uni(rng)), r = R0 * (0.7 + 0.3 * uni(rng)), lean = 0.04 + 0.1 * uni(rng);
            Vec3 p{std::cos(az) * at, std::sin(az) * at, -0.3 * r};
            const int joints = std::max(3, int(tall / node));
            for (int j = 0; j < joints; ++j) {
                const double f0 = double(j) / joints, f1 = double(j + 1) / joints;
                const double bend = lean * (0.3 + f1);  // (more toward the top)
                const Vec3 d = unit({std::cos(az) * bend, std::sin(az) * bend, 1.0});
                const Vec3 q = p + d * (tall / joints);
                t.wood.push_back({p, q, r * (1 - 0.4 * f0), r * (1 - 0.4 * f1)});
                // Its joint: a ring a little wider.
                t.wood.push_back({q - d * (0.3 * r), q + d * (0.3 * r), r * (1.18 - 0.4 * f1), r * (1.18 - 0.4 * f1)});
                if (s.leaves && f1 > 0.45 && (j % 2 == 1 || f1 > 0.8)) {
                    const double ta = 2 * kPi * uni(rng);
                    const Vec3 out = unit({std::cos(ta), std::sin(ta), 0.45});
                    const Vec3 tip = q + out * (W * 0.07);
                    t.wood.push_back({q, tip, std::max(0.35 * r, minR), minR});
                    Clump spray;
                    spray.e1 = unit({out[0], out[1], 0.15});
                    spray.e2 = unit(cross({0, 0, 1}, spray.e1));
                    spray.e3 = cross(spray.e1, spray.e2);
                    spray.c = tip + spray.e1 * (W * 0.05 * foliage);
                    spray.a = W * (0.07 + 0.03 * uni(rng)) * foliage, spray.b = W * 0.028 * foliage, spray.h = W * 0.012;
                    spray.lumpy = 0.25;
                    t.leaves.push_back(spray);
                }
                p = q;
            }
            if (s.leaves) {
                Clump top = round(p + Vec3{0, 0, W * 0.03}, W * 0.045 * foliage, 1.6);
                top.lumpy = 0.25;
                t.leaves.push_back(top);
            }
        }
        break;
    }
    case TreeKind::Cactus: {
        // A saguaro: a ribbed column, rounded on top; arms out sideways and up from it, as many as
        // the branches ask; flowers on the tops.
        const int ribs = 12;
        const double top = H - R0;
        const int pieces = 6;
        for (int j = 0; j < pieces; ++j) {
            Segment g{{0, 0, -0.3 * R0 + (top + 0.3 * R0) * j / pieces}, {0, 0, -0.3 * R0 + (top + 0.3 * R0) * (j + 1) / pieces}, R0, R0};
            g.ribs = ribs;
            t.wood.push_back(g);
        }
        std::vector<Vec3> tops{{0, 0, top}};
        const int arms = int(std::lround(s.branches * 4));
        for (int i = 0; i < arms; ++i) {
            const double az = i * 2 * kPi / std::max(arms, 1) + (uni(rng) - 0.5) * 0.8;
            const double from = H * (0.3 + 0.25 * uni(rng)), out = R0 * (2.0 + 0.8 * uni(rng)), ra = R0 * (0.62 + 0.15 * uni(rng));
            const double up = std::min(H * (0.2 + 0.2 * uni(rng)), top - from - ra);
            const Vec3 dir{std::cos(az), std::sin(az), 0};
            const Vec3 elbow = Vec3{0, 0, from} + dir * out + Vec3{0, 0, 0.6 * ra};
            Segment a1{{0, 0, from}, elbow, ra, ra};
            a1.ribs = ribs;
            t.wood.push_back(a1);
            Segment a2{elbow, elbow + Vec3{0, 0, std::max(up, ra)}, ra, ra * 0.95};
            a2.ribs = ribs;
            t.wood.push_back(a2);
            tops.push_back(a2.b);
        }
        if (s.leaves)
            for (const Vec3& p : tops) {
                const int flowers = 3 + int(std::lround(2 * s.foliage));
                const double rr = std::hypot(1.0, 1.0) > 0 ? R0 * 0.45 : 0;
                for (int f = 0; f < flowers; ++f) {
                    const double az = f * 2 * kPi / flowers + uni(rng) * 0.5;
                    Clump fl = round(p + Vec3{std::cos(az) * rr, std::sin(az) * rr, R0 * 0.75}, std::max(R0 * 0.22, minR * 1.5), 0.7);
                    fl.lumpy = 0.15;
                    t.leaves.push_back(fl);
                }
            }
        break;
    }
    case TreeKind::Pine: {
        // A Scots pine: a tall straight trunk (a little kinked), bare most of the way; a few boughs
        // high up rising then levelling, a flat-topped clump at each end and one on top.
        const double trunkTop = H * 0.9;
        Vec3 a{0, 0, -0.4 * R0};
        const int pieces = 6;
        for (int j = 1; j <= pieces; ++j) {
            const double f = double(j) / pieces;
            const Vec3 b{(uni(rng) - 0.5) * W * 0.03, (uni(rng) - 0.5) * W * 0.03, trunkTop * f};
            t.wood.push_back({a, b, R0 * (1 - 0.65 * (j - 1.0) / pieces), R0 * (1 - 0.65 * f)});
            a = b;
        }
        const int boughs = 4 + int(std::lround(s.branches * 5));
        for (int i = 0; i < boughs; ++i) {
            const double az = i * 2.4 + uni(rng) * 0.6, z = H * (0.55 + 0.3 * uni(rng));
            const double reach = W * (0.25 + 0.2 * uni(rng)) * (1.1 - (z / H - 0.55));
            const Vec3 dir{std::cos(az), std::sin(az), 0};
            const Vec3 from{0, 0, z}, bend = from + dir * (reach * 0.45) + Vec3{0, 0, reach * 0.35}, end = bend + dir * (reach * 0.55);
            const double r = R0 * 0.32;
            t.wood.push_back({from, bend, r, r * 0.7});
            t.wood.push_back({bend, end, r * 0.7, r * 0.45});
            if (s.leaves) {
                t.leaves.push_back(round(end + Vec3{0, 0, W * 0.04}, W * (0.12 + 0.05 * uni(rng)) * foliage, 0.45));
                t.leaves.push_back(round(bend + Vec3{0, 0, W * 0.05}, W * 0.08 * foliage, 0.5));
            }
        }
        if (s.leaves)
            t.leaves.push_back(round(a + Vec3{0, 0, W * 0.03}, W * 0.13 * foliage, 0.5));
        break;
    }
    case TreeKind::Alien: {
        switch (s.alien) {
        case AlienStyle::Pods: {
            // Curving stalks rising from the ground, a pod swelling at each top, smaller ones on the way.
            const int stalks = 3 + int(std::lround(s.branches * 4));
            for (int i = 0; i < stalks; ++i) {
                const double az = i * 2 * kPi / stalks + uni(rng) * 0.5, spin = (uni(rng) - 0.5) * 3.0;
                const double reach = W * (0.18 + 0.2 * uni(rng)), tall = H * (0.55 + 0.4 * uni(rng));
                Vec3 a{0, 0, -0.4 * R0};
                const int pieces = 8;
                for (int j = 1; j <= pieces; ++j) {
                    const double f = double(j) / pieces, ang = az + spin * f;
                    const Vec3 b{std::cos(ang) * reach * std::sin(f * kPi * 0.6), std::sin(ang) * reach * std::sin(f * kPi * 0.6), tall * f};
                    t.wood.push_back({a, b, R0 * 0.6 * (1.1 - 0.6 * (j - 1.0) / pieces), R0 * 0.6 * (1.1 - 0.6 * f)});
                    if (j == 3 || j == 6) {
                        Clump bud = round(b, R0 * 0.9, 1.3);
                        bud.lumpy = 0.06;
                        t.leaves.push_back(bud);
                    }
                    a = b;
                }
                Clump pod = round(a + Vec3{0, 0, R0 * 1.4}, W * (0.08 + 0.05 * s.foliage) * (0.8 + 0.4 * uni(rng)), 1.4);
                pod.lumpy = 0.05;
                t.leaves.push_back(pod);
            }
            break;
        }
        case AlienStyle::Eyestalks: {
            // (Slice 172.) Curving stalks from the ground, an eye on each, its pupil looking out.
            const int stalks = 3 + int(std::lround(s.branches * 5));
            for (int i = 0; i < stalks; ++i) {
                const double az = i * 2 * kPi / stalks + uni(rng) * 0.5, spin = (uni(rng) - 0.5) * 2.0;
                const double reach = W * (0.2 + 0.18 * uni(rng)), tall = H * (0.5 + 0.38 * uni(rng));
                Vec3 a{0, 0, -0.4 * R0};
                const int pieces = 8;
                Vec3 last{0, 0, 1};
                for (int j = 1; j <= pieces; ++j) {
                    const double f = double(j) / pieces, ang = az + spin * f;
                    const Vec3 b{std::cos(ang) * reach * std::sin(f * kPi * 0.5), std::sin(ang) * reach * std::sin(f * kPi * 0.5),
                                 tall * f};
                    t.wood.push_back({a, b, R0 * 0.45 * (1.1 - 0.5 * (j - 1.0) / pieces), R0 * 0.45 * (1.1 - 0.5 * f)});
                    last = unit(b - a);
                    a = b;
                }
                const double eye = W * (0.06 + 0.035 * s.foliage) * (0.8 + 0.4 * uni(rng));
                const Vec3 c = a + last * (eye * 0.8);
                Clump ball = round(c, eye);
                ball.lumpy = 0.0;
                t.leaves.push_back(ball);
                if (s.fruit) {
                    // Looking out (away from the middle), a little down or up.
                    Vec3 look{c[0], c[1], 0};
                    if (std::hypot(look[0], look[1]) < 1e-9)
                        look = {1, 0, 0};
                    look = unit(look + Vec3{0, 0, (uni(rng) - 0.6) * 0.8} * std::hypot(look[0], look[1]));
                    Vec3 e2, e3;
                    frame(look, e2, e3);
                    const double pr = eye * 0.48;
                    Clump pupil{c + look * (eye * 0.9), e2, e3, look, pr, pr, std::max(eye * 0.2, minR), 0.0};
                    t.fruit.push_back(pupil);
                }
            }
            break;
        }
        case AlienStyle::Spiral: {
            // A corkscrew trunk; flat disc caps stacked up it, smaller higher.
            const double coil = W * 0.12, turns = 2.0 + s.branches * 2.0;
            const int pieces = 32;
            Vec3 a{0, 0, -0.4 * R0};
            for (int j = 1; j <= pieces; ++j) {
                const double f = double(j) / pieces, ang = f * turns * 2 * kPi;
                const Vec3 b{std::cos(ang) * coil * std::min(1.0, f * 4), std::sin(ang) * coil * std::min(1.0, f * 4), H * 0.9 * f};
                t.wood.push_back({a, b, R0 * (1.0 - 0.6 * (j - 1.0) / pieces), R0 * (1.0 - 0.6 * f)});
                if (j % 6 == 5) {
                    const double size = (W / 2) * (1.05 - 0.75 * f) * (0.6 + 0.4 * s.foliage);
                    Clump disc = round(b, size, 0.16);
                    disc.lumpy = 0.08;
                    t.leaves.push_back(disc);
                }
                a = b;
            }
            Clump tipCap = round(a, W * 0.08, 0.5);
            tipCap.lumpy = 0.05;
            t.leaves.push_back(tipCap);
            break;
        }
        case AlienStyle::Tendrils: {
            // A squat trunk; tendrils writhing out and curling down, a bead at each end.
            const double trunkTop = H * 0.45;
            t.wood.push_back({{0, 0, -0.4 * R0}, {0, 0, trunkTop}, R0, R0 * 0.8});
            const int tendrils = 6 + int(std::lround(s.branches * 6));
            for (int i = 0; i < tendrils; ++i) {
                const double az = i * 2 * kPi / tendrils + uni(rng) * 0.4;
                Vec3 a{0, 0, trunkTop - R0 * uni(rng)};
                double heading = az, up = 1.2;
                const int pieces = 14;
                const double step = W * 0.5 / pieces * 1.6;
                for (int j = 1; j <= pieces; ++j) {
                    const double f = double(j) / pieces;
                    heading += (0.15 + 0.35 * f) * (i % 2 ? 1 : -1);  // curling more as it goes
                    up -= 0.22;
                    const Vec3 d = unit({std::cos(heading), std::sin(heading), up});
                    const Vec3 b = a + d * step;
                    t.wood.push_back({a, b, R0 * 0.45 * (1.05 - (j - 1.0) / pieces), R0 * 0.45 * (1.05 - f)});
                    a = b;
                }
                Clump bead = round(a, std::max(R0 * 0.5, minR * 2) * (0.8 + 0.6 * s.foliage), 1.0);
                bead.lumpy = 0.03;
                t.leaves.push_back(bead);
            }
            break;
        }
        case AlienStyle::Mushroom: {
            // A great mushroom: a thick curved stalk under a broad cap; little ones round its foot.
            const double bend = (uni(rng) - 0.5) * W * 0.15;
            const auto at = [&](double f) { return Vec3{bend * f * f, 0, -0.4 * R0 + (H * 0.78 + 0.4 * R0) * f}; };
            const int pieces = 6;
            for (int j = 0; j < pieces; ++j)
                t.wood.push_back({at(double(j) / pieces), at(double(j + 1) / pieces), R0 * (1.3 - 0.4 * j / pieces),
                                  R0 * (1.3 - 0.4 * (j + 1.0) / pieces)});
            Clump cap = round(at(1.0) + Vec3{0, 0, H * 0.06}, W / 2 * (0.75 + 0.25 * s.foliage), 0.32);
            cap.lumpy = 0.07;
            t.leaves.push_back(cap);
            const int small = 2 + int(std::lround(s.branches * 3));
            for (int i = 0; i < small; ++i) {
                const double az = uni(rng) * 2 * kPi, d = R0 * (2.0 + 2.5 * uni(rng)), h = H * (0.1 + 0.12 * uni(rng));
                const Vec3 foot{std::cos(az) * d, std::sin(az) * d, -0.2 * R0};
                const Vec3 top = foot + Vec3{0, 0, h};
                t.wood.push_back({foot, top, std::max(R0 * 0.3, minR), std::max(R0 * 0.25, minR)});
                Clump c = round(top, h * 0.45, 0.4);
                c.lumpy = 0.06;
                t.leaves.push_back(c);
            }
            break;
        }
        case AlienStyle::Crystal: {
            // Pointed six-sided crystals from a lumpy rock: a tall one in the middle, the rest
            // leaning out round it, shorter the more they lean.
            Clump rock = round({0, 0, W * 0.02}, W * 0.24, 0.42);
            rock.lumpy = 0.3;
            t.wood.push_back({{0, 0, -0.2 * R0}, {0, 0, 0.2 * R0}, R0 * 0.5, R0 * 0.5});  // (holds the rock to the ground)
            t.lumps.push_back(rock);
            const int n = 5 + int(std::lround(s.branches * 9));
            for (int i = 0; i < n; ++i) {
                const double tilt = i == 0 ? 0.05 : 0.25 + 0.65 * uni(rng), az = 2 * kPi * uni(rng);
                const Vec3 d = turned({0, 0, 1}, tilt, az);
                const double off = i == 0 ? 0.0 : W * 0.1 * uni(rng);
                const Vec3 foot{std::cos(az) * off, std::sin(az) * off, W * 0.04};
                const double len = (i == 0 ? H * 0.95 : H * (0.35 + 0.4 * uni(rng)) * (1 - 0.45 * tilt));
                const double r = R0 * (i == 0 ? 1.0 : 0.45 + 0.4 * uni(rng)) * (0.7 + 0.6 * s.foliage);
                t.crystals.push_back({foot, foot + d * len, r});
            }
            break;
        }
        case AlienStyle::Coral: {
            // Branching coral: thick stems forking again and again, curving upward, a knob at
            // each tip.
            struct Grow {
                Vec3 p, d;
                double len, r;
                int level;
            };
            std::vector<Grow> todo;
            const int stems = 2 + int(std::lround(s.branches * 3));
            for (int i = 0; i < stems; ++i)
                todo.push_back({{0, 0, -0.3 * R0}, turned({0, 0, 1}, 0.15 + 0.3 * uni(rng), i * 2 * kPi / stems + uni(rng)), H * 0.32, R0, 0});
            const int levels = 3 + int(std::lround(s.branches * 1.5));
            while (!todo.empty()) {
                Grow g = todo.back();
                todo.pop_back();
                const Vec3 mid = g.p + g.d * (g.len * 0.5);
                const Vec3 d2 = unit(g.d + Vec3{0, 0, 0.35});
                const Vec3 end = mid + d2 * (g.len * 0.5);
                t.wood.push_back({g.p, mid, g.r, g.r * 0.92});
                t.wood.push_back({mid, end, g.r * 0.92, g.r * 0.82});
                if (g.level >= levels || g.r * 0.8 < minR) {
                    Clump tip = round(end, std::max(g.r * 1.35, minR * 1.6), 1.0);
                    tip.lumpy = 0.12;
                    t.leaves.push_back(tip);
                    continue;
                }
                for (int c = 0; c < 2; ++c)
                    todo.push_back({end, turned(d2, 0.35 + 0.3 * uni(rng), c * kPi + uni(rng) * 1.2), g.len * 0.72, g.r * 0.8, g.level + 1});
            }
            break;
        }
        }
        break;
    }
    }
    return t;
}

double reachUp(const Tree& t, double sz)
{
    double top = 0;
    for (const Segment& g : t.wood)
        top = std::max({top, g.a[2] * sz + g.ra, g.b[2] * sz + g.rb});
    for (const Clump& c : t.leaves)
        top = std::max(top, c.c[2] * sz + std::max({c.a * std::abs(c.e1[2]), c.b * std::abs(c.e2[2]), c.h * std::abs(c.e3[2])}));
    for (const Crystal& c : t.crystals)
        top = std::max({top, c.a[2] * sz + c.r, c.b[2] * sz});
    for (const Clump& c : t.lumps)
        top = std::max(top, c.c[2] * sz + c.h);
    for (const Clump& c : t.fruit)
        top = std::max(top, c.c[2] * sz + std::max({c.a, c.b, c.h}));
    return top;
}

double reachOut(const Tree& t, double sx)
{
    double out = 0;
    for (const Segment& g : t.wood)
        out = std::max({out, std::hypot(g.a[0], g.a[1]) * sx + g.ra, std::hypot(g.b[0], g.b[1]) * sx + g.rb});
    for (const Clump& c : t.leaves)
        out = std::max(out, std::hypot(c.c[0], c.c[1]) * sx + std::max({c.a, c.b}));
    for (const Crystal& c : t.crystals)
        out = std::max({out, std::hypot(c.a[0], c.a[1]) * sx + c.r, std::hypot(c.b[0], c.b[1]) * sx + c.r});
    for (const Clump& c : t.lumps)
        out = std::max(out, std::hypot(c.c[0], c.c[1]) * sx + std::max(c.a, c.b));
    for (const Clump& c : t.fruit)
        out = std::max(out, std::hypot(c.c[0], c.c[1]) * sx + std::max({c.a, c.b, c.h}));
    return out;
}

// Stretched (its positions, not its thicknesses) to the height and crown width asked for.
void fit(Tree& t, double H, double W)
{
    const auto solve = [](auto reach, double want) {
        double lo = 0.05, hi = 20.0;
        for (int i = 0; i < 40; ++i) {
            const double m = (lo + hi) / 2;
            (reach(m) < want ? lo : hi) = m;
        }
        return (lo + hi) / 2;
    };
    const double sz = solve([&](double v) { return reachUp(t, v); }, H);
    const double sx = solve([&](double v) { return reachOut(t, v); }, W / 2);
    const auto stretch = [&](Vec3& p) {
        p[0] *= sx;
        p[1] *= sx;
        if (p[2] > 0)
            p[2] *= sz;
    };
    for (Segment& g : t.wood) {
        stretch(g.a);
        stretch(g.b);
    }
    for (Clump& c : t.leaves)
        stretch(c.c);
    for (Crystal& c : t.crystals) {
        stretch(c.a);
        stretch(c.b);
    }
    for (Clump& c : t.lumps)
        stretch(c.c);
    for (Clump& c : t.fruit)
        stretch(c.c);
    if (t.crownBottom < 0)
        return;
    // A rounded crown: what was fitted to a box drawn in to the ellipsoid inside it (points
    // moved, so the branches still reach their clumps).
    const double bottom = t.crownBottom * sz;
    const double zc = (bottom + H) / 2, rz = (H - bottom) / 2, rx = W / 2;
    const auto round = [&](Vec3& p) {
        if (p[2] <= bottom)
            return;
        const double qx = p[0] / rx, qy = p[1] / rx, qz = (p[2] - zc) / rz;
        const double box = std::max(std::hypot(qx, qy), std::abs(qz));
        const double ball = std::sqrt(qx * qx + qy * qy + qz * qz);
        if (ball < 1e-9)
            return;
        const double w = std::clamp((p[2] - bottom) / (0.25 * rz), 0.0, 1.0);  // none at the trunk's top
        const double f = 1.0 + (box / ball - 1.0) * w;
        p = {p[0] * f, p[1] * f, zc + (p[2] - zc) * f};
    };
    for (Segment& g : t.wood) {
        round(g.a);
        round(g.b);
    }
    for (Clump& c : t.leaves)
        round(c.c);
}

struct Parts {
    std::vector<Mesh> meshes;
    int sidesMost;
    int sphereLevel;
    double smallest;
    Noise noise;

    void frustum(const Segment& g)
    {
        const Vec3 d = unit(g.b - g.a);
        Vec3 u, v;
        frame(d, u, v);
        int n = std::clamp(int(2 * kPi * std::max(g.ra, g.rb) / (smallest * 1.5)), 6, sidesMost);
        if (g.ribs > 0)
            n = g.ribs * 4;  // (four points a rib: its ridge, the groove between)
        Mesh m;
        for (const auto& [c, r] : {std::pair{g.a, g.ra}, std::pair{g.b, g.rb}})
            for (int i = 0; i < n; ++i) {
                const double a = i * 2 * kPi / n;
                const double fl = g.ribs > 0 ? 1.0 + 0.09 * std::cos(g.ribs * a) : 1.0;
                const Vec3 q = c + (u * std::cos(a) + v * std::sin(a)) * (r * fl);
                for (int k = 0; k < 3; ++k)
                    m.positions.push_back(float(q[k]));
            }
        const auto tri = [&](int a, int b, int c) {
            m.indices.push_back(std::uint32_t(a));
            m.indices.push_back(std::uint32_t(b));
            m.indices.push_back(std::uint32_t(c));
        };
        for (int i = 1; i + 1 < n; ++i) {
            tri(0, i + 1, i);
            tri(n, n + i, n + i + 1);
        }
        for (int i = 0; i < n; ++i) {
            const int j = (i + 1) % n;
            tri(i, j, n + j);
            tri(i, n + j, n + i);
        }
        meshes.push_back(std::move(m));
    }
    void ball(const Vec3& c, double r) { blob({c, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}, r, r, r, 0.0}, 1); }
    // A crystal (slice 158): six-sided, its faces r out, a point the last fifth of its length.
    void crystal(const Crystal& c)
    {
        const Vec3 d = unit(c.b - c.a);
        Vec3 u, v;
        frame(d, u, v);
        const double len = std::sqrt(dot(c.b - c.a, c.b - c.a));
        const Vec3 shoulder = c.a + d * (len * 0.8);
        Mesh m;
        for (const Vec3& at : {c.a, shoulder})
            for (int i = 0; i < 6; ++i) {
                const double a = i * kPi / 3;
                const Vec3 q = at + (u * std::cos(a) + v * std::sin(a)) * (c.r / std::cos(kPi / 6));
                for (int k = 0; k < 3; ++k)
                    m.positions.push_back(float(q[k]));
            }
        for (int k = 0; k < 3; ++k)
            m.positions.push_back(float(c.b[k]));
        const auto tri = [&](int a, int b, int e) {
            m.indices.push_back(std::uint32_t(a));
            m.indices.push_back(std::uint32_t(b));
            m.indices.push_back(std::uint32_t(e));
        };
        for (int i = 1; i + 1 < 6; ++i)
            tri(0, i + 1, i);
        for (int i = 0; i < 6; ++i) {
            const int j = (i + 1) % 6;
            tri(i, j, 6 + j);
            tri(i, 6 + j, 6 + i);
            tri(6 + i, 6 + j, 12);
        }
        meshes.push_back(std::move(m));
    }
    void blob(const Clump& c, int level)
    {
        const Mesh& sphere = unitSphere(level);
        Mesh m = sphere;
        for (std::size_t i = 0; i + 2 < m.positions.size(); i += 3) {
            const Vec3 q{sphere.positions[i], sphere.positions[i + 1], sphere.positions[i + 2]};
            const Vec3 w = c.c + c.e1 * (q[0] * c.a) + c.e2 * (q[1] * c.b) + c.e3 * (q[2] * c.h);
            const double f = 1.0 + c.lumpy * noise.fbm(w[0] / (c.a * 0.55), w[1] / (c.a * 0.55), w[2] / (c.a * 0.55), 2) * 1.6;
            const Vec3 p = c.c + c.e1 * (q[0] * c.a * f) + c.e2 * (q[1] * c.b * f) + c.e3 * (q[2] * c.h * f);
            for (int k = 0; k < 3; ++k)
                m.positions[i + std::size_t(k)] = float(p[std::size_t(k)]);
        }
        meshes.push_back(std::move(m));
    }
};

}  // namespace

const char* title(AlienStyle a)
{
    switch (a) {
    case AlienStyle::Pods: return "Pods (stalks with bulbs)";
    case AlienStyle::Spiral: return "Spiral (corkscrew with discs)";
    case AlienStyle::Tendrils: return "Tendrils (curling arms)";
    case AlienStyle::Mushroom: return "Giant mushroom";
    case AlienStyle::Crystal: return "Crystal (a cluster from a rock)";
    case AlienStyle::Coral: return "Coral (branching, knobbed tips)";
    case AlienStyle::Eyestalks: return "Eyes on stalks";
    }
    return "";
}

const char* title(PalmStyle p)
{
    switch (p) {
    case PalmStyle::Coconut: return "Coconut (curved, coconuts)";
    case PalmStyle::Date: return "Date (straight, rough trunk, dates)";
    case PalmStyle::Fan: return "Fan (round fan leaves)";
    }
    return "";
}

const char* title(TreeKind k)
{
    switch (k) {
    case TreeKind::Broadleaf: return "Oak (broadleaf)";
    case TreeKind::Conifer: return "Fir or spruce (conifer)";
    case TreeKind::Dead: return "Dead tree";
    case TreeKind::Palm: return "Palm";
    case TreeKind::Willow: return "Weeping willow";
    case TreeKind::Birch: return "Birch";
    case TreeKind::Cypress: return "Cypress (columnar)";
    case TreeKind::Fruit: return "Fruit tree";
    case TreeKind::Bush: return "Bush";
    case TreeKind::Alien: return "Alien";
    case TreeKind::Bamboo: return "Bamboo";
    case TreeKind::Cactus: return "Cactus (saguaro)";
    case TreeKind::Pine: return "Pine (Scots pine)";
    }
    return "";
}

TreeSpec defaults(TreeKind k, const TreeSpec& from)
{
    TreeSpec s = from;
    s.kind = k;
    switch (k) {
    case TreeKind::Broadleaf: s.height = 9000, s.crownWidth = 7000, s.trunkDiameter = 600, s.leaves = true; break;
    case TreeKind::Conifer: s.height = 12000, s.crownWidth = 5000, s.trunkDiameter = 450, s.leaves = true; break;
    case TreeKind::Dead: s.height = 7000, s.crownWidth = 6000, s.trunkDiameter = 550, s.leaves = false; break;
    case TreeKind::Palm: s.height = 10000, s.crownWidth = 6000, s.trunkDiameter = 350, s.leaves = true; break;
    case TreeKind::Willow: s.height = 10000, s.crownWidth = 9000, s.trunkDiameter = 650, s.leaves = true; break;
    case TreeKind::Birch: s.height = 12000, s.crownWidth = 4500, s.trunkDiameter = 300, s.leaves = true; break;
    case TreeKind::Cypress: s.height = 12000, s.crownWidth = 2500, s.trunkDiameter = 300, s.leaves = true; break;
    case TreeKind::Fruit: s.height = 4500, s.crownWidth = 5000, s.trunkDiameter = 250, s.leaves = true; break;
    case TreeKind::Bush: s.height = 1500, s.crownWidth = 2200, s.trunkDiameter = 80, s.leaves = true; break;
    case TreeKind::Alien: s.height = 8000, s.crownWidth = 6000, s.trunkDiameter = 500, s.leaves = true; break;
    case TreeKind::Bamboo: s.height = 7000, s.crownWidth = 3000, s.trunkDiameter = 100, s.leaves = true; break;
    case TreeKind::Cactus: s.height = 6000, s.crownWidth = 3000, s.trunkDiameter = 550, s.leaves = true; break;
    case TreeKind::Pine: s.height = 15000, s.crownWidth = 7000, s.trunkDiameter = 500, s.leaves = true; break;
    }
    s.twoShapes = true;  // (new trees: slice 158)
    return s;
}

double thinnest(const TreeSpec& s)
{
    return std::max(2.5 * s.smallest, 0.8);
}

void check(const TreeSpec& s)
{
    if (!(s.scale >= 1.0 && s.scale <= 1000.0))
        throw std::invalid_argument("The scale must be from 1:1 to 1:1000.");
    if (!(s.height >= 300 && s.height <= 150000 && s.crownWidth >= 200 && s.crownWidth <= 100000))
        throw std::invalid_argument("A tree must be from 0.3 to 150 m tall, its crown from 0.2 to 100 m across.");
    if (!(s.trunkDiameter >= 20 && s.trunkDiameter <= std::min(s.crownWidth, s.height / 3)))
        throw std::invalid_argument("The trunk must be at least 20 mm across, and narrower than the crown.");
    if (!(s.branches >= 0 && s.branches <= 1 && s.foliage >= 0 && s.foliage <= 1))
        throw std::invalid_argument("Branches and foliage must be from 0 to 100%.");
    if (!(s.lean >= 0 && s.lean <= 30))
        throw std::invalid_argument("A tree can lean at most 30 degrees.");
    if (!(s.smallest >= 0.02 && s.smallest <= 2))
        throw std::invalid_argument("The smallest detail must be from 0.02 to 2 mm.");
    if (!(s.footSize == 0 || (s.footSize >= 1 && s.footSize <= 200)) || !(s.footHeight == 0 || (s.footHeight >= 0.5 && s.footHeight <= 30)))
        throw std::invalid_argument("A peg or base must be from 1 to 200 mm across, from 0.5 to 30 mm tall or long.");
    if (s.height / s.scale < 10 * thinnest(s))
        throw std::invalid_argument("The tree is too small to print at this scale: make it taller, or the smallest "
                                    "detail finer.");
}

std::array<double, 2> footOf(const TreeSpec& s)
{
    const double k = 1.0 / s.scale;
    switch (s.foot) {
    case TreeFoot::Flat: return {0.0, 0.0};
    case TreeFoot::Peg: {
        const double d = s.footSize > 0 ? s.footSize : std::clamp(0.7 * s.trunkDiameter * k, 2.0, 6.0);
        return {d, s.footHeight > 0 ? s.footHeight : std::max(3.0, 1.5 * d)};
    }
    case TreeFoot::Base: {
        // (the gaming sizes: 25, 32, 40, 50 or 60 mm, the least that takes its roots or a third of its crown)
        double d = s.footSize;
        if (d <= 0) {
            const double want = std::max(0.33 * s.crownWidth * k, 2.6 * s.trunkDiameter * k);
            d = 60.0;
            for (const double g : {25.0, 32.0, 40.0, 50.0, 60.0})
                if (g >= want) {
                    d = g;
                    break;
                }
        }
        return {d, s.footHeight > 0 ? s.footHeight : 3.0};
    }
    }
    return {0.0, 0.0};
}

const char* title(TreeFoot f)
{
    switch (f) {
    case TreeFoot::Flat: return "Flat (its roots cut flat)";
    case TreeFoot::Peg: return "A peg under it";
    case TreeFoot::Base: return "A round base";
    }
    return "";
}

namespace {

// Its foot (slice 173), standing on Z = 0, and how far up it puts the tree.
Mesh footMesh(const TreeSpec& s, double& lift)
{
    const auto [d, h] = footOf(s);
    lift = 0.0;
    if (s.foot == TreeFoot::Flat || d <= 0 || h <= 0)
        return {};
    const double r = d / 2;
    if (s.foot == TreeFoot::Peg) {
        // Its tip chamfered (to push in, and to print without elephant's foot), its top up into the foot.
        lift = h;
        const double c = std::min(0.25 * r, 0.6);
        const double into = std::max(0.6 * s.trunkDiameter / s.scale / 2, 1.0);
        static const int rings = 4;
        const double rr[rings] = {r - c, r, r, 0.0}, zz[rings] = {0.0, c, h + into, h + into};
        return lathe::turned(rings, 32, [&](int i, double) { return std::array<double, 2>{std::max(rr[i], 1e-3), zz[i]}; });
    }
    // A base: its top edge bevelled.
    lift = h;
    const double b = std::min(0.35 * h, 1.0);
    static const int rings = 4;
    const double rr[rings] = {r, r, r - b, 0.0}, zz[rings] = {0.0, h - b, h, h};
    return lathe::turned(rings, 96, [&](int i, double) { return std::array<double, 2>{std::max(rr[i], 1e-3), zz[i]}; });
}

void lifted(Mesh& m, double by)
{
    for (std::size_t i = 2; i < m.positions.size(); i += 3)
        m.positions[i] = float(m.positions[i] + by);
}

}  // namespace

Made makeParts(const TreeSpec& s, bool quick)
{
    check(s);
    const double k = 1.0 / s.scale;
    const double minR = thinnest(s) / 2;
    Tree t = skeleton(s, minR);
    fit(t, s.height * k, s.crownWidth * k);
    // Leaning: turned about its foot.
    if (s.lean > 0) {
        const double a = s.lean * kPi / 180, c = std::cos(a), sn = std::sin(a);
        const auto turn = [&](Vec3& p) {
            const double x = p[0] * c + p[2] * sn, z = -p[0] * sn + p[2] * c;
            p[0] = x;
            p[2] = z;
        };
        for (Segment& g : t.wood) {
            turn(g.a);
            turn(g.b);
        }
        for (Clump& cl : t.leaves) {
            turn(cl.c);
            turn(cl.e1);
            turn(cl.e2);
            turn(cl.e3);
        }
        for (Clump& cl : t.lumps) {
            turn(cl.c);
            turn(cl.e1);
            turn(cl.e2);
            turn(cl.e3);
        }
        for (Crystal& c : t.crystals) {
            turn(c.a);
            turn(c.b);
        }
        for (Clump& cl : t.fruit) {
            turn(cl.c);
            turn(cl.e1);
            turn(cl.e2);
            turn(cl.e3);
        }
    }
    if (s.kind == TreeKind::Fruit && s.fruit && s.leaves && !t.leaves.empty()) {
        // Fruit: balls on the crown's outside, the lower sides of its clumps, each kept only
        // where no other clump swallows it (so it shows) and half sunk into its own.
        std::mt19937 fr(s.seed * 104729u + 11u);
        std::uniform_real_distribution<double> u(0.0, 1.0);
        const double r = std::max(60.0 * k, minR * 1.3);
        Vec3 mid{0, 0, 0};
        for (const Clump& c : t.leaves)
            mid = mid + c.c;
        mid = mid * (1.0 / double(t.leaves.size()));
        const auto inside = [](const Clump& c, const Vec3& p) {
            const Vec3 d = p - c.c;
            const double x = dot(d, c.e1) / c.a, y = dot(d, c.e2) / c.b, z = dot(d, c.e3) / c.h;
            return x * x + y * y + z * z < 1.0;
        };
        const std::size_t clumps = t.leaves.size();
        for (std::size_t i = 0; i < clumps; ++i) {
            const Clump c = t.leaves[i];
            Vec3 out = c.c - mid;
            out[2] = 0;
            if (std::hypot(out[0], out[1]) < 1e-9)
                out = {1, 0, 0};
            out = unit(out);
            for (int j = 0; j < 3; ++j) {
                const double az = (u(fr) - 0.5) * 2.2, cs = std::cos(az), sn = std::sin(az);
                const Vec3 dir = unit({out[0] * cs - out[1] * sn, out[0] * sn + out[1] * cs, -0.3 - 0.6 * u(fr)});
                const Vec3 on{dir[0] * c.a, dir[1] * c.b, dir[2] * c.h};  // on its surface (axis-aligned clumps)
                const Vec3 p = c.c + on * (1.0 + 1.25 * r / std::max({c.a, c.b, c.h}));
                bool hidden = false;
                for (std::size_t m = 0; m < clumps && !hidden; ++m)
                    hidden = m != i && inside(t.leaves[m], p);
                if (hidden || p[2] < r)
                    continue;
                Clump ball = round(p - on * (0.5 * r / std::max({c.a, c.b, c.h})), r);
                ball.lumpy = 0.0;
                t.fruit.push_back(ball);  // (slice 172: its own)
            }
        }
    }
    // Roots, flaring out from the trunk's foot.
    const double R0 = std::max(s.trunkDiameter * k / 2, minR);
    std::mt19937 rng(s.seed * 7919u + 3u);
    std::uniform_real_distribution<double> uni(0.0, 1.0);
    const bool rootless = s.kind == TreeKind::Bush || s.kind == TreeKind::Bamboo || s.kind == TreeKind::Cactus ||
                          (s.kind == TreeKind::Alien && (s.alien == AlienStyle::Crystal || s.alien == AlienStyle::Coral));
    const int roots = rootless ? 0 : 4 + int(uni(rng) * 3);
    for (int i = 0; i < roots; ++i) {
        const double a = i * 2 * kPi / roots + uni(rng) * 0.6;
        const double out = R0 * (2.0 + 0.8 * uni(rng));
        t.wood.push_back({{0, 0, R0 * 1.3}, {std::cos(a) * out, std::sin(a) * out, -R0 * 0.45}, R0 * 0.5,
                          std::max(R0 * 0.16, minR)});
    }
    for (Segment& g : t.wood) {
        g.ra = std::max(g.ra, minR);
        g.rb = std::max(g.rb, minR);
    }

    // The wood (trunk, branches, roots, a rock) and the foliage (clumps, fruit, flowers,
    // crystals, a coral's tips) apart, so they can be two shapes (slice 158).
    Parts wood{{}, quick ? 8 : 16, quick ? 2 : 3, s.smallest, Noise{s.seed * 40503u + 11u}};
    Parts leafy{{}, quick ? 8 : 16, quick ? 2 : 3, s.smallest, Noise{s.seed * 40503u + 11u}};
    Parts fruity{{}, quick ? 8 : 16, quick ? 2 : 3, s.smallest, Noise{s.seed * 40503u + 11u}};
    for (const Clump& c : t.fruit)
        fruity.blob(c, fruity.sphereLevel);
    for (const Segment& g : t.wood) {
        wood.frustum(g);
        if (g.ribs == 0)
            wood.ball(g.b, g.rb);  // the joint to the next piece
        else
            wood.ball(g.b, g.rb * 1.02);
    }
    for (const Clump& c : t.lumps)
        wood.blob(c, wood.sphereLevel);
    for (const Clump& c : t.leaves)
        leafy.blob(c, leafy.sphereLevel);
    for (const Crystal& c : t.crystals)
        leafy.crystal(c);
    Made out;
    if (quick) {
        const auto join = [](const std::vector<Mesh>& meshes) {
            Mesh m;
            for (const Mesh& p : meshes) {
                const std::uint32_t base = std::uint32_t(m.positions.size() / 3);
                m.positions.insert(m.positions.end(), p.positions.begin(), p.positions.end());
                for (std::uint32_t i : p.indices)
                    m.indices.push_back(base + i);
            }
            return m;
        };
        out.wood = join(wood.meshes);
        out.foliage = join(leafy.meshes);
        out.fruit = join(fruity.meshes);
        double lift = 0.0;
        const Mesh foot = footMesh(s, lift);
        if (lift > 0) {
            for (Mesh* m : {&out.wood, &out.foliage, &out.fruit})
                lifted(*m, lift);
            out.wood = join({out.wood, foot});
        }
        return out;
    }
    const auto solidOf = [](const std::vector<Mesh>& meshes) {
        std::vector<MeshSolid> solids;
        solids.reserve(meshes.size());
        for (const Mesh& p : meshes)
            solids.push_back(meshkernel::fromTriangles(p.positions, p.indices));
        return meshkernel::trimmed(meshkernel::merged(solids), {0, 0, 0}, {0, 0, 1});
    };
    const MeshSolid w = solidOf(wood.meshes);
    meshkernel::triangles(w, out.wood.positions, out.wood.indices);
    // The fruit (slice 172), clear of the wood; the foliage clear of both, so no two overlap.
    MeshSolid fr;
    if (!fruity.meshes.empty()) {
        fr = meshkernel::subtracted(solidOf(fruity.meshes), {w});
        if (!meshkernel::isEmpty(fr))
            meshkernel::triangles(fr, out.fruit.positions, out.fruit.indices);
    }
    if (!leafy.meshes.empty()) {
        // (clear of the wood, so the two shapes don't overlap)
        const MeshSolid f = out.fruit.indices.empty() ? meshkernel::subtracted(solidOf(leafy.meshes), {w})
                                                      : meshkernel::subtracted(solidOf(leafy.meshes), {w, fr});
        if (!meshkernel::isEmpty(f))
            meshkernel::triangles(f, out.foliage.positions, out.foliage.indices);
    }
    if (out.wood.indices.empty() && out.foliage.indices.empty())
        throw std::invalid_argument("The tree came out empty.");
    // Its peg or base (slice 173): the tree lifted onto it, joined to its wood.
    double lift = 0.0;
    const Mesh foot = footMesh(s, lift);
    if (lift > 0) {
        for (Mesh* m : {&out.wood, &out.foliage, &out.fruit})
            lifted(*m, lift);
        const MeshSolid joined = meshkernel::merged(
            {meshkernel::fromTriangles(out.wood.positions, out.wood.indices), meshkernel::fromTriangles(foot.positions, foot.indices)});
        out.wood = Mesh{};
        meshkernel::triangles(joined, out.wood.positions, out.wood.indices);
    }
    return out;
}

Mesh make(const TreeSpec& s, bool quick)
{
    const Made p = makeParts(s, quick);
    Mesh m = p.wood;
    if (p.foliage.indices.empty() && p.fruit.indices.empty())
        return m;
    if (quick) {
        for (const Mesh* extra : {&p.foliage, &p.fruit}) {
            const std::uint32_t base = std::uint32_t(m.positions.size() / 3);
            m.positions.insert(m.positions.end(), extra->positions.begin(), extra->positions.end());
            for (std::uint32_t i : extra->indices)
                m.indices.push_back(base + i);
        }
        return m;
    }
    std::vector<MeshSolid> all{meshkernel::fromTriangles(p.wood.positions, p.wood.indices)};
    for (const Mesh* extra : {&p.foliage, &p.fruit})
        if (!extra->indices.empty())
            all.push_back(meshkernel::fromTriangles(extra->positions, extra->indices));
    const MeshSolid whole = meshkernel::merged(all);
    Mesh out;
    meshkernel::triangles(whole, out.positions, out.indices);
    return out;
}

std::uint32_t woodColour(const TreeSpec& s)
{
    switch (s.kind) {
    case TreeKind::Bamboo: return 0xB3A65A;  // (a cane's)
    case TreeKind::Cactus: return 0x4F7A45;
    case TreeKind::Alien:
        return s.alien == AlienStyle::Crystal ? 0x6F6A66   // (its rock)
               : s.alien == AlienStyle::Coral ? 0xE07A5F
               : s.alien == AlienStyle::Mushroom  ? 0xD8CDB8
               : s.alien == AlienStyle::Eyestalks ? 0x6F8F4E
                                                  : 0x5A4A6E;
    default: return 0x6E5843;
    }
}

std::uint32_t fruitColour(const TreeSpec& s)
{
    switch (s.kind) {
    case TreeKind::Palm: return s.palm == PalmStyle::Date ? 0xB8641E : 0x7A5230;
    case TreeKind::Alien: return 0x2A2A2A;  // (pupils)
    default: return 0xC0392B;               // (apples)
    }
}

bool fruiting(const TreeSpec& s)
{
    return s.fruit && ((s.kind == TreeKind::Fruit && s.leaves) ||
                       (s.kind == TreeKind::Palm && s.leaves && s.palm != PalmStyle::Fan) ||
                       (s.kind == TreeKind::Alien && s.alien == AlienStyle::Eyestalks));
}

std::uint32_t foliageColour(const TreeSpec& s)
{
    switch (s.kind) {
    case TreeKind::Bamboo: return 0x6C8F3C;
    case TreeKind::Cactus: return 0xE8A0C0;  // (its flowers)
    case TreeKind::Pine:
    case TreeKind::Conifer:
    case TreeKind::Cypress: return 0x3F5E3A;
    case TreeKind::Alien:
        return s.alien == AlienStyle::Crystal ? 0x8F6FD8   // (amethyst)
               : s.alien == AlienStyle::Coral ? 0xF2C14E
               : s.alien == AlienStyle::Mushroom  ? 0xB0705A
               : s.alien == AlienStyle::Eyestalks ? 0xEDE7DA  // (the eyes' whites)
                                                  : 0x6E5AA0;
    default: return 0x55703F;
    }
}

namespace {

// Its bodies: the tree (its wood, or all of it in one), then its foliage as its own shape.
std::vector<Body> bodies(const TreeSpec& spec, const std::string& name, double x, double y)
{
    std::vector<Body> out;
    TreeSpec s = spec;
    if (s.twoShapes) {
        const Made m = makeParts(s);
        Body b = hinge::pieceBody(m.wood, name);
        s.offset = {b.placement.x, b.placement.y, b.placement.z};
        b.tree = s;
        b.colour = woodColour(s);
        b.placement.x += x;
        b.placement.y += y;
        out.push_back(std::move(b));
        if (!m.foliage.indices.empty()) {
            Body f = hinge::pieceBody(m.foliage, name + " foliage");
            f.colour = foliageColour(s);
            f.placement.x += x;
            f.placement.y += y;
            out.push_back(std::move(f));
        }
        if (!m.fruit.indices.empty()) {
            Body f = hinge::pieceBody(m.fruit, name + " fruit");
            f.colour = fruitColour(s);
            f.placement.x += x;
            f.placement.y += y;
            out.push_back(std::move(f));
        }
        return out;
    }
    out.push_back(body(s, make(s), name, x, y));
    return out;
}

}  // namespace

Body body(const TreeSpec& spec, const Mesh& made, const std::string& name, double x, double y)
{
    TreeSpec s = spec;
    Body b = hinge::pieceBody(made, name);
    s.offset = {b.placement.x, b.placement.y, b.placement.z};
    b.tree = s;
    // In one shape: its foliage's colour (a cactus, a crystal tree: their wood's), else its wood's.
    const bool leafy = s.leaves && s.kind != TreeKind::Dead;
    b.colour = s.kind == TreeKind::Cactus || (s.kind == TreeKind::Alien && s.alien == AlienStyle::Coral) ? woodColour(s)
               : s.kind == TreeKind::Alien || leafy                                                      ? foliageColour(s)
                                                                                                         : woodColour(s);
    b.placement.x += x;
    b.placement.y += y;
    return b;
}

ObjectId add(CommandStack& stack, Document& doc, TreeSpec s, const std::string& name, double x, double y)
{
    std::vector<Body> list = bodies(s, doc.uniqueName(name), x, y);
    stack.beginMacro("Add Tree");
    ObjectId tree = kInvalidId;
    try {
        for (std::size_t i = 0; i < list.size(); ++i) {
            list[i].id = doc.allocateId();
            if (i == 0)
                tree = list[i].id;
            else
                list[i].roofOf = tree;  // (its foliage goes with it)
            stack.execute(std::make_unique<AddBodyCommand>(std::move(list[i])));
        }
    } catch (...) {
        stack.abortMacro();
        throw;
    }
    stack.endMacro();
    return tree;
}

void update(CommandStack& stack, Document& doc, ObjectId id, TreeSpec s)
{
    const Body* old = doc.find(id);
    if (!old || !old->tree)
        throw std::invalid_argument("That shape isn't a tree.");
    const Transform frame = designFrame(*old, old->tree->offset);  // where it is, as turned (slice 161)
    const double bx = 0.0, by = 0.0;
    const Body before = *old;
    std::vector<Body> list = bodies(s, before.name, bx, by);
    // Its foliage and fruit now, if they're shapes of their own (told apart by the fruit's name).
    const auto isFruit = [](const std::string& n) { return n.size() >= 6 && n.compare(n.size() - 6, 6, " fruit") == 0; };
    ObjectId oldFoliage = kInvalidId, oldFruit = kInvalidId;
    for (ObjectId other : doc.topLevelIds())
        if (const Body* b = doc.find(other); b && b->roofOf == id)
            (isFruit(b->name) ? oldFruit : oldFoliage) = other;
    stack.beginMacro("Change Tree");
    try {
        Body after = list[0];
        after.id = id;
        if (before.tree->twoShapes == s.twoShapes && before.tree->kind == s.kind &&
            (s.kind != TreeKind::Alien || before.tree->alien == s.alien))
            after.colour = before.colour;  // its own colour, unless it's a different kind now
        placeIn(after, frame);
        stack.execute(std::make_unique<EditBodyCommand>(before, after, "Change Tree"));
        // Each new piece in place of the old one of its sort (kept name and colour), else added;
        // an old one with none to take its place removed.
        bool foliageKept = false, fruitKept = false;
        for (std::size_t i = 1; i < list.size(); ++i) {
            Body f = list[i];
            f.roofOf = id;
            placeIn(f, frame);
            const bool fruit = isFruit(f.name);
            const ObjectId old = fruit ? oldFruit : oldFoliage;
            (fruit ? fruitKept : foliageKept) = true;
            if (old != kInvalidId) {
                const Body was = *doc.find(old);
                f.id = old;
                f.name = was.name;
                if (before.tree->kind == s.kind && (s.kind != TreeKind::Alien || before.tree->alien == s.alien) &&
                    (s.kind != TreeKind::Palm || before.tree->palm == s.palm))
                    f.colour = was.colour;
                stack.execute(std::make_unique<EditBodyCommand>(was, f, "Change Tree"));
            } else {
                f.id = doc.allocateId();
                stack.execute(std::make_unique<AddBodyCommand>(std::move(f)));
            }
        }
        if (!foliageKept && oldFoliage != kInvalidId)
            stack.execute(std::make_unique<RemoveBodyCommand>(oldFoliage));
        if (!fruitKept && oldFruit != kInvalidId)
            stack.execute(std::make_unique<RemoveBodyCommand>(oldFruit));
    } catch (...) {
        stack.abortMacro();
        throw;
    }
    stack.endMacro();
}

}  // namespace forge::tree
