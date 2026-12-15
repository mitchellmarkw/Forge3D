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

// A peg (pin) from its base at t = 0 out to `length` (negative: the other way), with its rib,
// a little bevel at its tip, and a little more at its base (into what it's on).
MeshSolid peg(Axis axis, const Vec3& at, double length, double d, double rib)
{
    const double r = d / 2, rr = rib / 2, L = std::abs(length), m = 0.55 * L;
    std::vector<std::array<double, 2>> p{{-0.4, r},     {m - 0.15, r}, {m - 0.05, rr},       {m + 0.2, rr},
                                         {m + 0.3, r},  {L - 0.15, r}, {L, std::max(r - 0.15, 0.2)}};
    if (length < 0) {
        for (auto& q : p)
            q[0] = -q[0];
        std::reverse(p.begin(), p.end());
    }
    return lathe(axis, at, p);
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

// ---- The figure's sizes, at 50 mm (scaled by the height; the joints aren't).

struct Look {
    double hipX = 4.0;               // the legs' middles (8 mm apart: a foot on each of two studs)
    double kneeZ = 12.5, ballZ = 23.0, barZ = 27.3;
    double waistBottom = 25.4, waistTop = 29.0, torsoTop = 41.0;
    double shoulderZ = 38.0, elbowZ = 28.5, wristZ = 21.5;
    double neckBallZ = 42.6, headBottom = 41.4, headTop = 50.0;
    double backZ = 36.0;
    double sx;                       // the shoulders' flat ends (the connectors sit against them)
    double torsoHalfW;               // the torso, below the shoulders
    double waistHalfW, waistHalfD;
    double thighR, kneeHalf, shinR;
    double upperR, foreR, foreBulge, fistHalf;
};

Look lookFor(Build b)
{
    Look k;
    if (b == Build::Heroic) {
        k.sx = 8.6, k.torsoHalfW = 6.1, k.waistHalfW = 4.9, k.waistHalfD = 3.6;
        k.thighR = 3.2, k.kneeHalf = 2.9, k.shinR = 2.8;
        k.upperR = 2.6, k.foreR = 2.0, k.foreBulge = 2.5, k.fistHalf = 2.2;
    } else {
        k.sx = 8.2, k.torsoHalfW = 5.7, k.waistHalfW = 4.7, k.waistHalfD = 3.4;
        k.thighR = 2.9, k.kneeHalf = 2.8, k.shinR = 2.5;
        k.upperR = 2.3, k.foreR = 1.9, k.foreBulge = 2.2, k.fistHalf = 2.05;
    }
    return k;
}

// The connector (Mega's): a ball, flat on one side, with a peg out of that flat face and one out
// of its edge at right angles. Here: its middle at the origin, flat face to -X, the face peg along
// -X, the edge peg along -Z.
constexpr double kConnR = 2.0, kConnFlat = 0.5, kPegLength = 2.4, kHoleDepth = 2.6;

MeshSolid connector(const Settings& s)
{
    const MeshSolid body = meshkernel::intersected(
        {ball({0, 0, 0}, kConnR), rodAlong(Axis::X, {0, 0, 0}, kConnR + 1, -kConnFlat, kConnR + 1)});
    return unionOf({body, peg(Axis::X, {-kConnFlat, 0, 0}, -kPegLength, s.pin, s.pinRib),
                    peg(Axis::Z, {0, 0, -kConnR + 0.4}, -(kPegLength + 0.4), s.pin, s.pinRib)});
}

}  // namespace

