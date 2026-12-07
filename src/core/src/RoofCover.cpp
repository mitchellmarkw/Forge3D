// SPDX-License-Identifier: GPL-3.0-or-later
#include "forge/core/RoofCover.h"

#include "forge/core/Thatch.h"

#include "LatheMesh.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace forge::cover {
namespace {

using lathe::kPi;

// A covering's sizes: courses `gauge` apart up the slope, each piece `width` across, its foot
// `lift` proud, the joints between `joint` wide (half each side); its ridge's capping.
struct Sizes {
    double gauge = 0, width = 0, lift = 0, joint = 0, ridge = 0, ridgeLift = 0;
};

Sizes sizes(RoofCovering c, double k, double sm)
{
    Sizes z;
    switch (c) {
    case RoofCovering::Tiles:  // plain clay tiles: 265 × 165 mm, laid at a 100 mm gauge
        z.gauge = std::max(100.0 * k, 3 * sm);
        z.width = std::max(165.0 * k, 3 * sm);
        z.lift = std::max(18.0 * k, 0.6 * sm);
        z.joint = std::max(12.0 * k, 0.5 * sm);
        z.ridge = std::max(130.0 * k, 2.5 * sm), z.ridgeLift = 0.7;
        break;
    case RoofCovering::Slates:  // 500 × 250 mm slates at a 200 mm gauge: thinner, bigger
        z.gauge = std::max(200.0 * k, 4 * sm);
        z.width = std::max(250.0 * k, 4.5 * sm);
        z.lift = std::max(12.0 * k, 0.55 * sm);
        z.joint = std::max(8.0 * k, 0.45 * sm);
        z.ridge = std::max(110.0 * k, 2 * sm), z.ridgeLift = 0.6;
        break;
    case RoofCovering::Metal:  // corrugated: 76 mm waves 18 mm deep, sheets 2.4 m long
        z.gauge = std::max(2400.0 * k, 25 * sm);
        z.width = std::max(76.0 * k, 4 * sm);
        z.lift = std::max(18.0 * k, 0.5 * sm);
        z.ridge = std::max(100.0 * k, 1.5 * sm), z.ridgeLift = 0.45;
        break;
    default:
        break;
    }
    return z;
}

double frac(double v)
{
    return v - std::floor(v);
}

}  // namespace

bool laid(RoofCovering c)
{
    return c == RoofCovering::Tiles || c == RoofCovering::Slates || c == RoofCovering::Metal;
}

double relief(RoofCovering c, double s, double along, double k, double sm, std::uint32_t seed, bool quick)
{
    if (!laid(c))
        return 0.0;
    const Sizes z = sizes(c, k, sm);
    s = std::max(0.0, s);
    if (c == RoofCovering::Metal) {
        // The waves, running down the slope; each sheet's foot lapping the one below.
        const double wave = 0.5 * z.lift * (1 - std::cos(2 * kPi * along / z.width));
        const double f = frac(s / z.gauge);
        return wave + 0.45 * z.lift * std::pow(1 - f, 12);
    }
    // Tiles and slates: each course thickest at its foot (lapping the one below), thinning up to
    // the next's foot; between the pieces, every other course half a piece over, a joint.
    const double u = s / z.gauge;
    const int row = int(std::floor(u));
    const double f = u - row;
    const double across = along / z.width + (row % 2 ? 0.5 : 0.0);
    const long piece = long(std::floor(across));
    const double vary = c == RoofCovering::Slates
                            ? 0.8 + 0.4 * lathe::hash01(std::uint32_t(row * 7919 + piece * 104729), seed)  // (no two slates alike)
                            : 1.0;
    double h = z.lift * vary * (1 - f);
    if (!quick) {
        const double dj = z.width * std::abs(across - std::round(across));
        if (dj < z.joint)
            h *= dj / z.joint;  // down into the joint
    }
    return h;
}

double cell(RoofCovering c, double k, double sm, bool quick)
{
    const Sizes z = sizes(c, k, sm);
    if (quick)
        return std::max(z.gauge / 2, 1.0);
    if (c == RoofCovering::Metal)
        return std::max(z.width / 6, 0.5 * sm);
    return std::max(std::min(z.gauge / 6, z.joint), 0.5 * sm);
}

Mesh roof(RoofCovering c, double cx, double cy, double X, double Y, double top, double e, double t, bool alongX, bool hip,
          double k, double sm, std::uint32_t seed, bool quick)
{
    const Sizes z = sizes(c, k, sm);
    // One slope pair: `across` the ridge (from the middle), `along` it, its eave `half` out;
    // a rounded capping along the ridge.
    const auto slope = [&](double across, double along, double half) {
        const double a = std::abs(across), s = std::max(0.0, half - a);
        double h = top + e + s * t + relief(c, s, along, k, sm, seed, quick);
        if (a < z.ridge)
            h = std::max(h, top + e + half * t + z.ridge * z.ridgeLift * std::sqrt(1 - (a / z.ridge) * (a / z.ridge)));
        return h;
    };
    const auto hx = [&](double x, double y) { return slope(y - cy, x - cx, Y); };
    const auto hy = [&](double x, double y) { return slope(x - cx, y - cy, X); };
    const double g = cell(c, k, sm, quick);
    const int nx = std::clamp(int(2 * X / g), 4, 900), ny = std::clamp(int(2 * Y / g), 4, 900);
    return lathe::heightField(cx - X, cy - Y, cx + X, cy + Y, nx, ny, top, [&](double x, double y) {
        if (hip)
            return std::min(hx(x, y), hy(x, y));
        return alongX ? hx(x, y) : hy(x, y);
    });
}

