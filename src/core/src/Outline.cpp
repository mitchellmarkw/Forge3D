// SPDX-License-Identifier: GPL-3.0-or-later
#include "forge/core/Outline.h"

#include "LatheMesh.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>

namespace forge::outline {

namespace {
constexpr double kPi = 3.14159265358979323846;

P2 sub(P2 a, P2 b) { return {a[0] - b[0], a[1] - b[1]}; }
double dot(P2 a, P2 b) { return a[0] * b[0] + a[1] * b[1]; }
double crossz(P2 a, P2 b) { return a[0] * b[1] - a[1] * b[0]; }
double len(P2 a) { return std::hypot(a[0], a[1]); }
P2 unit(P2 a)
{
    const double l = len(a);
    return l > 1e-12 ? P2{a[0] / l, a[1] / l} : P2{1, 0};
}

// The arc of wall i: its centre, radius, start angle and sweep (anticlockwise positive).
struct Arc {
    P2 c;
    double r, a0, sweep;
};
Arc arcOf(P2 a, P2 b, double bulge)
{
    const double h = len(sub(b, a)) / 2;
    const P2 u = unit(sub(b, a)), right{u[1], -u[0]};
    const P2 m{(a[0] + b[0]) / 2, (a[1] + b[1]) / 2};
    const double s = bulge * h;  // the sagitta (+: to the right of the way along)
    const double r = (h * h + s * s) / (2 * std::abs(s));
    const P2 c{m[0] + right[0] * (s - (s > 0 ? r : -r)), m[1] + right[1] * (s - (s > 0 ? r : -r))};
    const double theta = 4 * std::atan(std::abs(bulge));
    // Bowing right (outward on an anticlockwise outline) goes round anticlockwise.
    return {c, r, std::atan2(a[1] - c[1], a[0] - c[0]), s > 0 ? theta : -theta};
}
}  // namespace

std::vector<P2> polygon(const std::vector<OutlinePoint>& o, std::vector<int>* from)
{
    std::vector<P2> out;
    if (from)
        from->clear();
    const std::size_t n = o.size();
    for (std::size_t i = 0; i < n; ++i) {
        const P2 a{o[i].x, o[i].y}, b{o[(i + 1) % n].x, o[(i + 1) % n].y};
        out.push_back(a);
        if (from)
            from->push_back(int(i));
        if (std::abs(o[i].bulge) < 1e-4 || len(sub(b, a)) < 1e-9)
            continue;
        const Arc arc = arcOf(a, b, o[i].bulge);
        for (int k = 1; k < kArcWalls; ++k) {
            const double t = arc.a0 + arc.sweep * k / kArcWalls;
            out.push_back({arc.c[0] + arc.r * std::cos(t), arc.c[1] + arc.r * std::sin(t)});
            if (from)
                from->push_back(int(i));
        }
    }
    return out;
}

double area(const std::vector<P2>& p)
{
    double a = 0;
    for (std::size_t i = 0; i < p.size(); ++i)
        a += crossz(p[i], p[(i + 1) % p.size()]);
    return a / 2;
}

std::vector<OutlinePoint> anticlockwise(std::vector<OutlinePoint> o)
{
    if (o.size() < 3 || area(polygon(o)) >= 0)
        return o;
    const std::size_t n = o.size();
    std::vector<OutlinePoint> r(n);
    for (std::size_t j = 0; j < n; ++j) {
        r[j] = o[n - 1 - j];
        // The wall from r[j] to r[j+1] was o's from o[n-2-j] to o[n-1-j], the other way round.
        r[j].bulge = -o[(2 * n - 2 - j) % n].bulge;
    }
    return r;
}

bool crosses(const std::vector<P2>& p)
{
    const std::size_t n = p.size();
    const auto hit = [](P2 a, P2 b, P2 c, P2 d) {
        const double d1 = crossz(sub(b, a), sub(c, a)), d2 = crossz(sub(b, a), sub(d, a));
        const double d3 = crossz(sub(d, c), sub(a, c)), d4 = crossz(sub(d, c), sub(b, c));
        const double e = 1e-9 * std::max({len(sub(b, a)), len(sub(d, c)), 1.0});
        return ((d1 > e && d2 < -e) || (d1 < -e && d2 > e)) && ((d3 > e && d4 < -e) || (d3 < -e && d4 > e));
    };
    for (std::size_t i = 0; i < n; ++i)
        for (std::size_t j = i + 2; j < n; ++j) {
            if (i == 0 && j == n - 1)
                continue;  // neighbours round the end
            if (hit(p[i], p[(i + 1) % n], p[j], p[(j + 1) % n]))
                return true;
        }
    // Corners on top of each other.
    for (std::size_t i = 0; i < n; ++i)
        for (std::size_t j = i + 1; j < n; ++j)
            if (len(sub(p[i], p[j])) < 1e-6)
                return true;
    return false;
}

std::vector<P2> offset(const std::vector<P2>& p, double d)
{
    const std::size_t n = p.size();
    std::vector<P2> out(n);
    for (std::size_t i = 0; i < n; ++i) {
        const P2 a = p[(i + n - 1) % n], b = p[i], c = p[(i + 1) % n];
        const P2 u1 = unit(sub(b, a)), u2 = unit(sub(c, b));
        const P2 n1{u1[1], -u1[0]}, n2{u2[1], -u2[0]};  // out (right of the way round)
        const double f = d / std::max(0.05, 1 + dot(n1, n2));
        out[i] = {b[0] + (n1[0] + n2[0]) * f, b[1] + (n1[1] + n2[1]) * f};
    }
    return out;
}

std::optional<std::string> problem(const std::vector<OutlinePoint>& o, double thickness)
{
    if (o.size() < 3)
        return "An outline needs at least three corners.";
    const std::vector<P2> p = polygon(o);
    if (crosses(p))
        return "The outline crosses itself: move a corner so its walls don't cross.";
    for (std::size_t i = 0; i < o.size(); ++i) {
        const P2 a{o[i].x, o[i].y}, b{o[(i + 1) % o.size()].x, o[(i + 1) % o.size()].y};
        if (len(sub(b, a)) < thickness)
            return "A wall is shorter than the walls are thick: move its corners apart, or take one out.";
        if (std::abs(o[i].bulge) > 1.5)
            return "A wall is bent too far.";
    }
    const double A = area(p);
    if (!(std::abs(A) > 0))
        return "The outline has no inside.";
    // The inside (the walls' inner faces) must still be one clean shape, every side the same way.
    std::vector<P2> ccw = p;
    if (A < 0)
        std::reverse(ccw.begin(), ccw.end());
    const std::vector<P2> in = offset(ccw, -thickness);
    if (area(in) <= 0 || crosses(in))
        return "Somewhere it's too narrow for its walls: make it wider there.";
    for (std::size_t i = 0; i < ccw.size(); ++i) {
        const P2 e0 = sub(ccw[(i + 1) % ccw.size()], ccw[i]), e1 = sub(in[(i + 1) % in.size()], in[i]);
        if (dot(e0, e1) <= 0)
            return "Somewhere it's too narrow for its walls: make it wider there.";
    }
    return std::nullopt;
}

std::vector<OutlinePoint> simplified(const std::vector<P2>& path, double tolerance, std::size_t most)
{
    std::vector<P2> pts;
    for (const P2& q : path)
        if (pts.empty() || len(sub(q, pts.back())) > 1e-6)
            pts.push_back(q);
    while (pts.size() > 2 && len(sub(pts.front(), pts.back())) < tolerance)
        pts.pop_back();  // it closes on its start
    if (pts.size() < 3)
        return {};
    for (int round = 0; round < 12; ++round) {
        // Douglas-Peucker on the closed path: split at the point farthest from the first.
        std::size_t far = 0;
        double fd = -1;
        for (std::size_t i = 0; i < pts.size(); ++i)
            if (const double d = len(sub(pts[i], pts[0])); d > fd)
                fd = d, far = i;
        std::vector<char> keep(pts.size(), 0);
        keep[0] = keep[far] = 1;
        const std::function<void(std::size_t, std::size_t)> dp = [&](std::size_t i, std::size_t j) {
            // i..j going round (j may be past the end: wrapped)
            const std::size_t n = pts.size();
            const P2 a = pts[i % n], b = pts[j % n];
            double best = -1;
            std::size_t at = 0;
            for (std::size_t k = i + 1; k < j; ++k) {
                const P2 q = pts[k % n];
                const P2 ab = sub(b, a);
                const double l = len(ab);
                const double d = l > 1e-12 ? std::abs(crossz(ab, sub(q, a))) / l : len(sub(q, a));
                if (d > best)
                    best = d, at = k;
            }
            if (best > tolerance) {
                keep[at % n] = 1;
                dp(i, at);
                dp(at, j);
            }
        };
        dp(0, far);
        dp(far, pts.size());
        std::vector<OutlinePoint> out;
        for (std::size_t i = 0; i < pts.size(); ++i)
            if (keep[i])
                out.push_back({pts[i][0], pts[i][1], 0.0});
        if (out.size() <= most && out.size() >= 3)
            return anticlockwise(out);
        if (out.size() < 3)
            return {};
        tolerance *= 1.5;
    }
    return {};
}

P2 snapped(P2 p, const std::vector<OutlinePoint>& sofar, double grid, bool square)
{
    const auto onGrid = [grid](double v) { return grid > 0 ? std::round(v / grid) * grid : v; };
    P2 q{onGrid(p[0]), onGrid(p[1])};
    if (!square || sofar.empty())
        return q;
    const P2 last{sofar.back().x, sofar.back().y};
    // Square with the last wall (or along X or Y for the first), within about 10 degrees.
    std::vector<P2> ways{{1, 0}, {0, 1}};
    if (sofar.size() >= 2) {
        const P2 prev{sofar[sofar.size() - 2].x, sofar[sofar.size() - 2].y};
        const P2 u = unit(sub(last, prev));
        ways = {u, {-u[1], u[0]}};
    }
    const P2 d = sub(p, last);
    const double l = len(d);
    if (l > 1e-9)
        for (const P2& w : ways) {
            const double along = dot(d, w);
            if (std::abs(crossz(w, d)) / l < std::sin(10 * kPi / 180)) {
                const double a = grid > 0 ? std::round(along / grid) * grid : along;
                q = {last[0] + w[0] * a, last[1] + w[1] * a};
                break;
            }
        }
    // Lined up with the first corner (to close square), when near.
    if (sofar.size() >= 2) {
        const P2 first{sofar.front().x, sofar.front().y};
        const double near = std::max(grid, 0.04 * std::max(len(sub(first, last)), 1.0));
        if (std::abs(q[0] - first[0]) < near && std::abs(q[0] - last[0]) > 1e-9)
            q[0] = first[0];
        if (std::abs(q[1] - first[1]) < near && std::abs(q[1] - last[1]) > 1e-9)
            q[1] = first[1];
    }
    return q;
}

P2 wallMiddle(const std::vector<OutlinePoint>& o, std::size_t i)
{
    const std::size_t n = o.size();
    const P2 a{o[i].x, o[i].y}, b{o[(i + 1) % n].x, o[(i + 1) % n].y};
    const P2 u = unit(sub(b, a)), right{u[1], -u[0]};
    const double s = o[i].bulge * len(sub(b, a)) / 2;
    return {(a[0] + b[0]) / 2 + right[0] * s, (a[1] + b[1]) / 2 + right[1] * s};
}

double bulgeThrough(const std::vector<OutlinePoint>& o, std::size_t i, P2 m)
{
    const std::size_t n = o.size();
    const P2 a{o[i].x, o[i].y}, b{o[(i + 1) % n].x, o[(i + 1) % n].y};
    const double h = len(sub(b, a)) / 2;
    if (h < 1e-9)
        return 0;
    const P2 u = unit(sub(b, a)), right{u[1], -u[0]};
    const P2 mid{(a[0] + b[0]) / 2, (a[1] + b[1]) / 2};
    const double b0 = dot(sub(m, mid), right) / h;
    return std::abs(b0) < 0.03 ? 0.0 : std::clamp(b0, -1.2, 1.2);
}

std::vector<OutlinePoint> withCorner(const std::vector<OutlinePoint>& o, std::size_t i, P2 p)
{
    std::vector<OutlinePoint> r = o;
    const std::size_t n = o.size();
    i %= n;
    OutlinePoint c{p[0], p[1], 0.0};
    if (std::abs(o[i].bulge) >= 1e-4) {
        // On the arc: each part an arc of the same circle.
        const P2 a{o[i].x, o[i].y}, b{o[(i + 1) % n].x, o[(i + 1) % n].y};
        const Arc arc = arcOf(a, b, o[i].bulge);
        double t = std::atan2(p[1] - arc.c[1], p[0] - arc.c[0]) - arc.a0;
        // how far round, the arc's way
        t = std::remainder(t, 2 * kPi);
        if (arc.sweep < 0 ? t > 0 : t < 0)
            t += arc.sweep < 0 ? -2 * kPi : 2 * kPi;
        t = std::clamp(t / arc.sweep, 0.05, 0.95) * arc.sweep;
        c = {arc.c[0] + arc.r * std::cos(arc.a0 + t), arc.c[1] + arc.r * std::sin(arc.a0 + t), 0.0};
        const double sgn = o[i].bulge > 0 ? 1 : -1;
        r[i].bulge = sgn * std::tan(std::abs(t) / 4);
        c.bulge = sgn * std::tan(std::abs(arc.sweep - t) / 4);
    }
    r.insert(r.begin() + std::ptrdiff_t(i + 1), c);
    return r;
}

std::vector<OutlinePoint> withoutCorner(const std::vector<OutlinePoint>& o, std::size_t i)
{
    if (o.size() <= 3 || i >= o.size())
        return o;
    std::vector<OutlinePoint> r = o;
    const std::size_t prev = (i + o.size() - 1) % o.size();
    r[prev].bulge = 0;  // the wall across where it was: straight
    r.erase(r.begin() + std::ptrdiff_t(i));
    return r;
}

double innermostRadius(const std::vector<P2>& p, P2* where)
{
    if (p.size() < 3)
        return 0;
    double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
    for (const P2& q : p)
        x0 = std::min(x0, q[0]), y0 = std::min(y0, q[1]), x1 = std::max(x1, q[0]), y1 = std::max(y1, q[1]);
    const auto inside = [&](P2 q) {
        bool in = false;
        for (std::size_t i = 0, j = p.size() - 1; i < p.size(); j = i++)
            if ((p[i][1] > q[1]) != (p[j][1] > q[1]) &&
                q[0] < (p[j][0] - p[i][0]) * (q[1] - p[i][1]) / (p[j][1] - p[i][1]) + p[i][0])
                in = !in;
        return in;
    };
    const auto clearance = [&](P2 q) {
        double d = 1e300;
        for (std::size_t i = 0; i < p.size(); ++i) {
            const P2 a = p[i], b = p[(i + 1) % p.size()], ab = sub(b, a);
            const double t = std::clamp(dot(sub(q, a), ab) / std::max(dot(ab, ab), 1e-18), 0.0, 1.0);
            d = std::min(d, len(sub(q, {a[0] + ab[0] * t, a[1] + ab[1] * t})));
        }
        return d;
    };
    double best = 0;
    P2 at{(x0 + x1) / 2, (y0 + y1) / 2};
    const int N = 48;
    for (int j = 0; j <= N; ++j)
        for (int i = 0; i <= N; ++i) {
            const P2 q{x0 + (x1 - x0) * i / N, y0 + (y1 - y0) * j / N};
            if (inside(q))
                if (const double d = clearance(q); d > best)
                    best = d, at = q;
        }
    // and a little search round the best
    double step = std::max(x1 - x0, y1 - y0) / N;
    for (int it = 0; it < 30; ++it, step *= 0.7)
        for (const P2 dv : {P2{1, 0}, P2{-1, 0}, P2{0, 1}, P2{0, -1}}) {
            const P2 q{at[0] + dv[0] * step, at[1] + dv[1] * step};
            if (inside(q))
                if (const double d = clearance(q); d > best)
                    best = d, at = q;
        }
    if (where)
        *where = at;
    return best;
}

double inradius(const std::vector<P2>& p)
{
    return innermostRadius(p, nullptr);
}

namespace {
// (The block cut down to the roof is a hair inside the plan, so its corners don't lie on the
// reaches' sides, where they meet: that leaves a needle standing.)
double hairOf(const std::vector<P2>& plan)
{
    double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
    for (const P2& q : plan)
        x0 = std::min(x0, q[0]), y0 = std::min(y0, q[1]), x1 = std::max(x1, q[0]), y1 = std::max(y1, q[1]);
    return 2e-4 * std::hypot(x1 - x0, y1 - y0) + 1e-6;
}
// A convex polygon cut to a box (x0, y0, x1, y1) (Sutherland-Hodgman).
std::vector<P2> clipped(std::vector<P2> poly, const double* box)
{
    const auto clip = [](const std::vector<P2>& in, int axis, double v, bool keepAbove) {
        std::vector<P2> o;
        for (std::size_t k = 0; k < in.size(); ++k) {
            const P2 p = in[k], q = in[(k + 1) % in.size()];
            const bool pin = keepAbove ? p[std::size_t(axis)] >= v : p[std::size_t(axis)] <= v;
            const bool qin = keepAbove ? q[std::size_t(axis)] >= v : q[std::size_t(axis)] <= v;
            if (pin)
                o.push_back(p);
            if (pin != qin) {
                const double t = (v - p[std::size_t(axis)]) / (q[std::size_t(axis)] - p[std::size_t(axis)]);
                o.push_back({p[0] + (q[0] - p[0]) * t, p[1] + (q[1] - p[1]) * t});
            }
        }
        return o;
    };
    poly = clip(poly, 0, box[0], true);
    poly = clip(poly, 0, box[2], false);
    poly = clip(poly, 1, box[1], true);
    return clip(poly, 1, box[3], false);
}
// Each side's reach (the wedge between the bisectors at its ends, a hair wider, pushed out past
// the side), cut to `box` (x0, y0, x1, y1) if given; its way in and along.
struct Reach {
    std::vector<P2> poly;
    P2 a, u, in;
    double len;
};
std::vector<Reach> reachesOf(const std::vector<P2>& plan, const double* box, double widen = 2e-3)
{
    const std::size_t n = plan.size();
    double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
    for (const P2& q : plan)
        x0 = std::min(x0, q[0]), y0 = std::min(y0, q[1]), x1 = std::max(x1, q[0]), y1 = std::max(y1, q[1]);
    const double span = std::hypot(x1 - x0, y1 - y0), far = 4 * span + 10;
    std::vector<P2> inward(n);
    for (std::size_t i = 0; i < n; ++i) {
        const P2 u = unit(sub(plan[(i + 1) % n], plan[i]));
        inward[i] = {-u[1], u[0]};
    }
    std::vector<P2> bis(n);
    for (std::size_t i = 0; i < n; ++i) {
        const P2 a = inward[(i + n - 1) % n], b = inward[i];
        P2 m{a[0] + b[0], a[1] + b[1]};
        if (len(m) < 1e-9)
            m = unit(sub(plan[(i + 1) % n], plan[(i + n - 1) % n]));  // (a spike back on itself)
        bis[i] = unit(m);
    }
    std::vector<Reach> out;
    for (std::size_t i = 0; i < n; ++i) {
        const P2 A = plan[i], B = plan[(i + 1) % n], u = unit(sub(B, A));
        // (Each reach turned out a hair past its bisectors, so the reaches overlap and leave no
        // gap where they meet: there a neighbour's face is no lower, so it changes nothing.)
        const P2 dA = unit({bis[i][0] - widen * u[0], bis[i][1] - widen * u[1]});
        const P2 dB = unit({bis[(i + 1) % n][0] + widen * u[0], bis[(i + 1) % n][1] + widen * u[1]});
        std::vector<P2> reach;
        const double den = crossz(dA, dB);
        bool met = false;
        if (std::abs(den) > 1e-12) {
            const P2 ab = sub(B, A);
            const double s = crossz(ab, dB) / den, t = crossz(ab, dA) / den;
            if (s > 0 && t > 0 && s < far && t < far) {
                reach = {A, B, {A[0] + dA[0] * s, A[1] + dA[1] * s}};
                met = true;
            }
        }
        if (!met)
            reach = {A, B, {B[0] + dB[0] * far, B[1] + dB[1] * far}, {A[0] + dA[0] * far, A[1] + dA[1] * far}};
        // (Its side itself pushed out past the wall a little, so no sliver of the block is left
        // standing along it.)
        // (Back along its own sides, so the sides stay where they were: moved any other way, a
        // side would leave a hairline gap from its neighbour's.)
        const double m = 1e-3 * span + 1e-6;
        const double bA = m / std::max(0.05, dot(dA, inward[i])), bB = m / std::max(0.05, dot(dB, inward[i]));
        reach[0] = {A[0] - dA[0] * bA, A[1] - dA[1] * bA};
        reach[1] = {B[0] - dB[0] * bB, B[1] - dB[1] * bB};
        if (box)
            reach = clipped(reach, box);
        if (reach.size() >= 3 && area(reach) > 1e-12)
            out.push_back({reach, A, u, inward[i], len(sub(B, A))});
    }
    return out;
}
}  // namespace

namespace {
// A block over the plan up to `top`, less, for each side, what's above its face within its
// reach (`cutter`: the part of a region of the plan above side i's face). Where no reach covers
// (a sliver where three reaches meet), each side whose inner half it's in cuts it instead, so
// it takes the lowest of their faces rather than standing up to the top.
MeshSolid carved(const std::vector<P2>& plan, double z0, double top, const double* box,
                 const std::function<MeshSolid(const Reach&, const std::vector<P2>&, bool)>& cutter)
{
    // `cutter(r, region, false)`: the part of the region above side r's face; `true`: below it
    // (and a hair above).
    const MeshSolid block = meshkernel::extruded({offset(plan, -hairOf(plan))}, z0, top);
    const std::vector<Reach> reaches = reachesOf(plan, box);
    if (reaches.empty())
        return block;
    std::vector<MeshSolid> cuts;
    for (const Reach& r : reaches)
        cuts.push_back(cutter(r, r.poly, false));
    const MeshSolid out = meshkernel::subtracted(block, {meshkernel::merged(cuts)});
    // Where the reaches meet three at a time, a sliver (or a needle with no width) can be left
    // standing up to the top. So it's kept under the faces of wider reaches too: nowhere lower
    // than a face whose reach it's in (so nothing true is lost), but no needles.
    std::vector<MeshSolid> under;
    for (const Reach& r : reachesOf(plan, box, 0.03))
        under.push_back(cutter(r, r.poly, true));
    return meshkernel::intersected({out, meshkernel::merged(under)});
}
}  // namespace

MeshSolid hipRoof(const std::vector<P2>& plan, double z0, double eave, double slope)
{
    // Every face rises from its side; a point's height is set by the lowest of the faces whose
    // reach (between the bisectors at its side's ends) it's in. So: a block high enough, less,
    // for each side, what's above its face within its reach.
    // (High enough for any face: no point is farther from a side's line than the plan is across.
    // Its sides can rise higher than the biggest circle inside reaches, past an inside corner.)
    double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
    for (const P2& q : plan)
        x0 = std::min(x0, q[0]), y0 = std::min(y0, q[1]), x1 = std::max(x1, q[0]), y1 = std::max(y1, q[1]);
    const double top = z0 + eave + slope * std::hypot(x1 - x0, y1 - y0) + 1;
    const double hair = 1e-3 * (top - z0);
    return carved(plan, z0, top, nullptr, [&](const Reach& r, const std::vector<P2>& region, bool below) {
        if (below)
            return meshkernel::trimmed(meshkernel::extruded({region}, z0 - 1, top + 1), {r.a[0], r.a[1], z0 + eave + hair},
                                       {slope * r.in[0], slope * r.in[1], -1.0});
        const MeshSolid wedge = meshkernel::extruded({region}, z0 + eave - 1e-4, top + 1);
        return meshkernel::trimmed(wedge, {r.a[0], r.a[1], z0 + eave}, {-slope * r.in[0], -slope * r.in[1], 1.0});
    });
}

MeshSolid styledRoof(const std::vector<P2>& plan, double z0, double ceiling, double cell, const Surface& h)
{
    double box[4] = {1e300, 1e300, -1e300, -1e300};
    for (const P2& q : plan)
        box[0] = std::min(box[0], q[0]), box[1] = std::min(box[1], q[1]), box[2] = std::max(box[2], q[0]),
        box[3] = std::max(box[3], q[1]);
    for (int i = 0; i < 2; ++i)
        box[i] -= 2 * cell, box[i + 2] += 2 * cell;
    // (Each side's number, for h: its place in the plan.)
    const std::size_t n = plan.size();
    const double hair = 1e-3 * (ceiling - z0);
    return carved(plan, z0, ceiling, box, [&](const Reach& r, const std::vector<P2>& region, bool under) {
        std::size_t me = 0;
        for (std::size_t i = 0; i < n; ++i)
            if (plan[i] == r.a)
                me = i;
        double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
        for (const P2& q : region)
            x0 = std::min(x0, q[0]), y0 = std::min(y0, q[1]), x1 = std::max(x1, q[0]), y1 = std::max(y1, q[1]);
        const int nx = std::clamp(int(std::ceil((x1 - x0) / cell)), 2, 900), ny = std::clamp(int(std::ceil((y1 - y0) / cell)), 2, 900);
        const Mesh below = lathe::heightField(x0, y0, x1, y1, nx, ny, z0 - 1, [&](double x, double y) {
            const P2 d{x - r.a[0], y - r.a[1]};
            return z0 + h(me, std::max(0.0, dot(d, r.in)), dot(d, r.u) - r.len / 2, r.len / 2) + (under ? hair : 0.0);
        });
        const MeshSolid wedge = meshkernel::extruded({region}, z0 - 0.5, ceiling + 1);
        const MeshSolid field = meshkernel::fromTriangles(below.positions, below.indices);
        if (under)
            return meshkernel::intersected({wedge, field});
        return meshkernel::subtracted(wedge, {field});
    });
}

P2 innermost(const std::vector<P2>& p)
{
    P2 at{0, 0};
    innermostRadius(p, &at);
    return at;
}

std::size_t nearestWall(const std::vector<OutlinePoint>& o, P2 p, P2* at)
{
    std::vector<int> from;
    const std::vector<P2> poly = polygon(o, &from);
    double best = 1e300;
    std::size_t wall = 0;
    for (std::size_t i = 0; i < poly.size(); ++i) {
        const P2 a = poly[i], b = poly[(i + 1) % poly.size()], ab = sub(b, a);
        const double t = std::clamp(dot(sub(p, a), ab) / std::max(dot(ab, ab), 1e-18), 0.0, 1.0);
        const P2 q{a[0] + ab[0] * t, a[1] + ab[1] * t};
        if (const double d = len(sub(p, q)); d < best) {
            best = d;
            wall = std::size_t(from[i]);
            if (at)
                *at = q;
        }
    }
    return wall;
}

Mesh posts(const std::vector<P2>& at, double r, double top)
{
    std::vector<MeshSolid> ps;
    for (const P2& c : at) {
        std::vector<P2> ring;
        for (int j = 0; j < 12; ++j)
            ring.push_back({c[0] + r * std::cos(2 * kPi * j / 12), c[1] + r * std::sin(2 * kPi * j / 12)});
        ps.push_back(meshkernel::extruded({ring}, 0, top));
    }
    if (ps.empty())
        return {};
    return meshkernel::displayMesh(meshkernel::together(ps));
}

std::optional<std::size_t> pickedPost(const std::vector<P2>& at, double r, double top, const std::array<double, 3>& o,
                                      const std::array<double, 3>& d, double* height, double* distance)
{
    std::optional<std::size_t> best;
    double bestT = 1e300;
    const double dd = d[0] * d[0] + d[1] * d[1];
    for (std::size_t i = 0; i < at.size(); ++i) {
        const double t = dd > 1e-12 ? ((at[i][0] - o[0]) * d[0] + (at[i][1] - o[1]) * d[1]) / dd : 0.0;
        const double px = o[0] + d[0] * t, py = o[1] + d[1] * t, z = o[2] + d[2] * t;
        if (t < 0 || std::hypot(px - at[i][0], py - at[i][1]) > r || z < 0 || z > top || t >= bestT)
            continue;
        bestT = t;
        best = i;
        if (height)
            *height = z;
        if (distance)
            *distance = t;
    }
    return best;
}

}  // namespace forge::outline
