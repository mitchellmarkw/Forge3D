// SPDX-License-Identifier: GPL-3.0-or-later
#include "forge/core/Boundary.h"
#include "forge/core/CastleTrim.h"

#include "forge/core/Building.h"

#include <random>
#include "forge/core/CommandStack.h"
#include "forge/core/Commands.h"
#include "forge/core/Document.h"
#include "forge/core/Hinge.h"
#include "forge/core/MeshKernel.h"
#include "forge/core/Transform.h"
#include "RockField.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>
#include <stdexcept>

namespace forge::boundary {

namespace {

constexpr double kPi = 3.14159265358979323846;
using P2 = std::array<double, 2>;

Vec3 add3(const Vec3& a, const Vec3& b) { return {a[0] + b[0], a[1] + b[1], a[2] + b[2]}; }
Vec3 sub3(const Vec3& a, const Vec3& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
Vec3 mul3(const Vec3& a, double t) { return {a[0] * t, a[1] * t, a[2] * t}; }
double dot3(const Vec3& a, const Vec3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
Vec3 cross3(const Vec3& a, const Vec3& b)
{
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}
Vec3 unit3(const Vec3& a)
{
    const double l = std::sqrt(dot3(a, a));
    return l > 1e-12 ? mul3(a, 1.0 / l) : Vec3{1, 0, 0};
}

// The segments of its line (model mm): from, to.
Mesh meshOf(const MeshSolid& m)
{
    Mesh out;
    meshkernel::triangles(m, out.positions, out.indices);
    return out;
}

std::vector<std::pair<P2, P2>> segments(const BoundarySpec& s)
{
    const double k = 1.0 / s.scale;
    std::vector<std::pair<P2, P2>> out;
    const std::size_t n = s.points.size();
    for (std::size_t i = 0; i + 1 < n + (s.closed && n > 2 ? 1 : 0); ++i) {
        const P2 a = s.points[i], b = s.points[(i + 1) % n];
        out.push_back({{a[0] * k, a[1] * k}, {b[0] * k, b[1] * k}});
    }
    return out;
}

// A curved line (slice 165) as short straight runs: its points through a smooth curve (a
// centripetal Catmull-Rom spline through the points), each run of it cut into pieces no longer
// than `most` (real mm), evenly along it. `corner`: which of the new points are the line's own;
// `runOf`: for each new run, the line's run it's in and where it starts along that (real mm).
struct Expanded {
    BoundarySpec s;
    std::vector<char> corner;
    std::vector<std::pair<int, double>> runOf;
};
P2 curvePoint(const BoundarySpec& s, std::size_t run, double t)
{
    const std::size_t n = s.points.size();
    const bool loop = s.closed && n > 2;
    const auto at = [&](long i) -> P2 {
        if (loop)
            return s.points[std::size_t(((i % long(n)) + long(n)) % long(n))];
        if (i < 0) {  // (beyond the ends: mirrored, so the curve leaves them straight)
            const P2 a = s.points[0], b = s.points[1];
            return {2 * a[0] - b[0], 2 * a[1] - b[1]};
        }
        if (i >= long(n)) {
            const P2 a = s.points[n - 1], b = s.points[n - 2];
            return {2 * a[0] - b[0], 2 * a[1] - b[1]};
        }
        return s.points[std::size_t(i)];
    };
    const long i = long(run);
    const P2 p0 = at(i - 1), p1 = at(i), p2 = at(i + 1), p3 = at(i + 2);
    const auto knot = [](const P2& a, const P2& b) { return std::sqrt(std::max(std::hypot(b[0] - a[0], b[1] - a[1]), 1e-9)); };
    const double t0 = 0, t1 = t0 + knot(p0, p1), t2 = t1 + knot(p1, p2), t3 = t2 + knot(p2, p3);
    const double u = t1 + (t2 - t1) * t;
    const auto lerp = [](const P2& a, const P2& b, double ta, double tb, double x) {
        const double w = (x - ta) / (tb - ta);
        return P2{a[0] + (b[0] - a[0]) * w, a[1] + (b[1] - a[1]) * w};
    };
    const P2 a1 = lerp(p0, p1, t0, t1, u), a2 = lerp(p1, p2, t1, t2, u), a3 = lerp(p2, p3, t2, t3, u);
    const P2 b1 = lerp(a1, a2, t0, t2, u), b2 = lerp(a2, a3, t1, t3, u);
    return lerp(b1, b2, t1, t2, u);
}
Expanded expand(const BoundarySpec& s, double most)
{
    Expanded e;
    e.s = s;
    e.s.curved = false;
    e.s.points.clear();
    e.s.gates.clear();
    const std::size_t n = s.points.size();
    const std::size_t runs = n < 2 ? 0 : (s.closed && n > 2 ? n : n - 1);
    std::vector<std::vector<double>> arcAt(runs);  // (each run's length so far at 64 steps)
    for (std::size_t r = 0; r < runs; ++r) {
        std::vector<P2> fine;
        for (int j = 0; j <= 64; ++j)
            fine.push_back(curvePoint(s, r, j / 64.0));
        std::vector<double> arc{0.0};
        for (int j = 1; j <= 64; ++j)
            arc.push_back(arc.back() + std::hypot(fine[std::size_t(j)][0] - fine[std::size_t(j - 1)][0],
                                                  fine[std::size_t(j)][1] - fine[std::size_t(j - 1)][1]));
        const double L = arc.back();
        // Its openings each on a straight piece of their own (and a little either side); the rest
        // cut evenly into pieces no longer than `most`.
        std::vector<std::pair<double, double>> fixed;
        for (const BoundaryGate& g : s.gates)
            if (g.segment == int(r)) {
                const double half = gateBlockWidth(s, g) / 2 + std::max(2 * s.thickness, 500.0);
                fixed.push_back({std::max(0.0, g.along - half), std::min(L, g.along + half)});
            }
        std::sort(fixed.begin(), fixed.end());
        std::vector<double> cuts;
        double from = 0;
        const auto even = [&](double a, double b) {
            const int pieces = std::max(1, int(std::ceil((b - a) / most - 1e-9)));
            for (int p = 0; p < pieces; ++p)
                cuts.push_back(a + (b - a) * p / pieces);
        };
        for (auto [f0, f1] : fixed) {
            if (f0 < from)
                continue;  // (overlapping another: that one's piece holds it)
            if (f0 - from < 0.5 * most)
                f0 = from;  // (no sliver before it: its piece starts there)
            else
                even(from, f0);
            cuts.push_back(f0);
            from = f1;
        }
        if (cuts.empty() || L - from >= 0.5 * most)
            even(from, L);  // (else its last piece runs on to the end)
        for (std::size_t p = 0; p < cuts.size(); ++p) {
            const double want = cuts[p];
            std::size_t j = 1;
            while (j < 64 && arc[j] < want)
                ++j;
            const double w = arc[j] > arc[j - 1] ? (want - arc[j - 1]) / (arc[j] - arc[j - 1]) : 0.0;
            const P2 q{fine[j - 1][0] + (fine[j][0] - fine[j - 1][0]) * w, fine[j - 1][1] + (fine[j][1] - fine[j - 1][1]) * w};
            e.s.points.push_back(p == 0 ? s.points[r] : q);
            e.corner.push_back(p == 0 ? 1 : 0);
            e.runOf.push_back({int(r), want});
        }
        arcAt[r] = std::move(arc);
    }
    if (!(s.closed && n > 2) && n >= 2) {
        e.s.points.push_back(s.points[n - 1]);
        e.corner.push_back(1);
    }
    // Its openings, moved to the new run they're in.
    for (BoundaryGate g : s.gates) {
        if (g.segment < 0 || g.segment >= int(runs))
            continue;
        int best = -1;
        for (std::size_t i = 0; i < e.runOf.size(); ++i)
            if (e.runOf[i].first == g.segment && e.runOf[i].second <= g.along + 1e-6)
                best = int(i);
        if (best < 0)
            continue;
        g.along -= e.runOf[std::size_t(best)].second;
        g.segment = best;
        e.s.gates.push_back(g);
    }
    return e;
}
// How long the line's run `i` is (real mm), curved or not.
double runLength(const BoundarySpec& s, std::size_t i)
{
    const std::size_t n = s.points.size();
    if (!s.curved) {
        const P2 a = s.points[i], b = s.points[(i + 1) % n];
        return std::hypot(b[0] - a[0], b[1] - a[1]);
    }
    double l = 0;
    P2 prev = curvePoint(s, i, 0);
    for (int j = 1; j <= 64; ++j) {
        const P2 q = curvePoint(s, i, j / 64.0);
        l += std::hypot(q[0] - prev[0], q[1] - prev[1]);
        prev = q;
    }
    return l;
}

// A box (model mm) from its own corner `lo` to `hi`, turned `angle` (radians) about Z and
// set at `at`.
MeshSolid boxAt(const Vec3& lo, const Vec3& hi, double angle, const Vec3& at)
{
    const std::vector<float> p = {float(lo[0]), float(lo[1]), float(lo[2]), float(hi[0]), float(lo[1]), float(lo[2]),
                                  float(hi[0]), float(hi[1]), float(lo[2]), float(lo[0]), float(hi[1]), float(lo[2]),
                                  float(lo[0]), float(lo[1]), float(hi[2]), float(hi[0]), float(lo[1]), float(hi[2]),
                                  float(hi[0]), float(hi[1]), float(hi[2]), float(lo[0]), float(hi[1]), float(hi[2])};
    const std::vector<std::uint32_t> t = {0, 2, 1, 0, 3, 2, 4, 5, 6, 4, 6, 7, 0, 1, 5, 0, 5, 4,
                                          1, 2, 6, 1, 6, 5, 2, 3, 7, 2, 7, 6, 3, 0, 4, 3, 4, 7};
    const Transform tr = Transform::translation(at) * Transform::rotationXYZ(0, 0, angle * 180.0 / kPi);
    return meshkernel::transformed(meshkernel::fromTriangles(p, t), tr);
}

// A prism: a convex outline (counter-clockwise in its u, v) swept along `axis` from `a`;
// u x v must point along the axis.
MeshSolid prismOf(const std::vector<P2>& outline, const Vec3& a, const Vec3& axis, const Vec3& u, const Vec3& v)
{
    Mesh m;
    const std::size_t n = outline.size();
    for (const Vec3& base : {a, add3(a, axis)})
        for (const P2& p : outline) {
            const Vec3 q = add3(base, add3(mul3(u, p[0]), mul3(v, p[1])));
            for (double c : q)
                m.positions.push_back(float(c));
        }
    const auto tri = [&](std::size_t x, std::size_t y, std::size_t z) {
        for (std::size_t i : {x, y, z})
            m.indices.push_back(std::uint32_t(i));
    };
    for (std::size_t i = 1; i + 1 < n; ++i) {
        tri(0, i + 1, i);
        tri(n, n + i, n + i + 1);
    }
    for (std::size_t i = 0; i < n; ++i) {
        const std::size_t j = (i + 1) % n;
        tri(i, j, n + j);
        tri(i, n + j, n + i);
    }
    return meshkernel::fromTriangles(m.positions, m.indices);
}

std::vector<P2> circle(double r, int n)
{
    std::vector<P2> c;
    for (int i = 0; i < n; ++i)
        c.push_back({r * std::cos(2 * kPi * i / n), r * std::sin(2 * kPi * i / n)});
    return c;
}

// An upright round post (model mm).
MeshSolid roundPost(const P2& at, double r, double z0, double z1)
{
    return prismOf(circle(r, 10), {at[0], at[1], z0}, {0, 0, z1 - z0}, {1, 0, 0}, {0, 1, 0});
}

// A tube through the points, radius r, its ends capped (model mm).
MeshSolid tube(const std::vector<Vec3>& pts, double r, int sides)
{
    Mesh m;
    const std::size_t n = pts.size();
    Vec3 normal{0, 0, 1};
    for (std::size_t i = 0; i < n; ++i) {
        const Vec3 t = unit3(i == 0 ? sub3(pts[1], pts[0])
                             : i + 1 == n ? sub3(pts[n - 1], pts[n - 2])
                                          : add3(unit3(sub3(pts[i], pts[i - 1])), unit3(sub3(pts[i + 1], pts[i]))));
        // The frame carried along, square to the tangent.
        normal = sub3(normal, mul3(t, dot3(normal, t)));
        if (dot3(normal, normal) < 1e-9)
            normal = std::abs(t[2]) < 0.9 ? Vec3{0, 0, 1} : Vec3{1, 0, 0};
        normal = unit3(sub3(normal, mul3(t, dot3(normal, t))));
        const Vec3 bi = cross3(t, normal);
        for (int k = 0; k < sides; ++k) {
            const double a = 2 * kPi * k / sides;
            const Vec3 p = add3(pts[i], add3(mul3(normal, r * std::cos(a)), mul3(bi, r * std::sin(a))));
            for (double c : p)
                m.positions.push_back(float(c));
        }
    }
    const auto at = [sides](std::size_t ring, int k) { return std::uint32_t(ring * std::size_t(sides) + std::size_t((k + sides) % sides)); };
    for (std::size_t i = 0; i + 1 < n; ++i)
        for (int k = 0; k < sides; ++k) {
            for (std::uint32_t v : {at(i, k), at(i, k + 1), at(i + 1, k + 1), at(i, k), at(i + 1, k + 1), at(i + 1, k)})
                m.indices.push_back(v);
        }
    for (int k = 1; k + 1 < sides; ++k) {
        for (std::uint32_t v : {at(0, 0), at(0, k + 1), at(0, k)})
            m.indices.push_back(v);
        for (std::uint32_t v : {at(n - 1, 0), at(n - 1, k), at(n - 1, k + 1)})
            m.indices.push_back(v);
    }
    // Wound the right way out (the frame can turn either way).
    MeshSolid solid = meshkernel::fromTriangles(m.positions, m.indices);
    if (meshkernel::volume(solid) < 0) {
        for (std::size_t i = 0; i + 2 < m.indices.size(); i += 3)
            std::swap(m.indices[i + 1], m.indices[i + 2]);
        solid = meshkernel::fromTriangles(m.positions, m.indices);
    }
    return solid;
}

// A point on top of a round or square post (model mm): `sides` round, from r at z0 to nothing at z1.
MeshSolid pointed(const P2& at, double r, double z0, double z1, int sides, double turn = 0.0)
{
    Mesh m;
    const auto put = [&](double x, double y, double z) {
        m.positions.push_back(float(x));
        m.positions.push_back(float(y));
        m.positions.push_back(float(z));
    };
    for (int i = 0; i < sides; ++i) {
        const double a = turn + 2 * kPi * i / sides;
        put(at[0] + r * std::cos(a), at[1] + r * std::sin(a), z0);
    }
    put(at[0], at[1], z1);  // the tip
    put(at[0], at[1], z0);  // the base's middle
    const auto n = std::uint32_t(sides);
    for (std::uint32_t i = 0; i < n; ++i) {
        const std::uint32_t j = (i + 1) % n;
        for (std::uint32_t v : {i, j, n})
            m.indices.push_back(v);
        for (std::uint32_t v : {n + 1, j, i})
            m.indices.push_back(v);
    }
    return meshkernel::fromTriangles(m.positions, m.indices);
}

// A gate hung in an opening (model mm, in the run's own frame: u along it, y across, z up),
// from u0 to u1, z0 to z1, `t` thick: a frame of stiles and rails, a diagonal brace, and filled
// as the fence is (bars with points for railings, pointed boards for pickets and palisades,
// boards else).
MeshSolid gatePanel(double u0, double u1, double z0, double z1, double t, double thin, double k, BoundaryKind kind)
{
    std::vector<MeshSolid> p;
    const double w = std::max(80.0 * k, thin), h = std::max(100.0 * k, thin);
    const bool iron = kind == BoundaryKind::IronRailings, pointedTop = kind == BoundaryKind::Picket || kind == BoundaryKind::Palisade;
    const double top = pointedTop ? z1 - std::min(0.12 * (z1 - z0), (u1 - u0) / 6) : z1;
    p.push_back(boxAt({u0, -t / 2, z0}, {u0 + w, t / 2, top}, 0, {0, 0, 0}));
    p.push_back(boxAt({u1 - w, -t / 2, z0}, {u1, t / 2, top}, 0, {0, 0, 0}));
    p.push_back(boxAt({u0, -t / 2, z0}, {u1, t / 2, z0 + h}, 0, {0, 0, 0}));
    p.push_back(boxAt({u0, -t / 2, top - h}, {u1, t / 2, top}, 0, {0, 0, 0}));
    if (!iron) {
        // The brace, from the hinge side's foot up to the other side's top (on the back).
        const double bw = w * 0.9;
        const std::vector<P2> brace{{u0 + w, z0 + h}, {u0 + w + bw, z0 + h}, {u1 - w, top - h - bw}, {u1 - w, top - h}};
        // (u x v = -Y: swept from its back face toward -Y)
        p.push_back(prismOf(brace, {0, t / 2 + 0.7 * t, 0}, {0, -0.7 * t - 0.01, 0}, {1, 0, 0}, {0, 0, 1}));
    }
    // Its infill: upright, a little in front.
    const double pitch = iron ? std::max(120.0 * k, 2.5 * thin) : std::max(110.0 * k, 1.6 * thin);
    const double bar = iron ? std::max(20.0 * k, thin * 0.8) : std::max(90.0 * k, thin);
    const int n = std::max(1, int(std::floor((u1 - u0 - 2 * w) / pitch)));
    for (int i = 0; i < n; ++i) {
        const double c = u0 + w + (u1 - u0 - 2 * w) * (i + 0.5) / n;
        if (iron) {
            p.push_back(boxAt({c - bar / 2, -bar / 2, z0}, {c + bar / 2, bar / 2, z1 - 2 * bar}, 0, {0, 0, 0}));
            p.push_back(pointed({c, 0}, bar * 0.95, z1 - 2 * bar, z1, 4, kPi / 4));
        } else {
            const double bw2 = std::min(bar, pitch * 0.9) / 2;
            const double y0 = -t / 2 - std::max(20.0 * k, 0.6 * thin);
            const double tip = pointedTop ? std::min(bw2 * 1.2, 0.1 * (z1 - z0)) : 0.0;
            const std::vector<P2> board{{c - bw2, z0}, {c + bw2, z0}, {c + bw2, z1 - tip}, {c, z1}, {c - bw2, z1 - tip}};
            p.push_back(prismOf(pointedTop ? board : std::vector<P2>{{c - bw2, z0}, {c + bw2, z0}, {c + bw2, top}, {c - bw2, top}},
                                {0, -t / 2 + 0.02, 0}, {0, y0 + t / 2 - 0.02, 0}, {1, 0, 0}, {0, 0, 1}));
        }
    }
    return meshkernel::merged(p);
}

// Where along the line its posts stand (model mm): the corners, and between them no more
// than `spacing` apart.
std::vector<P2> postsAlong(const BoundarySpec& s, double spacing)
{
    std::vector<P2> out;
    const auto segs = segments(s);
    for (std::size_t i = 0; i < segs.size(); ++i) {
        const auto [a, b] = segs[i];
        const double L = std::hypot(b[0] - a[0], b[1] - a[1]);
        const int n = std::max(1, int(std::ceil(L / spacing - 1e-9)));
        for (int j = 0; j < n; ++j)
            out.push_back({a[0] + (b[0] - a[0]) * j / n, a[1] + (b[1] - a[1]) * j / n});
        if (i + 1 == segs.size() && !s.closed)
            out.push_back(b);
    }
    return out;
}

}  // namespace

const char* title(BoundaryKind k)
{
    switch (k) {
    case BoundaryKind::Wall: return "Wall";
    case BoundaryKind::Picket: return "Picket fence";
    case BoundaryKind::PostRail: return "Post-and-rail fence";
    case BoundaryKind::Wattle: return "Wattle fence";
    case BoundaryKind::ChainLink: return "Chain-link fence";
    case BoundaryKind::BarbedWire: return "Barbed-wire fence";
    case BoundaryKind::Hedge: return "Hedge";
    case BoundaryKind::Palisade: return "Palisade (pointed logs)";
    case BoundaryKind::Ranch: return "Ranch fence (boards)";
    case BoundaryKind::IronRailings: return "Iron railings";
    case BoundaryKind::Hurdles: return "Hurdles (woven panels)";
    }
    return "";
}

const char* title(GateStyle g)
{
    switch (g) {
    case GateStyle::Gateway: return "Gateway (an arch in a block of its own)";
    case GateStyle::Gap: return "Gap (an opening)";
    case GateStyle::Gate: return "Gate (hung in the opening)";
    }
    return "";
}

double postWidth(BoundaryKind k)
{
    switch (k) {
    case BoundaryKind::Picket: return 90;
    case BoundaryKind::PostRail: return 125;
    case BoundaryKind::Wattle: return 50;
    case BoundaryKind::ChainLink: return 60;
    case BoundaryKind::BarbedWire: return 100;
    case BoundaryKind::Palisade: return 250;
    case BoundaryKind::Ranch: return 150;
    case BoundaryKind::IronRailings: return 100;
    case BoundaryKind::Hurdles: return 70;
    case BoundaryKind::Hedge: return 120;  // (a gate's posts)
    case BoundaryKind::Wall: break;
    }
    return 120;
}

BoundarySpec defaults(BoundaryKind k, const BoundarySpec& from)
{
    BoundarySpec s = from;
    s.kind = k;
    switch (k) {
    case BoundaryKind::Wall:
        s.height = 1500;
        if (from.kind == BoundaryKind::Hedge)
            s.thickness = 350;  // a hedge's width is no wall's thickness
        break;
    case BoundaryKind::Picket: s.height = 1000, s.postSpacing = 2400; break;
    case BoundaryKind::PostRail: s.height = 1200, s.postSpacing = 2400, s.rails = 3; break;
    case BoundaryKind::Wattle: s.height = 1000, s.postSpacing = 450; break;
    case BoundaryKind::ChainLink: s.height = 1800, s.postSpacing = 2500; break;
    case BoundaryKind::BarbedWire: s.height = 1300, s.postSpacing = 3000, s.rails = 4; break;
    case BoundaryKind::Hedge: s.height = 1500, s.thickness = 800; break;
    case BoundaryKind::Palisade: s.height = 2800, s.postSpacing = 3000; break;
    case BoundaryKind::Ranch: s.height = 1300, s.postSpacing = 2400, s.rails = 3; break;
    case BoundaryKind::IronRailings: s.height = 1200, s.postSpacing = 2500; break;
    case BoundaryKind::Hurdles: s.height = 1000, s.postSpacing = 1800; break;
    }
    return s;
}

double thinnest(const BoundarySpec& s)
{
    return std::max(2.5 * s.smallest, 0.8);
}

double length(const BoundarySpec& s)
{
    double l = 0;
    for (std::size_t i = 0; i < segments(s).size(); ++i)
        l += runLength(s, i);
    return l;
}

void check(const BoundarySpec& s)
{
    if (!(s.scale >= 1.0 && s.scale <= 1000.0))
        throw std::invalid_argument("The scale must be from 1:1 to 1:1000.");
    if (s.points.size() < 2)
        throw std::invalid_argument("Click on the plate to put at least two points: where it starts and ends.");
    if (s.points.size() > 200)
        throw std::invalid_argument("At most 200 points.");
    for (const auto& [a, b] : segments(s))
        if (std::hypot(b[0] - a[0], b[1] - a[1]) * s.scale < 100)
            throw std::invalid_argument("Two points are too close together (under 100 mm): move one, or take it out.");
    if (!(s.height >= 200 && s.height <= 30000))
        throw std::invalid_argument("It must be from 0.2 to 30 m high.");
    if (!(s.ruin >= 0 && s.ruin <= 100) || !(s.missing >= 0 && s.missing <= 100) || s.shellHoles < 0 || s.shellHoles > 30)
        throw std::invalid_argument("A ruin's amounts must be from 0 to 100%, its shell holes from 0 to 30.");
    if (s.kind == BoundaryKind::Hedge) {
        if (!(s.thickness >= 150 && s.thickness <= 10000))
            throw std::invalid_argument("A hedge must be from 150 mm to 10 m wide.");
    } else if (s.kind == BoundaryKind::Wall) {
        if (!(s.thickness >= 60 && s.thickness <= 5000))
            throw std::invalid_argument("A wall must be from 60 mm to 5 m thick.");
        if (!(s.unitLength >= 20 && s.unitHeight >= 10 && s.joint >= 0))
            throw std::invalid_argument("The bricks or stones must be at least 20 mm long and 10 mm high.");
        if (s.piers && !(s.pierSpacing >= 500))
            throw std::invalid_argument("Piers must be at least 500 mm apart.");
        if (s.battlements && !(s.parapetHeight >= 300 && s.merlonWidth >= 100 && s.crenelWidth >= 100))
            throw std::invalid_argument("Battlements: the parapet at least 300 mm high, merlons and crenels at least 100 mm.");
        if (s.towers && !(s.towerSize == 0 || (s.towerSize >= s.thickness && s.towerSize <= 30000)))
            throw std::invalid_argument("Towers must be at least as wide as the wall is thick, and at most 30 m.");
        if (s.towers && !(s.towerRise >= 0 && s.towerRise <= 30000))
            throw std::invalid_argument("Towers rise from 0 to 30 m above the wall.");
        if (s.buttresses && !(s.buttressSpacing >= 1000))
            throw std::invalid_argument("Buttresses must be at least 1 m apart.");
    } else {
        if (!(s.postSpacing >= 100 && s.postSpacing <= 10000))
            throw std::invalid_argument("Posts must be from 100 mm to 10 m apart.");
        if (!(s.rails >= 1 && s.rails <= 8))
            throw std::invalid_argument("From 1 to 8 rails or strands.");
    }
    if (!(s.smallest >= 0.02 && s.smallest <= 2))
        throw std::invalid_argument("The smallest detail must be from 0.02 to 2 mm.");
}

double towerAcross(const BoundarySpec& s)
{
    return s.towerSize > 0 ? s.towerSize : std::max(3.0 * s.thickness, 3000.0);
}

double gateBlockWidth(const BoundarySpec& s, const BoundaryGate& g)
{
    if (s.kind == BoundaryKind::Wall && g.style == GateStyle::Gateway)
        return g.gate.width + 2 * std::max(s.thickness, 600.0);
    // A gap or a gate (any gate in a fence or hedge): the opening and its piers or posts.
    const double side = s.kind == BoundaryKind::Wall ? (s.piers ? 1.5 * s.thickness : 0.0) : postWidth(s.kind);
    return g.gate.width + 2 * side;
}

double gateBlockHeight(const BoundarySpec& s, const BoundaryGate& g)
{
    return std::max(s.height, g.gate.height + std::max(600.0, 0.25 * g.gate.width));
}

BoundaryGate keptIn(const BoundarySpec& s, BoundaryGate g)
{
    g.gate.kind = OpeningKind::Gateway;
    g.gate.bottom = 0;
    g.gate.passage = true;
    if (s.kind != BoundaryKind::Wall && g.style == GateStyle::Gateway)
        g.style = GateStyle::Gate;  // (only a wall has gateways)
    g.gate.width = std::clamp(g.gate.width, 300.0, 20000.0);
    g.gate.height = std::clamp(g.gate.height, 300.0, 20000.0);
    if (g.style == GateStyle::Gate)
        g.gate.height = std::min(g.gate.height, s.height);  // (no higher than what it's in)
    const auto segs = segments(s);
    if (g.segment < 0 || g.segment >= int(segs.size()))
        return g;
    const double L = runLength(s, std::size_t(g.segment));  // (along its curve, if it's curved)
    const double sides = gateBlockWidth(s, g) - g.gate.width;
    g.gate.width = std::min(g.gate.width, std::max(300.0, L - sides - (g.style == GateStyle::Gateway ? 2 * s.thickness : 0.0)));
    const double half = gateBlockWidth(s, g) / 2;
    g.along = std::clamp(g.along, std::min(half, L / 2), std::max(L - half, L / 2));
    return g;
}

namespace {
std::optional<BoundaryGate> gateNear(const BoundarySpec& s, const std::array<double, 3>& o, const std::array<double, 3>& d, bool keep);
}

std::optional<BoundaryGate> gateAt(const BoundarySpec& s, const std::array<double, 3>& o, const std::array<double, 3>& d)
{
    if (s.curved && s.points.size() >= 2) {
        // On its straight pieces, then back to the curved run it's in (slice 165).
        const Expanded e = expand(s, 500.0);
        auto g = gateNear(e.s, o, d, false);
        if (!g)
            return std::nullopt;
        g->along += e.runOf[std::size_t(g->segment)].second;
        g->segment = e.runOf[std::size_t(g->segment)].first;
        return keptIn(s, *g);
    }
    return gateNear(s, o, d, true);
}

namespace {
std::optional<BoundaryGate> gateNear(const BoundarySpec& s, const std::array<double, 3>& o, const std::array<double, 3>& d, bool keep)
{
    const double k = 1.0 / s.scale, z = s.height * k / 2;
    const double reach = std::max((s.kind == BoundaryKind::Wall || s.kind == BoundaryKind::Hedge ? s.thickness : 400.0) * k * 1.5, 3.0);
    const auto segs = segments(s);
    double best = 1e300;
    std::optional<BoundaryGate> out;
    for (std::size_t i = 0; i < segs.size(); ++i) {
        const auto [a, b] = segs[i];
        // The nearest the ray comes to the run's middle line, half way up.
        const Vec3 p{a[0], a[1], z}, u{b[0] - a[0], b[1] - a[1], 0};
        const double uu = dot3(u, u), ud = dot3(u, d), dd = dot3(d, d);
        const Vec3 w = sub3(o, p);
        const double den = uu * dd - ud * ud;
        if (den < 1e-12)
            continue;
        double sU = (dd * dot3(u, w) - ud * dot3(d, w)) / den;
        sU = std::clamp(sU, 0.0, 1.0);
        const double t = std::max(0.0, -dot3(d, add3(w, mul3(u, -sU))) / dd);  // along the ray to there
        const Vec3 q = add3(o, mul3(d, t)), r = add3(p, mul3(u, sU));
        const double gap = std::sqrt(dot3(sub3(q, r), sub3(q, r)));
        if (gap > reach || gap >= best)
            continue;
        best = gap;
        BoundaryGate g;
        g.segment = int(i);
        g.along = sU * std::sqrt(uu) * s.scale;
        g.gate.kind = OpeningKind::Gateway;
        g.gate.width = std::min(3000.0, std::max(900.0, s.height * 0.8));
        g.gate.height = std::max(1800.0, std::min(4000.0, s.height + 600.0));
        g.gate.arch = ArchShape::Round;
        g.gate.voussoirs = true;
        if (s.kind != BoundaryKind::Wall) {
            // A fence's or hedge's: a field gate, as high as it is (a hedge: a gap).
            g.style = s.kind == BoundaryKind::Hedge ? GateStyle::Gap : GateStyle::Gate;
            g.gate.width = s.kind == BoundaryKind::Palisade ? 2500.0 : 1000.0;
            g.gate.height = s.height;
        }
        out = keep ? keptIn(s, g) : g;
    }
    return out;
}
}  // namespace

std::optional<std::size_t> pickedGate(const BoundarySpec& s, const std::array<double, 3>& o, const std::array<double, 3>& d)
{
    const auto spot = gateAt(s, o, d);
    if (!spot)
        return std::nullopt;
    for (std::size_t i = 0; i < s.gates.size(); ++i) {
        const BoundaryGate& g = s.gates[i];
        if (g.segment == spot->segment && std::abs(g.along - spot->along) <= gateBlockWidth(s, g) / 2)
            return i;
    }
    return std::nullopt;
}

namespace {

// It made along straight runs; `corner`: which of its points are its line's own (the rest
// curve it: slice 165), empty for all of them.
Mesh makeLine(const BoundarySpec& s, const std::vector<char>& corner, bool quick, std::vector<std::string>* notes,
              std::vector<std::pair<std::string, Mesh>>* pieces)
{
    check(s);
    const double k = 1.0 / s.scale, sm = s.smallest, thin = thinnest(s);
    const double H = s.height * k;
    const auto segs = segments(s);
    const std::size_t pointCount = s.points.size();
    const auto isCorner = [&](std::size_t i) { return corner.empty() || corner[i % corner.size()] != 0; };
    std::vector<MeshSolid> parts;
    std::set<std::string> noted;
    const auto note = [&](const std::string& n) {
        if (notes && noted.insert(n).second)
            notes->push_back(n);
    };
    const auto angleOf = [](const P2& a, const P2& b) { return std::atan2(b[1] - a[1], b[0] - a[0]); };

    if (s.kind == BoundaryKind::Hedge) {
        // A rounded block along the line, its surface lumpy with leaves (a level set).
        const double hw = std::max(s.thickness * k / 2, thin), top = H, rc = std::min(hw * 0.6, 0.3 * H);
        const rockfield::Noise noise{s.seed * 2246822519u + 5u};
        const double amp = (s.clipped ? 0.07 : 0.25) * hw, wave = (s.clipped ? 0.3 : 0.55) * hw;
        double edge = std::max(0.75 * sm, hw / 7.0);
        if (quick)
            edge *= 2.0;
        Bounds bb;
        for (const auto& [a, b] : segs)
            for (const P2& p : {a, b}) {
                bb.expand(float(p[0] - hw - amp - edge), float(p[1] - hw - amp - edge), -0.01f);
                bb.expand(float(p[0] + hw + amp + edge), float(p[1] + hw + amp + edge), float(top + amp + edge));
            }
        const auto field = [&](const Vec3& p) {
            double dxy = 1e300;
            for (const auto& [a, b] : segs) {
                const double ux = b[0] - a[0], uy = b[1] - a[1], l2 = ux * ux + uy * uy;
                const double t = std::clamp(((p[0] - a[0]) * ux + (p[1] - a[1]) * uy) / std::max(l2, 1e-12), 0.0, 1.0);
                dxy = std::min(dxy, std::hypot(p[0] - a[0] - ux * t, p[1] - a[1] - uy * t));
            }
            // A rounded rectangle across it.
            const double qx = dxy - (hw - rc), qz = p[2] - (top - rc);
            const double box = std::hypot(std::max(qx, 0.0), std::max(qz, 0.0)) + std::min(std::max(qx, qz), 0.0) - rc;
            const double leafy = box - amp * noise.fbm(p[0] / wave, p[1] / wave, p[2] / wave, 3);
            return -std::max(leafy, -p[2]);
        };
        MeshSolid hedge = meshkernel::levelSet(field, bb, edge, 0.0);
        // Gaps through it (slice 164), a gate between two posts in one hung that way.
        for (const BoundaryGate& g0 : s.gates) {
            if (g0.segment < 0 || g0.segment >= int(segs.size()) || meshkernel::isEmpty(hedge))
                continue;
            const BoundaryGate g = keptIn(s, g0);
            const auto [a, b] = segs[std::size_t(g.segment)];
            const double ang = angleOf(a, b), c = g.along * k, w = g.gate.width * k;
            const Transform tr = Transform::translation({a[0], a[1], 0}) * Transform::rotationXYZ(0, 0, ang * 180.0 / kPi);
            hedge = meshkernel::subtracted(hedge, {boxAt({c - w / 2, -hw - amp - edge - 1, -1}, {c + w / 2, hw + amp + edge + 1, top + amp + edge + 1}, ang, {a[0], a[1], 0})});
            if (g.style == GateStyle::Gate) {
                const double pr = std::max(postWidth(s.kind) * k, thin) / 2;
                for (double side : {-1.0, 1.0})
                    parts.push_back(meshkernel::transformed(boxAt({c + side * (w / 2 - pr) - pr, -pr, 0}, {c + side * (w / 2 - pr) + pr, pr, std::min(H, g.gate.height * k)}, 0, {0, 0, 0}), tr));
                parts.push_back(meshkernel::transformed(gatePanel(c - w / 2 + 2 * pr + 0.2, c + w / 2 - 2 * pr - 0.2, 0.03 * H + 0.2,
                                                                  std::min(H, g.gate.height * k) * 0.95, std::max(40.0 * k, thin), thin, k, BoundaryKind::PostRail),
                                                        tr));
            }
        }
        if (!meshkernel::isEmpty(hedge))
            parts.push_back(hedge);
    } else if (s.kind == BoundaryKind::Wall) {
        // Each straight run a solid stretch of the building's walls (laid both sides), turned
        // into place; piers at the corners and ends hide the joins (else the runs overlap).
        BuildingSpec run = building::defaults(s.material);
        run.scale = s.scale;
        run.solid = true;
        run.shape = BuildingShape::Rectangle;
        run.roof = RoofKind::None;
        run.height = s.height;
        run.wallThickness = s.thickness / 2;
        run.unitLength = s.unitLength;
        run.unitHeight = s.unitHeight;
        run.unitDepth = s.thickness / 2;
        run.joint = s.joint;
        run.mortar = s.mortar;
        run.battlements = s.battlements;
        run.parapetHeight = s.parapetHeight;
        run.merlonWidth = s.merlonWidth;
        run.crenelWidth = s.crenelWidth;
        run.smallest = s.smallest;
        run.missing = s.missing;  // (a ruin's: slice 157; its breaking down and rubble done over it all)
        run.rubble = false;
        const double T = s.thickness * k;
        const double top = (s.height + (s.battlements ? s.parapetHeight : 0.0)) * k;
        const double pier = 1.5 * T, pierTop = top + std::max(0.08 * H, 2 * sm);
        const double cap = std::max(60.0 * k, 2 * sm), over = std::max(0.12 * T, sm);
        // Its gates, kept in their runs; the stretches of wall between them (model mm along each run).
        std::vector<BoundaryGate> gates;
        for (const BoundaryGate& g0 : s.gates)
            if (g0.segment >= 0 && g0.segment < int(segs.size()))
                gates.push_back(keptIn(s, g0));
        std::sort(gates.begin(), gates.end(), [](const BoundaryGate& x, const BoundaryGate& y) {
            return x.segment != y.segment ? x.segment < y.segment : x.along < y.along;
        });
        // Where its piers stand at its points: every one of the line's own, and where it curves,
        // no more than their spacing apart.
        std::vector<char> pierAtPt(pointCount, 0);
        if (s.piers) {
            double since = 0;
            for (std::size_t i = 0; i < pointCount; ++i) {
                if (isCorner(i) || since >= s.pierSpacing * k * 0.999) {
                    pierAtPt[i] = 1;
                    since = 0;
                }
                if (i < segs.size())
                    since += std::hypot(segs[i].second[0] - segs[i].first[0], segs[i].second[1] - segs[i].first[1]);
            }
        }
        std::map<std::string, std::vector<MeshSolid>> gatePieces;
        double runLength = 0, holesSoFar = 0;
        for (const auto& [a, b] : segs)
            runLength += std::hypot(b[0] - a[0], b[1] - a[1]);
        for (std::size_t i = 0; i < segs.size(); ++i) {
            const auto [a, b] = segs[i];
            const double L = std::hypot(b[0] - a[0], b[1] - a[1]), ang = angleOf(a, b);
            // Into the next run at a corner (with no pier there), so the corner's filled.
            const bool cornerStart = s.closed || i > 0, cornerEnd = s.closed || i + 1 < segs.size();
            const double e0 = !pierAtPt[i] && cornerStart ? T / 2 : 0.0;
            const double e1 = !pierAtPt[(i + 1) % pointCount] && cornerEnd ? T / 2 : 0.0;
            // The stretches: [u0, u1] along it, into a gate's block a little either side.
            std::vector<std::pair<double, double>> stretches;
            double from = -e0;
            for (const BoundaryGate& g : gates) {
                if (g.segment != int(i))
                    continue;
                const double c = g.along * k, half = gateBlockWidth(s, g) * k / 2;
                if (g.style != GateStyle::Gateway) {
                    // A gap (or a gate in one): the wall stops, at a pier either side if it has them.
                    const double wedge = g.gate.width * k / 2 + (s.piers ? pier / 2 : 0.0);
                    if (c - wedge - from > 1e-6)
                        stretches.push_back({from, c - wedge});
                    from = c + wedge;
                    continue;
                }
                if (c - half - from > 1e-6)
                    stretches.push_back({from, c - half + std::min(T / 2, half / 4)});
                from = c + half - std::min(T / 2, half / 4);
            }
            if (L + e1 - from > 1e-6)
                stretches.push_back({from, L + e1});
            const auto place = [&](const MeshSolid& m, double mid) {
                const Vec3 at{a[0] + std::cos(ang) * mid, a[1] + std::sin(ang) * mid, 0};
                const Transform tr = Transform::translation(at) * Transform::rotationXYZ(0, 0, ang * 180.0 / kPi);
                return meshkernel::transformed(m, tr);
            };
            for (std::size_t j = 0; j < stretches.size(); ++j) {
                const auto [u0, u1] = stretches[j];
                BuildingSpec r = run;
                r.width = (u1 - u0) * s.scale;
                r.depth = s.thickness;
                r.seed = s.seed + std::uint32_t(i) * 101u + std::uint32_t(j) * 7u;
                if (s.shellHoles > 0 && runLength > 0) {
                    // (its share of the shell holes, by its length)
                    const double before = holesSoFar;
                    holesSoFar += s.shellHoles * (u1 - u0) / runLength;
                    r.shellHoles = int(std::lround(holesSoFar)) - int(std::lround(before));
                }
                const building::Made made = building::make(r, quick);
                for (const auto& nt : made.notes)
                    note(nt);
                std::vector<MeshSolid> piece{meshkernel::fromTriangles(made.walls.positions, made.walls.indices)};
                if (s.coping && !s.battlements && !(s.ruin > 0))
                    piece.push_back(boxAt({-(u1 - u0) / 2 - over * 0.5, -T / 2 - over, top}, {(u1 - u0) / 2 + over * 0.5, T / 2 + over, top + cap}, 0, {0, 0, 0}));
                parts.push_back(place(piece.size() == 1 ? piece[0] : meshkernel::merged(piece), (u0 + u1) / 2));
            }
            // Each gate in a block of its own, as high as it needs, a little thicker than the wall.
            for (const BoundaryGate& g : gates) {
                if (g.segment != int(i))
                    continue;
                if (g.style != GateStyle::Gateway) {
                    if (g.style == GateStyle::Gate) {
                        const double w = g.gate.width * k, clear = std::max(0.02 * w, 0.3);
                        parts.push_back(place(gatePanel(-w / 2 + clear, w / 2 - clear, std::max(0.02 * H, 0.3), g.gate.height * k,
                                                        std::max(60.0 * k, thin), thin, k, BoundaryKind::PostRail),
                                              g.along * k));
                    }
                    continue;
                }
                BuildingSpec gb = run;
                gb.width = gateBlockWidth(s, g);
                gb.depth = s.thickness * 1.2;
                gb.wallThickness = gb.depth / 2;
                gb.unitDepth = gb.depth / 2;
                gb.height = gateBlockHeight(s, g);
                gb.seed = s.seed + 50000u + std::uint32_t(i) * 31u + std::uint32_t(std::lround(g.along));
                // Its front: the right of the line (the block's own -Y) or its left.
                int front = 0;
                double bestY = 0;
                for (int w = 0; w < building::wallCount(gb); ++w) {
                    const building::Face f = building::face(gb, w);
                    const double y = f.out[1] * (g.leftSide ? 1.0 : -1.0);
                    if (y > bestY) {
                        bestY = y;
                        front = w;
                    }
                }
                BuildingOpening o = g.gate;
                o.kind = OpeningKind::Gateway;
                o.wall = front;
                o.along = building::face(gb, front).length * s.scale / 2;
                o.bottom = 0;
                o.passage = true;
                gb.openings = {building::keptIn(gb, o)};
                const building::Made made = building::make(gb, quick);
                for (const auto& nt : made.notes)
                    note(nt);
                const double gtop = (gb.height + (gb.battlements ? gb.parapetHeight : 0.0)) * k;
                std::vector<MeshSolid> piece{meshkernel::fromTriangles(made.walls.positions, made.walls.indices)};
                if (s.coping && !s.battlements) {
                    const double bw = gb.width * k, bd = gb.depth * k;
                    piece.push_back(boxAt({-bw / 2 - over, -bd / 2 - over, gtop}, {bw / 2 + over, bd / 2 + over, gtop + cap * 1.3}, 0, {0, 0, 0}));
                }
                MeshSolid block = piece.size() == 1 ? piece[0] : meshkernel::merged(piece);
                if (!made.cuts.indices.empty())  // its portcullis's slot on up through the coping
                    block = meshkernel::subtracted(block, {meshkernel::fromTriangles(made.cuts.positions, made.cuts.indices)});
                parts.push_back(place(block, g.along * k));
                for (const auto& [role, m] : made.pieces)
                    gatePieces[role].push_back(place(meshkernel::fromTriangles(m.positions, m.indices), g.along * k));
            }
        }
        if (pieces)
            for (auto& [role, ms] : gatePieces)
                pieces->push_back({role, meshOf(meshkernel::merged(ms))});
        if (s.piers) {
            // At every point, and along the runs no more than the spacing apart.
            BuildingSpec p = run;
            p.battlements = false;
            p.width = p.depth = 1.5 * s.thickness;
            p.height = (pierTop / k);
            std::vector<std::pair<P2, double>> spots;
            for (std::size_t i = 0; i < segs.size(); ++i) {
                const auto [a, b] = segs[i];
                const double L = std::hypot(b[0] - a[0], b[1] - a[1]), ang = angleOf(a, b);
                const int m = std::max(1, int(std::ceil(L / (s.pierSpacing * k) - 1e-9)));
                for (int j = 0; j < m; ++j) {
                    // Not in a gate's block (its own sides stand in for piers there).
                    const double u = L * j / m;
                    if (j == 0 && (!pierAtPt[i] || (s.towers && isCorner(i))))
                        continue;  // a tower there (or, where it curves, not a pier's place)
                    bool inGate = false;
                    for (const BoundaryGate& g : gates)
                        inGate = inGate || (g.segment == int(i) && std::abs(u - g.along * k) < gateBlockWidth(s, g) * k / 2 + pier / 2);
                    if (!inGate)
                        spots.push_back({{a[0] + (b[0] - a[0]) * j / m, a[1] + (b[1] - a[1]) * j / m}, ang});
                }
                if (i + 1 == segs.size() && !s.closed && !(s.towers && isCorner(i + 1)))
                    spots.push_back({b, ang});
                // Either side of a gap or a gate.
                for (const BoundaryGate& g : gates)
                    if (g.segment == int(i) && g.style != GateStyle::Gateway)
                        for (double side : {-1.0, 1.0}) {
                            const double u = g.along * k + side * (g.gate.width * k / 2 + pier / 2);
                            spots.push_back({{a[0] + (b[0] - a[0]) * u / L, a[1] + (b[1] - a[1]) * u / L}, ang});
                        }
            }
            for (std::size_t i = 0; i < spots.size(); ++i) {
                p.seed = s.seed + 7777u + std::uint32_t(i) * 13u;
                const building::Made made = building::make(p, quick);
                std::vector<MeshSolid> piece{meshkernel::fromTriangles(made.walls.positions, made.walls.indices)};
                piece.push_back(boxAt({-pier / 2 - over, -pier / 2 - over, pierTop}, {pier / 2 + over, pier / 2 + over, pierTop + cap * 1.3}, 0, {0, 0, 0}));
                const Transform tr = Transform::translation({spots[i].first[0], spots[i].first[1], 0}) *
                                     Transform::rotationXYZ(0, 0, spots[i].second * 180.0 / kPi);
                parts.push_back(meshkernel::transformed(meshkernel::merged(piece), tr));
            }
        }
        // A castle's curtain wall (slice 149).
        const double out = s.outsideLeft ? 1.0 : -1.0;  // its outside: the run's local -Y (right), or +Y
        const double towerR = s.towers ? towerAcross(s) * k / 2 : 0.0;
        // How far from a run's end its features keep: a tower's, a pier's, or nothing there.
        const auto clearAt = [&](std::size_t pt) {
            pt %= pointCount;
            return s.towers && isCorner(pt) ? towerR : pierAtPt[pt] ? pier / 2 : 0.0;
        };
        // Towers at its points (where piers were), the wall running into them.
        if (s.towers) {
            std::vector<std::pair<P2, double>> at;
            for (std::size_t i = 0; i < segs.size(); ++i)
                if (isCorner(i))
                    at.push_back({segs[i].first, angleOf(segs[i].first, segs[i].second)});
            if (!s.closed && !segs.empty())
                at.push_back({segs.back().second, angleOf(segs.back().first, segs.back().second)});
            BuildingSpec tw = run;
            tw.battlements = false;
            tw.width = tw.depth = towerAcross(s) * 0.5;  // a core, hidden in the tower
            tw.height = s.height * 0.5;
            BuildingTower t;
            t.shape = s.towerShape;
            t.size = towerAcross(s);
            t.height = s.height + s.towerRise;
            t.top = s.towerTop;
            tw.parapetHeight = s.parapetHeight;
            tw.merlonWidth = s.merlonWidth;
            tw.crenelWidth = s.crenelWidth;
            tw.towers = {t};
            tw.gallery = s.gallery;
            tw.missing = s.missing;
            for (std::size_t i = 0; i < at.size(); ++i) {
                tw.seed = s.seed + 9000u + std::uint32_t(i) * 17u;
                const building::Made made = building::make(tw, quick);
                for (const auto& nt : made.notes)
                    note(nt);
                const Transform tr = Transform::translation({at[i].first[0], at[i].first[1], 0}) *
                                     Transform::rotationXYZ(0, 0, at[i].second * 180.0 / kPi);
                parts.push_back(meshkernel::transformed(meshkernel::fromTriangles(made.walls.positions, made.walls.indices), tr));
                for (const auto& [role, m] : made.pieces)
                    if (pieces)
                        pieces->push_back({role, meshOf(meshkernel::transformed(meshkernel::fromTriangles(m.positions, m.indices), tr))});
            }
        }
        // Clear of a gate's block along a run?
        const auto clearOfGates = [&](std::size_t i, double u0, double u1) {
            for (const BoundaryGate& g : gates)
                if (g.segment == int(i)) {
                    const double c = g.along * k, half = gateBlockWidth(s, g) * k / 2;
                    if (u1 > c - half && u0 < c + half)
                        return false;
                }
            return true;
        };
        // Stairs up its inside to the top: a flight along each run, from just past its start.
        if (s.stairs) {
            const double rise = std::max(180.0 * k, 2 * sm), tread = rise * 1.3;
            const int n = std::max(3, int(std::ceil(H / rise)));
            const double flight = n * tread, w = std::max(0.6 * T, std::max(700.0 * k, 4 * sm));
            for (std::size_t i = 0; i < segs.size(); ++i) {
                const auto [a, b] = segs[i];
                const double L = std::hypot(b[0] - a[0], b[1] - a[1]), ang = angleOf(a, b);
                const double u0 = clearAt(i) + 0.3 * T;
                if (!isCorner(i) || u0 + flight > L - clearAt(i + 1) || !clearOfGates(i, u0, u0 + flight))
                    continue;  // (no room in this run; one flight to a run of its line)
                // Its inner face: +Y (left) if the outside's the right.
                const double y0 = -out * T / 2, y1 = -out * (T / 2 + w);
                std::vector<MeshSolid> steps;
                for (int st = 0; st < n; ++st)
                    steps.push_back(boxAt({u0 + st * tread, std::min(y0, y1) - (out > 0 ? 0.0 : 0.05), 0},
                                          {u0 + flight, std::max(y0, y1) + (out > 0 ? 0.05 : 0.0), std::min(H, (st + 1) * H / n)}, 0, {0, 0, 0}));
                const Transform tr = Transform::translation({a[0], a[1], 0}) * Transform::rotationXYZ(0, 0, ang * 180.0 / kPi);
                parts.push_back(meshkernel::transformed(meshkernel::merged(steps), tr));
            }
        }
        // Buttresses on its outside: stepped back twice as they rise.
        double buttressDue = 0.0;  // (where it curves: how far into the next run the next one's due)
        if (s.buttresses) {
            const double bw = std::max(0.7 * T, 3 * sm), d = std::max(0.8 * T, 3 * sm);
            for (std::size_t i = 0; i < segs.size(); ++i) {
                const auto [a, b] = segs[i];
                const double L = std::hypot(b[0] - a[0], b[1] - a[1]), ang = angleOf(a, b);
                const double first = clearAt(i) + bw, last = L - clearAt(i + 1) - bw, step = s.buttressSpacing * k;
                if (isCorner(i))
                    buttressDue = 0.0;
                std::vector<double> us;
                if (!corner.empty()) {
                    // Where it curves: their spacing apart along it all, from its run's start.
                    buttressDue = buttressDue <= 0 ? first : buttressDue;
                    for (; buttressDue <= L; buttressDue += step)
                        if (buttressDue >= first && buttressDue <= last)
                            us.push_back(buttressDue);
                    buttressDue -= L;
                } else if (last >= first) {
                    const int m = std::max(1, int(std::floor((last - first) / step)) + 1);
                    const double used = (m - 1) * step, start = (first + last - used) / 2;
                    for (int j = 0; j < m; ++j)
                        us.push_back(start + j * step);
                }
                for (const double u : us) {
                    if (!clearOfGates(i, u - bw, u + bw))
                        continue;
                    const double face = out * T / 2;
                    const auto slab = [&](double depth, double z0, double z1) {
                        const double y0 = face - out * 0.1, y1 = face + out * depth;
                        return boxAt({u - bw / 2, std::min(y0, y1), z0}, {u + bw / 2, std::max(y0, y1), z1}, 0, {0, 0, 0});
                    };
                    const MeshSolid one = meshkernel::merged({slab(d, 0, 0.45 * H), slab(0.66 * d, 0, 0.72 * H), slab(0.33 * d, 0, 0.9 * H)});
                    const Transform tr = Transform::translation({a[0], a[1], 0}) * Transform::rotationXYZ(0, 0, ang * 180.0 / kPi);
                    parts.push_back(meshkernel::transformed(one, tr));
                }
            }
        }
        // Over its battlements, on its outside (slice 150).
        if (s.gallery != Gallery::None && s.battlements) {
            const bool hoard = s.gallery == Gallery::Hoardings;
            castle::Sizes z;
            z.out = (hoard ? 1100.0 : 450.0) * k;
            z.spacing = std::max((hoard ? 1500.0 : 1100.0) * k, 6 * sm);
            z.smallest = sm;
            z.walk = H;
            z.parapet = s.parapetHeight * k;
            for (std::size_t i = 0; i < segs.size(); ++i) {
                const auto [a, b] = segs[i];
                const double L = std::hypot(b[0] - a[0], b[1] - a[1]);
                if (L <= clearAt(i) + clearAt(i + 1))
                    continue;
                const P2 d{(b[0] - a[0]) / L, (b[1] - a[1]) / L};
                const P2 o = out < 0 ? P2{d[1], -d[0]} : P2{-d[1], d[0]};  // its outside
                const auto at = [&](double u) { return P2{a[0] + d[0] * u + o[0] * T / 2, a[1] + d[1] * u + o[1] * T / 2}; };
                // Between its towers (or piers), and not through a gateway's block.
                std::vector<std::pair<double, double>> runs{{clearAt(i) * 0.8, L - clearAt(i + 1) * 0.8}};
                for (const BoundaryGate& g : gates) {
                    if (g.segment != int(i))
                        continue;
                    const double c = g.along * k, half = gateBlockWidth(s, g) * k / 2;
                    std::vector<std::pair<double, double>> next;
                    for (const auto& [u0, u1] : runs) {
                        if (c - half > u0)
                            next.push_back({u0, std::min(u1, c - half)});
                        if (c + half < u1)
                            next.push_back({std::max(u0, c + half), u1});
                    }
                    runs = next;
                }
                for (const auto& [u0, u1] : runs)
                    if (u1 - u0 > z.out)
                        parts.push_back(hoard ? castle::hoardings({{at(u0), at(u1), o}}, z) : castle::machicolations({{at(u0), at(u1), o}}, z));
            }
        }
    } else {
        // Fences: posts, then what's between them, on a thin strip to stand on; gaps and gates
        // (slice 164) cut through the infill, a post either side.
        const double base = s.base ? std::max(0.8, 3 * sm) : 0.0;
        const auto at = [](double v, double least) { return std::max(v, least); };
        double spacingModel = s.postSpacing * k;
        const double postR = at(postWidth(s.kind) * k, thin) / 2;
        const bool roundPosts = s.kind == BoundaryKind::Wattle || s.kind == BoundaryKind::ChainLink ||
                                s.kind == BoundaryKind::BarbedWire || s.kind == BoundaryKind::Palisade ||
                                s.kind == BoundaryKind::Hurdles;
        if (thin > 40 * k) {
            char buf[120];
            std::snprintf(buf, sizeof buf, "Parts thinner than %.1f mm (rails, pickets, rods, wire) thickened to it so they print.", thin);
            note(buf);
        }
        // Its openings (a wall's gateways count as gates here).
        std::vector<BoundaryGate> gates;
        for (const BoundaryGate& g0 : s.gates)
            if (g0.segment >= 0 && g0.segment < int(segs.size()))
                gates.push_back(keptIn(s, g0));
        const auto inOpening = [&](const P2& p) {
            for (const BoundaryGate& g : gates) {
                const auto [a, b] = segs[std::size_t(g.segment)];
                const double L = std::hypot(b[0] - a[0], b[1] - a[1]);
                const double ux = (b[0] - a[0]) / L, uy = (b[1] - a[1]) / L;
                const double u = (p[0] - a[0]) * ux + (p[1] - a[1]) * uy, off = std::abs(-(p[0] - a[0]) * uy + (p[1] - a[1]) * ux);
                if (off < 1e-6 && std::abs(u - g.along * k) < g.gate.width * k / 2 + 2.5 * postR)
                    return true;
            }
            return false;
        };
        const double postTop = s.kind == BoundaryKind::PostRail || s.kind == BoundaryKind::Picket || s.kind == BoundaryKind::Ranch ? H * 0.98 : H;
        const auto post = [&](const P2& p, double ang) {
            if (s.kind == BoundaryKind::IronRailings) {
                // Stout square posts with a ball-ish cap.
                parts.push_back(boxAt({-postR, -postR, 0}, {postR, postR, postTop - postR}, ang, {p[0], p[1], 0}));
                parts.push_back(pointed(p, postR * 1.2, postTop - postR, postTop + postR * 0.8, 8));
            } else if (roundPosts) {
                parts.push_back(roundPost(p, postR, 0, postTop));
                if (s.kind == BoundaryKind::Palisade)
                    parts.push_back(pointed(p, postR, postTop, postTop + 1.4 * postR, 10));
            } else {
                parts.push_back(boxAt({-postR, -postR, 0}, {postR, postR, postTop}, 0, {p[0], p[1], 0}));
            }
        };
        if (s.kind != BoundaryKind::Palisade)  // (a palisade is all posts: its logs)
            for (const P2& p : postsAlong(s, spacingModel))
                if (!inOpening(p))
                    post(p, 0.0);
        if (base > 0) {
            const double w = std::max(postR * 3, 2.5);
            for (const auto& [a, b] : segs) {
                const double L = std::hypot(b[0] - a[0], b[1] - a[1]), ang = angleOf(a, b);
                parts.push_back(boxAt({0, -w / 2, 0}, {L, w / 2, base}, ang, {a[0], a[1], 0}));
            }
            for (const auto& pt : s.points)  // the corners rounded off
                parts.push_back(roundPost({pt[0] * k, pt[1] * k}, w / 2, 0, base));
        }
        // Rods woven in and out round upright stakes `pitch` apart, from u0 to u1 along a run.
        const auto weave = [&](std::vector<MeshSolid>& run, const Vec3& o, double ang, double u0, double u1, double pitch,
                               double z0, double z1, double stakeR) {
            const double rr = at(25 * k, thin) / 2;
            const int stakes = std::max(1, int(std::ceil((u1 - u0) / pitch - 1e-9)));
            const Vec3 along{std::cos(ang), std::sin(ang), 0}, out{std::sin(ang), -std::cos(ang), 0};
            const double sway = stakeR + rr * 0.9;
            int rod = 0;
            for (double z = z0 + rr; z < z1 - rr * 0.5; z += 2 * rr * 0.95, ++rod) {
                std::vector<Vec3> pts;
                for (int j = 0; j <= stakes * 4; ++j) {
                    const double u = u0 + (u1 - u0) * j / (stakes * 4.0);
                    // In front of one stake, behind the next; the next rod the other way round.
                    const double side = std::cos(kPi * (j / 4.0 + rod)) * sway;
                    pts.push_back(add3(add3(o, mul3(along, u)), add3(mul3(out, side), {0, 0, z})));
                }
                run.push_back(tube(pts, rr, quick ? 4 : 6));
            }
            return rod;
        };
        std::mt19937 logRng(s.seed * 2654435761u + 3u);
        std::uniform_real_distribution<double> logU(0.0, 1.0);
        for (std::size_t si = 0; si < segs.size(); ++si) {
            const auto [a, b] = segs[si];
            const double L = std::hypot(b[0] - a[0], b[1] - a[1]), ang = angleOf(a, b);
            const Vec3 o{a[0], a[1], 0};
            std::vector<MeshSolid> run;  // what's between the posts, cut at its openings
            switch (s.kind) {
            case BoundaryKind::Picket: {
                const double rh = at(90 * k, thin), rt = at(40 * k, thin * 0.75);
                for (double z : {0.22 * H, 0.72 * H})
                    run.push_back(boxAt({0, -rt / 2, z}, {L, rt / 2, z + rh}, ang, o));
                // Pickets on the rails' front, pointed.
                const double pw = at(75 * k, thin), gap = at(55 * k, 0.6 * thin), pt = at(22 * k, 0.6 * thin);
                const int count = std::max(1, int(std::floor((L - 2 * postR) / (pw + gap))));
                const double used = count * pw + (count - 1) * gap, start = (L - used) / 2;
                const double tip = std::min(pw * 0.6, 0.08 * H), z0 = base > 0 ? base * 0.5 : 0.05 * H;
                for (int i = 0; i < count; ++i) {
                    const double u0 = start + i * (pw + gap);
                    // In the fence's own frame: across (u) and up (z), swept through its thickness.
                    const std::vector<P2> outline{{u0, z0}, {u0 + pw, z0}, {u0 + pw, H - tip}, {u0 + pw / 2, H}, {u0, H - tip}};
                    const Vec3 along{std::cos(ang), std::sin(ang), 0}, out{std::sin(ang), -std::cos(ang), 0};
                    // u x v = along x up = out: swept outwards from the rails' front face.
                    run.push_back(prismOf(outline, add3(o, mul3(out, rt / 2)), mul3(out, pt), along, {0, 0, 1}));
                }
                break;
            }
            case BoundaryKind::PostRail: {
                const double rh = at(150 * k, thin), rt = at(75 * k, thin);
                for (int i = 0; i < s.rails; ++i) {
                    const double z = s.rails == 1 ? 0.6 * H : 0.25 * H + (0.9 * H - rh - 0.25 * H) * i / (s.rails - 1);
                    run.push_back(boxAt({-postR, -rt / 2, z}, {L + postR, rt / 2, z + rh}, ang, o));
                }
                break;
            }
            case BoundaryKind::Wattle: {
                // Rods woven in and out round the stakes, a rod apart.
                if (weave(run, o, ang, 0.0, L, spacingModel, std::max(base, 0.04 * H), H, postR) == 0)
                    note("The fence is too low for its rods.");
                break;
            }
            case BoundaryKind::ChainLink: {
                // A top rail; the mesh as two sets of wires crossing on the slant (coarser if
                // it must be, to print), cut to the panel.
                const double rr = at(40 * k, thin) / 2;
                run.push_back(tube({{a[0], a[1], H - rr}, {b[0], b[1], H - rr}}, rr, 8));
                const double wire = std::max(1.5 * sm, 0.5), pitch = std::max(50 * k, 3 * wire);
                if (pitch > 50 * k * 1.01)
                {
                    char buf[120];
                    std::snprintf(buf, sizeof buf, "The chain-link mesh drawn coarser (%.1f mm) so it prints.", pitch);
                    note(buf);
                }
                const double z0 = std::max(base, 0.03 * H), z1 = H - 2 * rr;
                std::vector<MeshSolid> wires;
                const double span = L + (z1 - z0);
                const double w2 = wire / std::sqrt(2.0);
                for (int dir : {1, -1})
                    for (double c = -span; c <= span; c += pitch) {
                        // A strip along u = c + dir * (z - z0), in the panel's plane.
                        // (A parallelogram, counter-clockwise whichever way it leans.)
                        const std::vector<P2> outline{{c - w2, z0 - 1}, {c + w2, z0 - 1}, {c + w2 + dir * (z1 - z0 + 2), z1 + 1},
                                                      {c - w2 + dir * (z1 - z0 + 2), z1 + 1}};
                        const Vec3 along{std::cos(ang), std::sin(ang), 0}, out{std::sin(ang), -std::cos(ang), 0};
                        // along x up = out: swept outwards through the panel.
                        wires.push_back(prismOf(outline, add3(o, mul3(out, -wire / 2)), mul3(out, wire), along, {0, 0, 1}));
                    }
                const MeshSolid panel = boxAt({0, -wire, z0}, {L, wire, z1}, ang, o);
                run.push_back(meshkernel::intersected({meshkernel::together(wires), panel}));
                break;
            }
            case BoundaryKind::BarbedWire: {
                const double wr = std::max(0.5 * thin, 0.4) / 2;
                const Vec3 along{std::cos(ang), std::sin(ang), 0}, out{std::sin(ang), -std::cos(ang), 0};
                for (int i = 0; i < s.rails; ++i) {
                    const double z = s.rails == 1 ? 0.7 * H : 0.25 * H + (0.95 * H - 0.25 * H) * i / (s.rails - 1);
                    const Vec3 p0 = add3(o, {0, 0, z}), p1 = add3(add3(o, mul3(along, L)), {0, 0, z});
                    run.push_back(tube({add3(p0, mul3(out, postR)), add3(p1, mul3(out, postR))}, wr, 6));
                    // Barbs: a short cross every so often.
                    const double every = std::max(150 * k, 6 * wr * 2);
                    for (double u = every / 2; u < L; u += every) {
                        const Vec3 c = add3(add3(add3(o, mul3(along, u)), mul3(out, postR)), {0, 0, z});
                        const double bl = std::max(4 * wr, 1.0);
                        run.push_back(tube({add3(c, Vec3{0, 0, -bl}), add3(c, Vec3{0, 0, bl})}, wr * 0.8, 4));
                        run.push_back(tube({add3(c, mul3(out, -bl)), add3(c, mul3(out, bl))}, wr * 0.8, 4));
                    }
                }
                break;
            }
            case BoundaryKind::Palisade: {
                // Logs side by side, pointed, their tops a little uneven; two rails behind.
                const double d = 2 * postR;
                const int n = std::max(1, int(std::floor(L / d)));
                const double step = L / n;
                for (int i = 0; i <= n; ++i) {
                    if (i == n && (s.closed || si + 1 < segs.size()))
                        continue;  // (the next run starts there)
                    const P2 p{a[0] + (b[0] - a[0]) * i / n, a[1] + (b[1] - a[1]) * i / n};
                    if (inOpening(p))
                        continue;
                    const double top = postTop * (0.94 + 0.06 * logU(logRng));
                    run.push_back(roundPost(p, step / 2 * 0.98, 0, top));
                    run.push_back(pointed(p, step / 2 * 0.98, top, top + 1.4 * postR, 10));
                }
                const double rh = at(150 * k, thin), rt = at(100 * k, thin);
                for (double z : {0.25 * H, 0.7 * H})
                    run.push_back(boxAt({0, postR * 0.7, z}, {L, postR * 0.7 + rt, z + rh}, ang, o));
                break;
            }
            case BoundaryKind::Ranch: {
                // Wide boards on the posts' front face.
                const double bh = at(150 * k, thin), bt = at(30 * k, 0.7 * thin);
                for (int i = 0; i < s.rails; ++i) {
                    const double z = s.rails == 1 ? 0.6 * H : 0.2 * H + (0.95 * H - bh - 0.2 * H) * i / (s.rails - 1);
                    run.push_back(boxAt({-postR, -postR - bt, z}, {L + postR, -postR + 0.01, z + bh}, ang, o));
                }
                break;
            }
            case BoundaryKind::IronRailings: {
                // Bars with spear points between a bottom and a top rail.
                const double bar = at(18 * k, 0.8 * thin), pitch = std::max(120 * k, 2.5 * bar);
                if (pitch > 120 * k * 1.01) {
                    char buf[120];
                    std::snprintf(buf, sizeof buf, "The railings' bars spaced wider (%.1f mm) so they print.", pitch);
                    note(buf);
                }
                const double rh = at(40 * k, thin), z0 = std::max(base, 0.08 * H), tip = std::max(3 * bar, 0.06 * H);
                run.push_back(boxAt({0, -bar / 2, z0}, {L, bar / 2, z0 + rh}, ang, o));
                run.push_back(boxAt({0, -bar / 2, H - tip - 2 * rh}, {L, bar / 2, H - tip - rh}, ang, o));
                const int n = std::max(1, int(std::floor((L - 2 * postR) / pitch)));
                const Vec3 along{std::cos(ang), std::sin(ang), 0};
                for (int i = 0; i < n; ++i) {
                    const double u = postR + (L - 2 * postR) * (i + 0.5) / n;
                    const P2 p{a[0] + along[0] * u, a[1] + along[1] * u};
                    run.push_back(boxAt({-bar / 2, -bar / 2, base > 0 ? base * 0.5 : 0}, {bar / 2, bar / 2, H - tip}, ang, {p[0], p[1], 0}));
                    run.push_back(pointed(p, bar * 0.9, H - tip, H, 4, ang + kPi / 4));
                }
                break;
            }
            case BoundaryKind::Hurdles: {
                // A woven panel between each pair of stakes, each with its own end uprights.
                const int panels = std::max(1, int(std::ceil(L / spacingModel - 1e-9)));
                const double ur = at(30 * k, thin) / 2;
                for (int j = 0; j < panels; ++j) {
                    const double u0 = L * j / panels + postR + ur * 1.2, u1 = L * (j + 1) / panels - postR - ur * 1.2;
                    if (u1 - u0 < 4 * ur)
                        continue;
                    const Vec3 along{std::cos(ang), std::sin(ang), 0};
                    const double z0 = std::max(base, 0.06 * H), z1 = 0.95 * H;
                    for (double u : {u0, u1})
                        run.push_back(roundPost({a[0] + along[0] * u, a[1] + along[1] * u}, ur, base > 0 ? base * 0.5 : 0, z1));
                    if (weave(run, o, ang, u0, u1, std::max((u1 - u0) / 4, 4 * ur), z0, z1 - ur, ur) == 0)
                        note("The hurdles are too low for their rods.");
                }
                break;
            }
            case BoundaryKind::Wall:
            case BoundaryKind::Hedge: break;
            }
            // Its openings: the infill cut away (the strip under it kept), a post either side, a gate.
            for (const BoundaryGate& g : gates) {
                if (g.segment != int(si))
                    continue;
                const double c = g.along * k, w = g.gate.width * k;
                if (!run.empty())
                    run = {meshkernel::subtracted(meshkernel::merged(run),
                                                  {boxAt({c - w / 2, -5 * postR - 50, base > 0 ? base : -1.0}, {c + w / 2, 5 * postR + 50, 3 * H + 50}, ang, o)})};
                const Vec3 along{std::cos(ang), std::sin(ang), 0};
                for (double side : {-1.0, 1.0}) {
                    const double u = c + side * (w / 2 + postR);
                    post({a[0] + along[0] * u, a[1] + along[1] * u}, ang);
                }
                if (g.style == GateStyle::Gate || g.style == GateStyle::Gateway) {
                    const double clear = std::max(0.02 * w, 0.3);
                    const MeshSolid panel = gatePanel(c - w / 2 + clear, c + w / 2 - clear, std::max(base, 0.03 * H) + 0.2,
                                                      std::min(g.gate.height * k, postTop), std::max(40.0 * k, thin), thin, k, s.kind);
                    run.push_back(meshkernel::transformed(panel, Transform::translation(o) * Transform::rotationXYZ(0, 0, ang * 180.0 / kPi)));
                }
            }
            for (MeshSolid& m : run)
                parts.push_back(std::move(m));
        }
    }
    Mesh m;
    if (quick) {
        meshkernel::triangles(meshkernel::together(parts), m.positions, m.indices);
    } else {
        MeshSolid all = meshkernel::merged(parts);
        if (s.kind != BoundaryKind::Hedge && (s.ruin > 0 || s.missing > 0 || s.shellHoles > 0)) {
            // A ruin (slice 157): broken down all along (its towers each on their own), rubble at
            // a wall's foot either side, nothing left hanging.
            const bool wall = s.kind == BoundaryKind::Wall;
            const double unit = wall && s.unitLength > 0 ? s.unitLength * k : 300.0 * k;
            const double course = wall && s.unitHeight > 0 ? (s.unitHeight + s.joint) * k : 40.0 * k;
            std::vector<building::RuinTower> towers;
            if (wall && s.towers) {
                std::vector<P2> at;
                for (std::size_t i = 0; i < segs.size(); ++i)
                    if (isCorner(i))
                        at.push_back(segs[i].first);
                if (!s.closed && !segs.empty())
                    at.push_back(segs.back().second);
                const double top = (s.height + s.towerRise + (s.towerTop == TowerTop::Battlements ? s.parapetHeight : 0.0)) * k;
                for (const P2& p : at)
                    towers.push_back({p[0], p[1], towerAcross(s) * k / 2, top, s.towerShape == TowerShape::Round});
            }
            if (s.ruin > 0)
                all = building::brokenDown(all, (s.height + (wall && s.battlements ? s.parapetHeight : 0.0)) * k, s.ruin, unit, course,
                                           s.seed, towers);
            if (wall && s.rubble) {
                std::mt19937 rng(s.seed * 31u + 7u);
                std::uniform_real_distribution<double> u01(0.0, 1.0);
                double total = 0;
                for (const auto& [a, b] : segs)
                    total += std::hypot(b[0] - a[0], b[1] - a[1]);
                const int many = std::max(1, int(std::lround(total / (3000.0 * k) * (s.ruin + s.missing) / 100.0))) + s.shellHoles;
                std::vector<std::array<double, 2>> spots;
                for (int i = 0; i < many && total > 0 && !segs.empty(); ++i) {
                    const auto& [a, b] = segs[std::size_t(rng() % segs.size())];
                    const double t = 0.1 + 0.8 * u01(rng), L = std::hypot(b[0] - a[0], b[1] - a[1]);
                    const double side = (u01(rng) < 0.5 ? 1 : -1) * (s.thickness * k / 2 + 0.1);
                    const double nx = -(b[1] - a[1]) / L, ny = (b[0] - a[0]) / L;
                    spots.push_back({a[0] + (b[0] - a[0]) * t + nx * side, a[1] + (b[1] - a[1]) * t + ny * side});
                }
                if (!spots.empty())
                    all = meshkernel::merged({all, building::rubbleHeaps(spots, 0.4 * s.height * k, unit, course, k, sm, s.seed)});
            }
            all = building::standingOnly(all);
        }
        meshkernel::triangles(meshkernel::trimmed(all, {0, 0, 0}, {0, 0, 1}), m.positions, m.indices);
    }
    if (m.indices.empty())
        throw std::invalid_argument("It came out empty.");
    return m;
}

}  // namespace

Mesh make(const BoundarySpec& s, bool quick, std::vector<std::string>* notes, std::vector<std::pair<std::string, Mesh>>* pieces)
{
    check(s);
    if (!s.curved)
        return makeLine(s, {}, quick, notes, pieces);
    // Curved (slice 165): made along short straight runs following its curve, a fence's a post
    // apart, a wall's no more than 1.5 m (its piers on its spacing), a hedge's 0.8 m.
    double most = 800.0;
    if (s.kind == BoundaryKind::Wall)
        most = s.piers ? s.pierSpacing / std::ceil(s.pierSpacing / 1500.0) : 1500.0;
    else if (s.kind == BoundaryKind::Palisade)
        most = 1500.0;
    else if (s.kind != BoundaryKind::Hedge)
        most = s.postSpacing;
    const Expanded e = expand(s, std::max(most, 150.0));
    return makeLine(e.s, e.corner, quick, notes, pieces);
}

Mesh pointMarkers(const BoundarySpec& s, int picked)
{
    const double k = 1.0 / s.scale;
    double extent = 0;
    for (const auto& p : s.points)
        extent = std::max({extent, std::abs(p[0] * k), std::abs(p[1] * k)});
    const double r = std::max(1.0, 0.012 * std::max(extent, 50.0));
    const double h = s.height * k * 1.3 + 3 * r;
    std::vector<MeshSolid> posts;
    for (std::size_t i = 0; i < s.points.size(); ++i) {
        const double hi = int(i) == picked ? h * 1.4 : h;
        posts.push_back(boxAt({-r, -r, 0}, {r, r, hi}, 0, {s.points[i][0] * k, s.points[i][1] * k, 0}));
    }
    Mesh m;
    if (!posts.empty())
        meshkernel::triangles(meshkernel::together(posts), m.positions, m.indices);
    return m;
}

std::optional<std::array<double, 2>> onPlate(const BoundarySpec& s, const std::array<double, 3>& o,
                                             const std::array<double, 3>& d)
{
    if (std::abs(d[2]) < 1e-12)
        return std::nullopt;
    const double t = -o[2] / d[2];
    if (t < 0)
        return std::nullopt;
    return std::array<double, 2>{(o[0] + d[0] * t) * s.scale, (o[1] + d[1] * t) * s.scale};
}

std::optional<std::size_t> pickedPoint(const BoundarySpec& s, const std::array<double, 3>& o,
                                       const std::array<double, 3>& d)
{
    const double k = 1.0 / s.scale;
    double extent = 0;
    for (const auto& p : s.points)
        extent = std::max({extent, std::abs(p[0] * k), std::abs(p[1] * k)});
    const double r = std::max(1.0, 0.012 * std::max(extent, 50.0)) * 2.5;
    const double top = s.height * k * 1.3 + 3 * r;
    // The nearest post the ray passes (seen from above), anywhere up it.
    std::optional<std::size_t> best;
    double bestT = 1e300;
    const double dd = d[0] * d[0] + d[1] * d[1];
    for (std::size_t i = 0; i < s.points.size(); ++i) {
        const double cx = s.points[i][0] * k, cy = s.points[i][1] * k;
        const double t = dd > 1e-12 ? ((cx - o[0]) * d[0] + (cy - o[1]) * d[1]) / dd : -o[2] / d[2];
        const double px = o[0] + d[0] * t, py = o[1] + d[1] * t, z = o[2] + d[2] * t;
        if (t < 0 || std::hypot(px - cx, py - cy) > r || z < -r || z > top || t >= bestT)
            continue;
        bestT = t;
        best = i;
    }
    return best;
}

std::uint32_t colour(const BoundarySpec& s)
{
    static const std::uint32_t walls[] = {0xB5563A, 0x9C978F, 0x8B5A2B, 0xC9B48C, 0x8F8579, 0x86735F};
    switch (s.kind) {
    case BoundaryKind::Wall: return walls[std::clamp(int(s.material), 0, 5)];
    case BoundaryKind::Picket: return 0xE6E1D6;
    case BoundaryKind::PostRail: return 0x8B6B47;
    case BoundaryKind::Wattle: return 0x9A7B4F;
    case BoundaryKind::ChainLink: return 0x9EA3A8;
    case BoundaryKind::BarbedWire: return 0x7E6A55;
    case BoundaryKind::Hedge: return 0x4F6E3A;
    case BoundaryKind::Palisade: return 0x7A5C3E;
    case BoundaryKind::Ranch: return 0xA07850;
    case BoundaryKind::IronRailings: return 0x2E3236;
    case BoundaryKind::Hurdles: return 0xA08458;
    }
    return 0x9C978F;
}

Body body(const BoundarySpec& spec, const Mesh& made, const std::string& name, double x, double y)
{
    BoundarySpec s = spec;
    Body b = hinge::pieceBody(made, name);
    s.offset = {b.placement.x, b.placement.y, b.placement.z};
    b.boundary = s;
    b.colour = colour(s);
    b.placement.x += x;
    b.placement.y += y;
    return b;
}

namespace {
// Its gates' separate pieces as bodies, linked to it (as a building's roof is).
std::vector<Body> pieceBodies(const std::vector<std::pair<std::string, Mesh>>& pieces, const std::string& name, ObjectId of,
                              double x, double y)
{
    std::vector<Body> out;
    for (const auto& [role, mesh] : pieces) {
        if (mesh.indices.empty())
            continue;
        Body p = hinge::pieceBody(mesh, name + " " + role);
        p.colour = 0x5A4632;
        p.roofOf = of;
        p.placement.x += x;
        p.placement.y += y;
        out.push_back(std::move(p));
    }
    return out;
}

std::string roleOf(const std::string& name)
{
    const auto sp = name.rfind(' ');
    return sp == std::string::npos ? name : name.substr(sp + 1);
}
}  // namespace

ObjectId add(CommandStack& stack, Document& doc, BoundarySpec s, const std::string& name, double x, double y)
{
    std::vector<std::pair<std::string, Mesh>> pieces;
    const Mesh made = make(s, false, nullptr, &pieces);
    Body b = body(s, made, doc.uniqueName(name), x, y);
    b.id = doc.allocateId();
    const ObjectId id = b.id;
    const std::vector<Body> parts = pieceBodies(pieces, b.name, id, x, y);
    if (parts.empty()) {
        stack.execute(std::make_unique<AddBodyCommand>(std::move(b)));
        return id;
    }
    stack.beginMacro("Add Wall");
    try {
        stack.execute(std::make_unique<AddBodyCommand>(std::move(b)));
        for (Body p : parts) {
            p.id = doc.allocateId();
            stack.execute(std::make_unique<AddBodyCommand>(std::move(p)));
        }
    } catch (...) {
        stack.abortMacro();
        throw;
    }
    stack.endMacro();
    return id;
}

void update(CommandStack& stack, Document& doc, ObjectId id, BoundarySpec s)
{
    const Body* old = doc.find(id);
    if (!old || !old->boundary)
        throw std::invalid_argument("That shape isn't a wall or fence.");
    const Transform frame = designFrame(*old, old->boundary->offset);  // where it is, as turned (slice 161)
    const double bx = 0.0, by = 0.0;
    const Body before = *old;
    std::vector<std::pair<std::string, Mesh>> pieces;
    Body after = body(s, make(s, false, nullptr, &pieces), before.name, bx, by);
    after.id = id;
    placeIn(after, frame);
    std::vector<ObjectId> oldPieces;
    for (ObjectId o : doc.topLevelIds())
        if (const Body* p = doc.find(o); p && p->roofOf == id)
            oldPieces.push_back(o);
    stack.beginMacro("Change Wall or Fence");
    try {
        stack.execute(std::make_unique<EditBodyCommand>(before, after, "Change Wall or Fence"));
        std::vector<ObjectId> kept;
        for (Body p : pieceBodies(pieces, before.name, id, bx, by)) {
            placeIn(p, frame);
            ObjectId match = kInvalidId;
            for (ObjectId o : oldPieces)
                if (std::find(kept.begin(), kept.end(), o) == kept.end() && roleOf(doc.find(o)->name) == roleOf(p.name))
                    match = o;
            if (match != kInvalidId) {
                const Body was = *doc.find(match);
                p.id = match;
                p.name = was.name;
                p.colour = was.colour;
                kept.push_back(match);
                stack.execute(std::make_unique<EditBodyCommand>(was, p, "Change Wall or Fence"));
            } else {
                p.id = doc.allocateId();
                stack.execute(std::make_unique<AddBodyCommand>(std::move(p)));
            }
        }
        for (ObjectId o : oldPieces)
            if (std::find(kept.begin(), kept.end(), o) == kept.end())
                stack.execute(std::make_unique<RemoveBodyCommand>(o));
    } catch (...) {
        stack.abortMacro();
        throw;
    }
    stack.endMacro();
}

}  // namespace forge::boundary