Mesh cone(RoofCovering c, double cx, double cy, double baseZ, double R, double e, double rise, bool round, double k, double sm,
          std::uint32_t seed, bool quick)
{
    // Its profile: under the eave from the middle out, up the eave's front, up the slope to its
    // top; the relief pushed out square to the slope.
    const double len = std::hypot(R, rise), nr = rise / len, nz = R / len;
    const double g = cell(c, k, sm, quick);
    const int steps = std::clamp(int(len / g), 8, 500);
    struct P {
        double r, z, s;
    };
    std::vector<P> prof{{0.25 * R, baseZ, -1}, {R, baseZ, -1}};
    for (int i = 0; i <= steps; ++i) {
        const double f = double(i) / steps;
        prof.push_back({R * (1 - f) + 1e-3 * f, baseZ + e + rise * f, f * len * (R / len)});  // (s: in plan, from the eave)
    }
    const double girth = round ? 2 * kPi * R : 8 * R;
    const int around = quick ? std::clamp(int(girth / 2.0), 24, 96) : std::clamp(int(girth / g), 48, 1200);
    return lathe::turned(int(prof.size()), around, [&](int i, double ang) -> std::array<double, 2> {
        const P& q = prof[std::size_t(i)];
        if (q.s < 0)
            return {q.r, q.z};
        // Across: round the cone at its eave (so the pieces line up course by course).
        const double d = relief(c, q.s, ang * R, k, sm, seed, quick);
        return {q.r + d * nr, q.z + d * nz};
    }, cx, cy, !round);
}

double surface(RoofCovering c, double s, double along, double e, double t, double k, double sm, std::uint32_t seed, bool quick)
{
    s = std::max(0.0, s);
    if (c == RoofCovering::Thatch)
        return thatch::surface(s, along, t, k, sm, seed, quick);
    return e + s * t + relief(c, s, along, k, sm, seed, quick);
}

double grid(RoofCovering c, double k, double sm, bool quick)
{
    if (c == RoofCovering::Thatch)
        return thatch::cell(k, sm, quick);
    if (laid(c))
        return cell(c, k, sm, quick);
    return std::max(quick ? 2.0 : 0.5, sm);
}

Mesh field(double x0, double y0, double x1, double y1, double top, double cell, const std::function<double(double, double)>& h)
{
    const int nx = std::clamp(int((x1 - x0) / cell), 4, 900), ny = std::clamp(int((y1 - y0) / cell), 4, 900);
    return lathe::heightField(x0, y0, x1, y1, nx, ny, top, [&](double x, double y) { return top + h(x, y); });
}

Mesh dome(RoofCovering c, double cx, double cy, double baseZ, double R, double e, double rise, double k, double sm,
          std::uint32_t seed, bool quick)
{
    // Its profile: under its foot, up its foot's edge, then a quarter ellipse to the top, the
    // covering pushed out square to it; the courses counted up the curve.
    const double g = laid(c) ? cell(c, k, sm, quick) : std::max(quick ? 2.0 : 0.6, sm);
    const int steps = std::clamp(int(1.6 * std::max(R, rise) / g), 16, 360);
    struct P {
        double r, z, nr, nz, s;
    };
    std::vector<P> prof{{0.2 * R, baseZ, 0, -1, -1}, {R, baseZ, 1, 0, -1}};
    double arc = 0, pr = R, pz = baseZ + e;
    for (int i = 0; i <= steps; ++i) {
        const double a = 0.5 * kPi * i / steps;
        const double r = std::max(1e-3, R * std::cos(a)), z = baseZ + e + rise * std::sin(a);
        arc += std::hypot(r - pr, z - pz);
        pr = r, pz = z;
        const double nr = std::cos(a) / R, nz = std::sin(a) / std::max(rise, 1e-6), l = std::hypot(nr, nz);
        prof.push_back({r, z, nr / l, nz / l, arc});
    }
    const double girth = 2 * kPi * R;
    const int around = quick ? std::clamp(int(girth / 2.0), 24, 96) : std::clamp(int(girth / g), 64, 900);
    Mesh m = lathe::turned(int(prof.size()), around, [&](int i, double ang) -> std::array<double, 2> {
        const P& q = prof[std::size_t(i)];
        if (q.s < 0 || !laid(c))
            return {q.r, q.z};
        const double d = relief(c, q.s, ang * R, k, sm, seed, quick) * std::min(1.0, 4 * q.r / R);  // (fading at the top)
        return {q.r + d * q.nr, q.z + d * q.nz};
    }, cx, cy, false);
    return m;
}

Mesh finial(double cx, double cy, double top, double R, double sm)
{
    // A stem and a ball, sunk into the top.
    const double stem = std::max(0.05 * R, 1.5 * sm), ball = std::max(0.09 * R, 2 * sm);
    std::vector<std::array<double, 2>> fin{{stem, top - 0.5 * stem}};
    fin.push_back({stem, top + 0.15 * R});
    for (int i = 0; i <= 12; ++i) {
        const double a = -0.5 * kPi + kPi * i / 12;
        fin.push_back({std::max(1e-3, ball * std::cos(a)), top + 0.15 * R + ball + ball * std::sin(a)});
    }
    return lathe::turned(int(fin.size()), 32, [&](int i, double) { return fin[std::size_t(i)]; }, cx, cy, false);
}

}  // namespace forge::cover
