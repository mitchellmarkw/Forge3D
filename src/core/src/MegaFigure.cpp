// SPDX-License-Identifier: GPL-3.0-or-later
#include "forge/core/MegaFigure.h"

#include "forge/core/CommandStack.h"
#include "forge/core/Commands.h"
#include "forge/core/Document.h"
#include "forge/core/Hinge.h"
#include "forge/core/Layout.h"
#include "forge/core/MeshKernel.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <numbers>
#include <stdexcept>

namespace forge::megafig {

namespace {

constexpr double kPi = std::numbers::pi;

// ---- The organic shapes: distances (negative inside), meshed as level sets.

double len3(double x, double y, double z) { return std::sqrt(x * x + y * y + z * z); }

// A box (centre, half sizes), its edges rounded by r.
double box(const Vec3& p, const Vec3& c, const Vec3& half, double r)
{
    const double q[3] = {std::abs(p[0] - c[0]) - half[0] + r, std::abs(p[1] - c[1]) - half[1] + r,
                         std::abs(p[2] - c[2]) - half[2] + r};
    return len3(std::max(q[0], 0.0), std::max(q[1], 0.0), std::max(q[2], 0.0)) + std::min(std::max({q[0], q[1], q[2]}), 0.0) - r;
}

// An ellipsoid (near enough a distance, for blending).
double ellipsoid(const Vec3& p, const Vec3& c, const Vec3& r)
{
    const double x = (p[0] - c[0]) / r[0], y = (p[1] - c[1]) / r[1], z = (p[2] - c[2]) / r[2];
    const double k = std::sqrt(x * x + y * y + z * z);
    return (k - 1.0) * std::min({r[0], r[1], r[2]});
}

// A rod with round ends from a (radius ra) to b (radius rb).
double rod(const Vec3& p, const Vec3& a, const Vec3& b, double ra, double rb)
{
    const Vec3 pa{p[0] - a[0], p[1] - a[1], p[2] - a[2]}, ba{b[0] - a[0], b[1] - a[1], b[2] - a[2]};
    const double l2 = ba[0] * ba[0] + ba[1] * ba[1] + ba[2] * ba[2];
    const double h = l2 > 0 ? std::clamp((pa[0] * ba[0] + pa[1] * ba[1] + pa[2] * ba[2]) / l2, 0.0, 1.0) : 0.0;
    return len3(pa[0] - ba[0] * h, pa[1] - ba[1] * h, pa[2] - ba[2] * h) - (ra + (rb - ra) * h);
}

// A cylinder along X (at y, z; from x0 to x1).
double cylinderX(const Vec3& p, double y, double z, double r, double x0, double x1)
{
    return std::max(std::hypot(p[1] - y, p[2] - z) - r, std::max(x0 - p[0], p[0] - x1));
}

double blend(double a, double b, double k)
{
    const double h = std::clamp(0.5 + 0.5 * (b - a) / k, 0.0, 1.0);
    return b * (1.0 - h) + a * h - k * h * (1.0 - h);
}

using Field = std::function<double(const Vec3&)>;

MeshSolid solidOf(const Field& f, const Vec3& lo, const Vec3& hi, double edge)
{
    Bounds b;
    b.expand(float(lo[0] - 2 * edge), float(lo[1] - 2 * edge), float(lo[2] - 2 * edge));
    b.expand(float(hi[0] + 2 * edge), float(hi[1] + 2 * edge), float(hi[2] + 2 * edge));
    // (fewer triangles where the surface is near flat: a level set's are all the same size)
    return meshkernel::simplified(meshkernel::levelSet([&](const Vec3& p) { return -f(p); }, b, edge, 0.0), 0.004);
}

// ---- The joints: exact solids turned about an axis.

enum class Axis { X, Y, Z };

// Turned about a line through `at` along the axis, from a profile of (distance along it, radius),
// the distances rising.
MeshSolid lathe(Axis axis, const Vec3& at, const std::vector<std::array<double, 2>>& profile, int segments = 64)
{
    std::vector<float> pos;
    std::vector<std::uint32_t> idx;
    for (const auto& [t, r] : profile)
        for (int k = 0; k < segments; ++k) {
            const double a = 2 * kPi * k / segments;
            pos.insert(pos.end(), {float(r * std::cos(a)), float(r * std::sin(a)), float(t)});
        }
    const auto ring = [&](std::size_t i, int k) {
        return std::uint32_t(i * std::size_t(segments) + std::size_t((k + segments) % segments));
    };
    for (std::size_t i = 0; i + 1 < profile.size(); ++i)
        for (int k = 0; k < segments; ++k) {
            const std::uint32_t a = ring(i, k), b = ring(i, k + 1), c = ring(i + 1, k + 1), d = ring(i + 1, k);
            idx.insert(idx.end(), {a, b, c, a, c, d});
        }
    const auto cap = [&](std::size_t i, bool top) {
        const auto centre = std::uint32_t(pos.size() / 3);
        pos.insert(pos.end(), {0.0f, 0.0f, float(profile[i][0])});
        for (int k = 0; k < segments; ++k) {
            if (top)
                idx.insert(idx.end(), {centre, ring(i, k), ring(i, k + 1)});
            else
                idx.insert(idx.end(), {centre, ring(i, k + 1), ring(i, k)});
        }
    };
    cap(0, false);
    cap(profile.size() - 1, true);
    MeshSolid s = meshkernel::fromTriangles(pos, idx);
    if (meshkernel::volume(s) < 0) {
        for (std::size_t t = 0; t < idx.size(); t += 3)
            std::swap(idx[t + 1], idx[t + 2]);
        s = meshkernel::fromTriangles(pos, idx);
    }
    // Turned to the axis (local Z to it, keeping it a rotation), moved to `at`.
    Transform t;
    if (axis == Axis::X)
        t.m = {{{0, 0, 1, at[0]}, {1, 0, 0, at[1]}, {0, 1, 0, at[2]}}};
    else if (axis == Axis::Y)
        t.m = {{{0, 1, 0, at[0]}, {0, 0, 1, at[1]}, {1, 0, 0, at[2]}}};
    else
        t.m = {{{1, 0, 0, at[0]}, {0, 1, 0, at[1]}, {0, 0, 1, at[2]}}};
    return meshkernel::transformed(s, t);
}

MeshSolid ball(const Vec3& c, double r)
{
    std::vector<std::array<double, 2>> p;
    const int n = 32;
    for (int i = 1; i < n; ++i) {
        const double a = kPi * i / n;
        p.push_back({-r * std::cos(a), r * std::sin(a)});
    }
    return lathe(Axis::Z, c, p);
}

// A plain rod (or a hole's room) along the axis from t0 to t1 (past `at`).
MeshSolid rodAlong(Axis axis, const Vec3& at, double r, double t0, double t1)
{
    return lathe(axis, at, {{t0, r}, {t1, r}});
}

// A peg with its collar (a rib round it that clicks into a groove in the hole), from its base at
// t = 0 out `length` along the axis (`dir` -1: the other way), a little more at its base (into
// what it's on), its tip bevelled unless the collar's there.
struct PegSpec {
    double d, collar, fromTip, length;
};
constexpr double kCollarLength = 0.6;

MeshSolid peg(Axis axis, const Vec3& at, double dir, const PegSpec& p)
{
    const double r = p.d / 2, rc = std::max(p.collar, p.d) / 2, L = p.length;
    const double c1 = std::clamp(L - p.fromTip, kCollarLength, L), c0 = c1 - kCollarLength;
    std::vector<std::array<double, 2>> q{{-0.4, r}};
    if (c0 > 0.15) {
        q.push_back({c0 - 0.1, r});
        q.push_back({c0, rc});
    } else {
        q.push_back({0.0, rc});
    }
    if (L - c1 > 0.25) {  // (the collar short of the tip)
        q.push_back({c1, rc});
        q.push_back({c1 + 0.1, r});
        q.push_back({L - 0.15, r});
        q.push_back({L, std::max(r - 0.15, 0.2)});
    } else {  // (the collar at the tip, bevelled)
        q.push_back({L - 0.12, rc});
        q.push_back({L, rc - 0.12});
    }
    if (dir < 0) {
        for (auto& v : q)
            v[0] = -v[0];
        std::reverse(q.begin(), q.end());
    }
    return lathe(axis, at, q);
}

// The hole for that peg: from t0 to t1 along the axis past `at` (the peg's base), and the groove its
// collar clicks into.
std::vector<MeshSolid> holeFor(Axis axis, const Vec3& at, double dir, double t0, double t1, const PegSpec& p, double holeD, double fit)
{
    const double L = p.length, c1 = std::clamp(L - p.fromTip, kCollarLength, L), c0 = c1 - kCollarLength;
    const auto span = [&](double a, double b, double r) {
        const double x = dir * a, y = dir * b;
        return lathe(axis, at, {{std::min(x, y), r}, {std::max(x, y), r}});
    };
    return {span(t0, t1, (holeD + fit) / 2), span(c0 - 0.05, std::max(c1 + 0.05, std::min(t1, L + 0.3)), (std::max(p.collar, p.d) + fit) / 2 + 0.03)};
}

MeshSolid unionOf(std::vector<MeshSolid> s) { return meshkernel::merged(s); }
MeshSolid minus(const MeshSolid& a, std::vector<MeshSolid> b)
{
    return meshkernel::subtracted(a, b);
}

Mesh meshOf(const MeshSolid& s)
{
    Mesh m;
    meshkernel::triangles(s, m.positions, m.indices);
    return m;
}

// The figure's left (+X) side mirrored to its right.
MeshSolid mirrored(const MeshSolid& s)
{
    Transform t;
    t.m[0][0] = -1;
    return meshkernel::transformed(s, t);
}

// The connector (Mega's): a ball, flat on one side, with a peg out of that flat face (the arm
// peg) and a longer one out of its edge at right angles (the torso peg). Here: its middle at the
// origin, flat face to -X, the face peg along -X, the edge peg along -Z.
constexpr double kConnR = 2.0, kConnFlat = 0.5;

PegSpec armPeg(const Settings& s) { return {s.pin, s.armPegCollar, s.armPegCollarFromTip, s.armPegLength}; }
PegSpec torsoPeg(const Settings& s) { return {s.pin, s.torsoPegCollar, s.torsoPegCollarFromTip, s.torsoPegLength}; }

MeshSolid connector(const Settings& s)
{
    const MeshSolid body = meshkernel::intersected(
        {ball({0, 0, 0}, kConnR), rodAlong(Axis::X, {0, 0, 0}, kConnR + 1, -kConnFlat, kConnR + 1)});
    return unionOf({body, peg(Axis::X, {-kConnFlat, 0, 0}, -1, armPeg(s)), peg(Axis::Z, {0, 0, -kConnR}, -1, torsoPeg(s))});
}

}  // namespace

void check(const Settings& s)
{
    if (!(s.height >= kLeastHeight && s.height <= kMostHeight))
        throw std::invalid_argument("The height must be from 45 to 75 mm.");
    const auto in = [](double v, double lo, double hi) { return v >= lo && v <= hi; };
    for (const auto& [b, so, m] : {std::array<double, 3>{s.neckBall, s.neckSocket, s.neckMouth},
                                   std::array<double, 3>{s.hipBall, s.hipSocket, s.hipMouth}})
        if (!in(b, 2.0, 6.0) || !in(so, b, b + 1.0) || !in(m, 1.5, b))
            throw std::invalid_argument("A ball, its socket and the socket's opening don't go together: the socket "
                                        "must be at least the ball (up to 1 mm more) and its opening less than the ball.");
    if (!in(s.hipSpan, 2 * s.hipBall + 1.0, 20.0) || !in(s.hipAxle, 1.0, s.hipBall) || !in(s.tLength, 10.0, 25.0))
        throw std::invalid_argument("The T connector's sizes don't go together (its balls' span, the bar between them, "
                                    "or its length).");
    if (!in(s.waistPeg, 1.5, 4.5) || !in(s.waistCollar, s.waistPeg, s.waistPeg + 1.0) || !in(s.waistHole, s.waistPeg, 5.0) ||
        !in(s.waistCollarFromTip, 0.0, 6.0))
        throw std::invalid_argument("The waist peg, its collar and its hole don't go together.");
    if (!in(s.pin, 1.0, 3.0) || !in(s.pinHole, s.pin, 3.5) || !in(s.torsoPegCollar, s.pin, s.pin + 1.0) ||
        !in(s.armPegCollar, s.pin, s.pin + 1.0) || !in(s.torsoPegLength, 2.0, 7.0) || !in(s.armPegLength, 1.5, 5.0) ||
        !in(s.torsoPegCollarFromTip, 0.0, s.torsoPegLength - 0.6) || !in(s.armPegCollarFromTip, 0.0, s.armPegLength - 0.6))
        throw std::invalid_argument("The connectors' pegs, their collars and their holes don't go together.");
    if (!in(s.grip, 0.0, 4.0) || !in(s.studHole, 0.0, 6.0) || !in(s.fit, 0.0, 0.5))
        throw std::invalid_argument("The grip (up to 4 mm), the stud hole (up to 6 mm) or the fit (up to 0.5 mm) is too big.");
}

// ---- The figure's sizes, at 50 mm (scaled by the height; the joints aren't).
namespace {
struct Look {
    double hipX = 4.0;               // the legs' middles (8 mm apart: a foot on each of two studs)
    double kneeZ = 12.0, ballZ = 22.0;
    double collarBottom = 25.1, collarTop = 25.9, waistBottom = 25.2, waistTop = 29.0, torsoTop = 40.6;
    double shoulderZ = 37.0, elbowZ = 28.0, wristZ = 21.3;
    double neckBallZ = 43.4, headBottom = 41.9, headTop = 50.0;
    double backZ = 34.4;
    double sx;                       // the torso's side at the shoulders (the cups' middles)
    double torsoHalfW;               // the torso, below the shoulders
    double waistHalfW, waistHalfD;
    double thighR, kneeHalf, shinR;
    double upperR, foreR, foreBulge, fistHalf;
};

Look lookFor(Build b)
{
    Look k;
    if (b == Build::Heroic) {
        k.sx = 6.3, k.torsoHalfW = 6.0, k.waistHalfW = 4.9, k.waistHalfD = 3.6;
        k.thighR = 3.2, k.kneeHalf = 2.9, k.shinR = 2.8;
        k.upperR = 2.6, k.foreR = 2.0, k.foreBulge = 2.5, k.fistHalf = 2.2;
    } else {
        k.sx = 6.1, k.torsoHalfW = 5.7, k.waistHalfW = 4.7, k.waistHalfD = 3.4;
        k.thighR = 2.9, k.kneeHalf = 2.8, k.shinR = 2.5;
        k.upperR = 2.3, k.foreR = 1.9, k.foreBulge = 2.2, k.fistHalf = 2.05;
    }
    return k;
}
}  // namespace

std::vector<Part> build(const Settings& s)
{
    check(s);
    const double sc = s.height / 50.0;
    const Look k = lookFor(s.build);
    const bool heroic = s.build == Build::Heroic;
    const auto Z = [&](double z) { return z * sc; };
    const auto X = [&](double x) { return x * sc; };
    const double edge = 0.08 * std::min(sc, 1.0);
    const double f = s.fit;
    const double pocketR = kConnR + 0.15 + f / 2;  // (round a connector's ball)
    const PegSpec aPeg = armPeg(s), tPeg = torsoPeg(s);

    // Where things are.
    const double hipX = X(k.hipX), ballX = (s.hipSpan - s.hipBall) / 2, kneeZ = Z(k.kneeZ), ballZ = Z(k.ballZ);
    const double collarBottom = Z(k.collarBottom), collarTop = Z(k.collarTop);
    const double waistBottom = Z(k.waistBottom), waistTop = Z(k.waistTop), torsoTop = Z(k.torsoTop);
    const double shoulderZ = Z(k.shoulderZ), elbowZ = Z(k.elbowZ), wristZ = Z(k.wristZ);
    const double neckBallZ = Z(k.neckBallZ), headBottom = Z(k.headBottom), headTop = Z(k.headTop);
    const double upperR = X(k.upperR), foreR = X(k.foreR), foreBulge = X(k.foreBulge), fist = X(k.fistHalf);
    // The shoulder: a round cup in the torso's side, the upper arm's round end turning in it, round the
    // connector's ball (its middle a little out from the torso's side, at cx); the connector's edge peg
    // into the cup's middle (its collar just past the cup), its face peg forward into the arm (round
    // which the arm swings out). The torso is kept clear of where that peg swings (a wide rim round
    // the cup).
    const double sx = X(k.sx);
    const double cx = sx + 0.6;                     // the shoulder connector's (and the cup's) middle
    const double cupR = 2.45 + f / 2;               // the cup
    const double rimR = s.armPegLength + kConnFlat + 0.75 + f / 2;  // the rim round it (the face peg's swing)
    const double rimDepth = 1.0;
    const double ax = sx + upperR + 0.3;            // the arm's middle (beside the torso)
    const double ex = ax - 1.4;                     // the elbow connector's middle (inside the arm)
    const double domeR = 3.0;                       // the thighs' round tops (about the hip balls' line)
    const double kneeR = 2.6;                       // the knee's round ends
    const double stemHalf = 0.9;                    // the T connector's stem (between the thighs)

    std::vector<Part> parts;
    const auto add = [&](const std::string& name, const MeshSolid& solid) {
        parts.push_back({name, meshOf(solid)});
    };

    // ---- Head: on the neck's ball (a socket from below).
    {
        const Field head = [&](const Vec3& p) {
            double d;
            if (heroic) {
                d = ellipsoid(p, {0, X(0.3), Z(46.9)}, {X(3.7), X(4.0), Z(3.2)});
                d = blend(d, box(p, {0, X(-0.6), Z(44.2)}, {X(3.1), X(3.0), Z(2.1)}, X(1.2)), X(0.9));  // the jaw
                d = blend(d, ellipsoid(p, {0, X(-3.1), Z(46.7)}, {X(3.0), X(0.9), Z(0.7)}), X(0.5));      // the brow
                d = blend(d, ellipsoid(p, {0, X(-3.5), Z(45.5)}, {X(0.6), X(0.6), Z(0.9)}), X(0.4));      // the nose
            } else {
                d = ellipsoid(p, {0, X(0.2), Z(46.2)}, {X(3.8), X(4.1), Z(4.0)});
                d = blend(d, box(p, {0, X(-0.8), Z(43.9)}, {X(2.7), X(2.8), Z(1.9)}, X(1.2)), X(0.9));
            }
            return std::max({d, headBottom - p[2], p[2] - headTop});
        };
        MeshSolid h = solidOf(head, {X(-5), X(-5), headBottom}, {X(5), X(5), headTop}, edge);
        h = minus(h, {ball({0, 0, neckBallZ}, (s.neckSocket + f) / 2),
                      rodAlong(Axis::Z, {0, 0, 0}, (s.neckMouth + f) / 2, headBottom - 1, neckBallZ)});
        add("Head", h);
    }

    // ---- Torso: the neck's ball up on a stalk; a cup in each shoulder with the connector's hole in its
    // middle; holes for the back's accessory and the waist peg.
    const double pegTip = ballZ - s.hipBall / 2 + s.tLength;  // the T connector's peg's tip
    const PegSpec wPeg{s.waistPeg, s.waistCollar, s.waistCollarFromTip, pegTip - collarTop};
    {
        const double halfW = X(k.torsoHalfW);
        const Field torso = [&](const Vec3& p) {
            double d;
            if (heroic) {
                d = ellipsoid(p, {0, 0, Z(36.0)}, {halfW, X(4.3), Z(4.8)});
                d = blend(d, box(p, {0, 0, Z(31.4)}, {X(5.0), X(3.6), Z(2.6)}, X(1.5)), X(1.2));          // the belly
                for (const double sgn : {-1.0, 1.0}) {
                    d = blend(d, ellipsoid(p, {sgn * X(2.9), X(-3.0), Z(36.6)}, {X(3.0), X(1.8), Z(2.2)}), X(0.8));  // pecs
                    d = blend(d, ellipsoid(p, {sgn * X(3.4), X(0.5), Z(39.6)}, {X(2.6), X(2.8), Z(1.6)}), X(0.9));   // traps
                    d = blend(d, ellipsoid(p, {sgn * X(3.2), X(2.6), Z(35.0)}, {X(2.6), X(1.8), Z(3.6)}), X(1.0));   // the back
                    for (const double z : {30.3, 31.9, 33.5})
                        d = blend(d, ellipsoid(p, {sgn * X(1.1), X(-3.45), Z(z)}, {X(1.0), X(0.5), Z(0.75)}), X(0.3));  // abs
                }
            } else {
                d = box(p, {0, 0, Z(36.2)}, {halfW, X(3.9), Z(3.9)}, X(2.0));
                d = blend(d, box(p, {0, 0, Z(31.4)}, {X(4.8), X(3.4), Z(2.6)}, X(1.5)), X(1.2));
                for (const double sgn : {-1.0, 1.0})
                    d = blend(d, ellipsoid(p, {sgn * X(3.4), X(0.4), Z(39.6)}, {X(2.4), X(2.3), Z(1.4)}), X(0.8));
            }
            d = std::max(d, std::abs(p[0]) - halfW);
            // The shoulders: rounded out to the cups (round them and their rims, a wall thick).
            for (const double sgn : {-1.0, 1.0}) {
                const Vec3 q{sgn * p[0], p[1], p[2]};
                d = blend(d, ellipsoid(q, {sx - 1.8, 0, shoulderZ + 0.1}, {2.6, rimR + 0.7, rimR + 0.4}), X(1.0));
            }
            return std::max({d, waistTop - p[2], p[2] - torsoTop, std::abs(p[0]) - sx});
        };
        MeshSolid t = solidOf(torso, {-sx, X(-7), waistTop}, {sx, X(7), torsoTop}, edge);
        // The back: how far out it is at the accessory hole.
        double backY = X(7);
        while (backY > 0 && torso({0, backY, Z(k.backZ)}) > 0)
            backY -= 0.02;
        std::vector<MeshSolid> holes = holeFor(Axis::Z, {0, 0, collarTop}, 1, waistTop - collarTop - 1, wPeg.length + 0.3, wPeg,
                                               s.waistHole, f);
        for (const double sgn : {-1.0, 1.0}) {
            const Vec3 c{sgn * cx, 0, shoulderZ};
            holes.push_back(ball(c, cupR));
            holes.push_back(sgn > 0 ? rodAlong(Axis::X, {0, 0, shoulderZ}, rimR, sx - rimDepth, sx + 1)
                                    : rodAlong(Axis::X, {0, 0, shoulderZ}, rimR, -sx - 1, -sx + rimDepth));
            // The connector's edge peg's hole, in the cup's middle (its base on the connector's ball).
            for (auto& h : holeFor(Axis::X, {sgn * (cx - kConnR), 0, shoulderZ}, -sgn, -0.5, tPeg.length + 0.3, tPeg, s.pinHole, f))
                holes.push_back(h);
        }
        if (s.grip > 0)
            holes.push_back(rodAlong(Axis::Y, {0, 0, Z(k.backZ)}, (s.grip + f) / 2, backY - 3.0, backY + 2));
        t = minus(t, holes);
        // The neck: a stalk up from the shoulders, the ball on top.
        t = unionOf({t,
                     lathe(Axis::Z, {0, 0, 0},
                           {{torsoTop - 1.0, 2.2}, {torsoTop, 2.0}, {torsoTop + 0.7, 1.4}, {neckBallZ - 1.2, 1.2}, {neckBallZ, 1.2}}),
                     ball({0, 0, neckBallZ}, s.neckBall / 2)});
        add("Torso", t);
    }

    // ---- T connector: its peg (with its collar) up through the waist into the torso, a flange the
    // waist sits on, a stem down between the thighs, and the hips' balls out to each side at its foot.
    {
        const double cw = std::max(2.4, s.waistPeg / 2 + 1.0), cd = std::max(1.5, s.waistPeg / 2 + 0.2);
        std::vector<MeshSolid> pieces{
            peg(Axis::Z, {0, 0, collarTop}, 1, wPeg),
            meshkernel::extruded({{{-cw, -cd}, {cw, -cd}, {cw, cd}, {-cw, cd}}}, collarBottom, collarTop),  // the flange
            meshkernel::extruded({{{-stemHalf, -1.2}, {stemHalf, -1.2}, {stemHalf, 1.2}, {-stemHalf, 1.2}}}, ballZ - 1.0, collarBottom + 0.1),
            rodAlong(Axis::X, {0, 0, ballZ}, s.hipAxle / 2, -ballX, ballX)};
        for (const double sgn : {-1.0, 1.0})
            pieces.push_back(ball({sgn * ballX, 0, ballZ}, s.hipBall / 2));
        add("T connector", unionOf(pieces));
    }

    // ---- Waist: a belt and briefs, sitting on the T connector's flange, free on its peg; room for the
    // thighs' tops.
    {
        const double hw = X(k.waistHalfW) + X(0.2), hd = X(k.waistHalfD) + X(0.3);
        const Field waist = [&](const Vec3& p) {
            double d = box(p, {0, 0, (waistBottom + waistTop) / 2 - 0.3}, {hw, hd, (waistTop - waistBottom) / 2 + 0.3}, X(1.0));
            // The briefs: down between the thighs in front, and the seat behind.
            const double drop = ballZ + 0.6;
            const double t = std::clamp((p[2] - drop) / (waistBottom - drop), 0.0, 1.0);
            d = blend(d, std::max({std::abs(p[0]) - (0.85 + t * (hw - 1.6)), p[1] + hd - 0.1 - 0.4 * t, -p[1] - (hd - 0.9),
                                   drop - p[2], p[2] - waistBottom - 1}), 0.4);
            d = blend(d, ellipsoid(p, {0, hd - X(0.8), waistBottom - X(0.4)}, {hw - X(0.6), X(1.4), X(1.6)}), X(0.6));
            if (heroic)  // a buckle
                d = blend(d, box(p, {0, -hd + X(0.2), waistTop - X(1.0)}, {X(1.6), X(0.6), X(0.9)}, X(0.3)), X(0.2));
            d = std::max(d, p[2] - waistTop);
            // (the thighs' round tops turn under it, either side of the stem)
            if (std::abs(p[0]) > stemHalf + 0.05)
                d = std::max(d, domeR + 0.15 - std::hypot(p[1], p[2] - ballZ));
            return d;
        };
        MeshSolid w = solidOf(waist, {-hw, -hd - X(1), ballZ}, {hw, hd + X(1), waistTop}, edge);
        const double cw = std::max(2.4, s.waistPeg / 2 + 1.0) + 0.15, cd = std::max(1.5, s.waistPeg / 2 + 0.2) + 0.15;
        w = minus(w, {meshkernel::extruded({{{-cw, -cd}, {cw, -cd}, {cw, cd}, {-cw, cd}}}, waistBottom - 1, collarTop + 0.05),
                      meshkernel::extruded({{{-stemHalf - 0.15, -1.35}, {stemHalf + 0.15, -1.35}, {stemHalf + 0.15, 1.35}, {-stemHalf - 0.15, 1.35}}},
                                           ballZ - 3, collarTop),
                      rodAlong(Axis::Z, {0, 0, 0}, (s.waistCollar + 0.3 + f) / 2, waistBottom - 1, waistTop + 1)});
        add("Waist", w);
    }

    // ---- The legs (the left one; the right mirrored).
    const double thighR = X(k.thighR), kneeHalf = X(k.kneeHalf), shinR = X(k.shinR);
    MeshSolid thigh, shin;
    {
        const double c = hipX;
        const Field organic = [&](const Vec3& p) {
            double d = rod(p, {c, 0, ballZ}, {c, 0, kneeZ + 1.0}, thighR, thighR - X(0.5));
            if (heroic)
                d = blend(d, ellipsoid(p, {c, X(-0.4), Z(18.0)}, {thighR, thighR + X(0.2), Z(4.8)}), X(1.0));  // the quads
            return std::max(d, stemHalf + 0.15 - p[0]);  // (clear of the T connector's stem)
        };
        const double top = kneeZ + kneeR + 0.15;
        const Field t = [&](const Vec3& p) {
            // Round on top about the hip balls' line (it swings on the ball, under the waist)...
            const double dome = p[2] > ballZ ? std::hypot(p[1], p[2] - ballZ) - domeR : ballZ - p[2] - 1e3;
            const double upper = std::max({organic(p), dome, top - p[2]});
            // ...and at the knee, its inner half: round about the knee's line.
            const double tab = std::max({std::min(std::max(organic(p), kneeZ - p[2]), cylinderX(p, 0, kneeZ, kneeR, c - kneeHalf, c - 0.05)),
                                         p[0] - (c - 0.05), p[2] - (top + 0.5)});
            return std::min(upper, tab);
        };
        thigh = solidOf(t, {c - thighR - 1, -thighR - 1, kneeZ - kneeR}, {c + thighR + 1, thighR + 1, ballZ + domeR}, edge);
        // The socket for the hip ball, its opening on the inside.
        thigh = minus(thigh, {ball({ballX, 0, ballZ}, (s.hipSocket + f) / 2), rodAlong(Axis::X, {0, 0, ballZ}, (s.hipMouth + f) / 2, -1, ballX)});
        // The knee's hole (with its collar's groove), right through the inner half: the lower leg's peg comes in
        // from the outside and out through it, so the two legs' pegs face each other on the inside.
        thigh = minus(thigh, holeFor(Axis::X, {c + 0.05, 0, kneeZ}, -1, 0.0, std::max(aPeg.length + 0.3, kneeHalf + 0.6), aPeg,
                                     s.pinHole, f));

        const double low = kneeZ - kneeR - 0.15;
        const Field organicShin = [&](const Vec3& p) {
            double d = rod(p, {c, 0, kneeZ}, {c, 0, Z(3.5)}, shinR, shinR - X(0.3));
            if (heroic) {
                d = blend(d, ellipsoid(p, {c, X(0.9), Z(8.2)}, {X(2.6), X(2.4), Z(3.0)}), X(0.9));        // the calf
                d = blend(d, rod(p, {c, 0, Z(5.6)}, {c, 0, Z(4.2)}, shinR + X(0.6), shinR + X(0.6)), X(0.6));  // the boot's top
                d = blend(d, box(p, {c, X(-1.4), Z(1.8)}, {X(3.2), X(4.6), Z(1.8)}, X(0.8)), X(0.8));     // the boot
            } else {
                d = blend(d, ellipsoid(p, {c, X(0.7), Z(8.3)}, {X(2.3), X(2.1), Z(2.9)}), X(0.8));
                d = blend(d, box(p, {c, X(-1.3), Z(1.6)}, {X(3.0), X(4.3), Z(1.6)}, X(0.8)), X(0.8));
            }
            return std::max(d, -p[2]);
        };
        const Field l = [&](const Vec3& p) {
            const double lower = std::max(organicShin(p), p[2] - low);
            const double cheek = std::max({std::min(std::max(organicShin(p), p[2] - kneeZ), cylinderX(p, 0, kneeZ, kneeR, c + 0.05, c + kneeHalf)),
                                           (c + 0.05) - p[0], (low - 0.5) - p[2]});
            return std::min(lower, cheek);
        };
        shin = solidOf(l, {c - X(4), X(-7), 0}, {c + X(4), X(4), kneeZ + kneeR}, edge);
        std::vector<MeshSolid> holes;
        if (s.studHole > 0)
            holes.push_back(rodAlong(Axis::Z, {c, X(-1.2), 0}, (s.studHole + f) / 2, -1, 1.9));
        if (!holes.empty())
            shin = minus(shin, holes);
        // The knee's peg (an arm peg), out of the lower leg's outer half, inward through the thigh's inner half.
        shin = unionOf({shin, peg(Axis::X, {c + 0.05, 0, kneeZ}, -1, aPeg)});
    }

    // ---- The arms (the left one; the right mirrored): upper arm, lower arm, hand, two connectors.
    //  Shoulder: the connector's edge peg in, into the torso's cup; its face peg forward into the upper
    //  arm's round end, its dome at the back of the arm. The arm swings forward and back (the connector
    //  turning in the torso) and out to the side (the arm turning on the face peg).
    //  Elbow: the connector on the inside of the arm, its edge peg up into the upper arm (the forearm
    //  turns) and its face peg out into the lower arm (the elbow bends).
    MeshSolid upper, fore, hand;
    const double xf = ax;  // (the lower arm under the upper)
    {
        const Vec3 C{cx, 0, shoulderZ}, cup = C;
        const double front = kConnFlat + s.armPegLength + 0.35;  // (how far forward the face peg reaches)
        const Field u = [&](const Vec3& p) {
            double d = rod(p, {ax, 0, shoulderZ - 1.4}, {ax, 0, elbowZ + 3.0}, upperR, upperR - X(0.3));
            d = blend(d, ellipsoid(p, {ax - X(0.2), X(-0.2), shoulderZ - 1.0}, {upperR + X(0.4), upperR + X(0.5), X(2.4)}), X(0.8));  // the deltoid
            d = blend(d, ellipsoid(p, {cx + 0.4, -0.6, shoulderZ}, {2.6, front + 0.1, 2.5}), 0.8);  // the round end, round the connector
            if (heroic)
                d = blend(d, ellipsoid(p, {ax, X(-0.8), (shoulderZ + elbowZ) / 2 - X(0.4)}, {X(2.4), X(2.4), X(2.4)}), X(0.8));  // the biceps
            // In the torso's cup: round there (so it turns in it), and clear of its rim.
            if (p[0] < sx - rimDepth)
                d = std::max(d, len3(p[0] - cup[0], p[1], p[2] - cup[2]) - (cupR - 0.15));
            else if (p[0] < sx + 0.1)
                d = std::max(d, std::hypot(p[1], p[2] - shoulderZ) - (rimR - 0.2));
            return std::max(d, elbowZ + kConnR + 0.2 - p[2]);
        };
        upper = solidOf(u, {sx - 3, -front - 2, elbowZ}, {ax + upperR + 1.5, upperR + 3.5, shoulderZ + 4}, edge);
        std::vector<MeshSolid> cuts{
            // The shoulder connector: its ball in from the back, its face peg's hole forward, and a slot for
            // its edge peg (which stays level as the arm swings out).
            ball(C, pocketR), rodAlong(Axis::Y, C, pocketR, 0, 6),
            meshkernel::extruded({{{sx - 8, -s.pin / 2 - 0.2}, {cx + s.pin / 2 + 0.2, -s.pin / 2 - 0.2},
                                   {cx + s.pin / 2 + 0.2, s.pin / 2 + 0.2}, {sx - 8, s.pin / 2 + 0.2}}},
                                 shoulderZ - s.pin / 2 - 0.2, shoulderZ + 6),
            ball({ex, 0, elbowZ}, pocketR)};
        for (auto& h : holeFor(Axis::Y, {cx, -kConnFlat, shoulderZ}, -1, -0.1, aPeg.length + 0.4, aPeg, s.pinHole, f))
            cuts.push_back(h);
        for (auto& h : holeFor(Axis::Z, {ex, 0, elbowZ + kConnR}, 1, -0.5, tPeg.length + 0.3, tPeg, s.pinHole, f))
            cuts.push_back(h);
        upper = minus(upper, cuts);

        const Field lo = [&](const Vec3& p) {
            double d = rod(p, {xf, 0, elbowZ}, {xf, X(-0.2), wristZ + 1.0}, 2.2, foreR);
            d = blend(d, ellipsoid(p, {xf, X(-0.3), elbowZ - X(2.8)}, {foreBulge, foreBulge, X(2.6)}), X(0.8));
            d = blend(d, rod(p, {xf, X(-0.2), wristZ + X(1.4)}, {xf, X(-0.2), wristZ + X(0.2)}, foreR + X(0.35), foreR + X(0.35)), X(0.3));  // the cuff
            return std::max(d, wristZ - p[2]);
        };
        fore = solidOf(lo, {xf - X(3.5), X(-3.5), wristZ}, {xf + X(3.5), X(3.5), elbowZ + 2.5}, edge);
        std::vector<MeshSolid> fcuts{ball({ex, 0, elbowZ}, pocketR), rodAlong(Axis::Z, {ex, 0, 0}, s.torsoPegCollar / 2 + 0.2, elbowZ, elbowZ + 8)};
        for (auto& h : holeFor(Axis::X, {ex + kConnFlat, 0, elbowZ}, 1, -0.1, aPeg.length + 2.0, aPeg, s.pinHole, f))
            fcuts.push_back(h);
        for (auto& h : holeFor(Axis::Z, {xf, 0, wristZ}, 1, -1.0, aPeg.length + 0.3, aPeg, s.pinHole, f))
            fcuts.push_back(h);
        fore = minus(fore, fcuts);

        // The hand (as Mega's): fingers curled round into a C about a grip across it (front to back), open
        // underneath a little narrower than the grip so a weapon snaps in; the back of the hand up to the
        // wrist's peg; the fingers' grooves round the curl.
        const double gripR = (s.grip > 0 ? s.grip : 3.18) / 2;
        const double ro = gripR + 1.1;                 // the curl's outside
        const double gz = wristZ - ro - 0.4;           // the grip's middle
        const double hw = std::max(1.7, fist - 0.4);   // half the hand's width (front to back)
        const Field hf = [&](const Vec3& p) {
            const double r = std::hypot(p[0] - xf, p[2] - gz);
            double d = std::max(r - ro, std::abs(p[1]) - hw);
            d = blend(d, box(p, {xf + 0.15, 0, (gz + wristZ) / 2 + 0.2}, {1.95, hw, (wristZ - gz) / 2 + 0.2}, 0.8), 0.6);  // the back of the hand
            const auto cut = [](double a, double b, double kk) { return -blend(-a, b, kk); };  // (a less b, rounded)
            // The fingers' grooves, round the curl on the outside and underneath, fading over the back of the hand.
            const double depth = 0.3 * std::clamp((p[0] - xf + 0.3) / 1.2, 0.0, 1.0) * std::clamp((gz + 1.6 - p[2]) / 1.2, 0.0, 1.0);
            if (depth > 0.02)
                for (const double g : {-hw / 2, 0.0, hw / 2})
                    d = cut(d, std::max({std::abs(p[1] - g) - 0.15, ro - depth - r, r - ro - 0.6}), 0.1);
            // Open underneath, a little narrower than the grip, its edges (the finger tips, the thumb) rounded.
            if (s.grip > 0)
                d = cut(d, std::max(std::abs(p[0] - xf) - 0.8 * (s.grip + f) / 2, p[2] - gz), 0.5);
            return std::max(d, p[2] - wristZ);
        };
        hand = solidOf(hf, {xf - ro - 1, -hw - 1, gz - ro - 1}, {xf + ro + 1, hw + 1, wristZ}, 0.6 * edge);  // (finer: small)
        if (s.grip > 0)
            hand = minus(hand, {rodAlong(Axis::Y, {xf, 0, gz}, (s.grip + f) / 2, -hw - 3, hw + 3)});
        hand = unionOf({hand, peg(Axis::Z, {xf, 0, wristZ}, 1, aPeg)});
    }
    // The connectors, turned to their places (the base one: face peg -X, edge peg -Z, dome +X).
    const MeshSolid conn = connector(s);
    Transform shoulder, elbow;
    shoulder.m = {{{0, 0, 1, cx}, {1, 0, 0, 0}, {0, 1, 0, shoulderZ}}};  // edge peg in (-X), face peg forward (-Y), dome back
    elbow.m = {{{-1, 0, 0, ex}, {0, 1, 0, 0}, {0, 0, -1, elbowZ}}};      // edge peg up, face peg out (+X), dome in
    const MeshSolid shoulderConn = meshkernel::transformed(conn, shoulder), elbowConn = meshkernel::transformed(conn, elbow);

    add("Left upper arm", upper);
    add("Right upper arm", mirrored(upper));
    add("Left lower arm", fore);
    add("Right lower arm", mirrored(fore));
    add("Left hand", hand);
    add("Right hand", mirrored(hand));
    add("Left shoulder connector", shoulderConn);
    add("Right shoulder connector", mirrored(shoulderConn));
    add("Left elbow connector", elbowConn);
    add("Right elbow connector", mirrored(elbowConn));
    add("Left thigh", thigh);
    add("Right thigh", mirrored(thigh));
    add("Left lower leg", shin);
    add("Right lower leg", mirrored(shin));
    return parts;
}

Made make(CommandStack& stack, Document& doc, const Settings& s)
{
    std::vector<Part> parts = build(s);
    Made made;
    // Together, standing on the plate where there's room (or at the middle).
    std::vector<Bounds> boxes;
    for (const Part& p : parts)
        boxes.push_back(p.mesh.bounds());
    Vec3 by{0, 0, 0};
    if (s.plate[0] > 0 && s.plate[1] > 0) {
        const auto at = roomOnPlate(doc, boxes, s.plate, {s.plate[0] / 2, s.plate[1] / 2, 0}, 5.0, true);
        made.onPlate = !at.empty() && at[0].has_value();
        by = made.onPlate ? *at[0] : Vec3{s.plate[0] / 2, s.plate[1] / 2, 0};
    }
    const std::string prefix = s.build == Build::Heroic ? "Heroic " : "Realistic ";
    stack.beginMacro("Mega-Style Figure");
    try {
        for (Part& p : parts) {
            for (std::size_t i = 0; i + 2 < p.mesh.positions.size(); i += 3)
                for (int a = 0; a < 3; ++a)
                    p.mesh.positions[i + std::size_t(a)] += float(by[std::size_t(a)]);
            std::string lower = p.name;
            lower[0] = char(std::tolower(static_cast<unsigned char>(lower[0])));
            Body b = hinge::pieceBody(p.mesh, prefix + lower);
            b.id = doc.allocateId();
            b.name = doc.uniqueName(b.name);
            made.parts.push_back(b.id);
            stack.execute(std::make_unique<AddBodyCommand>(std::move(b)));
        }
    } catch (...) {
        stack.abortMacro();
        throw;
    }
    stack.endMacro();
    return made;
}

}  // namespace forge::megafig
