// SPDX-License-Identifier: GPL-3.0-or-later
#include "forge/core/FairyHouse.h"

#include "forge/core/CommandStack.h"
#include "forge/core/Commands.h"
#include "forge/core/Document.h"
#include "forge/core/Hinge.h"
#include "forge/core/MeshKernel.h"
#include "forge/core/Outline.h"
#include "forge/core/Thatch.h"
#include "forge/core/Transform.h"

#include "LatheMesh.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <stdexcept>

namespace forge::fairy {

namespace {
using lathe::kPi;
using V3 = std::array<double, 3>;

MeshSolid solid(const Mesh& m) { return meshkernel::fromTriangles(m.positions, m.indices); }
Mesh meshOf(const MeshSolid& s)
{
    Mesh m;
    meshkernel::triangles(s, m.positions, m.indices);
    return m;
}

// A prism: `outline` (u, v: anticlockwise, convex) at `a`, run along `axis`; u x v along axis.
MeshSolid prism(const std::vector<std::array<double, 2>>& outline, const V3& a, const V3& axis, const V3& u, const V3& v)
{
    Mesh m;
    const std::size_t n = outline.size();
    for (int end = 0; end < 2; ++end)
        for (const auto& p : outline)
            for (int c = 0; c < 3; ++c)
                m.positions.push_back(float(a[std::size_t(c)] + axis[std::size_t(c)] * end + u[std::size_t(c)] * p[0] +
                                            v[std::size_t(c)] * p[1]));
    const auto at = [n](int end, std::size_t i) { return std::uint32_t(std::size_t(end) * n + i % n); };
    for (std::size_t i = 1; i + 1 < n; ++i) {
        for (std::uint32_t q : {at(0, 0), at(0, i + 1), at(0, i)})
            m.indices.push_back(q);
        for (std::uint32_t q : {at(1, 0), at(1, i), at(1, i + 1)})
            m.indices.push_back(q);
    }
    for (std::size_t i = 0; i < n; ++i)
        for (std::uint32_t q : {at(0, i), at(0, i + 1), at(1, i + 1), at(0, i), at(1, i + 1), at(1, i)})
            m.indices.push_back(q);
    return solid(m);
}

MeshSolid box(const V3& lo, const V3& hi)
{
    return prism({{lo[0], lo[1]}, {hi[0], lo[1]}, {hi[0], hi[1]}, {lo[0], hi[1]}}, {0, 0, lo[2]}, {0, 0, hi[2] - lo[2]},
                 {1, 0, 0}, {0, 1, 0});
}

double frac(double v) { return v - std::floor(v); }

// The house's size in model mm, and its walls'.
struct Geo {
    double k, sm, R, H, wall, fl;
};
Geo geoOf(const FairyHouseSpec& s)
{
    Geo g;
    g.k = 1.0 / s.scale;
    g.sm = s.smallest;
    g.R = s.diameter * g.k / 2;
    g.H = s.height * g.k;
    g.wall = std::max({0.1 * g.R, 3 * g.sm, 1.6});
    g.fl = std::max(0.8 * g.wall, 1.2);
    return g;
}

// ---- The bodies, grown by d (inward: negative) --------------------------------------------

// A tree stump: bark furrows up it, roots spreading at its foot, a rounded rim at its top.
Mesh stump(const FairyHouseSpec& s, const Geo& g, double d, bool quick)
{
    const int nz = quick ? 14 : 48, around = quick ? 48 : 220;
    const int roots = 5 + int(lathe::hash01(3, s.seed) * 3);
    const double ph = lathe::hash01(4, s.seed) * 6.28;
    const double barkA = std::max(0.035 * g.R, 1.2 * g.sm);
    const int furrows = std::max(10, int(std::lround(2 * kPi * g.R / std::max(0.14 * g.R, 4 * g.sm))) / 2 * 2);
    const double rim = std::min(0.05 * g.R, 0.15 * g.H);
    // Rings: the foot's middle, up the side, round the rim, the top's middle.
    return lathe::turned(nz + 4, around, [&](int i, double a) -> std::array<double, 2> {
        if (i == 0)
            return {0.3 * g.R, 0.0};
        if (i == nz + 3)
            return {0.3 * g.R, g.H + d};
        if (i >= nz + 1) {  // the rim, rounding in
            const double f = (i - nz) / 2.0;
            const double r = g.R + d + barkA * 0.5;
            return {r - rim * f, g.H + d - rim * (1 - f) * 0.6};
        }
        const double z = (g.H - rim) * (i - 1) / (nz - 1);
        double root = 0;
        for (int r = 0; r < roots; ++r) {
            const double ra = ph + 2 * kPi * (r + 0.3 * lathe::hash01(10 + r, s.seed)) / roots;
            const double da = std::remainder(a - ra, 2 * kPi);
            const double reach = 0.35 + 0.4 * lathe::hash01(20 + r, s.seed);
            root += reach * std::exp(-da * da / 0.045) * std::exp(-z / (0.17 * g.H));
        }
        const double flare = 0.12 * std::exp(-z / (0.1 * g.H));
        const double bark = quick ? 0.0 : barkA * std::abs(std::sin(furrows * a / 2 + 0.9 * std::sin(z / (0.3 * g.R) + ph)));
        return {g.R * (1 + flare + root) + bark + d, z};
    });
}

// A toadstool's stem: fat in the middle, flared at the foot.
Mesh stem(const FairyHouseSpec& s, const Geo& g, double d, bool quick)
{
    const int nz = quick ? 12 : 40, around = quick ? 40 : 160;
    const double ph = lathe::hash01(5, s.seed) * 6.28;
    return lathe::turned(nz + 2, around, [&](int i, double a) -> std::array<double, 2> {
        if (i == 0)
            return {0.3 * g.R, 0.0};
        if (i == nz + 1)
            return {0.3 * g.R, g.H + d};
        const double z = g.H * (i - 1) / (nz - 1);
        const double f = z / g.H;
        const double wob = quick ? 0.0 : 0.015 * g.R * std::sin(3 * a + ph + 4 * f);
        return {g.R * (1 + 0.1 * std::sin(kPi * f) + 0.25 * std::exp(-f / 0.08)) + wob + d, z == g.H ? g.H + d : z};
    });
}

// A log on its side along X, flattened under to stand: bark along it, its ends cut square.
Mesh logMesh(const FairyHouseSpec& s, const Geo& g, double d, bool quick)
{
    const int nz = quick ? 10 : 40, around = quick ? 48 : 200;
    const double L = g.H, ph = lathe::hash01(6, s.seed) * 6.28;
    const double barkA = std::max(0.03 * g.R, 1.2 * g.sm);
    const int furrows = std::max(10, int(std::lround(2 * kPi * g.R / std::max(0.12 * g.R, 4 * g.sm))) / 2 * 2);
    Mesh m = lathe::turned(nz + 2, around, [&](int i, double a) -> std::array<double, 2> {
        if (i == 0)
            return {0.3 * g.R, -d};
        if (i == nz + 1)
            return {0.3 * g.R, L + d};
        const double z = L * (i - 1) / (nz - 1);
        const double bark = quick ? 0.0 : barkA * std::abs(std::sin(furrows * a / 2 + 0.6 * std::sin(z / (0.5 * g.R) + ph)));
        return {g.R + bark + d, z <= 0 ? -d : z >= L ? L + d : z};
    });
    // Turned to lie along X, its middle at the origin, lifted so it sits on a flat under it.
    const double lift = 0.8 * g.R;
    for (std::size_t i = 0; i < m.positions.size(); i += 3) {
        const double x = m.positions[i], y = m.positions[i + 1], z = m.positions[i + 2];
        m.positions[i] = float(z - L / 2);
        m.positions[i + 1] = float(y);
        m.positions[i + 2] = float(-x + lift);
    }
    return m;
}

// A hill: a low dome, grassy.
Mesh hill(const FairyHouseSpec& s, const Geo& g, double d, bool quick)
{
    const int nz = quick ? 14 : 50, around = quick ? 48 : 220;
    const double ph = lathe::hash01(7, s.seed) * 6.28;
    const double A = std::max(0.02 * g.R, 1.0 * g.sm), tuft = std::max(0.5 * g.sm, 0.006 * g.R);
    return lathe::turned(nz + 2, around, [&](int i, double a) -> std::array<double, 2> {
        if (i == 0)
            return {0.3 * g.R, 0.0};
        const double f = std::min(1.0, (i - 1.0) / nz);  // 0 at its foot, 1 at its top
        const double phi = f * kPi / 2 * 0.97;
        const double R = g.R + d, H = g.H + d;
        double r = R * std::pow(std::cos(phi), 0.8), z = H * std::sin(phi);
        if (i == 1)
            z = 0.0;
        double grass = A * (std::sin(5 * a + ph + 3 * f) * 0.5 + std::sin(11 * a - 2 * ph + 7 * f) * 0.3);
        if (!quick) {
            // Tufts: bumps at odd frequencies across and up, so they don't line up.
            const double x = a * g.R, y = f * g.H * 1.6;
            const double q = std::max(1.0, 0.04 * g.R);
            grass += tuft * (std::sin(x / q * 1.7 + 2.1 * std::sin(y / q * 0.9)) * std::sin(y / q * 2.3 + 1.3 * std::sin(x / q * 1.1)) +
                             0.6 * std::sin(x / q * 4.1 + y / q * 3.3) * std::sin(x / q * 2.9 - y / q * 3.7));
        }
        const double nr = std::cos(phi), nz2 = std::sin(phi);
        return {r + grass * nr, std::max(0.0, z + grass * nz2 * (i > 1))};
    });
}

// A snail shell's spiral: growing 3 times a turn, each turn lapping the last; its middle
// set over so the biggest turn's side (an eighth of a turn back from its mouth, at its foot's
// front-left) is over the house's middle, where its door goes.
struct SnailShape {
    double S, b, a0, c0, cx;
    double doorZ(double zc) const { return zc - 0.7071 * a0 * std::exp(-b * kPi / 4); }
    double tube() const { return c0 * std::exp(-b * kPi / 4); }
};
SnailShape snailShape(const Geo& g)
{
    SnailShape sh;
    sh.S = g.R;
    sh.b = std::log(3.0) / (2 * kPi);
    sh.a0 = sh.S / 1.55;
    sh.c0 = 0.55 * sh.a0;
    sh.cx = 0.7071 * sh.a0 * std::exp(-sh.b * kPi / 4);
    return sh;
}

// A snail's shell: a spiral tube in the X-Z plane, flat-sided (Y), round about (0, 0, zc); in
// pieces of a quarter turn (each closed, overlapping the next) so no piece crosses itself.
std::vector<Mesh> shellPieces(const FairyHouseSpec& s, const Geo& g, double d, double zc, bool quick, bool inside)
{
    const SnailShape sh = snailShape(g);
    const double S = sh.S, b = sh.b, a0 = sh.a0, c0 = sh.c0, cxs = sh.cx;
    const double t0 = -2.6 * kPi, t1 = 0.0;
    const int around = quick ? 24 : 72, perPiece = quick ? 6 : 18;
    const double growth = std::max(0.6 * g.sm, 0.008 * S);
    std::vector<Mesh> out;
    const int pieces = 6;
    for (int p = 0; p < pieces; ++p) {
        const double ta = t0 + (t1 - t0) * p / pieces - (p ? 0.05 : 0.0), tb = t0 + (t1 - t0) * (p + 1) / pieces + 0.05;
        const double rho0 = c0 * std::exp(b * ta) + d;
        if (inside && rho0 < 2 * g.sm)
            continue;  // too small to hollow
        Mesh m;
        const auto put = [&m](const V3& q) {
            for (double c : q)
                m.positions.push_back(float(c));
            return std::uint32_t(m.positions.size() / 3 - 1);
        };
        std::vector<V3> centres;
        for (int i = 0; i <= perPiece; ++i) {
            const double t = ta + (tb - ta) * i / perPiece, e = std::exp(b * t);
            const V3 c{cxs + a0 * e * std::cos(t - kPi / 2), 0.0, zc + a0 * e * std::sin(t - kPi / 2)};
            // Out from the spiral's middle (in the plane), and across it (Y).
            const V3 out2{std::cos(t - kPi / 2), 0.0, std::sin(t - kPi / 2)};
            double rho = c0 * e + d;
            if (!quick && !inside)
                rho += growth * std::abs(std::sin(t * 9));
            rho = std::max(rho, 0.2 * g.sm);
            for (int j = 0; j < around; ++j) {
                const double ph = 2 * kPi * j / around;
                put({c[0] + rho * std::cos(ph) * out2[0], 0.85 * rho * std::sin(ph), c[2] + rho * std::cos(ph) * out2[2]});
            }
            centres.push_back(c);
        }
        const std::uint32_t ca = put(centres.front()), cb = put(centres.back());
        const auto v = [around](int i, int j) { return std::uint32_t(i * around + (j % around)); };
        const auto tri = [&m](std::uint32_t x, std::uint32_t y, std::uint32_t z) {
            for (std::uint32_t q : {x, y, z})
                m.indices.push_back(q);
        };
        for (int i = 0; i < perPiece; ++i)
            for (int j = 0; j < around; ++j) {
                tri(v(i, j), v(i, j + 1), v(i + 1, j + 1));
                tri(v(i, j), v(i + 1, j + 1), v(i + 1, j));
            }
        for (int j = 0; j < around; ++j) {
            tri(ca, v(0, j + 1), v(0, j));
            tri(cb, v(perPiece, j), v(perPiece, j + 1));
        }
        out.push_back(std::move(m));
    }
    return out;
}

// The snail's foot (along X, its head at +X) and the shell's middle height.
struct SnailBody {
    MeshSolid foot;
    double footTop, zc;
};
SnailBody snailFoot(const FairyHouseSpec& s, const Geo& g, bool quick)
{
    const double S = g.R, W = 0.55 * S, L = 2.6 * S;
    const int nz = quick ? 12 : 36, around = quick ? 32 : 96;
    Mesh f = lathe::turned(nz + 2, around, [&](int i, double) -> std::array<double, 2> {
        if (i == 0)
            return {0.02 * W, 0.0};
        if (i == nz + 1)
            return {0.02 * W, L};
        const double u = (i - 1.0) / (nz - 1);
        return {W * std::pow(std::sin(kPi * std::clamp(u, 0.02, 0.98)), 0.5) * (0.7 + 0.3 * u), u * L};
    });
    // Lying along X, squashed low, its belly flat.
    const double low = 0.5;
    for (std::size_t i = 0; i < f.positions.size(); i += 3) {
        const double x = f.positions[i], y = f.positions[i + 1], z = f.positions[i + 2];
        f.positions[i] = float(z - 0.55 * L);
        f.positions[i + 1] = float(y);
        f.positions[i + 2] = float(-x * low + 0.25 * W);
    }
    MeshSolid foot = meshkernel::trimmed(solid(f), {0, 0, 0}, {0, 0, 1});
    // Its head, raised at the front, and two eye stalks.
    const double hx = 0.42 * L, hr = 0.42 * W;
    std::vector<MeshSolid> parts{foot};
    const auto ball = [&](double x, double y, double z, double r) {
        Mesh b = lathe::turned(quick ? 6 : 14, quick ? 12 : 28, [&](int i, double) -> std::array<double, 2> {
            const double phi = -kPi / 2 + kPi * (i + 0.5) / (quick ? 6 : 14);
            return {r * std::cos(phi), z + r * std::sin(phi)};
        }, x, y);
        return solid(b);
    };
    parts.push_back(ball(hx, 0, 0.55 * W, hr));
    const double st = std::max(1.5 * g.sm, 0.06 * W);
    for (double side : {-1.0, 1.0}) {
        const double sx = hx + 0.25 * hr, sy = side * 0.35 * hr, z0 = 0.55 * W + 0.6 * hr, len = 0.9 * W;
        const double lean = 0.35;
        parts.push_back(prism({{-st, -st}, {st, -st}, {st, st}, {-st, st}}, {sx, sy, z0}, {lean * len, side * 0.15 * len, len},
                              {1, 0, 0}, {0, 1, 0}));
        parts.push_back(ball(sx + lean * len, sy + side * 0.15 * len, z0 + len, std::max(2.2 * st, 1.2 * g.sm)));
    }
    SnailBody sb;
    sb.foot = meshkernel::merged(parts);
    sb.footTop = 0.65 * W;
    sb.zc = sb.footTop + 0.85 * S;
    return sb;
}

// A mushroom cap, sitting at `z0` on a seat `seat` across: flat under its middle, gills out to
// its rim, a dome over, raised spots on it.
Mesh capMesh(const FairyHouseSpec& s, double Rc, double Hc, double z0, double seat, double sm, bool spots, bool quick)
{
    const int under = quick ? 6 : 16, dome = quick ? 12 : 44, around = quick ? 48 : 220;
    const int gills = std::max(24, int(2 * kPi * Rc / std::max(4 * sm, 0.03 * Rc)));
    struct Spot {
        double a, phi, r;
    };
    std::vector<Spot> sp;
    if (spots && !quick)
        for (int i = 0; i < 14; ++i)
            sp.push_back({lathe::hash01(40 + i, s.seed) * 2 * kPi, 0.15 + 0.75 * lathe::hash01(60 + i, s.seed),
                          (0.08 + 0.08 * lathe::hash01(80 + i, s.seed))});
    const double spotH = std::max(sm, 0.02 * Rc);
    const int rings = 2 + under + 1 + dome;
    return lathe::turned(rings, around, [&](int i, double a) -> std::array<double, 2> {
        if (i == 0)
            return {0.3 * seat, z0};
        if (i == 1)
            return {seat, z0};
        if (i <= 1 + under) {  // the gills, rising to the rim
            const double f = double(i - 1) / under, r = seat + (0.96 * Rc - seat) * f;
            const double gill = quick ? 0.0 : std::max(0.6 * sm, 0.01 * Rc) * std::abs(std::sin(gills * a / 2)) * f;
            return {r, z0 + 0.14 * Hc * f + gill};
        }
        if (i == 2 + under)
            return {Rc, z0 + 0.2 * Hc};  // the rim
        const double phi = kPi / 2 * (i - 2 - under) / dome * 0.98;
        double r = Rc * std::cos(phi), z = z0 + 0.2 * Hc + 0.8 * Hc * std::sin(phi);
        double bump = 0;
        for (const Spot& q : sp) {
            const double da = std::remainder(a - q.a, 2 * kPi) * std::cos(phi), dp = (phi / (kPi / 2)) - q.phi;
            const double dist = std::hypot(da, dp * 1.4);
            if (dist < q.r)
                bump = std::max(bump, spotH * std::min(1.0, 3 * (1 - dist / q.r)));
        }
        return {r + bump * std::cos(phi), z + bump * std::sin(phi)};
    });
}

// ---- A storybook cottage (slice 132) --------------------------------------------------------

using P2 = std::array<double, 2>;

// Its plan (model mm), anticlockwise, and a point inside it that sees all of it.
std::vector<P2> planOf(const FairyHouseSpec& s, const Geo& g)
{
    const double W = 2 * g.R, D = s.depth * g.k;
    switch (s.plan) {
    case FairyPlan::Rect: return {{-W / 2, -D / 2}, {W / 2, -D / 2}, {W / 2, D / 2}, {-W / 2, D / 2}};
    case FairyPlan::L: {
        const double ww = 0.45 * W, wd = 0.5 * D;
        return {{-W / 2, -D / 2}, {W / 2 - ww, -D / 2}, {W / 2 - ww, -D / 2 - wd}, {W / 2, -D / 2 - wd}, {W / 2, D / 2}, {-W / 2, D / 2}};
    }
    case FairyPlan::Round: {
        std::vector<P2> p;
        for (int i = 0; i < 96; ++i)
            p.push_back({W / 2 * std::cos(2 * kPi * i / 96), W / 2 * std::sin(2 * kPi * i / 96)});
        return p;
    }
    case FairyPlan::Drawn: {  // slice 138
        std::vector<P2> p = outline::polygon(s.outline);
        for (P2& q : p)
            q = {q[0] * g.k, q[1] * g.k};
        return p;
    }
    }
    return {};
}
P2 planCentre(const FairyHouseSpec& s, const Geo& g)
{
    if (s.plan == FairyPlan::Drawn)
        return outline::innermost(planOf(s, g));
    if (s.plan == FairyPlan::L)
        return {g.R - 0.45 * g.R, -0.4 * s.depth * g.k};
    return {0, 0};
}

// The plan moved out by d (in: negative), its corners mitred.
std::vector<P2> offsetPlan(const std::vector<P2>& p, double d)
{
    const std::size_t n = p.size();
    std::vector<P2> out;
    for (std::size_t i = 0; i < n; ++i) {
        const P2 a = p[(i + n - 1) % n], b = p[i], c = p[(i + 1) % n];
        const auto nrm = [](P2 u, P2 v) {
            const double dx = v[0] - u[0], dy = v[1] - u[1], l = std::hypot(dx, dy);
            return P2{dy / l, -dx / l};
        };
        const P2 n1 = nrm(a, b), n2 = nrm(b, c);
        const double dot = n1[0] * n2[0] + n1[1] * n2[1];
        const double f = d / std::max(0.2, 1 + dot);
        out.push_back({b[0] + (n1[0] + n2[0]) * f, b[1] + (n1[1] + n2[1]) * f});
    }
    return out;
}

// A plan's prism from z0 to z1.
MeshSolid planPrism(const std::vector<P2>& p, double z0, double z1)
{
    // (Any plan, slice 138: one a fan from a corner can't fill is filled properly.)
    return meshkernel::extruded({p}, z0, z1);
}

// How a wall finish pushes the wall out at s along its foot (of `perimeter`) and z up it.
struct Finish {
    FairyWalls walls;
    double k, sm, H, perimeter;
    std::uint32_t seed;
    double cs, zc, jw, A, ch, bl;
    int cols;
    Finish(FairyWalls w, double k_, double sm_, double H_, double P, std::uint32_t seed_)
        : walls(w), k(k_), sm(sm_), H(H_), perimeter(P), seed(seed_)
    {
        cs = std::max(380.0 * k, 6 * sm);
        zc = 0.72 * cs;
        jw = std::max(sm, 28.0 * k);
        cols = std::max(3, int(std::lround(P / cs)));
        ch = std::max(75.0 * k, 3.2 * sm);
        bl = std::max(225.0 * k, 2.6 * ch);
        A = walls == FairyWalls::Fieldstone ? std::max(1.5 * sm, 45.0 * k)
          : walls == FairyWalls::Brick      ? std::max(0.8 * sm, 22.0 * k)
                                            : std::max(0.8 * sm, 30.0 * k);
    }
    double most() const { return A * 1.3 + 0.03 * H; }
    double step() const
    {
        return walls == FairyWalls::Brick ? std::max(0.3, std::max(12.0 * k, 0.9 * sm)) : walls == FairyWalls::Fieldstone ? std::max(0.35, 0.8 * jw) : 1.0;
    }
    double at(double s, double z) const
    {
        switch (walls) {
        case FairyWalls::Stucco: {
            const double q = std::max(2.0, 0.05 * perimeter);
            return A * (0.6 + 0.4 * std::sin(s / q * 1.3 + 2 * lathe::hash01(1, seed)) * std::sin(z / q * 1.7 + 1.1) +
                        0.3 * std::sin(s / q * 3.1 - z / q * 2.3));
        }
        case FairyWalls::Fieldstone: {
            const double cw = perimeter / cols;
            const int ci0 = int(std::floor(s / cw)), ri0 = int(std::floor(z / zc));
            double f1 = 1e9, f2 = 1e9;
            std::uint32_t near = 0;
            for (int di = -1; di <= 1; ++di)
                for (int dr = -1; dr <= 1; ++dr) {
                    const int ci = ((ci0 + di) % cols + cols) % cols, ri = ri0 + dr;
                    const std::uint32_t id = std::uint32_t(ci * 7919 + (ri + 1000) * 104729);
                    const double cx = (ci0 + di + 0.15 + 0.7 * lathe::hash01(id, seed)) * cw;
                    const double cz = (ri + 0.15 + 0.7 * lathe::hash01(id + 1, seed)) * zc;
                    const double d = std::hypot(std::remainder(s - cx, perimeter), (z - cz) * 1.25);
                    if (d < f1) {
                        f2 = f1;
                        f1 = d;
                        near = id;
                    } else if (d < f2) {
                        f2 = d;
                    }
                }
            return A * std::pow(std::min(1.0, (f2 - f1) / jw), 0.6) * (0.7 + 0.3 * lathe::hash01(near + 2, seed));
        }
        case FairyWalls::Brick: {
            const int row = int(std::floor(z / ch));
            const double zi = z - row * ch, jb = std::max(12.0 * k, 0.9 * sm);
            const double sb = s + (row % 2) * bl / 2 + lathe::hash01(std::uint32_t(row + 500), seed) * 0.2 * bl;
            const int col = int(std::floor(sb / bl));
            const double si = sb - col * bl;
            if (zi < jb || si < jb)
                return 0.0;
            return A * (0.85 + 0.3 * lathe::hash01(std::uint32_t(row * 997 + col), seed));
        }
        }
        return 0;
    }
};

// The cottage's walls, finished: points round the plan's foot, pushed out along their way out by
// the finish, a bulge in each wall's middle and a lean, ring on ring up to the top.
Mesh cottageWalls(const FairyHouseSpec& s, const Geo& g, bool quick)
{
    const std::vector<P2> plan = planOf(s, g);
    const std::size_t n = plan.size();
    double P = 0;
    for (std::size_t i = 0; i < n; ++i)
        P += std::hypot(plan[(i + 1) % n][0] - plan[i][0], plan[(i + 1) % n][1] - plan[i][1]);
    const Finish fin(s.walls, g.k, g.sm, g.H, P, s.seed);
    double step = quick ? std::max(2.0, P / 120) : fin.step();
    if (!quick && (P / step) * (g.H / step) > 200000)
        step = std::sqrt(P * g.H / 200000);
    // Round the foot: each point with its way out, how far along, which wall and how far along it.
    struct Foot {
        P2 p, n;
        double s, u;
        int wall;
    };
    std::vector<Foot> feet;
    double s0 = 0;
    const bool round = s.plan == FairyPlan::Round;
    for (std::size_t i = 0; i < n; ++i) {
        const P2 a = plan[i], b = plan[(i + 1) % n];
        const double len = std::hypot(b[0] - a[0], b[1] - a[1]);
        const P2 en{(b[1] - a[1]) / len, -(b[0] - a[0]) / len};
        // (Round: each of its short sides split as finely as the finish needs too — slice 133 fix.)
        const int m = round ? std::max(1, int(std::ceil(len / step))) : std::max(2, int(std::ceil(len / step)));
        for (int j = 0; j < m; ++j) {
            const double f = double(j) / m;
            P2 nn = en;
            P2 at{a[0] + (b[0] - a[0]) * f, a[1] + (b[1] - a[1]) * f};
            if (round) {  // on the circle, out from its middle
                const double r = std::hypot(a[0], a[1]), l = std::hypot(at[0], at[1]);
                nn = {at[0] / l, at[1] / l};
                at = {nn[0] * r, nn[1] * r};
            } else if (j == 0) {  // a corner: between its walls (mitred)
                const P2 pa = plan[(i + n - 1) % n];
                const double lp = std::hypot(a[0] - pa[0], a[1] - pa[1]);
                const P2 pn{(a[1] - pa[1]) / lp, -(a[0] - pa[0]) / lp};
                const double dot = pn[0] * en[0] + pn[1] * en[1], d = 1 / std::max(0.2, 1 + dot);
                nn = {(pn[0] + en[0]) * d, (pn[1] + en[1]) * d};
            }
            feet.push_back({at, nn, s0 + len * f, f, int(i)});
        }
        s0 += len;
    }
    // Round plans need finer: subdivide by step (each segment is short already).
    const int nz = std::max(2, int(std::ceil(g.H / (quick ? std::max(2.0, g.H / 16) : step))));
    const double bulge = round ? 0.0 : 0.012 * std::min(2 * g.R, s.depth * g.k);
    const auto lean = [&](int wall) { return (lathe::hash01(std::uint32_t(300 + wall), s.seed) - 0.5) * 0.035 * g.H; };
    const P2 c = planCentre(s, g);
    const auto pointAt = [&](int i, int j) -> std::array<double, 3> {
        const double z = g.H * i / nz;
        const Foot& f = feet[std::size_t(j)];
        double d = quick ? 0.4 * fin.A : fin.at(f.s, z);
        d += bulge * std::sin(kPi * f.u) * std::pow(std::sin(kPi * std::min(z / g.H, 1.0)), 0.7);
        d += lean(f.wall) * (z / g.H) * (f.u == 0.0 ? 0.5 : 1.0);
        d += 0.25 * fin.A * std::exp(-z / (0.05 * g.H));  // a little spread at its foot
        return {f.p[0] + f.n[0] * d, f.p[1] + f.n[1] * d, z};
    };
    if (s.plan != FairyPlan::Drawn)
        return lathe::rings(nz + 1, int(feet.size()), pointAt, {c[0], c[1], 0.0}, {c[0], c[1], g.H});
    // A drawn plan (slice 138): its foot and top filled by triangles, not fanned from a middle
    // (it may not see all of itself).
    Mesh m;
    const int M = int(feet.size());
    for (int i = 0; i <= nz; ++i)
        for (int j = 0; j < M; ++j) {
            const auto p = pointAt(i, j);
            for (double v : p)
                m.positions.push_back(float(v));
        }
    const auto id = [M](int i, int j) { return std::uint32_t(i * M + (j % M)); };
    const auto tri = [&m](std::uint32_t a, std::uint32_t b, std::uint32_t c) {
        m.indices.push_back(a), m.indices.push_back(b), m.indices.push_back(c);
    };
    for (int i = 0; i < nz; ++i)
        for (int j = 0; j < M; ++j) {
            tri(id(i, j), id(i, j + 1), id(i + 1, j + 1));
            tri(id(i, j), id(i + 1, j + 1), id(i + 1, j));
        }
    for (int i : {0, nz}) {
        std::vector<std::array<double, 2>> ring;
        for (int j = 0; j < M; ++j)
            ring.push_back({m.positions[3 * id(i, j)], m.positions[3 * id(i, j) + 1]});
        for (const auto& t : meshkernel::triangulated(ring)) {
            if (i == 0)
                tri(id(0, t[0]), id(0, t[2]), id(0, t[1]));  // facing down
            else
                tri(id(nz, t[0]), id(nz, t[1]), id(nz, t[2]));
        }
    }
    return m;
}

// An opening's place: where on the wall it goes (at angle a from the middle), facing out.
struct Place {
    V3 o, n, t;
};
Place placeOf(const FairyHouseSpec& s, const Geo& g, double a)
{
    const V3 dir{std::cos(a), std::sin(a), 0};
    if (s.kind != FairyKind::Cottage)
        return {{0, 0, 0}, dir, {-dir[1], dir[0], 0}};
    // Where a ray out from the middle leaves the plan, and that wall's way out.
    const std::vector<P2> plan = planOf(s, g);
    const std::size_t n = plan.size();
    double best = 1e300;
    P2 nn{dir[0], dir[1]};
    for (std::size_t i = 0; i < n; ++i) {
        const P2 p = plan[i], q = plan[(i + 1) % n];
        const double ex = q[0] - p[0], ey = q[1] - p[1];
        const double den = dir[0] * ey - dir[1] * ex;
        if (std::abs(den) < 1e-12)
            continue;
        const double t = (p[0] * ey - p[1] * ex) / den, u = (p[0] * dir[1] - p[1] * dir[0]) / den;
        if (t > 1e-6 && u >= -1e-9 && u <= 1 + 1e-9 && t < best) {
            best = t;
            const double l = std::hypot(ex, ey);
            nn = {ey / l, -ex / l};
        }
    }
    if (best >= 1e299)
        best = g.R;
    const V3 at{dir[0] * best, dir[1] * best, 0};
    const V3 n3{nn[0], nn[1], 0};
    const double back = 1.5 * g.wall + 2;
    return {{at[0] - n3[0] * back, at[1] - n3[1] * back, 0}, n3, {-n3[1], n3[0], 0}};
}

// The roof over a rectangle (its ridge along X if alongX), in the cottage's style: its eaves
// `droop` below the walls' top (filled under; the walls are cut out of it after).
// A cottage roof's height in its style, `up` in from its eave (of `half` to the ridge) and
// `along` it from its middle (of `halfAlong`); across = half - up.
double cottageStyle(const FairyHouseSpec& s, const Geo& g, double up, double half, double along, double halfAlong,
                    double rise, double droop, bool quick)
{
    const double k = g.k, sm = g.sm, top = g.H;
    const double rw = std::max(260.0 * k, 4.5 * sm), sw = std::max(200.0 * k, 3.5 * sm), A = std::max(0.9 * sm, 45.0 * k);
    const double tw = std::max(250.0 * k, 4 * sm), tr = std::max(300.0 * k, 5 * sm), te = std::max(200.0 * k, 3 * sm);
    const double across = half - up;
    {
        const double a = std::abs(across), u = std::clamp(up / half, 0.0, 1.0);
        switch (s.roof) {
        case FairyRoof::Swoop: {
            // Thick at the eave and curling up there, then sweeping up, steepening to the ridge.
            double z = top + te * std::sqrt(std::clamp(up / te, 0.15, 1.0)) + rise * std::pow(u, 1.5) +
                       0.05 * rise * std::pow(std::max(0.0, 1 - u / 0.08), 2);
            if (!quick) {
                const int row = int(std::floor(up / rw));
                const int col = int(std::floor(along / sw + row * 0.5));
                const std::uint32_t id = std::uint32_t(row * 7919 + col + 100000);
                const double f = up / rw - row + 0.25 * lathe::hash01(id, s.seed);
                z += A * (1 - (f - std::floor(f))) * (0.6 + 0.4 * lathe::hash01(id + 7, s.seed));
            }
            return z;
        }
        case FairyRoof::Wavy: {
            double z = top - 0.6 * droop + (rise + 0.6 * droop) * u - 0.08 * rise * std::cos(kPi * along / halfAlong) * u;
            z += te * std::sqrt(std::clamp(up / te, 0.15, 1.0));
            z += 0.05 * rise * std::sin(2 * kPi * along / (0.8 * halfAlong)) * std::max(0.0, 1 - u / 0.25);
            z -= 0.1 * rise * std::pow(std::abs(along) / halfAlong, 6);
            if (!quick)
                z += A * std::abs(std::sin(kPi * along / tw)) + 0.5 * A * (1 - (up / tr - std::floor(up / tr)));
            return z;
        }
        case FairyRoof::Moss: {
            // Squarish (it covers the corners), falling to its eaves at its edge.
            const double r = std::pow(std::pow(std::abs(along) / halfAlong, 4.0) + std::pow(a / half, 4.0), 1 / 4.0);
            double z = top - droop + (rise + droop) * std::pow(std::max(0.0, 1 - r * r), 0.45);
            const double q = std::max(2.0, 0.12 * halfAlong);
            z += 0.05 * rise * std::sin(along / q + 1.3) * std::sin(across / q * 1.4 + 0.7);
            if (!quick)
                z += 0.5 * sm * std::sin(along / q * 9.7) * std::sin(across / q * 11.3 + 0.3);
            return z;
        }
        default: return top;
        }
    }
}

Mesh cottageRoofPart(const FairyHouseSpec& s, const Geo& g, double cx, double cy, double X, double Y, double rise,
                     bool alongX, double droop, bool quick)
{
    const double k = g.k, sm = g.sm, top = g.H;
    const double rw = std::max(260.0 * k, 4.5 * sm), tw = std::max(250.0 * k, 4 * sm);
    const double half = alongX ? Y : X, halfAlong = alongX ? X : Y;
    const auto styled = [&](double across, double along) {
        return cottageStyle(s, g, half - std::abs(across), half, along, halfAlong, rise, droop, quick);
    };
    const auto h = [&](double x, double y) {
        const double across = alongX ? y - cy : x - cx, along = alongX ? x - cx : y - cy;
        double z = styled(across, along);
        if (s.roof == FairyRoof::Swoop) {
            // Its ends rolled down the same way (the ridge's ends hipped and curling).
            // (`up` measured in from the end: past `half` in, the end no longer lowers it.)
            const double upEnd = halfAlong - std::abs(along);
            if (upEnd < half)
                z = std::min(z, styled(half - upEnd, across));
        }
        return z;
    };
    const double cell = quick ? 2.0 : std::max(0.4, std::min({rw, tw}) / 4);
    const int nx = std::clamp(int(2 * X / cell), 4, 600), ny = std::clamp(int(2 * Y / cell), 4, 600);
    return lathe::heightField(cx - X, cy - Y, cx + X, cy + Y, nx, ny, top - droop, h);
}

// The turret (front left), the posts' places, the chimney's.
struct Extras {
    P2 turret{};
    double rt = 0, ht = 0;
    std::vector<P2> posts;
    P2 chimney{};
    double cw = 0;
};
Extras extrasOf(const FairyHouseSpec& s, const Geo& g)
{
    Extras e;
    const std::vector<P2> plan = planOf(s, g);
    const double W = 2 * g.R, D = s.plan == FairyPlan::Round ? W : s.depth * g.k;
    e.rt = std::max(0.2 * std::min(W, D), 4 * g.wall);
    e.ht = 1.6 * g.H;
    e.turret = s.plan == FairyPlan::Round ? P2{g.R * std::cos(-0.75 * kPi), g.R * std::sin(-0.75 * kPi)} : P2{-W / 2, -D / 2};
    if (s.plan != FairyPlan::Round)
        for (std::size_t i = 0; i < plan.size(); ++i) {
            const P2 a = plan[(i + plan.size() - 1) % plan.size()], b = plan[i], c = plan[(i + 1) % plan.size()];
            const double cross = (b[0] - a[0]) * (c[1] - b[1]) - (b[1] - a[1]) * (c[0] - b[0]);
            if (cross > 0 && !(s.turret && std::hypot(b[0] - e.turret[0], b[1] - e.turret[1]) < 1e-6))
                e.posts.push_back(b);  // convex corners
        }
    e.cw = std::max(550.0 * g.k, 7 * g.sm);
    e.chimney = s.plan == FairyPlan::Round ? P2{g.R * std::cos(0.35), g.R * std::sin(0.35)} : P2{W / 2, 0.18 * D};
    if (s.plan == FairyPlan::Drawn) {
        // A drawn plan (slice 138): its turret on the corner nearest the front left; its chimney
        // where a line out from its middle, a little to the right of back-right, meets a wall.
        double best = 1e300;
        for (std::size_t i = 0; i < plan.size(); ++i) {
            const P2 a = plan[(i + plan.size() - 1) % plan.size()], b = plan[i], c = plan[(i + 1) % plan.size()];
            if ((b[0] - a[0]) * (c[1] - b[1]) - (b[1] - a[1]) * (c[0] - b[0]) > 0 && b[0] + b[1] < best)
                best = b[0] + b[1], e.turret = b;
        }
        e.posts.clear();
        // (At its own corners that turn out, not the many small ones a curved wall is made of.)
        std::vector<int> from;
        outline::polygon(s.outline, &from);
        for (std::size_t i = 0; i < plan.size(); ++i) {
            if (i > 0 && from[i] == from[i - 1])
                continue;  // inside a curved wall
            const P2 a = plan[(i + plan.size() - 1) % plan.size()], b = plan[i], c = plan[(i + 1) % plan.size()];
            const double cross = (b[0] - a[0]) * (c[1] - b[1]) - (b[1] - a[1]) * (c[0] - b[0]);
            const double la = std::hypot(b[0] - a[0], b[1] - a[1]), lc = std::hypot(c[0] - b[0], c[1] - b[1]);
            if (cross > 0.25 * la * lc && !(s.turret && std::hypot(b[0] - e.turret[0], b[1] - e.turret[1]) < 1e-6))
                e.posts.push_back(b);
        }
        const P2 mid = outline::innermost(plan);
        const P2 dir{std::cos(0.35), std::sin(0.35)};
        double t = 1e300;
        for (std::size_t i = 0; i < plan.size(); ++i) {
            const P2 p = plan[i], q = plan[(i + 1) % plan.size()];
            const double ex = q[0] - p[0], ey = q[1] - p[1], den = dir[0] * ey - dir[1] * ex;
            if (std::abs(den) < 1e-12)
                continue;
            const double px = p[0] - mid[0], py = p[1] - mid[1];
            const double tt = (px * ey - py * ex) / den, u = (px * dir[1] - py * dir[0]) / den;
            if (tt > 1e-6 && u >= 0 && u <= 1 && tt < t)
                t = tt;
        }
        if (t < 1e299)
            e.chimney = {mid[0] + dir[0] * t, mid[1] + dir[1] * t};
    }
    return e;
}

// ---- A teapot, a boot, a pumpkin, an acorn (slice 136) --------------------------------------

// A tube along a path (each point with its radius), closed at both ends.
MeshSolid tube(const std::vector<V3>& path, const std::vector<double>& radius, int around)
{
    const std::size_t n = path.size();
    std::vector<V3> nrm(n), bin(n);
    // Frames carried along the path (no twist), starting square to its first leg.
    V3 t0{path[1][0] - path[0][0], path[1][1] - path[0][1], path[1][2] - path[0][2]};
    const auto unit = [](V3 v) {
        const double l = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
        return V3{v[0] / l, v[1] / l, v[2] / l};
    };
    const auto cross = [](V3 a, V3 b) { return V3{a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; };
    t0 = unit(t0);
    V3 up = std::abs(t0[2]) < 0.9 ? V3{0, 0, 1} : V3{1, 0, 0};
    V3 b = unit(cross(t0, up)), nn = cross(b, t0);
    for (std::size_t i = 0; i < n; ++i) {
        const V3 a = path[i > 0 ? i - 1 : 0], c = path[i + 1 < n ? i + 1 : n - 1];
        const V3 t = unit({c[0] - a[0], c[1] - a[1], c[2] - a[2]});
        b = unit(cross(t, nn));
        nn = cross(b, t);
        nrm[i] = nn;
        bin[i] = b;
    }
    const V3 e0 = path.front(), e1 = path.back();
    Mesh m = lathe::rings(int(n), around, [&](int i, int j) -> std::array<double, 3> {
        const double a = 2 * kPi * j / around;
        const std::size_t q = std::size_t(i);
        return {path[q][0] + radius[q] * (std::cos(a) * nrm[q][0] + std::sin(a) * bin[q][0]),
                path[q][1] + radius[q] * (std::cos(a) * nrm[q][1] + std::sin(a) * bin[q][1]),
                path[q][2] + radius[q] * (std::cos(a) * nrm[q][2] + std::sin(a) * bin[q][2])};
    }, e0, e1);
    MeshSolid out = meshkernel::fromTriangles(m.positions, m.indices);
    if (meshkernel::volume(out) < 0) {  // (its winding depends on the frame's hand)
        for (std::size_t i = 0; i < m.indices.size(); i += 3)
            std::swap(m.indices[i + 1], m.indices[i + 2]);
        out = meshkernel::fromTriangles(m.positions, m.indices);
    }
    return out;
}

// A teapot's radius (smooth) at height z: a foot, a round belly, a shoulder, a neck with a rim.
double teapotR(const Geo& g, double z)
{
    const double R = g.R, H = g.H, rn = 0.55 * R;
    const auto belly = [&](double zz) {
        const double u = std::clamp((zz - 0.06 * H) / (0.76 * H), 0.0, 1.0);
        return R * (0.62 + 0.38 * std::sin(kPi * (0.15 + 0.75 * u)));
    };
    if (z < 0.06 * H)
        return 0.72 * R;
    if (z <= 0.82 * H)
        return belly(z);
    if (z <= 0.88 * H) {
        const double f = (z - 0.82 * H) / (0.06 * H);
        return belly(0.82 * H) + (rn - belly(0.82 * H)) * (0.5 - 0.5 * std::cos(kPi * f));
    }
    return rn + 0.05 * R * std::max(0.0, (z - 0.96 * H) / (0.04 * H));  // its rim
}

// An acorn's: standing on a flat foot, widest under its middle, narrowing to its cup.
double acornR(const Geo& g, double z)
{
    const double u = std::clamp(z / g.H, 0.0, 1.0);
    return g.R * (0.5 + 0.5 * std::sin(kPi * u * 0.75 + 0.2));
}

// A pumpkin: a squashed ball, ribbed; its height param from its foot (phi0) to its top (phi1).
constexpr double kPumpPhi0 = -1.15, kPumpPhi1 = 1.2;
double pumpkinZ(const Geo& g, double phi)
{
    return g.H * (std::sin(phi) - std::sin(kPumpPhi0)) / (std::sin(kPumpPhi1) - std::sin(kPumpPhi0));
}
double pumpkinCut(const Geo& g) { return 0.78 * g.H; }
double pumpkinR(const Geo& g, double z)  // (smooth, by height)
{
    double lo = kPumpPhi0, hi = kPumpPhi1;
    for (int i = 0; i < 40; ++i) {
        const double mid = (lo + hi) / 2;
        (pumpkinZ(g, mid) < z ? lo : hi) = mid;
    }
    return g.R * std::pow(std::cos(lo), 0.75);
}
Mesh pumpkinMesh(const FairyHouseSpec& s, const Geo& g, double d, bool quick, bool ribbed)
{
    const int nz = quick ? 16 : 60, around = quick ? 60 : 300;
    const int ribs = 8 + int(lathe::hash01(31, s.seed) * 5);
    return lathe::turned(nz, around, [&](int i, double a) -> std::array<double, 2> {
        const double phi = kPumpPhi0 + (kPumpPhi1 - kPumpPhi0) * i / (nz - 1);
        double r = g.R * std::pow(std::cos(phi), 0.75);
        if (ribbed)
            r *= 1 - 0.07 * std::pow(1 - std::abs(std::sin(ribs * a / 2)), 5);
        return {r + d, pumpkinZ(g, phi) + (i == 0 ? 0.0 : i == nz - 1 ? d : 0.0)};
    });
}

// A teapot's body, grown by d.
Mesh teapotMesh(const Geo& g, double d, bool quick)
{
    const int nz = quick ? 20 : 90, around = quick ? 48 : 200;
    return lathe::turned(nz + 2, around, [&](int i, double) -> std::array<double, 2> {
        if (i == 0)
            return {0.3 * 0.72 * g.R, 0.0};
        if (i == nz + 1)
            return {0.3 * 0.55 * g.R, g.H};
        const double z = g.H * (i - 1) / (nz - 1);
        double r = teapotR(g, z);
        if (!quick)  // two raised bands round its belly
            for (double zb : {0.3, 0.62})
                r += 0.012 * g.R * std::exp(-std::pow((z - zb * g.H) / (0.012 * g.H), 2));
        return {r + d, z};
    });
}

// A boot: its leg upright (round the middle), its foot forward (to -Y), flat under.
struct BootShape {
    double R, W, hf, hh, zc, heelY, L;
};
BootShape bootShape(const Geo& g)
{
    BootShape b;
    b.R = g.R;
    b.W = 2.1 * g.R;
    b.hf = 0.4 * g.H;
    b.hh = 0.65 * b.hf;
    b.zc = b.hf - b.hh;
    b.heelY = 0.9 * g.R;
    b.L = 3.4 * g.R;
    return b;
}
// Its foot: from its heel (just behind the leg) to a rounded toe, flat under, lower to the toe;
// a welt round its sole (d >= 0).
MeshSolid footOf(const Geo& g, double d, bool quick)
{
    const BootShape b = bootShape(g);
    const double yHeel = 1.05 * g.R, yToe = -2.8 * g.R, len = yHeel - yToe, tn = 0.62;
    const int n = quick ? 22 : 80, around = quick ? 24 : 96;
    const auto shape = [&](double t, double& w, double& h) {
        double e = 1;
        if (t < 0.1)
            e = std::sqrt(std::max(0.0, 1 - std::pow(1 - t / 0.1, 2)));
        else if (t > tn)
            e = std::pow(std::max(0.0, 1 - std::pow((t - tn) / (1 - tn), 2.4)), 1 / 2.4);
        const double low = std::clamp((t - 0.3) / 0.45, 0.0, 1.0);
        w = (b.W / 2) * (1 - 0.12 * t) * (t > tn ? e : std::max(e, 0.0)) + d;
        h = b.hf * (1 - 0.38 * low * low * (3 - 2 * low)) * (t > tn ? std::pow(e, 0.7) : 1.0) + 2 * d;
        if (t < 0.1)
            w = (b.W / 2) * e + d, h = b.hf * std::max(e, 0.3) + 2 * d;
    };
    Mesh m = lathe::rings(n, around, [&](int i, int j) -> std::array<double, 3> {
        const double t = 0.004 + 0.992 * i / (n - 1), a = 2 * kPi * j / around;
        double w, h;
        shape(t, w, h);
        w = std::max(w, 0.02 * g.R), h = std::max(h, 0.02 * g.R);
        const double c = std::cos(a), sn = std::sin(a);
        const double x = w * (c < 0 ? -1 : 1) * std::pow(std::abs(c), 0.55);
        const double z = h / 2 + (h / 2) * (sn < 0 ? -1 : 1) * std::pow(std::abs(sn), 0.55);
        return {x, yHeel - t * len, z - std::abs(d) - 0.04 * b.hf};
    }, {0, yHeel + 0.002 * len, 0.3 * b.hf}, {0, yToe - 0.002 * len, 0.1 * b.hf});
    MeshSolid f = meshkernel::fromTriangles(m.positions, m.indices);
    if (meshkernel::volume(f) < 0) {
        for (std::size_t i = 0; i < m.indices.size(); i += 3)
            std::swap(m.indices[i + 1], m.indices[i + 2]);
        f = meshkernel::fromTriangles(m.positions, m.indices);
    }
    return meshkernel::trimmed(f, {0, 0, 0}, {0, 0, 1});
}
MeshSolid bootFoot(const Geo& g, double d, bool quick)
{
    const MeshSolid f = footOf(g, d, quick);
    if (d < 0)
        return f;
    // A welt round its sole.
    const BootShape b = bootShape(g);
    const MeshSolid welt = meshkernel::trimmed(footOf(g, d + std::max(0.8 * g.sm, 0.03 * g.R), quick), {0, 0, 0.09 * b.hf}, {0, 0, -1});
    return meshkernel::merged({f, welt});
}
MeshSolid bootLeg(const Geo& g, double d, double z0, double z1, bool quick, bool plain)
{
    const int nz = quick ? 10 : 40, around = quick ? 40 : 160;
    return solid(lathe::turned(nz + 2, around, [&](int i, double a) -> std::array<double, 2> {
        if (i == 0)
            return {0.3 * g.R, z0};
        if (i == nz + 1)
            return {0.3 * g.R, z1};
        const double z = z0 + (z1 - z0) * (i - 1) / (nz - 1), u = z / g.H;
        double r = g.R * (1 + 0.08 * u * u * u);
        if (!plain) {
            r += 0.06 * g.R * (u > 0.88 ? 1.0 : 0.0);  // its cuff
            if (!quick && u > 0.35 && u < 0.6)          // creases at its ankle
                r += 0.015 * g.R * std::sin(u * 90 + 2 * std::sin(a * 3));
        }
        return {r + d, z};
    }));
}

// A chimney at c, from z0 to z1: stacked stones, or a little pipe with a hat (slice 136).
MeshSolid chimneyAt(const FairyHouseSpec& s, const Geo& g, P2 c, double cw, double z0, double z1, bool quick)
{
    if (s.chimneyStyle == FairyChimney::Pipe) {
        const double r = std::max(0.2 * cw, 1.5 * g.sm), hat = 2.3 * r;
        std::vector<MeshSolid> parts;
        parts.push_back(solid(lathe::turned(4, quick ? 20 : 40, [&](int i, double) -> std::array<double, 2> {
            static const double rs[] = {0.3, 1, 1, 0.3};
            return {r * rs[i], i < 2 ? z0 : z1 + 0.6 * r};
        }, c[0], c[1])));
        parts.push_back(solid(lathe::turned(3, quick ? 20 : 40, [&](int i, double) -> std::array<double, 2> {
            if (i == 0)
                return {0.3 * hat, z1 + 0.3 * r};
            if (i == 1)
                return {hat, z1 + 0.3 * r};
            return {0.05 * hat, z1 + 1.6 * r};
        }, c[0], c[1])));
        return meshkernel::merged(parts);
    }
    const double bh = std::max(220.0 * g.k, 4 * g.sm);
    std::vector<MeshSolid> blocks;
    const int nb = std::max(1, int(std::ceil((z1 - z0) / bh)));
    double lx = 0, ly = 0;
    const double way = (lathe::hash01(900, s.seed) - 0.5) * 2;
    for (int i = 0; i < nb; ++i) {
        const double b0 = z0 + i * bh, b1 = std::min(z1, b0 + bh * 1.02);
        if (i > nb / 2) {  // leaning, higher up
            lx += 0.025 * cw * way;
            ly += 0.015 * cw;
        }
        const std::uint32_t id = std::uint32_t(950 + i);
        const double sx = cw * (0.92 + 0.16 * lathe::hash01(id, s.seed)), sy = cw * (0.92 + 0.16 * lathe::hash01(id + 50, s.seed));
        const double jx = quick ? 0 : (lathe::hash01(id + 100, s.seed) - 0.5) * 0.08 * cw, jy = quick ? 0 : (lathe::hash01(id + 150, s.seed) - 0.5) * 0.08 * cw;
        const double cx = c[0] + lx + jx, cy = c[1] + ly + jy;
        blocks.push_back(box({cx - sx / 2, cy - sy / 2, b0}, {cx + sx / 2, cy + sy / 2, b1}));
    }
    const double pr = 0.22 * cw, ph = 0.7 * bh;  // a pot on top
    blocks.push_back(solid(lathe::turned(4, 24, [&](int i, double) -> std::array<double, 2> {
        static const double rs[] = {0.3, 1, 0.85, 0.3};
        return {pr * rs[i], i < 2 ? z1 - 0.1 : z1 + ph};
    }, c[0] + lx, c[1] + ly)));
    return meshkernel::merged(blocks);
}

// Where a house's walls end at the top (its roof's on that), and how wide its opening is inside there.
double wallTop(const FairyHouseSpec& s, const Geo& g) { return s.kind == FairyKind::Pumpkin ? pumpkinCut(g) : g.H; }
double lipDepth(const Geo& g) { return std::max({3.0, 5 * g.sm, 0.04 * g.H}); }

double topInner(const FairyHouseSpec& s, const Geo& g)
{
    switch (s.kind) {
    case FairyKind::Teapot: return 0.55 * g.R - g.wall;
    case FairyKind::Pumpkin: return pumpkinR(g, pumpkinCut(g)) - g.wall;
    case FairyKind::Acorn: return acornR(g, g.H) - g.wall;
    case FairyKind::Boot: {  // (its leg flares a little: as narrow as it is where the lip reaches down to)
        const double u = std::max(0.0, (g.H - lipDepth(g) - 1) / g.H);
        return g.R * (1 + 0.08 * u * u * u) - g.wall;
    }
    default: return g.R - g.wall;
    }
}

MeshSolid chimneyOf(const FairyHouseSpec& s, const Geo& g, const Extras& e, double topZ, bool quick)
{
    return chimneyAt(s, g, e.chimney, e.cw, 0.0, topZ, quick);
}

// How far a cottage's finish (and its walls' lean and bulge) stands out of its plan.
double cottageMost(const FairyHouseSpec& s, const Geo& g)
{
    const Finish f(s.walls, g.k, g.sm, g.H, 1.0, s.seed);
    return f.most() + 0.012 * std::min(2 * g.R, s.depth * g.k) + 0.3;
}

// Moss on a roof (slice 133): patches where a smooth random field is highest (its threshold
// chosen so they cover about `cover` % of what faces up), each standing up a little, rough
// (tufted) on top, feathering out at its edge.
Mesh mossed(const Mesh& roof, double cover, double k, double sm, std::uint32_t seed, bool quick)
{
    if (cover <= 0 || roof.indices.empty())
        return roof;
    Mesh m = roof;
    const std::size_t nv = m.positions.size() / 3;
    std::vector<V3> normal(nv, V3{0, 0, 0});
    for (std::size_t i = 0; i + 2 < m.indices.size(); i += 3) {
        const std::uint32_t a = m.indices[i], b = m.indices[i + 1], c = m.indices[i + 2];
        V3 p[3];
        for (int q = 0; q < 3; ++q)
            for (int d = 0; d < 3; ++d)
                p[q][std::size_t(d)] = m.positions[3 * m.indices[i + std::size_t(q)] + std::size_t(d)];
        const V3 e1{p[1][0] - p[0][0], p[1][1] - p[0][1], p[1][2] - p[0][2]}, e2{p[2][0] - p[0][0], p[2][1] - p[0][1], p[2][2] - p[0][2]};
        const V3 n{e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]};
        for (std::uint32_t v : {a, b, c})
            for (int d = 0; d < 3; ++d)
                normal[v][std::size_t(d)] += n[std::size_t(d)];
    }
    // A smooth field over the roof: a few waves at random slants, two sizes of patch.
    const double patch = std::max(900.0 * k, 12 * sm);
    struct Wave {
        V3 d;
        double f, ph, w;
    };
    std::vector<Wave> waves;
    for (int i = 0; i < 10; ++i) {
        const double th = lathe::hash01(1200 + i, seed) * 2 * kPi, z = lathe::hash01(1300 + i, seed) * 2 - 1;
        const double r = std::sqrt(1 - z * z);
        waves.push_back({{r * std::cos(th), r * std::sin(th), z}, (i < 5 ? 1.0 : 2.3) * 2 * kPi / patch,
                         lathe::hash01(1400 + i, seed) * 2 * kPi, i < 5 ? 1.0 : 0.45});
    }
    const auto field = [&](const V3& p) {
        double v = 0;
        for (const Wave& w : waves)
            v += w.w * std::sin((p[0] * w.d[0] + p[1] * w.d[1] + p[2] * w.d[2]) * w.f + w.ph);
        return v;
    };
    std::vector<double> value(nv, -1e9);
    std::vector<double> up;
    std::vector<V3> unit(nv);
    for (std::size_t v = 0; v < nv; ++v) {
        const V3& n = normal[v];
        const double l = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        if (l < 1e-12)
            continue;
        unit[v] = {n[0] / l, n[1] / l, n[2] / l};
        if (unit[v][2] < 0.2)
            continue;  // only what faces up
        value[v] = field({m.positions[3 * v], m.positions[3 * v + 1], m.positions[3 * v + 2]});
        up.push_back(value[v]);
    }
    if (up.empty())
        return roof;
    std::vector<double> sorted = up;
    const std::size_t at = std::min(sorted.size() - 1, std::size_t((1 - std::clamp(cover, 0.0, 100.0) / 100) * double(sorted.size())));
    std::nth_element(sorted.begin(), sorted.begin() + std::ptrdiff_t(at), sorted.end());
    const double thr = sorted[at];
    const double feather = 0.25;  // of the field's swing: the patch's edge
    const double thick = std::max(1.2 * sm, 70.0 * k), tuft = std::max(0.6 * sm, 0.35 * thick);
    const double fq = 2 * kPi / std::max(1.5 * sm, 40.0 * k);
    for (std::size_t v = 0; v < nv; ++v) {
        if (value[v] < thr)
            continue;
        const double e = std::clamp((value[v] - thr) / feather, 0.0, 1.0);
        const double x = m.positions[3 * v], y = m.positions[3 * v + 1], z = m.positions[3 * v + 2];
        double rough = 0;
        if (!quick)
            rough = tuft * (0.5 * std::sin(x * fq + 1.7 * std::sin(y * fq * 0.7)) * std::sin(y * fq * 1.3 + z * fq * 0.4) +
                            0.3 * (lathe::hash01(std::uint32_t(v), seed + 77) - 0.5));
        const double d = (thick * std::sqrt(e) + rough * e) * std::clamp(unit[v][2] * 1.5, 0.0, 1.0);
        for (int q = 0; q < 3; ++q)
            m.positions[3 * v + std::size_t(q)] += float(unit[v][std::size_t(q)] * d);
    }
    return m;
}

// A lid's lip (slice 135): a ring under it, `lipGap` in from the walls' inside, so it can't
// slide off.
constexpr double lipGap = 0.3;
double lipThick(double sm) { return std::max(1.2, 3 * sm); }

// Ivy up a house's walls (slice 136), its own piece: where a smooth random field (higher low
// down, so it climbs from the ground) is highest, the walls' outsides pushed out in leafy clumps;
// the ivy is that less the house. Not over its doors and windows.
Mesh ivyOn(const FairyHouseSpec& s, const Geo& g, const MeshSolid& house, bool quick)
{
    // Vines climbing from the ground, wandering, branching, with three-lobed leaves either side;
    // found on its walls by rays in from outside, level, toward its middle.
    const Mesh m = meshOf(house);
    const std::size_t nt = m.indices.size() / 3;
    const auto P = [&](std::uint32_t v) { return V3{m.positions[3 * v], m.positions[3 * v + 1], m.positions[3 * v + 2]}; };
    double zlo = 1e300, zhi = -1e300;
    for (std::size_t i = 2; i < m.positions.size(); i += 3)
        zlo = std::min(zlo, double(m.positions[i])), zhi = std::max(zhi, double(m.positions[i]));
    if (nt == 0 || zhi <= zlo)
        return {};
    const int bins = 96;
    const double bz = (zhi - zlo) / bins;
    std::vector<std::vector<std::uint32_t>> bin(bins);
    for (std::size_t t = 0; t < nt; ++t) {
        double a = 1e300, b = -1e300;
        for (int q = 0; q < 3; ++q) {
            const double z = m.positions[3 * m.indices[3 * t + std::size_t(q)] + 2];
            a = std::min(a, z), b = std::max(b, z);
        }
        for (int i = std::clamp(int((a - zlo) / bz), 0, bins - 1); i <= std::clamp(int((b - zlo) / bz), 0, bins - 1); ++i)
            bin[std::size_t(i)].push_back(std::uint32_t(t));
    }
    const double far = 4 * std::max({g.R, g.H, 1.0}) + 10;
    struct Hit {
        V3 p, n;
    };
    // A level ray in at angle a, height z: where it first meets the house, and the way out there.
    const auto cast = [&](double a, double z) -> std::optional<Hit> {
        if (z <= zlo || z >= zhi)
            return std::nullopt;
        const V3 o{far * std::cos(a), far * std::sin(a), z}, dir{-std::cos(a), -std::sin(a), 0};
        double best = 1e300;
        V3 bn{};
        for (std::uint32_t t : bin[std::size_t(std::clamp(int((z - zlo) / bz), 0, bins - 1))]) {
            const V3 p0 = P(m.indices[3 * t]), p1 = P(m.indices[3 * t + 1]), p2 = P(m.indices[3 * t + 2]);
            const V3 e1{p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2]}, e2{p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2]};
            const V3 h{dir[1] * e2[2] - dir[2] * e2[1], dir[2] * e2[0] - dir[0] * e2[2], dir[0] * e2[1] - dir[1] * e2[0]};
            const double det = e1[0] * h[0] + e1[1] * h[1] + e1[2] * h[2];
            if (std::abs(det) < 1e-14)
                continue;
            const V3 sv{o[0] - p0[0], o[1] - p0[1], o[2] - p0[2]};
            const double u = (sv[0] * h[0] + sv[1] * h[1] + sv[2] * h[2]) / det;
            if (u < 0 || u > 1)
                continue;
            const V3 qv{sv[1] * e1[2] - sv[2] * e1[1], sv[2] * e1[0] - sv[0] * e1[2], sv[0] * e1[1] - sv[1] * e1[0]};
            const double v = (dir[0] * qv[0] + dir[1] * qv[1] + dir[2] * qv[2]) / det;
            if (v < 0 || u + v > 1)
                continue;
            const double d = (e2[0] * qv[0] + e2[1] * qv[1] + e2[2] * qv[2]) / det;
            if (d > 0 && d < best) {
                best = d;
                bn = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]};
            }
        }
        if (best >= 1e299)
            return std::nullopt;
        double l = std::sqrt(bn[0] * bn[0] + bn[1] * bn[1] + bn[2] * bn[2]);
        if (bn[0] * dir[0] + bn[1] * dir[1] + bn[2] * dir[2] > 0)
            l = -l;  // facing out, toward the ray
        return Hit{{o[0] + best * dir[0], o[1] + best * dir[1], z}, {bn[0] / l, bn[1] / l, bn[2] / l}};
    };
    const double k = g.k, sm = g.sm, top = std::max(wallTop(s, g), 1.0);
    const double R = std::max(g.R, 1.0), margin = std::max(2 * sm, 0.04 * R);
    const double leaf = std::max(3.5 * sm, 300.0 * k), vr = std::max(sm, 0.12 * leaf);
    const double thick = std::max(1.2 * sm, 0.2 * leaf);
    // Its doors and windows, kept clear.
    const auto clearOf = [&](double x, double y, double z) {
        const double a = std::atan2(y, x);
        for (const FairyOpening& o : s.openings) {
            const double da = std::abs(std::remainder(a - o.angle * kPi / 180, 2 * kPi)) * std::hypot(x, y);
            if (da < o.width * k / 2 + margin + leaf && z > o.bottom * k - margin - leaf && z < (o.bottom + o.height) * k + margin + leaf)
                return false;
        }
        return true;
    };
    const double cover = std::clamp(s.ivyCover, 0.0, 100.0) / 100;
    const int vines = std::max(1, int(std::lround((quick ? 2 : 3) + cover * (quick ? 6 : 13))));
    const double step = 0.8 * leaf;
    const auto rnd = [&](std::uint32_t i) { return lathe::hash01(i, s.seed + 4401); };
    std::vector<MeshSolid> parts;
    // A three-lobed leaf at c, lying on the wall (n), pointing along dir.
    const auto leafAt = [&](V3 c, V3 n, V3 dir, double size) {
        const V3 w{n[1] * dir[2] - n[2] * dir[1], n[2] * dir[0] - n[0] * dir[2], n[0] * dir[1] - n[1] * dir[0]};
        const int rings = quick ? 3 : 5, around = quick ? 9 : 18;
        Mesh lm = lathe::rings(rings, around, [&](int i, int j) -> std::array<double, 3> {
            const double th = kPi * (i + 1) / (rings + 1), ph = 2 * kPi * j / around;
            const double rho = 0.5 * size * (0.72 + 0.28 * std::cos(3 * ph)) * std::sin(th), t = 0.5 * thick * std::cos(th);
            const double a = rho * std::cos(ph), b = rho * std::sin(ph);
            return {c[0] + a * dir[0] + b * w[0] - t * n[0], c[1] + a * dir[1] + b * w[1] - t * n[1], c[2] + a * dir[2] + b * w[2] - t * n[2]};
        }, {c[0] - 0.5 * thick * n[0], c[1] - 0.5 * thick * n[1], c[2] - 0.5 * thick * n[2]},
           {c[0] + 0.5 * thick * n[0], c[1] + 0.5 * thick * n[1], c[2] + 0.5 * thick * n[2]});
        MeshSolid one = meshkernel::fromTriangles(lm.positions, lm.indices);
        if (meshkernel::volume(one) < 0) {
            for (std::size_t i = 0; i < lm.indices.size(); i += 3)
                std::swap(lm.indices[i + 1], lm.indices[i + 2]);
            one = meshkernel::fromTriangles(lm.positions, lm.indices);
        }
        parts.push_back(one);
    };
    std::uint32_t salt = 0;
    // One vine (or sprig) from angle a, height z, climbing up to zEnd, leaning `lean` (radians a step).
    const std::function<void(double, double, double, double, int)> grow = [&](double a, double z, double zEnd, double lean, int depth) {
        std::vector<V3> path;
        std::vector<Hit> hits;
        double wob = rnd(++salt) * 6.28;
        while (z < zEnd) {
            auto h = cast(a, z);
            if (!h || std::abs(h->n[2]) > 0.85 || !clearOf(h->p[0], h->p[1], z)) {
                // round an opening (or a lip): try a little to either side, else stop
                bool moved = false;
                for (double tryA : {0.25, -0.25, 0.5, -0.5}) {
                    const double r = std::max(std::hypot(path.empty() ? R : path.back()[0], path.empty() ? 0 : path.back()[1]), 0.3 * R);
                    const double na = a + tryA * step / r * (lean >= 0 ? 1 : -1);
                    if (auto h2 = cast(na, z); h2 && std::abs(h2->n[2]) <= 0.85 && clearOf(h2->p[0], h2->p[1], z)) {
                        a = na, h = h2, moved = true;
                        break;
                    }
                }
                if (!moved) {
                    if (path.empty()) {  // (not up its foot or belly yet: up a little)
                        z += 0.5 * step;
                        continue;
                    }
                    break;
                }
            }
            hits.push_back(*h);
            path.push_back({h->p[0] + 0.3 * vr * h->n[0], h->p[1] + 0.3 * vr * h->n[1], z});
            const double r = std::max(std::hypot(h->p[0], h->p[1]), 0.3 * R);
            wob += 0.9;
            a += (lean + 0.35 * std::sin(wob)) * step / r;
            z += step * (depth == 0 ? 1.0 : 0.55);
        }
        if (path.size() < 2)
            return;
        std::vector<double> rad(path.size());
        for (std::size_t i = 0; i < path.size(); ++i)
            rad[i] = vr * (depth == 0 ? 1.0 - 0.35 * double(i) / double(path.size()) : 0.75);
        try {
            parts.push_back(tube(path, rad, quick ? 6 : 10));
        } catch (const std::exception&) {
        }
        for (std::size_t i = 0; i < path.size(); ++i) {
            const Hit& h = hits[i];
            V3 up{0, 0, 1};
            const double un = up[2] * h.n[2];
            up = {-un * h.n[0], -un * h.n[1], 1 - un * h.n[2]};
            const double ul = std::sqrt(up[0] * up[0] + up[1] * up[1] + up[2] * up[2]);
            up = {up[0] / ul, up[1] / ul, up[2] / ul};
            const V3 side{h.n[1] * up[2] - h.n[2] * up[1], h.n[2] * up[0] - h.n[0] * up[2], h.n[0] * up[1] - h.n[1] * up[0]};
            for (double sd : {-1.0, 1.0}) {
                if (quick && sd > 0 && i % 2)
                    continue;
                const double size = leaf * (0.75 + 0.45 * rnd(++salt)) * (depth == 0 ? 1.0 : 0.8);
                const double off = 0.45 * size, tilt = 0.5 + 0.3 * rnd(++salt);
                V3 dir{sd * side[0] + tilt * up[0], sd * side[1] + tilt * up[1], sd * side[2] + tilt * up[2]};
                const double dl = std::sqrt(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
                dir = {dir[0] / dl, dir[1] / dl, dir[2] / dl};
                const V3 c{h.p[0] + off * dir[0] + 0.5 * thick * h.n[0], h.p[1] + off * dir[1] + 0.5 * thick * h.n[1],
                           h.p[2] + off * dir[2] + 0.5 * thick * h.n[2]};
                if (clearOf(c[0], c[1], c[2]))
                    leafAt(c, h.n, dir, size);
            }
            // now and then a sprig off to one side
            if (depth == 0 && i > 1 && i + 2 < path.size() && rnd(++salt) < 0.22)
                grow(std::atan2(h.p[1], h.p[0]), h.p[2], std::min(zEnd, h.p[2] + 4 * step), (rnd(++salt) < 0.5 ? -1.0 : 1.0) * 1.1, 1);
        }
    };
    for (int v = 0; v < vines; ++v) {
        const double a = 2 * kPi * (v + 0.6 * rnd(++salt)) / vines;
        const double reach = top * std::clamp(0.3 + 0.75 * cover * (0.7 + 0.5 * rnd(++salt)), 0.15, 1.0);
        grow(a, std::max(zlo + 0.6 * vr, 0.5 * vr), std::min(reach, zhi - vr), (rnd(++salt) - 0.5) * 0.6, 0);
    }
    if (parts.empty())
        return {};
    try {
        return meshOf(meshkernel::subtracted(meshkernel::merged(parts), {house}));
    } catch (const std::exception&) {
        return {};
    }
}

