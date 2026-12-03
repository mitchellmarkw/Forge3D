// SPDX-License-Identifier: GPL-3.0-or-later
#include "forge/core/Thatch.h"

#include "LatheMesh.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace forge::thatch {

namespace {
using lathe::kPi;

double frac(double v) { return v - std::floor(v); }

// A cone's profile: under its eave from the middle out, round its eave's nose, up the slope to
// a knot at the top. Each point with the way out of it (to push the surface along) and how far
// up the slope it is (0 off the slope).
struct ProfilePoint {
    double r, z, nr, nz, s;
};
std::vector<ProfilePoint> coneProfile(double R, double baseZ, double te, double rise, int slopeSteps)
{
    std::vector<ProfilePoint> p;
    const double nose = 0.4 * te;
    p.push_back({0.25 * R, baseZ, 0, -1, -1});
    p.push_back({R - nose, baseZ, 0, -1, -1});
    for (int i = 1; i <= 4; ++i) {  // the nose: a quarter round, bottom to front
        const double a = -kPi / 2 + kPi / 2 * i / 4;
        p.push_back({R - nose + nose * std::cos(a), baseZ + nose + nose * std::sin(a), std::cos(a), std::sin(a), -1});
    }
    // Up the slope from the eave's top to the knot.
    const double knot = std::min(0.12 * R, 0.25 * rise);
    const double r0 = R, z0 = baseZ + te, r1 = knot, z1 = baseZ + te + rise - knot;
    const double len = std::hypot(r0 - r1, z1 - z0), nr = (z1 - z0) / len, nz = (r0 - r1) / len;
    for (int i = 0; i <= slopeSteps; ++i) {
        const double f = double(i) / slopeSteps;
        p.push_back({r0 + (r1 - r0) * f, z0 + (z1 - z0) * f, nr, nz, f * len});
    }
    for (int i = 1; i <= 4; ++i) {  // the knot, rounded over
        const double a = std::atan2(nz, nr) + (kPi / 2 - std::atan2(nz, nr)) * i / 4;
        p.push_back({std::max(1e-3, knot * (1 - 0.9 * i / 4.0)), z1 + knot * std::sin(kPi / 2 * i / 4.0), std::cos(a), std::sin(a), -1});
    }
    return p;
}
}  // namespace

double thickness(double k, double sm) { return std::max(350.0 * k, 4 * sm); }

Mesh cone(double cx, double cy, double baseZ, double R, double rise, bool round, double k, double sm, std::uint32_t seed,
          bool quick)
{
    const double te = std::min(thickness(k, sm), 0.35 * std::max(rise, 1.0));
    const double cs = std::max(300.0 * k, 5 * sm), sp = std::max(60.0 * k, 2.5 * sm);
    const double A = std::max(0.8 * sm, 0.16 * te), a = std::max(0.45 * sm, 0.05 * te);
    const int steps = std::clamp(int(std::hypot(R, rise) / (quick ? cs / 2 : cs / 6)), 8, 400);
    const auto prof = coneProfile(R, baseZ, te, rise, steps);
    const int straws = std::max(12, int(std::lround(2 * kPi * R / sp)));
    const int around = quick ? std::clamp(int(2 * kPi * R / 2.0), 24, 96) : std::clamp(straws * 3, 48, 900);
    const double ph = lathe::hash01(1, seed) * 6.28;
    return lathe::turned(int(prof.size()), around, [&](int i, double ang) -> std::array<double, 2> {
        const ProfilePoint& q = prof[std::size_t(i)];
        double d = 0;
        if (q.s >= 0) {
            d += A * (1 - frac(q.s / cs));  // courses, each lapping the one below
            if (!quick)
                d += a * std::abs(std::sin(straws * ang / 2 + 0.7 * std::sin(q.s / cs * 2.3 + ph)));
        }
        return {q.r + d * q.nr, q.z + d * q.nz};
    }, cx, cy, !round);
}

Mesh shingleCone(double cx, double cy, double baseZ, double R, double rise, bool round, double k, double sm,
                 std::uint32_t seed, bool quick)
{
    (void)seed;
    const double te = std::min(std::max(150.0 * k, 2 * sm), 0.3 * std::max(rise, 1.0));
    const double row = std::max(250.0 * k, 4 * sm), sw = std::max(200.0 * k, 3 * sm);
    const double A = std::max(0.7 * sm, 0.5 * te);
    const int steps = std::clamp(int(std::hypot(R, rise) / (quick ? row / 2 : row / 6)), 8, 400);
    const auto prof = coneProfile(R, baseZ, te, rise, steps);
    const int M = std::max(8, int(std::lround(2 * kPi * R / sw)));
    const int around = quick ? std::clamp(int(2 * kPi * R / 2.0), 24, 96) : std::clamp(M * 8, 48, 900);
    return lathe::turned(int(prof.size()), around, [&](int i, double ang) -> std::array<double, 2> {
        const ProfilePoint& q = prof[std::size_t(i)];
        double d = 0;
        if (q.s >= 0) {
            const double u = q.s / row;
            const double scallop = quick ? 1.0 : 0.55 + 0.45 * std::abs(std::cos(M * ang / 2 + (int(u) % 2 ? kPi / 2 : 0.0)));
            d += A * (1 - frac(u)) * scallop;
        }
        return {q.r + d * q.nr, q.z + d * q.nz};
    }, cx, cy, !round);
}

