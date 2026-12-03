// SPDX-License-Identifier: GPL-3.0-or-later
#include "forge/core/Outline.h"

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

double inradius(const std::vector<P2>& p)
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
    return best;
}

MeshSolid hipRoof(const std::vector<P2>& plan, double z0, double eave, double slope)
{
    // Every face rises from its side; a point's height is set by the lowest of the faces whose
    // reach (between the bisectors at its side's ends) it's in. So: a block high enough, less,
    // for each side, what's above its face within its reach.
    const std::size_t n = plan.size();
    double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
    for (const P2& q : plan)
        x0 = std::min(x0, q[0]), y0 = std::min(y0, q[1]), x1 = std::max(x1, q[0]), y1 = std::max(y1, q[1]);
    const double span = std::hypot(x1 - x0, y1 - y0), far = 4 * span + 10;
    const double peak = 1.02 * inradius(plan) + 1e-3;
    const double top = z0 + eave + slope * peak;
    const MeshSolid block = meshkernel::extruded({plan}, z0, top);
    std::vector<P2> inward(n);  // each side's
    for (std::size_t i = 0; i < n; ++i) {
        const P2 u = unit(sub(plan[(i + 1) % n], plan[i]));
        inward[i] = {-u[1], u[0]};
    }
    std::vector<P2> bis(n);  // at each corner, between its sides' inward ways
    for (std::size_t i = 0; i < n; ++i) {
        const P2 a = inward[(i + n - 1) % n], b = inward[i];
        P2 m{a[0] + b[0], a[1] + b[1]};
        if (len(m) < 1e-9)
            m = unit(sub(plan[(i + 1) % n], plan[(i + n - 1) % n]));  // (a spike back on itself)
        bis[i] = unit(m);
    }
    std::vector<MeshSolid> cutters;
    for (std::size_t i = 0; i < n; ++i) {
        const P2 A = plan[i], B = plan[(i + 1) % n], u = unit(sub(B, A));
        // (Each reach turned out a hair past its bisectors, so the reaches overlap and leave no
        // gap where they meet: there a neighbour's face is no lower, so it changes nothing.)
        const P2 dA = unit({bis[i][0] - 2e-3 * u[0], bis[i][1] - 2e-3 * u[1]});
        const P2 dB = unit({bis[(i + 1) % n][0] + 2e-3 * u[0], bis[(i + 1) % n][1] + 2e-3 * u[1]});
        std::vector<P2> reach;
        // Where the bisectors meet (if they do, ahead of both)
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
        {
            const double m = 1e-3 * span + 1e-6;
            const P2 nIn = inward[i];
            reach[0] = {A[0] - nIn[0] * m - u[0] * m, A[1] - nIn[1] * m - u[1] * m};
            reach[1] = {B[0] - nIn[0] * m + u[0] * m, B[1] - nIn[1] * m + u[1] * m};
        }
        if (area(reach) <= 1e-12)
            continue;
        const MeshSolid wedge = meshkernel::extruded({reach}, z0 + eave - 1e-4, top + 1);
        const P2 nI = inward[i];
        cutters.push_back(meshkernel::trimmed(wedge, {A[0], A[1], z0 + eave}, {-slope * nI[0], -slope * nI[1], 1.0}));
    }
    if (cutters.empty())
        return block;
    return meshkernel::subtracted(block, {meshkernel::merged(cutters)});
}

}  // namespace forge::outline