// The moss on a roof as its own piece (slice 134): the mossed roof less the roof, so the patches
// sit on it exactly, to colour (or print) apart.
Mesh mossOn(const MeshSolid& roof, double cover, double k, double sm, std::uint32_t seed, bool quick)
{
    const Mesh plain = meshOf(roof);
    return meshOf(meshkernel::subtracted(solid(mossed(plain, cover, k, sm, seed, quick)), {roof}));
}

// The house's body grown by d (model mm), and its inside. Cached: openings need several.
struct Bodies {
    const FairyHouseSpec& s;
    Geo g;
    bool quick;
    double snailZc = 0, footTop = 0;
    MeshSolid foot;
    std::map<long long, MeshSolid> grown;

    MeshSolid at(double d)
    {
        const long long key = std::llround(d * 1000);
        if (auto it = grown.find(key); it != grown.end())
            return it->second;
        MeshSolid m;
        switch (s.kind) {
        case FairyKind::Stump: m = solid(stump(s, g, d, quick)); break;
        case FairyKind::Toadstool: m = solid(stem(s, g, d, quick)); break;
        case FairyKind::Log: m = meshkernel::trimmed(solid(logMesh(s, g, d, quick)), {0, 0, 0}, {0, 0, 1}); break;
        case FairyKind::Hill: m = solid(hill(s, g, d, quick)); break;
        case FairyKind::Snail: {
            std::vector<MeshSolid> ps;
            for (const Mesh& p : shellPieces(s, g, d, snailZc, quick, false))
                ps.push_back(solid(p));
            m = meshkernel::merged(ps);
            break;
        }
        case FairyKind::Teapot: m = solid(teapotMesh(g, d, quick)); break;
        case FairyKind::Acorn:
            m = solid(lathe::turned(quick ? 20 : 80, quick ? 48 : 200, [&](int i, double a) -> std::array<double, 2> {
                const int last = quick ? 19 : 79;
                if (i == 0)
                    return {0.3 * acornR(g, 0), 0.0};
                if (i == last)
                    return {0.3 * acornR(g, g.H), g.H};
                const double z = g.H * (i - 1) / (last - 2);
                return {acornR(g, z) + (quick ? 0.0 : 0.006 * g.R * std::abs(std::sin(18 * a))) + d, std::min(z, g.H)};
            }));
            break;
        case FairyKind::Pumpkin:
            m = meshkernel::trimmed(solid(pumpkinMesh(s, g, d, quick, true)), {0, 0, pumpkinCut(g)}, {0, 0, -1});
            break;
        case FairyKind::Boot: m = meshkernel::merged({bootLeg(g, d, 0.0, g.H, quick, false), bootFoot(g, d, quick)}); break;
        case FairyKind::Cottage:
            // Plain (the finish only ever stands out of it): out past the finish, or in.
            m = planPrism(offsetPlan(planOf(s, g), d > 0 ? d + cottageMost(s, g) : d), 0.0, g.H);
            break;
        }
        grown[key] = m;
        return m;
    }
    // The hollow inside, over the floor.
    MeshSolid inside()
    {
        const double w = g.wall;
        switch (s.kind) {
        case FairyKind::Stump:
        case FairyKind::Toadstool: {
            // Open at the top (slice 135): the roof's a lid on it.
            const double ri = g.R - w, top = g.H + 1;
            return solid(lathe::turned(4, quick ? 40 : 96, [&](int i, double) -> std::array<double, 2> {
                static const double rs[] = {0.3, 1, 1, 0.3};
                return {ri * rs[i], i < 2 ? g.fl : top};
            }));
        }
        case FairyKind::Log: {
            const double ri = g.R - w, L = g.H - 2 * w, lift = 0.8 * g.R;
            Mesh cm = lathe::turned(4, quick ? 40 : 96, [&](int i, double) -> std::array<double, 2> {
                static const double rs[] = {0.3, 1, 1, 0.3};
                return {ri * rs[i], i < 2 ? 0.0 : L};
            });
            for (std::size_t i = 0; i < cm.positions.size(); i += 3) {
                const double x = cm.positions[i], y = cm.positions[i + 1], z = cm.positions[i + 2];
                cm.positions[i] = float(z - L / 2);
                cm.positions[i + 1] = float(y);
                cm.positions[i + 2] = float(-x + lift);
            }
            return meshkernel::trimmed(solid(cm), {0, 0, logFloor()}, {0, 0, 1});
        }
        case FairyKind::Hill: {
            const double ri = g.R - w, hi = g.H - w;
            return solid(lathe::turned(18, quick ? 40 : 96, [&](int i, double) -> std::array<double, 2> {
                if (i == 0)
                    return {0.3 * ri, g.fl};
                const double phi = (i - 1) / 16.0 * kPi / 2 * 0.97;
                return {ri * std::pow(std::cos(phi), 0.8), g.fl + std::max(0.0, (hi - g.fl)) * std::sin(phi)};
            }));
        }
        case FairyKind::Cottage:
            return planPrism(offsetPlan(planOf(s, g), -w), floorLevel(s) * g.k, g.H + 1);
        case FairyKind::Teapot:
        case FairyKind::Acorn:
            // Smooth inside, open at the top.
            return solid(lathe::turned(42, quick ? 40 : 96, [&](int i, double) -> std::array<double, 2> {
                const auto r = [&](double z) { return (s.kind == FairyKind::Teapot ? teapotR(g, z) : acornR(g, z)) - w; };
                if (i == 0)
                    return {0.3 * r(g.fl), g.fl};
                if (i == 41)
                    return {0.3 * r(g.H), g.H + 1};
                const double z = g.fl + (g.H + 1 - g.fl) * (i - 1) / 39.0;
                return {std::max(0.5, r(std::min(z, g.H))), z};
            }));
        case FairyKind::Pumpkin:
            return solid(lathe::turned(40, quick ? 40 : 96, [&](int i, double) -> std::array<double, 2> {
                if (i == 0)
                    return {0.3 * (pumpkinR(g, g.fl) - w), g.fl};
                if (i == 39)
                    return {0.3 * (pumpkinR(g, g.H - w) - w), g.H - w};
                const double z = g.fl + (g.H - w - g.fl) * (i - 1) / 37.0;
                return {std::max(0.5, pumpkinR(g, z) - w), z};
            }));
        case FairyKind::Boot:
            return meshkernel::trimmed(meshkernel::merged({bootLeg(g, -w, g.fl, g.H + 1, quick, true), bootFoot(g, -w, quick)}),
                                       {0, 0, g.fl}, {0, 0, 1});
        case FairyKind::Snail: {
            std::vector<MeshSolid> ps;
            for (const Mesh& p : shellPieces(s, g, -w, snailZc, quick, true))
                ps.push_back(solid(p));
            return ps.empty() ? MeshSolid{} : meshkernel::merged(ps);
        }
        }
        return {};
    }
    double logFloor() const { return std::max(g.wall, 0.8 * g.R - 0.6 * (g.R - g.wall)); }
};

