// SPDX-License-Identifier: GPL-3.0-or-later
#include "forge/core/FairyHouse.h"

#include "forge/core/CommandStack.h"
#include "forge/core/Commands.h"
#include "forge/core/Document.h"
#include "forge/core/Hinge.h"
#include "forge/core/MeshKernel.h"
#include "forge/core/Thatch.h"
#include "forge/core/Transform.h"

#include "LatheMesh.h"

#include <algorithm>
#include <cmath>
#include <map>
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
    }
    return {};
}
P2 planCentre(const FairyHouseSpec& s, const Geo& g)
{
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
    return prism(p, {0, 0, z0}, {0, 0, z1 - z0}, {1, 0, 0}, {0, 1, 0});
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
    return lathe::rings(nz + 1, int(feet.size()), [&](int i, int j) -> std::array<double, 3> {
        const double z = g.H * i / nz;
        const Foot& f = feet[std::size_t(j)];
        double d = quick ? 0.4 * fin.A : fin.at(f.s, z);
        d += bulge * std::sin(kPi * f.u) * std::pow(std::sin(kPi * std::min(z / g.H, 1.0)), 0.7);
        d += lean(f.wall) * (z / g.H) * (f.u == 0.0 ? 0.5 : 1.0);
        d += 0.25 * fin.A * std::exp(-z / (0.05 * g.H));  // a little spread at its foot
        return {f.p[0] + f.n[0] * d, f.p[1] + f.n[1] * d, z};
    }, {c[0], c[1], 0.0}, {c[0], c[1], g.H});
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
Mesh cottageRoofPart(const FairyHouseSpec& s, const Geo& g, double cx, double cy, double X, double Y, double rise,
                     bool alongX, double droop, bool quick)
{
    const double k = g.k, sm = g.sm, top = g.H;
    const double rw = std::max(260.0 * k, 4.5 * sm), sw = std::max(200.0 * k, 3.5 * sm), A = std::max(0.9 * sm, 45.0 * k);
    const double tw = std::max(250.0 * k, 4 * sm), tr = std::max(300.0 * k, 5 * sm), te = std::max(200.0 * k, 3 * sm);
    const double half = alongX ? Y : X, halfAlong = alongX ? X : Y;
    const auto styled = [&](double across, double along) {
        const double a = std::abs(across), up = half - a, u = std::clamp(up / half, 0.0, 1.0);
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
    return e;
}

MeshSolid chimneyOf(const FairyHouseSpec& s, const Geo& g, const Extras& e, double topZ, bool quick)
{
    const double bh = std::max(220.0 * g.k, 4 * g.sm);
    std::vector<MeshSolid> blocks;
    const int nb = int(std::ceil(topZ / bh));
    double lx = 0, ly = 0;
    const double way = (lathe::hash01(900, s.seed) - 0.5) * 2;
    for (int i = 0; i < nb; ++i) {
        const double z0 = i * bh, z1 = std::min(topZ, z0 + bh * 1.02);
        if (i > nb / 2) {  // leaning, higher up
            lx += 0.025 * e.cw * way;
            ly += 0.015 * e.cw;
        }
        const std::uint32_t id = std::uint32_t(950 + i);
        const double sx = e.cw * (0.92 + 0.16 * lathe::hash01(id, s.seed)), sy = e.cw * (0.92 + 0.16 * lathe::hash01(id + 50, s.seed));
        const double jx = quick ? 0 : (lathe::hash01(id + 100, s.seed) - 0.5) * 0.08 * e.cw, jy = quick ? 0 : (lathe::hash01(id + 150, s.seed) - 0.5) * 0.08 * e.cw;
        const double cx = e.chimney[0] + lx + jx, cy = e.chimney[1] + ly + jy;
        blocks.push_back(box({cx - sx / 2, cy - sy / 2, z0}, {cx + sx / 2, cy + sy / 2, z1}));
    }
    // A pot on top.
    const double pr = 0.22 * e.cw, ph = 0.7 * bh;
    blocks.push_back(solid(lathe::turned(4, 24, [&](int i, double) -> std::array<double, 2> {
        static const double rs[] = {0.3, 1, 0.85, 0.3};
        return {pr * rs[i], i < 2 ? topZ - 0.1 : topZ + ph};
    }, e.chimney[0] + lx, e.chimney[1] + ly)));
    return meshkernel::merged(blocks);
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
double lipDepth(const Geo& g) { return std::max({3.0, 5 * g.sm, 0.04 * g.H}); }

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

const char* title(FairyKind k)
{
    switch (k) {
    case FairyKind::Stump: return "Tree-stump house";
    case FairyKind::Toadstool: return "Toadstool house";
    case FairyKind::Snail: return "Snail-shell house";
    case FairyKind::Log: return "Hollow-log house";
    case FairyKind::Hill: return "Hill house (a gnome's)";
    case FairyKind::Cottage: return "Storybook cottage";
    }
    return "";
}

const char* title(FairyRoof r)
{
    switch (r) {
    case FairyRoof::None: return "None (open at the top)";
    case FairyRoof::Flat: return "Flat top (tree rings)";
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
    case FairyKind::Stump: return {FairyRoof::Flat, FairyRoof::Thatch, FairyRoof::Cap, FairyRoof::Shingles, FairyRoof::None};
    case FairyKind::Toadstool: return {FairyRoof::Cap, FairyRoof::Thatch, FairyRoof::Shingles};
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
    case FairyKind::Cottage:
        s.diameter = 5000, s.depth = 3600, s.height = 2600, s.roof = FairyRoof::Swoop, s.roofHeight = 3000, s.overhang = 500;
        s.roofWidth = 6000;
        s.plan = from.kind == FairyKind::Cottage ? from.plan : FairyPlan::Rect;
        s.walls = from.kind == FairyKind::Cottage ? from.walls : FairyWalls::Stucco;
        s.posts = from.kind == FairyKind::Cottage ? from.posts : true;
        s.chimney = true, s.steps = true, s.turret = from.kind == FairyKind::Cottage && from.turret;
        s.shutters = from.kind == FairyKind::Cottage && from.shutters;
        if (s.plan == FairyPlan::Round)
            s.depth = s.diameter;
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
    window.angle = k == FairyKind::Log ? -60 : k == FairyKind::Cottage ? -50 : -30;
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
    if (s.roof != FairyRoof::None && (s.kind == FairyKind::Stump || s.kind == FairyKind::Toadstool)) {
        const double Rr = s.roofWidth * k / 2, Hr = s.roofHeight * k, top = g.H;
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
        default: break;
        }
        // A lip under it, just inside the walls' top, so it sits on firmly (slice 135).
        if (s.roofSeparate) {
            const double ri = g.R - g.wall - lipGap, lt = std::min(lipThick(sm), 0.5 * ri), ld = lipDepth(g);
            const auto cylinder = [&](double r, double z0, double z1) {
                return solid(lathe::turned(4, quick ? 48 : 128, [&](int i, double) -> std::array<double, 2> {
                    static const double rs[] = {0.3, 1, 1, 0.3};
                    return {r * rs[i], i < 2 ? z0 : z1};
                }));
            };
            roof = meshOf(meshkernel::merged(
                {solid(roof), meshkernel::subtracted(cylinder(ri, top - ld, top + 0.05), {cylinder(ri - lt, top - ld - 1, top + 1)})}));
        }
        if (s.roofSeparate)
            made.pieces.push_back({"roof", roof});
        else
            house = meshkernel::merged({house, solid(roof)});
        if (s.moss)
            made.pieces.push_back({"moss", mossOn(solid(roof), s.mossCover, k, sm, s.seed, quick)});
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
        p.colour = role == "moss" ? mossColour : roofColour(s);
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