Mesh leafCone(double cx, double cy, double baseZ, double R, double rise, double k, double sm, std::uint32_t seed, bool quick)
{
    const double te = std::min(std::max(120.0 * k, 2 * sm), 0.3 * std::max(rise, 1.0));
    const double row = std::max(450.0 * k, 6 * sm), lw = std::max(380.0 * k, 5 * sm);
    const double A = std::max(1.0 * sm, 0.6 * te);
    const int steps = std::clamp(int(std::hypot(R, rise) / (quick ? row / 3 : row / 10)), 8, 500);
    const auto prof = coneProfile(R, baseZ, te, rise, steps);
    const int M = std::max(6, int(std::lround(2 * kPi * R / lw)));
    const int around = quick ? std::clamp(int(2 * kPi * R / 2.0), 24, 96) : std::clamp(M * 16, 64, 1200);
    const double tilt = lathe::hash01(9, seed);
    return lathe::turned(int(prof.size()), around, [&](int i, double ang) -> std::array<double, 2> {
        const ProfilePoint& q = prof[std::size_t(i)];
        double d = 0;
        if (q.s >= 0) {
            const double u = q.s / row;
            const int r = int(std::floor(u));
            const double f = 1 - (u - r);  // 1 at the leaf's tip (the row's foot), 0 at its stalk
            // This row's leaves, every other row half a leaf round; which one, and how far across it.
            const double across = ang / (2 * kPi) * M + (r % 2 ? 0.5 : 0.0) + 0.15 * tilt;
            const double da = across - std::floor(across) - 0.5;
            const double half = 0.5 * std::sin(kPi * std::min(1.0, 0.15 + 0.95 * f));  // pointed at its tip
            if (std::abs(da) < half) {
                const double edge = 1 - std::pow(std::abs(da) / half, 2);
                d += A * (0.35 + 0.65 * f) * std::sqrt(edge);
                if (!quick)
                    d -= 0.3 * A * std::exp(-(da / 0.04) * (da / 0.04)) * f;  // its rib
            }
        }
        return {q.r + d * q.nr, q.z + d * q.nz};
    }, cx, cy, false);
}

Mesh roof(double cx, double cy, double X, double Y, double top, double t, bool alongX, bool hip, double k, double sm,
          std::uint32_t seed, bool quick)
{
    const double te = thickness(k, sm);
    const double cs = std::max(300.0 * k, 5 * sm), sp = std::max(60.0 * k, 2.5 * sm);
    const double A = std::max(0.8 * sm, 0.16 * te), a = std::max(0.45 * sm, 0.05 * te);
    const double ph = lathe::hash01(2, seed) * 6.28;
    // One slope pair: across the ridge `across` (from the middle), along it `along`, the eave `half` out.
    const auto slope = [&](double across, double along, double half) {
        const double dy = std::abs(across), s = std::max(0.0, half - dy);
        double h = top + te * std::sqrt(std::clamp(s / te, 0.12, 1.0)) + s * t;
        h += 0.6 * te * std::exp(-(dy / (0.8 * te)) * (dy / (0.8 * te)));  // the ridge rolled over
        h += A * (1 - frac(s / cs));
        if (!quick)
            h += a * std::abs(std::sin(kPi * along / sp + 0.7 * std::sin(s / cs * 2.3 + ph)));
        return h;
    };
    const auto hx = [&](double x, double y) { return slope(y - cy, x - cx, Y); };
    const auto hy = [&](double x, double y) { return slope(x - cx, y - cy, X); };
    const double cell = quick ? std::max(cs / 2, 1.5) : sp / 2.5;
    const int nx = std::clamp(int(2 * X / cell), 4, 700), ny = std::clamp(int(2 * Y / cell), 4, 700);
    return lathe::heightField(cx - X, cy - Y, cx + X, cy + Y, nx, ny, top, [&](double x, double y) {
        if (hip)
            return std::min(hx(x, y), hy(x, y));
        return alongX ? hx(x, y) : hy(x, y);
    });
}

double surface(double s, double along, double t, double k, double sm, std::uint32_t seed, bool quick)
{
    const double te = thickness(k, sm);
    const double cs = std::max(300.0 * k, 5 * sm), sp = std::max(60.0 * k, 2.5 * sm);
    const double A = std::max(0.8 * sm, 0.16 * te), a = std::max(0.45 * sm, 0.05 * te);
    const double ph = lathe::hash01(2, seed) * 6.28;
    s = std::max(0.0, s);
    double h = te * std::sqrt(std::clamp(s / te, 0.12, 1.0)) + s * t + A * (1 - frac(s / cs));
    if (!quick)
        h += a * std::abs(std::sin(kPi * along / sp + 0.7 * std::sin(s / cs * 2.3 + ph)));
    return h;
}

double cell(double k, double sm, bool quick)
{
    const double cs = std::max(300.0 * k, 5 * sm), sp = std::max(60.0 * k, 2.5 * sm);
    return quick ? std::max(cs / 2, 1.5) : sp / 2.5;
}

}  // namespace forge::thatch