// An opening's outline (u: to its right seen from outside, v: up), model mm, its middle at u = 0.
std::vector<std::array<double, 2>> outlineOf(FairyShape shape, double w, double b, double h)
{
    std::vector<std::array<double, 2>> p;
    const int n = 24;
    if (shape == FairyShape::Round) {
        for (int i = 0; i < 2 * n; ++i) {
            const double a = -kPi / 2 + kPi * i / n;
            p.push_back({w / 2 * std::cos(a), b + h / 2 + h / 2 * std::sin(a)});
        }
        return p;
    }
    if (shape == FairyShape::Arched) {
        const double spring = b + std::max(h - w / 2, 0.05 * h);
        p.push_back({-w / 2, b});
        p.push_back({w / 2, b});
        for (int i = 0; i <= n; ++i) {
            const double a = kPi * i / n;
            p.push_back({w / 2 * std::cos(a), spring + (b + h - spring) * std::sin(a)});
        }
        return p;
    }
    // Crooked: leaning to its right, its top coming to a soft peak.
    const double lean = 0.12 * w, sh = b + 0.55 * h;
    const std::array<double, 2> rs{w / 2 + lean * 0.55, sh}, ls{-w / 2 + lean * 0.55, sh}, peak{lean, b + h};
    p.push_back({-w / 2, b});
    p.push_back({w / 2, b});
    const auto bez = [&](std::array<double, 2> a0, std::array<double, 2> c, std::array<double, 2> a1, bool first) {
        for (int i = first ? 0 : 1; i <= n / 2; ++i) {
            const double t = double(i) / (n / 2);
            p.push_back({(1 - t) * (1 - t) * a0[0] + 2 * (1 - t) * t * c[0] + t * t * a1[0],
                         (1 - t) * (1 - t) * a0[1] + 2 * (1 - t) * t * c[1] + t * t * a1[1]});
        }
    };
    bez(rs, {rs[0] - 0.02 * w, b + 0.92 * h}, peak, true);
    bez(peak, {ls[0] + 0.08 * w, b + 0.9 * h}, ls, false);
    return p;
}