void check(const Settings& s)
{
    if (!(s.height >= kLeastHeight && s.height <= kMostHeight))
        throw std::invalid_argument("The height must be from 45 to 75 mm.");
    const auto in = [](double v, double lo, double hi) { return v >= lo && v <= hi; };
    if (!in(s.ball, 2.0, 6.0) || !in(s.socket, s.ball, s.ball + 1.0) || !in(s.socketMouth, 1.5, s.ball))
        throw std::invalid_argument("The ball, its socket and the socket's opening don't go together: the socket "
                                    "must be at least the ball (up to 1 mm more) and its opening less than the ball.");
    if (!in(s.waistPeg, 1.5, 4.0) || !in(s.waistRib, s.waistPeg, s.waistPeg + 0.6) || !in(s.waistHole, s.waistPeg, 4.5))
        throw std::invalid_argument("The waist peg, its rib and its hole don't go together.");
    if (!in(s.pin, 1.0, 3.0) || !in(s.pinRib, s.pin, s.pin + 0.5) || !in(s.pinHole, s.pin, 3.5))
        throw std::invalid_argument("The arm and hand pegs, their ribs and their holes don't go together.");
    if (!in(s.grip, 0.0, 4.0) || !in(s.studHole, 0.0, 6.0) || !in(s.fit, 0.0, 0.5))
        throw std::invalid_argument("The grip (up to 4 mm), the stud hole (up to 6 mm) or the fit (up to 0.5 mm) is too big.");
}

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
    const double pinHoleR = (s.pinHole + f) / 2, socketR = (s.socket + f) / 2, mouthR = (s.socketMouth + f) / 2;

    // Where things are.
    const double hipX = X(k.hipX), kneeZ = Z(k.kneeZ), ballZ = Z(k.ballZ), barZ = Z(k.barZ);
    const double waistBottom = Z(k.waistBottom), waistTop = Z(k.waistTop), torsoTop = Z(k.torsoTop);
    const double shoulderZ = Z(k.shoulderZ), elbowZ = Z(k.elbowZ), wristZ = Z(k.wristZ);
    const double neckBallZ = Z(k.neckBallZ), headBottom = Z(k.headBottom), headTop = Z(k.headTop);
    const double sx = X(k.sx), xc = sx + kConnFlat + 0.2;  // the shoulder connector's middle
    const double bx = xc - 1.1;                                // the shoulder bosses' ends
    const double xf = xc - 1.2;                                 // the lower arm's middle
    const double barR = 1.1, neckR = 1.1;
    const double domeR = X(3.0);                                // the thighs' round tops
    const double kneeR = 2.6;                                   // the knee's round ends

    std::vector<Part> parts;
    const auto add = [&](const std::string& name, const MeshSolid& solid) {
        parts.push_back({name, meshOf(solid)});
    };

    // ---- Head: on the neck's ball (a socket from below).
    {
        const Field head = [&](const Vec3& p) {
            double d;
            if (heroic) {
                d = ellipsoid(p, {0, X(0.3), Z(46.8)}, {X(3.6), X(3.9), Z(3.4)});
                d = blend(d, box(p, {0, X(-0.6), Z(43.9)}, {X(3.0), X(3.0), Z(2.0)}, X(1.2)), X(0.9));  // the jaw
                d = blend(d, ellipsoid(p, {0, X(-3.1), Z(46.5)}, {X(3.0), X(0.9), Z(0.7)}), X(0.5));      // the brow
                d = blend(d, ellipsoid(p, {0, X(-3.5), Z(45.2)}, {X(0.6), X(0.6), Z(0.9)}), X(0.4));      // the nose
            } else {
                d = ellipsoid(p, {0, X(0.2), Z(46.1)}, {X(3.8), X(4.1), Z(4.2)});
                d = blend(d, box(p, {0, X(-0.8), Z(43.6)}, {X(2.7), X(2.8), Z(1.8)}, X(1.2)), X(0.9));
            }
            return std::max({d, headBottom - p[2], p[2] - headTop});
        };
        MeshSolid h = solidOf(head, {X(-5), X(-5), headBottom}, {X(5), X(5), headTop}, edge);
        h = minus(h, {ball({0, 0, neckBallZ}, socketR), rodAlong(Axis::Z, {0, 0, 0}, mouthR, headBottom - 1, neckBallZ)});
        add("Head", h);
    }

    // ---- Torso: the neck's ball on top, holes for the shoulders, the back's accessory and the waist peg.
    {
        const double halfW = X(k.torsoHalfW);
        const Field torso = [&](const Vec3& p) {
            double d;
            if (heroic) {
                d = ellipsoid(p, {0, 0, Z(37.0)}, {halfW, X(4.2), Z(4.6)});
                d = blend(d, box(p, {0, 0, Z(31.6)}, {X(5.0), X(3.6), Z(2.8)}, X(1.5)), X(1.2));          // the belly
                for (const double sgn : {-1.0, 1.0}) {
                    d = blend(d, ellipsoid(p, {sgn * X(2.9), X(-2.9), Z(37.6)}, {X(3.0), X(1.7), Z(2.1)}), X(0.8));  // pecs
                    d = blend(d, ellipsoid(p, {sgn * X(3.8), X(0.6), Z(40.0)}, {X(3.0), X(2.6), Z(1.7)}), X(0.9));   // traps
                    d = blend(d, ellipsoid(p, {sgn * X(4.4), X(0.8), Z(35.4)}, {X(1.8), X(3.0), Z(3.4)}), X(0.9));   // lats
                    for (const double z : {30.6, 32.3, 34.0})
                        d = blend(d, ellipsoid(p, {sgn * X(1.1), X(-3.45), Z(z)}, {X(1.0), X(0.5), Z(0.75)}), X(0.3));  // abs
                }
            } else {
                d = box(p, {0, 0, Z(37.2)}, {halfW, X(3.9), Z(3.9)}, X(2.0));
                d = blend(d, box(p, {0, 0, Z(31.6)}, {X(4.8), X(3.4), Z(2.8)}, X(1.5)), X(1.2));
                for (const double sgn : {-1.0, 1.0})
                    d = blend(d, ellipsoid(p, {sgn * X(3.6), X(0.4), Z(40.0)}, {X(2.6), X(2.3), Z(1.4)}), X(0.8));
            }
            d = std::max({d, waistTop - p[2], p[2] - torsoTop, std::abs(p[0]) - halfW});
            // The shoulders: a round boss out to each flat end, for the connector's face peg (short of the
            // connector, so its edge peg turns past it).
            for (const double sgn : {-1.0, 1.0}) {
                const Vec3 q{sgn * p[0], p[1], p[2]};
                d = std::min(d, cylinderX(q, 0, shoulderZ, 2.1, halfW - 1.0, bx));
            }
            return d;
        };
        MeshSolid t = solidOf(torso, {-sx, X(-6), waistTop}, {sx, X(6), torsoTop}, edge);
        // The back: how far out it is at the accessory hole.
        double backY = X(6);
        while (backY > 0 && torso({0, backY, Z(k.backZ)}) > 0)
            backY -= 0.02;
        std::vector<MeshSolid> holes{
            rodAlong(Axis::Z, {0, 0, 0}, (s.waistHole + f) / 2, waistTop - 1, waistTop + 4.3),
            rodAlong(Axis::X, {0, 0, shoulderZ}, pinHoleR, bx - kHoleDepth, bx + 1),
            rodAlong(Axis::X, {0, 0, shoulderZ}, pinHoleR, -bx - 1, -bx + kHoleDepth)};
        if (s.grip > 0)
            holes.push_back(rodAlong(Axis::Y, {0, 0, Z(k.backZ)}, (s.grip + f) / 2, backY - 3.0, backY + 2));
        t = minus(t, holes);
        // The neck and its ball.
        t = unionOf({t, rodAlong(Axis::Z, {0, 0, 0}, neckR, torsoTop - 0.5, neckBallZ), ball({0, 0, neckBallZ}, s.ball / 2)});
        add("Torso", t);
    }

    // ---- T connector: its peg up through the waist into the torso; a bar; the hips' balls hanging from it.
    {
        const double pegTop = waistTop + 4.0;
        const double r = s.waistPeg / 2, rr = s.waistRib / 2, rib = waistTop + 1.6;
        std::vector<MeshSolid> pieces{
            lathe(Axis::Z, {0, 0, 0}, {{barZ - 0.5, r}, {rib, r}, {rib + 0.1, rr}, {rib + 0.6, rr}, {rib + 0.7, r},
                                       {pegTop - 0.2, r}, {pegTop, r - 0.2}}),
            rodAlong(Axis::X, {0, 0, barZ}, barR, -hipX, hipX)};
        for (const double sgn : {-1.0, 1.0}) {
            pieces.push_back(ball({sgn * hipX, 0, barZ}, barR));
            pieces.push_back(rodAlong(Axis::Z, {sgn * hipX, 0, 0}, neckR, ballZ, barZ));
            pieces.push_back(ball({sgn * hipX, 0, ballZ}, s.ball / 2));
        }
        add("T connector", unionOf(pieces));
    }

    // ---- Waist: over the bar (it sits on it and turns with it), free on the peg; room for the thighs.
    {
        const double hw = X(k.waistHalfW) + X(0.2), hd = X(k.waistHalfD) + X(0.3);
        const Field waist = [&](const Vec3& p) {
            double d = box(p, {0, 0, (waistBottom + waistTop) / 2 - 0.3}, {hw, hd, (waistTop - waistBottom) / 2 + 0.3}, X(1.0));
            if (heroic)  // a belt with a buckle
                d = blend(d, box(p, {0, -hd + X(0.2), waistTop - X(1.0)}, {X(1.6), X(0.6), X(0.9)}, X(0.3)), X(0.2));
            d = std::max({d, waistBottom - p[2], p[2] - waistTop});
            for (const double sgn : {-1.0, 1.0})
                d = std::max(d, domeR + 0.3 - len3(p[0] - sgn * hipX, p[1], p[2] - ballZ));
            return d;
        };
        MeshSolid w = solidOf(waist, {-hw, -hd - X(1), waistBottom}, {hw, hd, waistTop}, edge);
        const double c = barR + 0.15;
        w = minus(w, {meshkernel::extruded({{{-hipX - barR - 0.3, -c}, {hipX + barR + 0.3, -c}, {hipX + barR + 0.3, c},
                                             {-hipX - barR - 0.3, c}}},
                                           waistBottom - 1, barZ),
                      rodAlong(Axis::X, {0, 0, barZ}, c, -hipX - barR - 0.3, hipX + barR + 0.3),
                      rodAlong(Axis::Z, {0, 0, 0}, (s.waistRib + 0.2 + f) / 2, waistBottom - 1, waistTop + 1)});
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
                d = blend(d, ellipsoid(p, {c, X(-0.4), Z(19.0)}, {thighR, thighR + X(0.2), Z(5.0)}), X(1.0));  // the quads
            return d;
        };
        const double top = kneeZ + kneeR + 0.15;
        const Field t = [&](const Vec3& p) {
            // Round on top (it turns on the ball; nothing above the ball's height but within the dome)...
            const double dome = std::min(len3(p[0] - c, p[1], p[2] - ballZ) - domeR, ballZ - p[2] > 0 ? ballZ - p[2] - 1e3 : p[2] - ballZ);
            const double upper = std::max({organic(p), dome, top - p[2]});
            // ...and at the knee, its inner half: round about the knee's line.
            const double tab = std::max({std::min(std::max(organic(p), kneeZ - p[2]), cylinderX(p, 0, kneeZ, kneeR, c - kneeHalf, c - 0.05)),
                                         p[0] - (c - 0.05), p[2] - (top + 0.5)});
            return std::min(upper, tab);
        };
        thigh = solidOf(t, {c - thighR - 1, -thighR - 1, kneeZ - kneeR}, {c + thighR + 1, thighR + 1, ballZ + domeR}, edge);
        thigh = minus(thigh, {ball({c, 0, ballZ}, socketR), rodAlong(Axis::Z, {c, 0, 0}, mouthR, ballZ, ballZ + domeR + 1)});
        // The knee's peg, out of the inner half into the lower leg's outer half.
        thigh = unionOf({thigh, peg(Axis::X, {c - 0.05, 0, kneeZ}, kPegLength, s.pin, s.pinRib)});

        const double low = kneeZ - kneeR - 0.15;
        const Field organicShin = [&](const Vec3& p) {
            double d = rod(p, {c, 0, kneeZ}, {c, 0, Z(3.5)}, shinR, shinR - X(0.3));
            if (heroic) {
                d = blend(d, ellipsoid(p, {c, X(0.9), Z(8.5)}, {X(2.6), X(2.4), Z(3.2)}), X(0.9));        // the calf
                d = blend(d, rod(p, {c, 0, Z(5.4)}, {c, 0, Z(4.2)}, shinR + X(0.5), shinR + X(0.5)), X(0.6));  // the boot's top
                d = blend(d, box(p, {c, X(-1.4), Z(1.8)}, {X(3.2), X(4.6), Z(1.8)}, X(0.8)), X(0.8));     // the boot
            } else {
                d = blend(d, ellipsoid(p, {c, X(0.7), Z(8.6)}, {X(2.3), X(2.1), Z(3.0)}), X(0.8));
                d = blend(d, box(p, {c, X(-1.3), Z(1.6)}, {X(3.0), X(4.3), Z(1.6)}, X(0.8)), X(0.8));
            }
            return std::max(d, -p[2]);
        };
        const Field l = [&](const Vec3& p) {
            const double lower = std::max(organicShin(p), p[2] - low);
            // Its outer half at the knee, round about the knee's line.
            const double cheek = std::max({std::min(std::max(organicShin(p), p[2] - kneeZ), cylinderX(p, 0, kneeZ, kneeR, c + 0.05, c + kneeHalf)),
                                           (c + 0.05) - p[0], (low - 0.5) - p[2]});
            return std::min(lower, cheek);
        };
        shin = solidOf(l, {c - X(4), X(-7), 0}, {c + X(4), X(4), kneeZ + kneeR}, edge);
        std::vector<MeshSolid> holes{rodAlong(Axis::X, {0, 0, kneeZ}, pinHoleR, c + 0.05 - 0.1, c + 0.05 + kHoleDepth)};
        if (s.studHole > 0)
            holes.push_back(rodAlong(Axis::Z, {c, X(-1.2), 0}, (s.studHole + f) / 2, -1, 1.9));
        shin = minus(shin, holes);
    }

    // ---- The arms (the left one; the right mirrored): upper arm, lower arm, hand, two connectors.
    const double upperR = X(k.upperR), foreR = X(k.foreR), foreBulge = X(k.foreBulge), fist = X(k.fistHalf);
    MeshSolid upper, fore, hand;
    {
        const Field u = [&](const Vec3& p) {
            double d = rod(p, {xc, 0, shoulderZ - 1.8}, {xc, 0, elbowZ + 3.0}, upperR, upperR - X(0.3));
            d = blend(d, ellipsoid(p, {xc + X(0.2), 0, shoulderZ - 1.6}, {upperR + X(0.3), upperR + X(0.3), X(2.2)}), X(0.8));  // the deltoid
            if (heroic)
                d = blend(d, ellipsoid(p, {xc, X(-0.8), (shoulderZ + elbowZ) / 2}, {X(2.4), X(2.4), X(2.4)}), X(0.8));  // the biceps
            // Clear of the torso's shoulder boss, and above the elbow connector.
            d = std::max(d, -std::max(std::hypot(p[1], p[2] - shoulderZ) - 2.35, p[0] - (sx + 0.15)));
            return std::max(d, elbowZ + kConnR + 0.2 - p[2]);
        };
        upper = solidOf(u, {xc - upperR - 1, -upperR - 1.5, elbowZ}, {xc + upperR + 1.5, upperR + 1, shoulderZ + kConnR + 1}, edge);
        upper = minus(upper, {ball({xc, 0, shoulderZ}, kConnR + 0.15 + f / 2), ball({xc, 0, elbowZ}, kConnR + 0.15 + f / 2),
                              rodAlong(Axis::Z, {xc, 0, 0}, pinHoleR, shoulderZ - kConnR - kHoleDepth, shoulderZ),
                              rodAlong(Axis::Z, {xc, 0, 0}, pinHoleR, elbowZ, elbowZ + kConnR + kHoleDepth)});

        const Field lo = [&](const Vec3& p) {
            double d = rod(p, {xf, 0, elbowZ}, {xf, X(-0.2), wristZ + 1.0}, 2.0, foreR);
            d = blend(d, ellipsoid(p, {xf, X(-0.3), elbowZ - X(2.8)}, {foreBulge, foreBulge, X(2.6)}), X(0.8));
            return std::max(d, wristZ - p[2]);
        };
        fore = solidOf(lo, {xf - X(3.5), X(-3.5), wristZ}, {xf + X(3.5), X(3.5), elbowZ + 2.5}, edge);
        fore = minus(fore, {ball({xc, 0, elbowZ}, kConnR + 0.15 + f / 2),
                            rodAlong(Axis::X, {0, 0, elbowZ}, pinHoleR, xc - kConnFlat - kHoleDepth, xc),
                            rodAlong(Axis::Z, {xc, 0, 0}, s.pinRib / 2 + 0.2, elbowZ, elbowZ + 6),
                            rodAlong(Axis::Z, {xf, 0, 0}, pinHoleR, wristZ - 1, wristZ + kHoleDepth)});

        const double fz = wristZ - fist - 0.1;  // the fist's middle
        const Field hf = [&](const Vec3& p) {
            double d = box(p, {xf, X(-0.2), fz}, {fist, fist, fist + 0.1}, X(1.2));
            for (int i = 0; i < 4; ++i)  // the knuckles
                d = blend(d, ellipsoid(p, {xf + fist - X(0.2), X(-1.5 + i * 1.0), fz - X(0.3)}, {X(0.5), X(0.5), X(0.6)}), X(0.25));
            d = blend(d, ellipsoid(p, {xf - fist + X(0.5), -fist + X(0.1), fz + X(0.6)}, {X(1.0), X(0.9), X(1.4)}), X(0.4));  // the thumb
            return std::max(d, p[2] - wristZ);
        };
        hand = solidOf(hf, {xf - fist - 1, -fist - 1.5, fz - fist - 1}, {xf + fist + 1, fist + 1, wristZ}, edge);
        if (s.grip > 0)
            hand = minus(hand, {rodAlong(Axis::Y, {xf, 0, fz}, (s.grip + f) / 2, -fist - 3, fist + 3)});
        hand = unionOf({hand, peg(Axis::Z, {xf, 0, wristZ}, kPegLength, s.pin, s.pinRib)});
    }
    // The connectors: the shoulder's face peg into the torso, its edge peg down into the upper arm; the
    // elbow's edge peg up into the upper arm, its face peg in, into the lower arm.
    const MeshSolid conn = connector(s);
    Transform shoulder = Transform::translation({xc, 0, shoulderZ});
    Transform elbow;
    elbow.m = {{{1, 0, 0, xc}, {0, -1, 0, 0}, {0, 0, -1, elbowZ}}};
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
