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
            const double ri = g.R - w, top = g.H - w;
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

// The prism of an outline run out from the house's middle at angle a.
MeshSolid radial(const std::vector<std::array<double, 2>>& outline, double a, double from, double to)
{
    const V3 n{std::cos(a), std::sin(a), 0}, t{-std::sin(a), std::cos(a), 0};
    return prism(outline, {n[0] * from, n[1] * from, 0}, {n[0] * (to - from), n[1] * (to - from), 0}, t, {0, 0, 1});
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
    }
    return "";
}

const char* title(FairyRoof r)
{
    switch (r) {
    case FairyRoof::None: return "None (a flat top)";
    case FairyRoof::Thatch: return "Thatch";
    case FairyRoof::Cap: return "Mushroom cap";
    case FairyRoof::Shingles: return "Shingles (scalloped)";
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
    case FairyKind::Stump: return {FairyRoof::None, FairyRoof::Thatch, FairyRoof::Cap, FairyRoof::Shingles};
    case FairyKind::Toadstool: return {FairyRoof::Cap, FairyRoof::Thatch, FairyRoof::Shingles};
    default: return {FairyRoof::None};
    }
}

double floorLevel(const FairyHouseSpec& s)
{
    const Geo g = geoOf(s);
    switch (s.kind) {
    case FairyKind::Snail: return 0.65 * 0.55 * g.R / g.k;
    case FairyKind::Log: return std::max(g.wall, 0.8 * g.R - 0.6 * (g.R - g.wall)) / g.k;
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
    window.angle = k == FairyKind::Log ? -60 : -30;
    window.width = window.height = 650;
    window.bottom = k == FairyKind::Hill ? 900 : k == FairyKind::Log ? floorLevel(s) + 600 : 1200;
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
    if (s.roof != FairyRoof::None && !(s.roofWidth > 0 && s.roofHeight > 0))
        throw std::invalid_argument("The roof needs a width and a height.");
    const Geo g = geoOf(s);
    if (g.R < 3 * g.wall)
        throw std::invalid_argument("The house is too small at this scale to hollow out: make it bigger.");
}

Made make(const FairyHouseSpec& spec, bool quick)
{
    check(spec);
    const FairyHouseSpec& s = spec;
    Made made;
    Bodies bodies{s, geoOf(s), quick};
    const Geo& g = bodies.g;
    if (s.kind == FairyKind::Snail) {
        const SnailBody sb = snailFoot(s, g, quick);
        bodies.foot = sb.foot;
        bodies.snailZc = sb.zc;
        bodies.footTop = sb.footTop;
    }
    MeshSolid house = bodies.at(0.0);
    if (s.kind == FairyKind::Snail)
        house = meshkernel::merged({house, bodies.foot});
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
        const auto shape = outlineOf(o.shape, w, b, h);
        const auto grownShape = outlineOf(o.shape, w + 2 * fw, o.door ? b : b - fw, o.door ? h + fw : h + 2 * fw);
        const MeshSolid hole = radial(shape, a, 0.0, far);
        MeshSolid ring = meshkernel::subtracted(radial(grownShape, a, 0.0, far), {radial(shape, a, -1.0, far + 1)});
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
                gaps.push_back(radial({{cu - nu, cv - nv}, {cu - nu + L * du, cv - nv + L * dv},
                                       {cu + nu + L * du, cv + nv + L * dv}, {cu + nu, cv + nv}},
                                      a, 0.0, far));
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
            MeshSolid door = meshkernel::intersected({radial(shape, a, 0.0, far), shell});
            // Planks: grooves up it.
            std::vector<MeshSolid> grooves;
            const double pw = std::max(180.0 * k, 4 * sm), gw = std::max(15.0 * k, sm);
            for (double u = -w / 2 + pw; u < w / 2 - pw / 3; u += pw)
                grooves.push_back(radial({{u - gw / 2, b - 1}, {u + gw / 2, b - 1}, {u + gw / 2, b + h + 1}, {u - gw / 2, b + h + 1}},
                                         a, 0.0, far));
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
                {door, meshkernel::intersected({radial(knob, a, 0.0, far),
                                                meshkernel::subtracted(bodies.at(-inset + std::max(2 * kr, 2 * sm)), {bodies.at(-inset - 0.5 * leaf)})})});
            fittings.push_back(door);
        } else if (o.bars) {
            const double cv = b + h / 2;
            const MeshSolid bars = meshkernel::merged({radial({{-bar / 2, b - 1}, {bar / 2, b - 1}, {bar / 2, b + h + 1}, {-bar / 2, b + h + 1}}, a, 0.0, far),
                                                       radial({{-w, cv - bar / 2}, {w, cv - bar / 2}, {w, cv + bar / 2}, {-w, cv + bar / 2}}, a, 0.0, far)});
            fittings.push_back(meshkernel::intersected({bars, radial(shape, a, 0.0, far), shell}));
        }
    }
    if (!frames.empty())
        house = meshkernel::merged({house, meshkernel::merged(frames)});
    if (!holes.empty())
        house = meshkernel::subtracted(house, {meshkernel::merged(holes)});
    if (!fittings.empty())
        house = meshkernel::merged({house, meshkernel::merged(fittings)});

    // A stump's top, if it's bare, and a log's ends: rings of growth, engraved.
    const double gd = std::max(sm, 25.0 * k), gw = std::max(sm, 20.0 * k);
    if (!quick && s.kind == FairyKind::Stump && s.roof == FairyRoof::None) {
        std::vector<MeshSolid> rings;
        for (double f : {0.2, 0.4, 0.6, 0.8}) {
            const double r = f * g.R;
            rings.push_back(meshkernel::subtracted(solid(lathe::turned(4, 96, [&](int i, double) -> std::array<double, 2> {
                static const double rs[] = {0.3, 1, 1, 0.3};
                return {(r + gw / 2) * rs[i], i < 2 ? g.H - gd : g.H + 5};
            })), {solid(lathe::turned(4, 96, [&](int i, double) -> std::array<double, 2> {
                static const double rs[] = {0.3, 1, 1, 0.3};
                return {(r - gw / 2) * rs[i], i < 2 ? g.H - gd - 1 : g.H + 6};
            }))}));
        }
        house = meshkernel::subtracted(house, {meshkernel::merged(rings)});
    }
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
        case FairyRoof::Cap: roof = capMesh(s, Rr, Hr, top, std::min(0.9 * g.R, Rr * 0.9), sm, s.spots, quick); break;
        case FairyRoof::None: break;
        }
        if (s.roofSeparate)
            made.pieces.push_back({"roof", roof});
        else
            house = meshkernel::merged({house, solid(roof)});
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
    for (std::size_t i = s.openings.size(); i-- > 0;) {
        const FairyOpening o = keptIn(s, s.openings[i]);
        const double da = std::abs(std::remainder((spot.angle - o.angle) * kPi / 180, 2 * kPi)) * R;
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
    const double fw = std::max(90.0 * k, 1.5 * g.sm) + 0.6;
    const auto shape = outlineOf(o.shape, o.width * k, o.bottom * k, o.height * k);
    const auto grown = outlineOf(o.shape, o.width * k + 2 * fw, o.bottom * k - fw, o.height * k + 2 * fw);
    const double far = 4 * std::max({g.R, g.H, 1.0}) + 10;
    const MeshSolid ring = meshkernel::subtracted(radial(grown, a, 0.0, far), {radial(shape, a, -1.0, far + 1)});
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
    }
    return 0x7A5A3A;
}

std::uint32_t roofColour(const FairyHouseSpec& s)
{
    switch (s.roof) {
    case FairyRoof::Thatch: return 0xC9A45C;
    case FairyRoof::Cap: return 0xB83228;
    case FairyRoof::Shingles: return 0x6E5A52;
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
        p.colour = roofColour(s);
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