// The prism of an outline run out from an opening's place, `from` to `to` along its way out.
MeshSolid along(const std::vector<std::array<double, 2>>& outline, const Place& pl, double from, double to)
{
    const V3& n = pl.n;
    return prism(outline, {pl.o[0] + n[0] * from, pl.o[1] + n[1] * from, 0}, {n[0] * (to - from), n[1] * (to - from), 0},
                 pl.t, {0, 0, 1});
}

// How far out along the place's way out (from its origin) the house's face is over a region
// (u across, z up: its box, and in it the outline), the nearest and the farthest (slice 139).
std::optional<std::pair<double, double>> faceDepths(const Mesh& skin, const Place& pl, const std::vector<std::array<double, 2>>& region,
                                                    double far)
{
    double u0 = 1e300, u1 = -1e300, z0 = 1e300, z1 = -1e300;
    for (const auto& q : region)
        u0 = std::min(u0, q[0]), u1 = std::max(u1, q[0]), z0 = std::min(z0, q[1]), z1 = std::max(z1, q[1]);
    const auto P = [&](std::uint32_t v) { return V3{skin.positions[3 * v], skin.positions[3 * v + 1], skin.positions[3 * v + 2]}; };
    // The triangles over the region (seen along the way out).
    std::vector<std::array<V3, 3>> tris;
    for (std::size_t i = 0; i + 2 < skin.indices.size(); i += 3) {
        std::array<V3, 3> t{P(skin.indices[i]), P(skin.indices[i + 1]), P(skin.indices[i + 2])};
        double a0 = 1e300, a1 = -1e300, b0 = 1e300, b1 = -1e300;
        for (const V3& v : t) {
            const double u = (v[0] - pl.o[0]) * pl.t[0] + (v[1] - pl.o[1]) * pl.t[1];
            a0 = std::min(a0, u), a1 = std::max(a1, u), b0 = std::min(b0, v[2]), b1 = std::max(b1, v[2]);
        }
        if (a1 >= u0 && a0 <= u1 && b1 >= z0 && b0 <= z1)
            tris.push_back(t);
    }
    const auto inside = [&](double u, double z) {
        bool in = false;
        for (std::size_t i = 0, j = region.size() - 1; i < region.size(); j = i++)
            if ((region[i][1] > z) != (region[j][1] > z) &&
                u < (region[j][0] - region[i][0]) * (z - region[i][1]) / (region[j][1] - region[i][1]) + region[i][0])
                in = !in;
        return in;
    };
    double lo = 1e300, hi = -1e300;
    const int N = 11;
    const V3 dir{-pl.n[0], -pl.n[1], 0};
    for (int i = 0; i <= N; ++i)
        for (int j = 0; j <= N; ++j) {
            const double u = u0 + (u1 - u0) * (0.02 + 0.96 * i / N), z = z0 + (z1 - z0) * (0.02 + 0.96 * j / N);
            if (!inside(u, z))
                continue;
            const V3 o{pl.o[0] + pl.n[0] * far + pl.t[0] * u, pl.o[1] + pl.n[1] * far + pl.t[1] * u, z};
            double best = 1e300;
            for (const auto& t : tris) {
                const V3 e1{t[1][0] - t[0][0], t[1][1] - t[0][1], t[1][2] - t[0][2]}, e2{t[2][0] - t[0][0], t[2][1] - t[0][1], t[2][2] - t[0][2]};
                const V3 h{dir[1] * e2[2] - dir[2] * e2[1], dir[2] * e2[0] - dir[0] * e2[2], dir[0] * e2[1] - dir[1] * e2[0]};
                const double det = e1[0] * h[0] + e1[1] * h[1] + e1[2] * h[2];
                if (std::abs(det) < 1e-14)
                    continue;
                const V3 sv{o[0] - t[0][0], o[1] - t[0][1], o[2] - t[0][2]};
                const double uu = (sv[0] * h[0] + sv[1] * h[1] + sv[2] * h[2]) / det;
                if (uu < 0 || uu > 1)
                    continue;
                const V3 q{sv[1] * e1[2] - sv[2] * e1[1], sv[2] * e1[0] - sv[0] * e1[2], sv[0] * e1[1] - sv[1] * e1[0]};
                const double vv = (dir[0] * q[0] + dir[1] * q[1] + dir[2] * q[2]) / det;
                if (vv < 0 || uu + vv > 1)
                    continue;
                const double d = (e2[0] * q[0] + e2[1] * q[1] + e2[2] * q[2]) / det;
                if (d > 0 && d < best)
                    best = d;
            }
            if (best < 1e299)
                lo = std::min(lo, far - best), hi = std::max(hi, far - best);
        }
    if (hi < lo)
        return std::nullopt;
    return std::pair{lo, hi};
}

FairyOpening keptIn(const FairyHouseSpec& s, FairyOpening o)
{
    o.width = std::clamp(o.width, 150.0, std::max(150.0, 0.8 * s.diameter));
    o.height = std::clamp(o.height, 150.0, std::max(150.0, (s.kind == FairyKind::Log ? s.diameter : s.height) * 0.95));
    if (o.shape == FairyShape::Round && !o.door)
        o.height = std::clamp(o.height, 0.6 * o.width, 1.6 * o.width);
    o.bottom = std::max(o.door ? floorLevel(s) : 0.0, o.bottom);
    return o;
}

}  // namespace

const char* title(FairyPlan p)
{
    switch (p) {
    case FairyPlan::Rect: return "Rectangle";
    case FairyPlan::L: return "L (a wing at the front right)";
    case FairyPlan::Round: return "Round";
    case FairyPlan::Drawn: return "Drawn (your own outline)";
    }
    return "";
}

FairyHouseSpec withOutline(const FairyHouseSpec& from, std::vector<OutlinePoint> o)
{
    FairyHouseSpec s = from;
    s.plan = FairyPlan::Drawn;
    s.outline = outline::anticlockwise(std::move(o));
    if (s.outline.size() >= 3) {
        double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
        for (const auto& p : outline::polygon(s.outline))
            x0 = std::min(x0, p[0]), y0 = std::min(y0, p[1]), x1 = std::max(x1, p[0]), y1 = std::max(y1, p[1]);
        s.diameter = std::round(x1 - x0), s.depth = std::round(y1 - y0);
    }
    return s;
}

FairyHouseSpec withPlan(const FairyHouseSpec& from, FairyPlan p)
{
    FairyHouseSpec s = from;
    if (p == FairyPlan::Drawn && (from.plan != FairyPlan::Drawn || from.outline.size() < 3)) {
        // To begin with, the plan it was (real mm), to reshape or draw over.
        FairyHouseSpec was = from;
        if (was.plan == FairyPlan::Drawn)
            was.plan = FairyPlan::Rect;
        const Geo g = geoOf(was);
        std::vector<OutlinePoint> o;
        const std::vector<P2> plan = planOf(was, g);
        if (was.plan == FairyPlan::Round) {  // a round one: four corners, each wall a quarter circle
            for (int i = 0; i < 4; ++i)
                o.push_back({from.diameter / 2 * std::cos(kPi / 2 * i - kPi / 4), from.diameter / 2 * std::sin(kPi / 2 * i - kPi / 4),
                             std::tan(kPi / 8)});
        } else
            for (const P2& q : plan)
                o.push_back({std::round(q[0] / g.k), std::round(q[1] / g.k), 0.0});
        return withOutline(s, o);
    }
    s.plan = p;
    if (p == FairyPlan::Round)
        s.depth = s.diameter;
    return s;
}

double wallThickness(const FairyHouseSpec& s)
{
    const Geo g = geoOf(s);
    return g.wall / g.k;
}

const char* title(FairyKind k)
{
    switch (k) {
    case FairyKind::Stump: return "Tree-stump house";
    case FairyKind::Toadstool: return "Toadstool house";
    case FairyKind::Snail: return "Snail-shell house";
    case FairyKind::Log: return "Hollow-log house";
    case FairyKind::Hill: return "Hill house (a gnome's)";
    case FairyKind::Cottage: return "Storybook cottage";
    case FairyKind::Teapot: return "Teapot house";
    case FairyKind::Boot: return "Boot house";
    case FairyKind::Pumpkin: return "Pumpkin house";
    case FairyKind::Acorn: return "Acorn house";
    }
    return "";
}

const char* title(FairyRoof r)
{
    switch (r) {
    case FairyRoof::None: return "None (open at the top)";
    case FairyRoof::Flat: return "Flat top (tree rings)";
    case FairyRoof::Leaves: return "Leaves";
    case FairyRoof::PotLid: return "Teapot lid";
    case FairyRoof::PumpkinTop: return "Its own top (with its stalk)";
    case FairyRoof::AcornCap: return "Acorn cup";
    case FairyRoof::Thatch: return "Thatch";
    case FairyRoof::Cap: return "Mushroom cap";
    case FairyRoof::Shingles: return "Shingles (scalloped)";
    case FairyRoof::Swoop: return "Swooping shingles";
    case FairyRoof::Wavy: return "Wavy tiles";
    case FairyRoof::Moss: return "Mossy mound";
    }
    return "";
}

const char* title(FairyShape s)
{
    switch (s) {
    case FairyShape::Round: return "Round";
    case FairyShape::Arched: return "Arched";
    case FairyShape::Crooked: return "Crooked";
    }
    return "";
}

std::vector<FairyRoof> roofsFor(FairyKind k)
{
    switch (k) {
    case FairyKind::Stump: return {FairyRoof::Flat, FairyRoof::Thatch, FairyRoof::Cap, FairyRoof::Shingles, FairyRoof::Leaves, FairyRoof::None};
    case FairyKind::Toadstool: return {FairyRoof::Cap, FairyRoof::Thatch, FairyRoof::Shingles, FairyRoof::Leaves};
    case FairyKind::Teapot: return {FairyRoof::PotLid, FairyRoof::Thatch, FairyRoof::Leaves, FairyRoof::Shingles, FairyRoof::None};
    case FairyKind::Boot: return {FairyRoof::Shingles, FairyRoof::Thatch, FairyRoof::Leaves, FairyRoof::None};
    case FairyKind::Pumpkin: return {FairyRoof::PumpkinTop, FairyRoof::Leaves, FairyRoof::Thatch, FairyRoof::None};
    case FairyKind::Acorn: return {FairyRoof::AcornCap, FairyRoof::Thatch, FairyRoof::Leaves, FairyRoof::Shingles, FairyRoof::None};
    case FairyKind::Cottage: return {FairyRoof::Swoop, FairyRoof::Wavy, FairyRoof::Thatch};
    default: return {FairyRoof::None};
    }
}

double floorLevel(const FairyHouseSpec& s)
{
    const Geo g = geoOf(s);
    switch (s.kind) {
    case FairyKind::Snail: return 0.65 * 0.55 * g.R / g.k;
    case FairyKind::Log: return std::max(g.wall, 0.8 * g.R - 0.6 * (g.R - g.wall)) / g.k;
    case FairyKind::Cottage: return s.steps ? 340.0 : g.fl / g.k;  // two steps up
    default: return g.fl / g.k;
    }
}

FairyHouseSpec defaults(FairyKind k, const FairyHouseSpec& from)
{
    FairyHouseSpec s;
    s.scale = from.scale;
    s.smallest = from.smallest;
    s.seed = from.seed;
    s.kind = k;
    s.chimney = false;  // a cottage's on (below); the rest add one if they like (slice 136)
    s.chimneyStyle = from.chimneyStyle;
    s.ivy = from.ivy;
    s.ivyCover = from.ivyCover;
    switch (k) {
    case FairyKind::Stump:
        s.diameter = 3000, s.height = 2800, s.roof = FairyRoof::Thatch, s.roofWidth = 4200, s.roofHeight = 2000;
        break;
    case FairyKind::Toadstool:
        s.diameter = 2000, s.height = 2600, s.roof = FairyRoof::Cap, s.roofWidth = 5000, s.roofHeight = 2200;
        break;
    case FairyKind::Snail: s.diameter = 3200, s.height = 3200, s.roof = FairyRoof::None; break;
    case FairyKind::Log: s.diameter = 2600, s.height = 5000, s.roof = FairyRoof::None; break;
    case FairyKind::Hill: s.diameter = 5000, s.height = 2400, s.roof = FairyRoof::None; break;
    case FairyKind::Teapot:
        s.diameter = 3200, s.height = 2800, s.roof = FairyRoof::PotLid, s.roofWidth = 3000, s.roofHeight = 1500;
        break;
    case FairyKind::Boot:
        s.diameter = 2200, s.height = 4200, s.roof = FairyRoof::Shingles, s.roofWidth = 3000, s.roofHeight = 1800;
        break;
    case FairyKind::Pumpkin:
        s.diameter = 4000, s.height = 3000, s.roof = FairyRoof::PumpkinTop, s.roofWidth = 3600, s.roofHeight = 1500;
        break;
    case FairyKind::Acorn:
        s.diameter = 3000, s.height = 3200, s.roof = FairyRoof::AcornCap, s.roofWidth = 3600, s.roofHeight = 1600;
        break;
    case FairyKind::Cottage:
        s.diameter = 5000, s.depth = 3600, s.height = 2600, s.roof = FairyRoof::Swoop, s.roofHeight = 3000, s.overhang = 500;
        s.roofWidth = 6000;
        s.plan = from.kind == FairyKind::Cottage ? from.plan : FairyPlan::Rect;
        if (s.plan == FairyPlan::Drawn)
            s.outline = from.outline;
        s.walls = from.kind == FairyKind::Cottage ? from.walls : FairyWalls::Stucco;
        s.posts = from.kind == FairyKind::Cottage ? from.posts : true;
        s.chimney = true, s.steps = true, s.turret = from.kind == FairyKind::Cottage && from.turret;
        s.shutters = from.kind == FairyKind::Cottage && from.shutters;
        if (s.plan == FairyPlan::Round)
            s.depth = s.diameter;
        if (s.plan == FairyPlan::Drawn)
            s = withOutline(s, s.outline);
        break;
    }
    FairyOpening door;
    door.door = true;
    door.shape = k == FairyKind::Hill || k == FairyKind::Snail ? FairyShape::Round : FairyShape::Arched;
    door.angle = -90;
    door.width = k == FairyKind::Snail ? 1000 : 900;
    door.height = k == FairyKind::Hill ? 1400 : k == FairyKind::Snail ? 1400 : 1700;
    if (door.shape == FairyShape::Round)
        door.width = door.height = std::min(door.height, 1300.0);
    door.bottom = floorLevel(s);
    FairyOpening window;
    // (A log's well along it from its door, clear of the door's frame: slice 140.)
    window.angle = k == FairyKind::Log ? -35 : k == FairyKind::Cottage ? -50 : -30;
    window.width = window.height = 650;
    window.bottom = k == FairyKind::Hill ? 900 : k == FairyKind::Log ? floorLevel(s) + 600 : k == FairyKind::Cottage ? 1100 : 1200;
    if (k == FairyKind::Cottage)
        window.shape = FairyShape::Crooked, window.width = 800, window.height = 900;
    if (k == FairyKind::Snail) {
        // Its door round, on the biggest turn's side, as big as that turn allows.
        const Geo g = geoOf(s);
        const SnailShape sh = snailShape(g);
        const double zc = 0.65 * 0.55 * g.R + 0.85 * g.R;
        door.width = door.height = std::floor(1.3 * sh.tube() / g.k / 50) * 50;
        door.bottom = sh.doorZ(zc) / g.k - door.height / 2;
        s.openings = {door};
        return s;
    }
    if (k == FairyKind::Boot) {
        // Its door in the side of its leg (slice 139: not the toe), a window up the other side and
        // one at the back.
        door.angle = 0, door.height = 1600, door.width = 800;
        window.angle = 180, window.bottom = 0.62 * s.height;
        FairyOpening other = window;
        other.angle = 90;
        s.openings = {keptIn(s, door), keptIn(s, window), keptIn(s, other)};
        return s;
    }
    s.openings = {keptIn(s, door), keptIn(s, window)};
    return s;
}

void check(const FairyHouseSpec& s)
{
    if (!(s.scale >= 1 && s.scale <= 1000))
        throw std::invalid_argument("The model scale must be between 1:1 and 1:1000.");
    if (!(s.diameter >= 300 && s.diameter <= 100000))
        throw std::invalid_argument("The house must be between 300 mm and 100 m across.");
    if (!(s.height >= 300 && s.height <= 100000))
        throw std::invalid_argument("The house must be between 300 mm and 100 m high (a log: long).");
    if (s.kind == FairyKind::Cottage && s.plan == FairyPlan::Drawn) {
        const Geo g0 = geoOf(s);
        if (const auto bad = outline::problem(s.outline, g0.wall / g0.k))
            throw std::invalid_argument(*bad);
    }
    if (s.kind == FairyKind::Cottage && s.plan != FairyPlan::Round && !(s.depth >= 600 && s.depth <= 100000))
        throw std::invalid_argument("The cottage must be between 600 mm and 100 m deep.");
    if (s.roof != FairyRoof::None && !(s.roofWidth > 0 && s.roofHeight > 0))
        throw std::invalid_argument("The roof needs a width and a height.");
    const Geo g = geoOf(s);
    if (g.R < 3 * g.wall)
        throw std::invalid_argument("The house is too small at this scale to hollow out: make it bigger.");
}

Made make(const FairyHouseSpec& spec, bool quick)
{
    check(spec);
    FairyHouseSpec kept = spec;
    if (kept.roof == FairyRoof::Moss) {  // (from before slice 133: moss is patches on a roof now)
        kept.roof = FairyRoof::Swoop;
        kept.moss = true;
        kept.mossCover = std::max(kept.mossCover, 70.0);
    }
    const FairyHouseSpec& s = kept;
    Made made;
    Bodies bodies{s, geoOf(s), quick};
    const Geo& g = bodies.g;
    if (s.kind == FairyKind::Snail) {
        const SnailBody sb = snailFoot(s, g, quick);
        bodies.foot = sb.foot;
        bodies.snailZc = sb.zc;
        bodies.footTop = sb.footTop;
    }
    MeshSolid house = s.kind == FairyKind::Cottage ? solid(cottageWalls(s, g, quick)) : bodies.at(0.0);
    if (s.kind == FairyKind::Snail)
        house = meshkernel::merged({house, bodies.foot});
    const Extras ex = s.kind == FairyKind::Cottage ? extrasOf(s, g) : Extras{};
    if (s.kind == FairyKind::Cottage) {
        std::vector<MeshSolid> parts{house};
        if (s.turret) {
            // A round tower at its front left, finished as the walls, standing taller.
            const Finish fin(s.walls, g.k, g.sm, ex.ht, 2 * kPi * ex.rt, s.seed + 5);
            const int nz = quick ? 12 : std::max(8, int(ex.ht / std::max(0.5, fin.step() * 1.5)));
            const int around = quick ? 40 : std::clamp(int(2 * kPi * ex.rt / std::max(0.35, fin.step())), 48, 900);
            parts.push_back(solid(lathe::turned(nz + 3, around, [&](int i, double a) -> std::array<double, 2> {
                if (i == 0)
                    return {0.3 * ex.rt, 0.0};
                if (i == nz + 2)
                    return {0.3 * ex.rt, ex.ht};
                const double z = ex.ht * (i - 1) / nz;
                return {ex.rt + (quick ? 0.4 * fin.A : fin.at(a * ex.rt, z)) + 0.25 * fin.A * std::exp(-z / (0.05 * ex.ht)), z};
            }, ex.turret[0], ex.turret[1])));
        }
        if (s.posts) {
            // Rough timber posts at its corners, splaying at their feet, bark up them.
            const double rp = std::max(140.0 * g.k, 2.5 * g.sm);
            for (std::size_t i = 0; i < ex.posts.size(); ++i) {
                const P2 c = ex.posts[i];
                const int furrows = 10 + int(lathe::hash01(std::uint32_t(700 + i), s.seed) * 6);
                parts.push_back(solid(lathe::turned(quick ? 8 : 30, quick ? 16 : 64, [&](int r, double a) -> std::array<double, 2> {
                    const int last = quick ? 7 : 29;
                    if (r == 0)
                        return {0.3 * rp, 0.0};
                    if (r == last)
                        return {0.3 * rp, g.H};
                    const double z = g.H * (r - 1) / (last - 2);
                    const double bark = quick ? 0.0 : 0.12 * rp * std::abs(std::sin(furrows * a / 2 + 0.5 * std::sin(z / rp)));
                    return {rp * (1 + 0.6 * std::exp(-z / (0.08 * g.H))) + bark, std::min(z, g.H)};
                }, c[0], c[1])));
            }
        }
        if (parts.size() > 1)
            house = meshkernel::merged(parts);
    }
    if (s.kind == FairyKind::Teapot) {
        // Its spout (out at +X, curving up) and handle (round at -X).
        std::vector<V3> path;
        std::vector<double> rad;
        for (int i = 0; i <= 14; ++i) {
            const double t = i / 14.0;
            path.push_back({0.72 * g.R + 0.66 * g.R * t, 0.0, 0.33 * g.H + 0.5 * g.H * std::pow(t, 1.6)});
            rad.push_back(std::max(1.5 * g.sm, 0.2 * g.R * (1 - t) + 0.085 * g.R * t));
        }
        const MeshSolid spout = tube(path, rad, quick ? 16 : 40);
        path.clear();
        rad.clear();
        const double cx = -0.93 * g.R, cz = 0.5 * g.H, rh = 0.24 * g.H, hr = std::max(1.5 * g.sm, 0.075 * g.R);
        path.push_back({-0.62 * g.R, 0, cz + rh * std::sin(70 * kPi / 180)});
        for (int i = 0; i <= 20; ++i) {
            const double a = (70 - 140.0 * i / 20) * kPi / 180;
            path.push_back({cx - rh * std::cos(a), 0, cz + rh * std::sin(a)});
        }
        path.push_back({-0.62 * g.R, 0, cz - rh * std::sin(70 * kPi / 180)});
        rad.assign(path.size(), hr);
        house = meshkernel::merged({house, spout, tube(path, rad, quick ? 12 : 28)});
    }
    const MeshSolid inside = bodies.inside();
    if (meshkernel::volume(inside) > 0)
        house = meshkernel::subtracted(house, {inside});

    // Doors and windows: a frame standing proud round each, cut through; a planked door set in,
    // a window's bars across it.
    const double k = g.k, sm = g.sm;
    const double fw = std::max(90.0 * k, 1.5 * sm), proud = std::max(50.0 * k, sm);
    const double inset = std::max(60.0 * k, sm), leaf = std::max(60.0 * k, 2 * sm), bar = std::max(45.0 * k, 1.2 * sm);
    const double far = 4 * std::max({g.R, g.H, 1.0}) + 10;
    std::vector<MeshSolid> frames, holes, fittings;
    std::unique_ptr<Mesh> skinMesh;  // the house's face, for flat doors (made when first needed)
    for (const FairyOpening& raw : s.openings) {
        const FairyOpening o = keptIn(s, raw);
        const double a = o.angle * kPi / 180, w = o.width * k, b = o.bottom * k, h = o.height * k;
        const Place pl = placeOf(s, g, a);
        const auto shape = outlineOf(o.shape, w, b, h);
        const auto grownShape = outlineOf(o.shape, w + 2 * fw, o.door ? b : b - fw, o.door ? h + fw : h + 2 * fw);
        const MeshSolid hole = along(shape, pl, 0.0, far);
        MeshSolid ring = meshkernel::subtracted(along(grownShape, pl, 0.0, far), {along(shape, pl, -1.0, far + 1)});
        ring = meshkernel::intersected({ring, bodies.at(proud)});
        if (meshkernel::volume(inside) > 0)
            ring = meshkernel::subtracted(ring, {inside});
        if (s.kind == FairyKind::Hill || s.kind == FairyKind::Snail) {
            // Stones round a hill's door (a shell's: its lip), with gaps between.
            std::vector<MeshSolid> gaps;
            const int stones = std::max(5, int((w + h) / std::max(4 * sm, 250.0 * k)));
            const double gw = std::max(sm, 20.0 * k);
            const V3 n{std::cos(a), std::sin(a), 0};
            for (int i = 0; i < stones; ++i) {
                // A thin slot out from the opening's middle, at angles round it.
                const double t = kPi * (i + 0.5) / stones - (o.shape == FairyShape::Round ? 0.0 : 0.0);
                const double ang = o.shape == FairyShape::Round ? 2 * t : t;
                const double cu = 0, cv = b + (o.shape == FairyShape::Round ? h / 2 : std::max(h - w / 2, 0.05 * h));
                const double du = std::cos(ang), dv = std::sin(ang), L = w + h;
                // Anticlockwise: its right side out, then back along its left.
                const double nu = -dv * gw / 2, nv = du * gw / 2;
                gaps.push_back(along({{cu - nu, cv - nv}, {cu - nu + L * du, cv - nv + L * dv},
                                       {cu + nu + L * du, cv + nv + L * dv}, {cu + nu, cv + nv}},
                                      pl, 0.0, far));
                (void)n;
            }
            if (!gaps.empty())
                ring = meshkernel::subtracted(ring, {meshkernel::merged(gaps)});
        }
        if (o.door) {
            // A flat door (slice 139): set into the wall, its face at the wall's deepest point over
            // it and the wall cut back flat round it; or standing proud at its farthest point, the
            // wall built out flat behind it. Its frame flat round it.
            if (!skinMesh)
                skinMesh = std::make_unique<Mesh>(meshOf(bodies.at(0)));
            const auto depth = faceDepths(*skinMesh, pl, grownShape, far);
            const double lo = depth ? depth->first : 1.5 * g.wall + 2, hi = depth ? depth->second : 1.5 * g.wall + 2;
            const double P = o.proud ? hi + proud : lo - inset;  // the door's face
            const double fd = proud;                              // its frame out past its face
            // (Set in, the wall's carried in round it to its frame: see below.)
            const double back = P - leaf;
            MeshSolid surround = meshkernel::subtracted(along(grownShape, pl, back, P + fd), {along(shape, pl, back - 1, P + fd + 1)});
            if (s.kind == FairyKind::Hill || s.kind == FairyKind::Snail) {
                std::vector<MeshSolid> gaps;
                const int stones = std::max(5, int((w + h) / std::max(4 * sm, 250.0 * k)));
                const double gw = std::max(sm, 20.0 * k);
                for (int i = 0; i < stones; ++i) {
                    const double t = kPi * (i + 0.5) / stones, ang = o.shape == FairyShape::Round ? 2 * t : t;
                    const double cv = b + (o.shape == FairyShape::Round ? h / 2 : std::max(h - w / 2, 0.05 * h));
                    const double du = std::cos(ang), dv = std::sin(ang), L = w + h, nu = -dv * gw / 2, nv = du * gw / 2;
                    gaps.push_back(along({{-nu, cv - nv}, {-nu + L * du, cv - nv + L * dv}, {nu + L * du, cv + nv + L * dv}, {nu, cv + nv}},
                                         pl, P - 0.45 * leaf, far));
                }
                surround = meshkernel::subtracted(surround, {meshkernel::merged(gaps)});
            }
            if (o.proud) {
                // Built out flat behind it, the way in left open behind the door.
                MeshSolid fill = along(grownShape, pl, lo - 0.5 * g.wall, P - leaf + 0.01);
                if (meshkernel::volume(inside) > 0)
                    fill = meshkernel::subtracted(fill, {inside});
                frames.push_back(fill);
                holes.push_back(along(shape, pl, 0.0, P - leaf + 0.02));
            } else {
                // Its face can be well inside the wall where the wall curves away round it (a pumpkin's
                // door, its face set back to where the wall curves in under it, is inside the hollow
                // half way up). So the wall's carried in, a frame's width thick round the reveal, from
                // the house's face to the door, the door set into wall all round (slice 140).
                const double bt = std::max(0.0, b - fw);
                MeshSolid jamb = meshkernel::subtracted(along(outlineOf(o.shape, w + 4 * fw, bt, b + h + 2 * fw - bt), pl, P - leaf, far),
                                                        {along(grownShape, pl, P - leaf - 1, far + 1)});
                frames.push_back(meshkernel::intersected({jamb, bodies.at(0)}));
                // Cut back flat to the door's face round it, and through behind.
                // (only out past the wall's farthest point there, not on through whatever's beyond)
                holes.push_back(along(grownShape, pl, P - leaf, hi + 2 * proud + 1));
                holes.push_back(along(shape, pl, 0.0, hi + 2 * proud + 1));
            }
            MeshSolid door = along(shape, pl, P - leaf, P);
            std::vector<MeshSolid> grooves;
            const double pw = std::max(180.0 * k, 4 * sm), gw = std::max(15.0 * k, sm);
            for (double u = -w / 2 + pw; u < w / 2 - pw / 3; u += pw)
                grooves.push_back(along({{u - gw / 2, b - 1}, {u + gw / 2, b - 1}, {u + gw / 2, b + h + 1}, {u - gw / 2, b + h + 1}},
                                        pl, P - 0.45 * leaf, P + 1));
            if (!grooves.empty())
                door = meshkernel::subtracted(door, {meshkernel::merged(grooves)});
            const double kr = std::max(0.06 * w, 1.2 * sm);
            std::vector<std::array<double, 2>> knob;
            for (int i = 0; i < 12; ++i)
                knob.push_back({0.3 * w + kr * std::cos(2 * kPi * i / 12), b + 0.45 * h + kr * std::sin(2 * kPi * i / 12)});
            fittings.push_back(meshkernel::merged({door, surround, along(knob, pl, P - 0.5 * leaf, P + std::max(2 * kr, 2 * sm))}));
            continue;
        }
        frames.push_back(ring);
        holes.push_back(hole);
        const MeshSolid shell = [&](double d0, double d1) {
            return meshkernel::subtracted(bodies.at(d0), {bodies.at(d1)});
        }(-inset, -inset - (o.door ? leaf : bar));
        if (o.door) {
            MeshSolid door = meshkernel::intersected({along(shape, pl, 0.0, far), shell});
            // Planks: grooves up it.
            std::vector<MeshSolid> grooves;
            const double pw = std::max(180.0 * k, 4 * sm), gw = std::max(15.0 * k, sm);
            for (double u = -w / 2 + pw; u < w / 2 - pw / 3; u += pw)
                grooves.push_back(along({{u - gw / 2, b - 1}, {u + gw / 2, b - 1}, {u + gw / 2, b + h + 1}, {u - gw / 2, b + h + 1}},
                                         pl, 0.0, far));
            if (!grooves.empty())
                door = meshkernel::subtracted(
                    door, {meshkernel::intersected({meshkernel::merged(grooves),
                                                    meshkernel::subtracted(bodies.at(-inset + 0.01), {bodies.at(-inset - 0.45 * leaf)})})});
            // A knob.
            const double kr = std::max(0.06 * w, 1.2 * sm);
            std::vector<std::array<double, 2>> knob;
            for (int i = 0; i < 12; ++i)
                knob.push_back({0.3 * w + kr * std::cos(2 * kPi * i / 12), b + 0.45 * h + kr * std::sin(2 * kPi * i / 12)});
            door = meshkernel::merged(
                {door, meshkernel::intersected({along(knob, pl, 0.0, far),
                                                meshkernel::subtracted(bodies.at(-inset + std::max(2 * kr, 2 * sm)), {bodies.at(-inset - 0.5 * leaf)})})});
            fittings.push_back(door);
        } else if (o.bars) {
            const double cv = b + h / 2;
            const MeshSolid bars = meshkernel::merged({along({{-bar / 2, b - 1}, {bar / 2, b - 1}, {bar / 2, b + h + 1}, {-bar / 2, b + h + 1}}, pl, 0.0, far),
                                                       along({{-w, cv - bar / 2}, {w, cv - bar / 2}, {w, cv + bar / 2}, {-w, cv + bar / 2}}, pl, 0.0, far)});
            fittings.push_back(meshkernel::intersected({bars, along(shape, pl, 0.0, far), shell}));
        }
        if (!o.door && s.shutters && s.kind == FairyKind::Cottage) {
            // Shutters either side (planked), standing a little proud; a window box under it.
            const double sw2 = 0.5 * w, st = std::max(50.0 * k, 1.2 * sm), gap = fw + 0.3;
            const double bottom = b + 0.05 * h, topV = b + 0.95 * h;
            const MeshSolid face = meshkernel::subtracted(bodies.at(proud + st), {bodies.at(-g.wall * 0.5)});
            for (double side : {-1.0, 1.0}) {
                const double u0 = side < 0 ? -w / 2 - gap - sw2 : w / 2 + gap, u1 = u0 + sw2;
                MeshSolid sh = meshkernel::intersected({along({{u0, bottom}, {u1, bottom}, {u1, topV}, {u0, topV}}, pl, 0.0, far), face});
                const double gw = std::max(15.0 * k, sm);
                std::vector<MeshSolid> boards;
                for (double u = u0 + sw2 / 3; u < u1 - 1e-6; u += sw2 / 3)
                    boards.push_back(along({{u - gw / 2, bottom - 1}, {u + gw / 2, bottom - 1}, {u + gw / 2, topV + 1}, {u - gw / 2, topV + 1}}, pl, 0.0, far));
                sh = meshkernel::subtracted(sh, {meshkernel::intersected({meshkernel::merged(boards),
                                                                          meshkernel::subtracted(bodies.at(proud + st + 0.01), {bodies.at(proud + st * 0.4)})})});
                fittings.push_back(sh);
            }
            const double bd = std::max(0.25 * w, 4 * sm), bh2 = std::max(0.22 * h, 4 * sm), bu = w / 2 + fw;
            const double bv1 = b - fw - 0.2, bv0 = bv1 - bh2;
            if (bv0 > 0.5) {
                const MeshSolid boxSolid = meshkernel::intersected(
                    {along({{-bu, bv0}, {bu, bv0}, {bu, bv1}, {-bu, bv1}}, pl, 0.0, far),
                     meshkernel::subtracted(bodies.at(bd), {bodies.at(-g.wall * 0.5)})});
                fittings.push_back(boxSolid);
                // Flowers: knobs along its top.
                if (!quick) {
                    const double out = 1.5 * g.wall + 2 + cottageMost(s, g) + bd * 0.5;
                    const V3 base{pl.o[0] + pl.n[0] * out, pl.o[1] + pl.n[1] * out, bv1};
                    const double fr = std::max(1.2 * sm, 0.07 * w);
                    for (double u = -bu + fr; u <= bu - fr + 1e-6; u += 1.7 * fr) {
                        const double x = base[0] + pl.t[0] * u, y = base[1] + pl.t[1] * u;
                        fittings.push_back(solid(lathe::turned(6, 16, [&](int i, double) -> std::array<double, 2> {
                            const double phi = -kPi / 2 + kPi * (i + 0.5) / 6;
                            return {fr * std::cos(phi), bv1 + fr * 0.6 + fr * std::sin(phi)};
                        }, x, y)));
                    }
                }
            }
        }
    }
    if (!frames.empty())
        house = meshkernel::merged({house, meshkernel::merged(frames)});
    if (!holes.empty())
        house = meshkernel::subtracted(house, {meshkernel::merged(holes)});
    if (!fittings.empty())
        house = meshkernel::merged({house, meshkernel::merged(fittings)});

    if (s.kind == FairyKind::Boot) {
        // Laces crossing up the front of its leg, through eyelets.
        const BootShape bs = bootShape(g);
        const Place pl = placeOf(s, g, -kPi / 2);
        const double z0 = 1.1 * bs.hf, z1 = 0.85 * g.H, xs = 0.25 * g.R, lw = std::max(1.2 * sm, 0.065 * g.R);
        const int crosses = 4;
        const double dz = (z1 - z0) / crosses;
        const auto strip = [&](P2 a, P2 b) {
            const double dx = b[0] - a[0], dy = b[1] - a[1], l = std::hypot(dx, dy);
            const double nx = -dy / l * lw / 2, ny = dx / l * lw / 2;
            return along({{a[0] - nx, a[1] - ny}, {b[0] - nx, b[1] - ny}, {b[0] + nx, b[1] + ny}, {a[0] + nx, a[1] + ny}}, pl, 0.0, far);
        };
        std::vector<MeshSolid> laces, eyes;
        for (int c = 0; c < crosses; ++c) {
            const double v0 = z0 + c * dz, v1 = v0 + dz;
            laces.push_back(strip({-xs, v0}, {xs, v1}));
            laces.push_back(strip({xs, v0}, {-xs, v1}));
        }
        const double er = std::max(1.2 * sm, 0.05 * g.R);
        for (int c = 0; c <= crosses; ++c)
            for (double side : {-1.0, 1.0}) {
                std::vector<std::array<double, 2>> ring;
                for (int i = 0; i < 14; ++i)
                    ring.push_back({side * xs + er * std::cos(2 * kPi * i / 14), z0 + c * dz + er * std::sin(2 * kPi * i / 14)});
                eyes.push_back(along(ring, pl, 0.0, far));
            }
        const MeshSolid skin = meshkernel::subtracted(bodies.at(proud), {bodies.at(-0.4)});
        house = meshkernel::merged({house, meshkernel::intersected({meshkernel::merged(laces), skin}),
                                    meshkernel::intersected({meshkernel::merged(eyes), meshkernel::subtracted(bodies.at(1.6 * proud), {bodies.at(-0.4)})})});
    }

    // A chimney on any kind but a cottage (its own, below) or a snail (slice 136): stone or a pipe,
    // half in the wall, up past the roof.
    P2 chimneyAtXY{};
    double chimneyClear = 0;
    if (s.chimney && s.kind != FairyKind::Cottage && s.kind != FairyKind::Snail) {
        const double cw = std::max(450.0 * k, 6 * sm), top = wallTop(s, g);
        const bool roofed = s.roof != FairyRoof::None && !fairy::roofsFor(s.kind).empty() && fairy::roofsFor(s.kind)[0] != FairyRoof::None;
        double z0 = 0.35 * top, z1 = top + (roofed ? 0.85 * s.roofHeight * k : 0.0) + 0.15 * top;
        double a = (s.kind == FairyKind::Teapot ? 75.0 : 35.0) * kPi / 180, r = g.R;
        if (s.kind == FairyKind::Log) {
            chimneyAtXY = {0.25 * g.H, 0.12 * g.R};
            z0 = 0.8 * g.R;
            z1 = 0.8 * g.R + 1.7 * g.R;
        } else if (s.kind == FairyKind::Hill) {
            chimneyAtXY = {0.3 * g.R, 0.25 * g.R};
            z0 = 0.15 * g.H;
            z1 = 1.3 * g.H;
        } else {
            if (s.kind == FairyKind::Teapot)
                r = teapotR(g, 0.6 * top);
            else if (s.kind == FairyKind::Acorn)
                r = acornR(g, 0.6 * top);
            else if (s.kind == FairyKind::Pumpkin)
                r = pumpkinR(g, 0.6 * top);
            else if (s.kind == FairyKind::Boot)
                a = 135.0 * kPi / 180;
            chimneyAtXY = {r * std::cos(a), r * std::sin(a)};
        }
        house = meshkernel::merged({house, chimneyAt(s, g, chimneyAtXY, cw, z0, z1, quick)});
        chimneyClear = 0.75 * cw + 0.06 * cw * 8 + lipGap + 0.2;
    }

    // A cottage's chimney, steps and roof.
    if (s.kind == FairyKind::Cottage) {
        const double rise = s.roofHeight * k, o = s.overhang * k;
        // (Only the mossy mound comes down over the walls' tops; its sides are steep enough to stay whole.)
        const double droop = s.roof == FairyRoof::Moss && s.plan != FairyPlan::Round ? 0.28 * g.H : 0.0;
        std::vector<MeshSolid> extra;
        if (s.chimney)
            extra.push_back(chimneyOf(s, g, ex, g.H + 0.8 * rise + 0.15 * g.H, quick));
        // Curved stone steps up to its first door, wider at the foot.
        if (s.steps)
            for (const FairyOpening& raw : s.openings) {
                if (!raw.door)
                    continue;
                const FairyOpening d = keptIn(s, raw);
                const Place pl = placeOf(s, g, d.angle * kPi / 180);
                const V3 at{pl.o[0] + pl.n[0] * (1.5 * g.wall + 2), pl.o[1] + pl.n[1] * (1.5 * g.wall + 2), 0};
                const double sh = d.bottom * k / 2, tread = std::max(250.0 * k, 5 * sm);
                for (int i = 0; i < 2; ++i) {
                    const double r = 0.5 * d.width * k + fw + (1 - i) * tread + 0.4 * tread;
                    std::vector<std::array<double, 2>> p;
                    for (int j = 0; j <= 24; ++j) {  // in front, a half round
                        const double t = kPi * j / 24;
                        p.push_back({at[0] + pl.t[0] * r * std::cos(t) + pl.n[0] * r * 0.75 * std::sin(t),
                                     at[1] + pl.t[1] * r * std::cos(t) + pl.n[1] * r * 0.75 * std::sin(t)});
                    }
                    p.push_back({at[0] - pl.t[0] * r - pl.n[0] * g.wall, at[1] - pl.t[1] * r - pl.n[1] * g.wall});
                    p.push_back({at[0] + pl.t[0] * r - pl.n[0] * g.wall, at[1] + pl.t[1] * r - pl.n[1] * g.wall});
                    double area = 0;
                    for (std::size_t q = 0; q < p.size(); ++q)
                        area += p[q][0] * p[(q + 1) % p.size()][1] - p[(q + 1) % p.size()][0] * p[q][1];
                    if (area < 0)
                        std::reverse(p.begin(), p.end());
                    extra.push_back(planPrism(p, 0.0, (i + 1) * sh));
                }
                break;
            }
        if (!extra.empty())
            house = meshkernel::merged({house, meshkernel::merged(extra)});

        // The roof: over each part of its plan; the walls cut out from under its drooping eaves.
        std::vector<MeshSolid> roofs;
        const double W = 2 * g.R, D = s.depth * k;
        if (s.plan == FairyPlan::Round) {
            const double Rr = g.R + o;
            Mesh m;
            if (s.roof == FairyRoof::Thatch)
                m = thatch::cone(0, 0, g.H, Rr, rise, true, k, sm, s.seed, quick);
            else if (s.roof == FairyRoof::Moss)
                m = lathe::turned(quick ? 14 : 48, quick ? 48 : 200, [&](int i, double a) -> std::array<double, 2> {
                    const int last = quick ? 13 : 47;
                    if (i == 0)
                        return {0.3 * Rr, g.H};
                    const double phi = kPi / 2 * (i - 1) / (last - 1) * 0.98;
                    const double lump = 0.05 * rise * std::sin(5 * a + 3 * phi) + (quick ? 0.0 : 0.5 * sm * std::sin(41 * a + 23 * phi));
                    return {(Rr + lump) * std::cos(phi), g.H + (rise + lump) * std::sin(phi)};
                });
            else
                m = thatch::shingleCone(0, 0, g.H, Rr, rise, true, k, sm, s.seed, quick);
            roofs.push_back(solid(m));
        } else if (s.plan == FairyPlan::Drawn) {
            // A drawn plan (slice 138): every face of its style rising from its own eave, meeting
            // in hips and valleys.
            const std::vector<P2> eaves = offsetPlan(planOf(s, g), o);
            const double peak = std::max(outline::inradius(eaves), 1.0);
            const double te = std::max(thatch::thickness(k, sm), std::max(200.0 * k, 3 * sm));
            const double ceiling = g.H + 1.4 * rise + 3 * te + 5;
            if (s.roof == FairyRoof::Thatch) {
                const double t = rise / peak;
                roofs.push_back(outline::styledRoof(eaves, g.H, ceiling, thatch::cell(k, sm, quick),
                                                    [&](std::size_t, double d, double along, double) {
                                                        return thatch::surface(d, along, t, k, sm, s.seed, quick);
                                                    }));
            } else {
                const double cell = quick ? 2.0 : std::max(0.4, std::min(std::max(260.0 * k, 4.5 * sm), std::max(250.0 * k, 4 * sm)) / 4);
                // (Never thinner than its eave: a wavy roof's dips stay roof; its waves along a side at
                // least as long as the roof is deep, so a short or curved side isn't rippled.)
                const double least = 0.6 * std::max(200.0 * k, 3 * sm);
                roofs.push_back(outline::styledRoof(eaves, g.H, ceiling, cell, [&](std::size_t, double d, double along, double half) {
                    return std::max(least, cottageStyle(s, g, std::min(d, peak), peak, along, std::max(half, peak), rise, 0.0, quick) - g.H);
                }));
            }
        } else {
            const auto part = [&](double cx, double cy, double X, double Y, bool alongX, double r) {
                if (s.roof == FairyRoof::Thatch) {
                    const double half = alongX ? Y : X;
                    const Mesh m = thatch::roof(cx, cy, X, Y, g.H, r / half, alongX, true, k, sm, s.seed, quick);
                    roofs.push_back(solid(m));
                } else {
                    roofs.push_back(solid(cottageRoofPart(s, g, cx, cy, X, Y, r, alongX, droop, quick)));
                }
            };
            const bool alongX = W >= D;
            part(0, 0, W / 2 + o, D / 2 + o, alongX, rise);
            if (s.plan == FairyPlan::L) {
                const double ww = 0.45 * W, wd = 0.5 * D, y0 = -D / 2 - wd - o, y1 = 0.0;
                const double X = ww / 2 + o, slope = rise / (alongX ? D / 2 + o : W / 2 + o);
                part(W / 2 - ww / 2, (y0 + y1) / 2, X, (y1 - y0) / 2, false, slope * X);
            }
        }
        MeshSolid roof = roofs.size() == 1 ? roofs[0] : meshkernel::merged(roofs);
        std::vector<MeshSolid> clear;
        if (droop > 0) {
            // Clear of the walls and all that stands out of them under its eaves (frames, shutters,
            // window boxes, posts), with a little room.
            clear.push_back(planPrism(offsetPlan(planOf(s, g), cottageMost(s, g) + proud + 0.3), g.H - droop - 1, g.H));
            clear.push_back(meshkernel::intersected({house, box({-1e4, -1e4, g.H - droop - 2}, {1e4, 1e4, g.H})}));
            if (s.posts) {
                const double rp = std::max(140.0 * g.k, 2.5 * g.sm) * 1.25 + 0.3;
                for (const P2& c : ex.posts)
                    clear.push_back(box({c[0] - rp, c[1] - rp, g.H - droop - 2}, {c[0] + rp, c[1] + rp, g.H + 0.01}));
            }
        }
        if (s.chimney) {
            const double c = 0.65 * ex.cw + 0.03 * ex.cw * 12 + 0.4;
            clear.push_back(box({ex.chimney[0] - c, ex.chimney[1] - c, g.H - droop - 2}, {ex.chimney[0] + c, ex.chimney[1] + c, g.H + rise * 3 + g.H}));
        }
        if (s.turret)
            clear.push_back(solid(lathe::turned(4, 64, [&](int i, double) -> std::array<double, 2> {
                static const double rs[] = {0.3, 1, 1, 0.3};
                return {(ex.rt + cottageMost(s, g) + 0.3) * rs[i], i < 2 ? g.H - droop - 2 : ex.ht + 1};
            }, ex.turret[0], ex.turret[1])));
        if (!clear.empty())
            roof = meshkernel::subtracted(roof, {meshkernel::merged(clear)});
        // The turret's own pointed roof, part of it.
        if (s.turret) {
            const double tr = ex.rt + 0.6 * o, trise = std::max(2.4 * ex.rt, 0.6 * rise);
            const Mesh tm = s.roof == FairyRoof::Thatch ? thatch::cone(ex.turret[0], ex.turret[1], ex.ht, tr, trise, true, k, sm, s.seed, quick)
                                                       : thatch::shingleCone(ex.turret[0], ex.turret[1], ex.ht, tr, trise, true, k, sm, s.seed, quick);
            house = meshkernel::merged({house, solid(tm)});
        }
        // A lip under it, just inside the walls' top, so it sits on firmly (slice 135); clear of the
        // chimney, where it stands inside.
        if (s.roofSeparate) {
            const std::vector<P2> plan = planOf(s, g);
            const double ld = lipDepth(g);
            MeshSolid lip = meshkernel::subtracted(planPrism(offsetPlan(plan, -g.wall - lipGap), g.H - ld, g.H + 0.05),
                                                   {planPrism(offsetPlan(plan, -g.wall - lipGap - lipThick(sm)), g.H - ld - 1, g.H + 1)});
            if (s.chimney) {
                const double c = 0.6 * ex.cw + 0.03 * ex.cw * 12 + lipGap;
                lip = meshkernel::subtracted(lip, {box({ex.chimney[0] - c, ex.chimney[1] - c, g.H - ld - 2}, {ex.chimney[0] + c, ex.chimney[1] + c, g.H + 2})});
            }
            roof = meshkernel::merged({roof, lip});
        }
        if (s.roofSeparate)
            made.pieces.push_back({"roof", meshOf(roof)});
        else
            house = meshkernel::merged({house, roof});
        if (s.moss)
            made.pieces.push_back({"moss", mossOn(roof, s.mossCover, k, sm, s.seed, quick)});
    }


    // A log's ends: rings of growth, engraved.
    const double gd = std::max(sm, 25.0 * k), gw = std::max(sm, 20.0 * k);
    if (!quick && s.kind == FairyKind::Log) {
        std::vector<MeshSolid> rings;
        const double lift = 0.8 * g.R, L = g.H;
        for (double end : {-1.0, 1.0})
            for (double f : {0.25, 0.5, 0.75}) {
                const double r = f * g.R;
                std::vector<std::array<double, 2>> outer, inner;
                for (int i = 0; i < 64; ++i) {
                    const double t = 2 * kPi * i / 64;
                    outer.push_back({(r + gw / 2) * std::cos(t), lift + (r + gw / 2) * std::sin(t)});
                    inner.push_back({(r - gw / 2) * std::cos(t), lift + (r - gw / 2) * std::sin(t)});
                }
                // On the end face: u along Y, v up; run in from the end.
                // u x v must run the way it's cut (into the log).
                const V3 u{0, -end, 0};
                const MeshSolid o = prism(outer, {end * (L / 2 + 1), 0, 0}, {-end * (gd + 1), 0, 0}, u, {0, 0, 1});
                const MeshSolid in = prism(inner, {end * (L / 2 + 2), 0, 0}, {-end * (gd + 3), 0, 0}, u, {0, 0, 1});
                rings.push_back(meshkernel::subtracted(o, {in}));
            }
        house = meshkernel::subtracted(house, {meshkernel::merged(rings)});
    }

    // The roof.
    const bool lidded = s.kind == FairyKind::Stump || s.kind == FairyKind::Toadstool || s.kind == FairyKind::Teapot ||
                        s.kind == FairyKind::Boot || s.kind == FairyKind::Pumpkin || s.kind == FairyKind::Acorn;
    if (s.roof != FairyRoof::None && lidded) {
        const double Rr = s.roofWidth * k / 2, Hr = s.roofHeight * k, top = wallTop(s, g);
        Mesh roof;
        switch (s.roof) {
        case FairyRoof::Thatch: roof = thatch::cone(0, 0, top, Rr, Hr, true, k, sm, s.seed, quick); break;
        case FairyRoof::Shingles: roof = thatch::shingleCone(0, 0, top, Rr, Hr, true, k, sm, s.seed, quick); break;
        case FairyRoof::Cap: roof = capMesh(s, Rr, Hr, top, std::min(1.05 * g.R, Rr * 0.9), sm, s.spots, quick); break;
        case FairyRoof::Flat: {
            // A flat lid as wide as the stump's top, its edge rounded, rings of growth engraved on it.
            const double tl = std::max({2.0, 0.035 * g.H, 3 * sm}), rl = g.R * 1.01 + std::max(0.035 * g.R, 1.2 * sm) * 0.5;
            const double round = 0.35 * tl;
            MeshSolid lid = solid(lathe::turned(8, quick ? 48 : 160, [&](int i, double) -> std::array<double, 2> {
                if (i == 0)
                    return {0.3 * rl, top};
                if (i == 7)
                    return {0.3 * rl, top + tl};
                const double a = -kPi / 2 + kPi * (i - 1) / 5;  // its edge, rounded over
                return {rl - round + round * std::cos(a), top + tl / 2 + (tl / 2) * std::sin(a)};
            }));
            if (!quick) {
                std::vector<MeshSolid> rings;
                for (double f : {0.15, 0.3, 0.45, 0.6, 0.75, 0.88}) {
                    const double r = f * rl;
                    rings.push_back(meshkernel::subtracted(solid(lathe::turned(4, 96, [&](int i, double) -> std::array<double, 2> {
                        static const double rs[] = {0.3, 1, 1, 0.3};
                        return {(r + gw / 2) * rs[i], i < 2 ? top + tl - gd : top + tl + 5};
                    })), {solid(lathe::turned(4, 96, [&](int i, double) -> std::array<double, 2> {
                        static const double rs[] = {0.3, 1, 1, 0.3};
                        return {(r - gw / 2) * rs[i], i < 2 ? top + tl - gd - 1 : top + tl + 6};
                    }))}));
                }
                lid = meshkernel::subtracted(lid, {meshkernel::merged(rings)});
            }
            roof = meshOf(lid);
            break;
        }
        case FairyRoof::Leaves: roof = thatch::leafCone(0, 0, top, Rr, Hr, k, sm, s.seed, quick); break;
        case FairyRoof::PotLid: {
            // A teapot's lid: a rim over its neck, a dome, a knob on top.
            const double rl = 0.55 * g.R + 0.06 * g.R, t = std::max(1.5, 2 * sm), hd = 0.17 * g.H;
            const double kr = std::max(0.08 * g.R, 2 * sm);
            std::vector<MeshSolid> parts{solid(lathe::turned(20, quick ? 48 : 128, [&](int i, double) -> std::array<double, 2> {
                if (i == 0)
                    return {0.3 * rl, top};
                if (i == 1)
                    return {rl, top};
                const double phi = kPi / 2 * (i - 2) / 17.0 * 0.97;
                return {rl * std::cos(phi), top + t + hd * std::sin(phi)};
            }))};
            parts.push_back(solid(lathe::turned(quick ? 6 : 14, quick ? 16 : 32, [&](int i, double) -> std::array<double, 2> {
                const double phi = -kPi / 2 + kPi * (i + 0.5) / (quick ? 6 : 14);
                return {kr * std::cos(phi), top + t + hd + 0.5 * kr + kr * std::sin(phi)};
            })));
            roof = meshOf(meshkernel::merged(parts));
            break;
        }
        case FairyRoof::PumpkinTop: {
            // Its own top, cut off level, its stalk curling up from it.
            MeshSolid lid = meshkernel::trimmed(solid(pumpkinMesh(s, g, 0.0, quick, true)), {0, 0, top}, {0, 0, 1});
            std::vector<V3> path;
            std::vector<double> rad;
            for (int i = 0; i <= 12; ++i) {
                const double t = i / 12.0;
                path.push_back({0.14 * g.R * t * t, 0.04 * g.R * t, 0.93 * g.H + 0.22 * g.H * t});
                rad.push_back(std::max(1.5 * sm, (0.08 - 0.025 * t) * g.R));
            }
            roof = meshOf(meshkernel::merged({lid, tube(path, rad, quick ? 12 : 28)}));
            break;
        }
        case FairyRoof::AcornCap: {
            // A scaly cup on the acorn, its rim reaching over and down a little, a stalk on top.
            const double seat = acornR(g, top), Rc = 1.12 * seat, skirt = 0.08 * g.H, ch = 0.3 * g.H;
            const int rows = 7, M = std::max(12, int(2 * kPi * Rc / std::max(5 * sm, 0.14 * Rc)));
            const double A = std::max(1.2 * sm, 0.04 * Rc);
            const int dome = quick ? 14 : 70;
            MeshSolid cup = solid(lathe::turned(3 + dome, quick ? 48 : std::clamp(M * 10, 96, 600), [&](int i, double a) -> std::array<double, 2> {
                if (i == 0)
                    return {0.3 * seat, top};
                if (i == 1)
                    return {seat, top};
                if (i == 2)
                    return {Rc, top - skirt};
                const double phi = kPi / 2 * (i - 3) / (dome - 1) * 0.98;
                double d = 0;
                if (!quick) {
                    const double u = phi / (kPi / 2) * rows;
                    const int row = int(std::floor(u));
                    const double f = u - row, across = a / (2 * kPi) * M + (row % 2 ? 0.5 : 0.0);
                    const double da = across - std::floor(across) - 0.5;
                    d = A * std::pow(1 - f, 0.7) * std::max(0.0, 1 - 4 * da * da);
                }
                return {(Rc + d) * std::cos(phi), top - skirt + (ch + skirt) * std::sin(phi) + d * std::sin(phi)};
            }));
            std::vector<V3> path;
            std::vector<double> rad;
            for (int i = 0; i <= 10; ++i) {
                const double t = i / 10.0;
                path.push_back({0.08 * g.R * t * t, 0.0, top + ch - 0.5 + 0.18 * g.H * t});
                rad.push_back(std::max(1.5 * sm, 0.06 * g.R));
            }
            roof = meshOf(meshkernel::merged({cup, tube(path, rad, quick ? 12 : 24)}));
            break;
        }
        default: break;
        }
        // A lip under it, just inside the walls' top, so it sits on firmly (slice 135).
        if (s.roofSeparate) {
            const double ri = topInner(s, g) - lipGap, lt = std::min(lipThick(sm), 0.5 * ri), ld = lipDepth(g);
            const auto cylinder = [&](double r, double z0, double z1) {
                return solid(lathe::turned(4, quick ? 48 : 128, [&](int i, double) -> std::array<double, 2> {
                    static const double rs[] = {0.3, 1, 1, 0.3};
                    return {r * rs[i], i < 2 ? z0 : z1};
                }));
            };
            roof = meshOf(meshkernel::merged(
                {solid(roof), meshkernel::subtracted(cylinder(ri, top - ld, top + 0.05), {cylinder(ri - lt, top - ld - 1, top + 1)})}));
        }
        if (chimneyClear > 0)  // round the chimney
            roof = meshOf(meshkernel::subtracted(solid(roof), {solid(lathe::turned(4, 32, [&](int i, double) -> std::array<double, 2> {
                static const double rs[] = {0.3, 1, 1, 0.3};
                return {chimneyClear * rs[i], i < 2 ? top - lipDepth(g) - 2 : top + 10 * g.H};
            }, chimneyAtXY[0], chimneyAtXY[1]))}));
        if (s.roofSeparate)
            made.pieces.push_back({"roof", roof});
        else
            house = meshkernel::merged({house, solid(roof)});
        if (s.moss)
            made.pieces.push_back({"moss", mossOn(solid(roof), s.mossCover, k, sm, s.seed, quick)});
    }
    // Ivy up its walls, its own piece (slice 136).
    if (s.ivy) {
        const Mesh ivy = ivyOn(s, g, house, quick);
        if (!ivy.indices.empty())
            made.pieces.push_back({"ivy", ivy});
    }
    if (!s.openings.empty()) {
        // (Cutting doors and the rest through curved walls can leave specks of nothing: dropped.)
        const std::vector<MeshSolid> bits = meshkernel::pieces(house);
        if (bits.size() > 1) {
            std::vector<MeshSolid> kept;
            for (const MeshSolid& b : bits)
                if (std::abs(meshkernel::volume(b)) > 1e-3)
                    kept.push_back(b);
            if (!kept.empty() && kept.size() < bits.size())
                house = kept.size() == 1 ? kept[0] : meshkernel::together(kept);
        }
    }
    made.house = meshOf(house);
    return made;
}

std::optional<Spot> spotAt(const FairyHouseSpec& s, const Mesh& made, const std::array<double, 3>& o,
                           const std::array<double, 3>& d)
{
    double best = 1e300;
    V3 hit{};
    for (std::size_t i = 0; i + 2 < made.indices.size(); i += 3) {
        V3 p[3];
        for (int c = 0; c < 3; ++c)
            for (int q = 0; q < 3; ++q)
                p[c][std::size_t(q)] = made.positions[3 * made.indices[i + std::size_t(c)] + std::size_t(q)];
        const V3 e1{p[1][0] - p[0][0], p[1][1] - p[0][1], p[1][2] - p[0][2]}, e2{p[2][0] - p[0][0], p[2][1] - p[0][1], p[2][2] - p[0][2]};
        const V3 pv{d[1] * e2[2] - d[2] * e2[1], d[2] * e2[0] - d[0] * e2[2], d[0] * e2[1] - d[1] * e2[0]};
        const double det = e1[0] * pv[0] + e1[1] * pv[1] + e1[2] * pv[2];
        if (std::abs(det) < 1e-12)
            continue;
        const double inv = 1 / det;
        const V3 tv{o[0] - p[0][0], o[1] - p[0][1], o[2] - p[0][2]};
        const double u = (tv[0] * pv[0] + tv[1] * pv[1] + tv[2] * pv[2]) * inv;
        if (u < 0 || u > 1)
            continue;
        const V3 qv{tv[1] * e1[2] - tv[2] * e1[1], tv[2] * e1[0] - tv[0] * e1[2], tv[0] * e1[1] - tv[1] * e1[0]};
        const double v = (d[0] * qv[0] + d[1] * qv[1] + d[2] * qv[2]) * inv;
        if (v < 0 || u + v > 1)
            continue;
        const double t = (e2[0] * qv[0] + e2[1] * qv[1] + e2[2] * qv[2]) * inv;
        if (t > 1e-6 && t < best) {
            best = t;
            hit = {o[0] + d[0] * t, o[1] + d[1] * t, o[2] + d[2] * t};
        }
    }
    if (best >= 1e299)
        return std::nullopt;
    return Spot{std::atan2(hit[1], hit[0]) * 180 / kPi, hit[2] * s.scale};
}

FairyOpening openingAt(const FairyHouseSpec& s, bool door, const Spot& spot)
{
    FairyOpening o;
    o.door = door;
    o.angle = spot.angle;
    if (door) {
        o.shape = s.kind == FairyKind::Hill || s.kind == FairyKind::Snail ? FairyShape::Round : FairyShape::Arched;
        o.width = 900;
        o.height = s.kind == FairyKind::Hill ? 1300 : s.kind == FairyKind::Snail ? 800 : 1700;
        if (o.shape == FairyShape::Round)
            o.width = o.height;
        o.bottom = s.kind == FairyKind::Snail ? spot.up - o.height / 2 : floorLevel(s);
    } else {
        o.width = o.height = 650;
        o.bottom = spot.up - o.height / 2;
    }
    return keptIn(s, o);
}

std::optional<std::size_t> pickedOpening(const FairyHouseSpec& s, const Spot& spot)
{
    const double R = s.diameter / 2;
    const Geo g = geoOf(s);
    // How far apart round the walls two angles' places are (real mm).
    const auto apart = [&](double a0, double a1) {
        if (s.kind != FairyKind::Cottage)
            return std::abs(std::remainder((a0 - a1) * kPi / 180, 2 * kPi)) * R;
        const Place p0 = placeOf(s, g, a0 * kPi / 180), p1 = placeOf(s, g, a1 * kPi / 180);
        const double back = 1.5 * g.wall + 2;  // (as placeOf sets it back)
        return std::hypot(p0.o[0] + p0.n[0] * back - p1.o[0] - p1.n[0] * back, p0.o[1] + p0.n[1] * back - p1.o[1] - p1.n[1] * back) / g.k;
    };
    for (std::size_t i = s.openings.size(); i-- > 0;) {
        const FairyOpening o = keptIn(s, s.openings[i]);
        const double da = apart(spot.angle, o.angle);
        if (da <= o.width / 2 + 100 && spot.up >= o.bottom - 100 && spot.up <= o.bottom + o.height + 100)
            return i;
    }
    return std::nullopt;
}

Mesh openingMarker(const FairyHouseSpec& s, const FairyOpening& raw)
{
    const FairyOpening o = keptIn(s, raw);
    Bodies bodies{s, geoOf(s), true};
    const Geo& g = bodies.g;
    if (s.kind == FairyKind::Snail) {
        const SnailBody sb = snailFoot(s, g, true);
        bodies.snailZc = sb.zc;
    }
    const double k = g.k, a = o.angle * kPi / 180;
    const Place pl = placeOf(s, g, a);
    const double fw = std::max(90.0 * k, 1.5 * g.sm) + 0.6;
    const auto shape = outlineOf(o.shape, o.width * k, o.bottom * k, o.height * k);
    const auto grown = outlineOf(o.shape, o.width * k + 2 * fw, o.bottom * k - fw, o.height * k + 2 * fw);
    const double far = 4 * std::max({g.R, g.H, 1.0}) + 10;
    const MeshSolid ring = meshkernel::subtracted(along(grown, pl, 0.0, far), {along(shape, pl, -1.0, far + 1)});
    return meshOf(meshkernel::intersected({ring, meshkernel::subtracted(bodies.at(2.0), {bodies.at(0.6)})}));
}

std::uint32_t colour(const FairyHouseSpec& s)
{
    switch (s.kind) {
    case FairyKind::Stump: return 0x7A5A3A;
    case FairyKind::Toadstool: return 0xE8DCC0;
    case FairyKind::Snail: return 0xC08A4A;
    case FairyKind::Log: return 0x6F4F32;
    case FairyKind::Hill: return 0x5E8A3A;
    case FairyKind::Cottage:
        return s.walls == FairyWalls::Fieldstone ? 0xA89C8A : s.walls == FairyWalls::Brick ? 0xA0522D : 0xEFE3C8;
    case FairyKind::Teapot: return 0x6FA8C8;
    case FairyKind::Boot: return 0x7A4E2E;
    case FairyKind::Pumpkin: return 0xE07B24;
    case FairyKind::Acorn: return 0xB07A3A;
    }
    return 0x7A5A3A;
}

std::uint32_t roofColour(const FairyHouseSpec& s)
{
    switch (s.roof) {
    case FairyRoof::Thatch: return 0xC9A45C;
    case FairyRoof::Cap: return 0xB83228;
    case FairyRoof::Shingles: return 0x6E5A52;
    case FairyRoof::Swoop: return 0x9A8470;
    case FairyRoof::Wavy: return 0xB5482E;
    case FairyRoof::Moss: return 0x5E8A3A;
    case FairyRoof::Flat: return 0x7A5A3A;
    case FairyRoof::Leaves: return 0x5E8A3A;
    case FairyRoof::PotLid: return 0x6FA8C8;
    case FairyRoof::PumpkinTop: return 0xE07B24;
    case FairyRoof::AcornCap: return 0x8A6A3A;
    case FairyRoof::None: break;
    }
    return 0x6E5A52;
}

Body body(const FairyHouseSpec& spec, const Mesh& made, const std::string& name, double x, double y)
{
    FairyHouseSpec s = spec;
    Body b = hinge::pieceBody(made, name);
    s.offset = {b.placement.x, b.placement.y, b.placement.z};
    b.fairy = s;
    b.colour = colour(s);
    b.placement.x += x;
    b.placement.y += y;
    return b;
}

namespace {
std::vector<Body> pieceBodies(const FairyHouseSpec& s, const std::vector<std::pair<std::string, Mesh>>& pieces,
                              const std::string& name, ObjectId of, double x, double y)
{
    std::vector<Body> out;
    for (const auto& [role, mesh] : pieces) {
        if (mesh.indices.empty())
            continue;
        Body p = hinge::pieceBody(mesh, name + " " + role);
        p.colour = role == "moss" ? mossColour : role == "ivy" ? ivyColour : roofColour(s);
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

ObjectId add(CommandStack& stack, Document& doc, FairyHouseSpec s, const std::string& name, double x, double y)
{
    const Made m = make(s, false);
    Body b = body(s, m.house, doc.uniqueName(name), x, y);
    b.id = doc.allocateId();
    const ObjectId id = b.id;
    const std::vector<Body> parts = pieceBodies(s, m.pieces, b.name, id, x, y);
    stack.beginMacro("Add Fairy House");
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

void update(CommandStack& stack, Document& doc, ObjectId id, FairyHouseSpec s)
{
    const Body* old = doc.find(id);
    if (!old || !old->fairy)
        throw std::invalid_argument("That shape isn't a fairy house.");
    const double bx = old->placement.x - old->fairy->offset[0];
    const double by = old->placement.y - old->fairy->offset[1];
    const Body before = *old;
    const Made m = make(s, false);
    Body after = body(s, m.house, before.name, bx, by);
    after.id = id;
    after.colour = before.fairy->kind == s.kind ? before.colour : after.colour;
    after.placement.z = before.placement.z - before.fairy->offset[2] + after.fairy->offset[2];
    after.placement.rotationX = before.placement.rotationX;
    after.placement.rotationY = before.placement.rotationY;
    after.placement.rotationZ = before.placement.rotationZ;
    std::vector<ObjectId> oldPieces;
    for (ObjectId o : doc.topLevelIds())
        if (const Body* p = doc.find(o); p && p->roofOf == id)
            oldPieces.push_back(o);
    stack.beginMacro("Change Fairy House");
    try {
        stack.execute(std::make_unique<EditBodyCommand>(before, after, "Change Fairy House"));
        std::vector<ObjectId> kept;
        for (Body p : pieceBodies(s, m.pieces, before.name, id, bx, by)) {
            p.placement.z += before.placement.z - before.fairy->offset[2];
            ObjectId match = kInvalidId;
            for (ObjectId o : oldPieces)
                if (std::find(kept.begin(), kept.end(), o) == kept.end() && roleOf(doc.find(o)->name) == roleOf(p.name))
                    match = o;
            if (match != kInvalidId) {
                const Body was = *doc.find(match);
                p.id = match;
                p.name = was.name;
                kept.push_back(match);
                stack.execute(std::make_unique<EditBodyCommand>(was, p, "Change Fairy House"));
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

}  // namespace forge::fairy
