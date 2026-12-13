// SPDX-License-Identifier: GPL-3.0-or-later
#include "forge/core/BrickFigure.h"
#include "forge/core/Solidify.h"

#include "forge/core/CommandStack.h"
#include "forge/core/Commands.h"
#include "forge/core/Document.h"
#include "forge/core/FigureStyle.h"
#include "forge/core/Hinge.h"
#include "forge/core/Layout.h"
#include "forge/core/LimbCut.h"
#include "forge/core/MaskSplit.h"
#include "forge/core/MeshKernel.h"

#include <algorithm>
#include <deque>
#include <cmath>
#include <functional>
#include <stdexcept>

namespace forge::brickfig {

namespace {

double len3(double x, double y, double z) { return std::sqrt(x * x + y * y + z * z); }

// A box (centre, half sizes), its edges rounded by r. Negative inside.
double box(const Vec3& p, const Vec3& c, const Vec3& half, double r)
{
    const double q[3] = {std::abs(p[0] - c[0]) - half[0] + r, std::abs(p[1] - c[1]) - half[1] + r,
                         std::abs(p[2] - c[2]) - half[2] + r};
    return len3(std::max(q[0], 0.0), std::max(q[1], 0.0), std::max(q[2], 0.0)) +
           std::min(std::max({q[0], q[1], q[2]}), 0.0) - r;
}

// A rod with round ends from a to b.
double capsule(const Vec3& p, const Vec3& a, const Vec3& b, double r)
{
    const Vec3 pa{p[0] - a[0], p[1] - a[1], p[2] - a[2]}, ba{b[0] - a[0], b[1] - a[1], b[2] - a[2]};
    const double l2 = ba[0] * ba[0] + ba[1] * ba[1] + ba[2] * ba[2];
    const double h = l2 > 0 ? std::clamp((pa[0] * ba[0] + pa[1] * ba[1] + pa[2] * ba[2]) / l2, 0.0, 1.0) : 0.0;
    return len3(pa[0] - ba[0] * h, pa[1] - ba[1] * h, pa[2] - ba[2] * h) - r;
}

// A cylinder along X (from x0 to x1) or Z, flat ended.
double cylinderX(const Vec3& p, double y, double z, double r, double x0, double x1)
{
    const double d = std::hypot(p[1] - y, p[2] - z) - r;
    const double e = std::max(x0 - p[0], p[0] - x1);
    return std::max(d, e);
}
double cylinderZ(const Vec3& p, double x, double y, double r, double z0, double z1)
{
    const double d = std::hypot(p[0] - x, p[1] - y) - r;
    const double e = std::max(z0 - p[2], p[2] - z1);
    return std::max(d, e);
}

double smoothUnion(double a, double b, double k)
{
    const double h = std::clamp(0.5 + 0.5 * (b - a) / k, 0.0, 1.0);
    return b * (1.0 - h) + a * h - k * h * (1.0 - h);
}

using Field = std::function<double(const Vec3&)>;

Mesh meshOf(const Field& f, const Vec3& lo, const Vec3& hi, double edge)
{
    Bounds b;
    b.expand(float(lo[0] - 2 * edge), float(lo[1] - 2 * edge), float(lo[2] - 2 * edge));
    b.expand(float(hi[0] + 2 * edge), float(hi[1] + 2 * edge), float(hi[2] + 2 * edge));
    const MeshSolid solid = meshkernel::levelSet([&](const Vec3& p) { return -f(p); }, b, edge, 0.0);
    Mesh m;
    meshkernel::triangles(solid, m.positions, m.indices);
    return m;
}

// A solid turned about a line along X (at y, z) from a profile of (x, radius), x rising (slice 180:
// the arm's clip, exact where the body's own mesh is too coarse for it).
MeshSolid latheX(double y, double z, const std::vector<std::array<double, 2>>& profile, int segments = 96)
{
    std::vector<float> pos;
    std::vector<std::uint32_t> idx;
    const auto at = [&](double x, double r, int k) {
        const double a = 2 * 3.14159265358979 * k / segments;
        pos.insert(pos.end(), {float(x), float(y + r * std::cos(a)), float(z + r * std::sin(a))});
    };
    for (const auto& [x, r] : profile)
        for (int k = 0; k < segments; ++k)
            at(x, r, k);
    const auto ring = [&](std::size_t i, int k) { return std::uint32_t(i * std::size_t(segments) + std::size_t((k + segments) % segments)); };
    for (std::size_t i = 0; i + 1 < profile.size(); ++i)
        for (int k = 0; k < segments; ++k) {
            const std::uint32_t a = ring(i, k), b = ring(i, k + 1), c = ring(i + 1, k + 1), d = ring(i + 1, k);
            idx.insert(idx.end(), {a, c, b, a, d, c});
        }
    const auto cap = [&](std::size_t i, bool end) {
        const auto centre = std::uint32_t(pos.size() / 3);
        pos.insert(pos.end(), {float(profile[i][0]), float(y), float(z)});
        for (int k = 0; k < segments; ++k) {
            if (end)
                idx.insert(idx.end(), {centre, ring(i, k + 1), ring(i, k)});
            else
                idx.insert(idx.end(), {centre, ring(i, k), ring(i, k + 1)});
        }
    };
    cap(0, false);
    cap(profile.size() - 1, true);
    MeshSolid s = meshkernel::fromTriangles(pos, idx);
    if (meshkernel::volume(s) < 0) {  // (wound the other way round)
        for (std::size_t t = 0; t < idx.size(); t += 3)
            std::swap(idx[t + 1], idx[t + 2]);
        s = meshkernel::fromTriangles(pos, idx);
    }
    return s;
}

MeshSolid boxSolid(const Vec3& lo, const Vec3& hi)
{
    return meshkernel::extruded({{{lo[0], lo[1]}, {hi[0], lo[1]}, {hi[0], hi[1]}, {lo[0], hi[1]}}}, lo[2], hi[2]);
}

// The body's sizes, as shares of the whole height T, in the build of the familiar brick
// toy figures (the generic, compatible kind): a torso narrower at the shoulders than the
// waist, hips with an axle the legs hang from, square legs with flat fronts, arms that
// angle out and bend forward, C-shaped hands. The head, its collar and stud included, is the top 12.95 of the toys' 41.83.
struct Sizes {
    double T;
    double legW, legD, axleZ, footH, footForward;  // each leg; the axle it turns on
    double gap;                                     // between the legs (the hips' lug)
    double hipW, hipBottom, hipTop;
    double legTopR;                                 // the legs' round tops about the axle (slice 182)
    double bandW, bandD;                            // the hips' band (slice 182: its own part)
    double hipPostA, hipPostH, hipPostX, hipPostHole, hipPostTaper, hipPostCorner;  // its two posts into the torso
    double armHoleR;                                // the arms' holes in the torso (the pegs this less the fit)
    double torsoBottomW, torsoTopW, torsoBottomD, torsoTopD, torsoTop;
    double shoulderZ, armR, foreR, handR, handH;
    double pegR, pegL;
    double postR, postH;
    double collarR, collarH;  // the head's collar (slice 177)
    double studR;             // stud holes in the legs (slice 180; 0: none)
    double round;
};

Sizes sizesFor(const Settings& s)
{
    const double T = s.height;
    Sizes z{};
    z.T = T;
    z.round = 0.012 * T;
    // Proportions from the toys' own drawing (slice 182; was another at 41 mm, slice 162), at their
    // 41.83 mm: legs 13.96 tall, 15.15 wide (both), 7.83 deep, 0.81 apart, their tops round (R3.54)
    // about the axle (2.32 across); hips 14.60 wide, 7.85 deep, 2.15 tall, two posts on top into the
    // torso (8-sided, 4.80 across, 4.75 tall, 8 mm apart, hollow, 2.80 across); a torso 12.77 tall,
    // 15.44 wide at the waist and 11 at the shoulders, 8 deep, the arms' holes R1.96.
    const double K = kStandardHeight;
    z.hipW = 15.15 / K * T;
    z.hipBottom = 13.96 / K * T;
    z.hipTop = 16.11 / K * T;
    z.gap = 0.81 / K * T;
    z.legW = (z.hipW - z.gap) / 2;
    z.legD = 7.83 / K * T;
    z.legTopR = 3.54 / K * T;
    z.axleZ = z.hipBottom - z.legTopR;  // the leg's round top just under the hips (less the fit)
    z.bandW = 14.60 / K * T;
    z.bandD = 7.85 / K * T;
    z.hipPostA = 2.40 / K * T;  // (half across its flats, at its foot)
    z.hipPostH = 4.75 / K * T;
    z.hipPostX = 4.0 / K * T;
    z.hipPostHole = 1.40 / K * T;
    z.hipPostTaper = 0.20 / K * T;
    z.hipPostCorner = 0.50 / K * T;
    z.footH = 0.06 * T;
    z.footForward = 0.015 * T;
    z.torsoBottomW = 15.44 / K * T;
    z.torsoTopW = 11.0 / K * T;
    z.torsoBottomD = 8.0 / K * T;
    z.torsoTopD = 6.93 / K * T;
    z.torsoTop = 28.88 / K * T;
    z.shoulderZ = z.torsoTop - 0.065 * T;
    z.armR = 0.05 * T;
    z.foreR = 0.045 * T;
    z.handR = 0.062 * T;  // (a 3 mm handle at 41 mm: slice 162; was 5.5%)
    z.handH = 0.065 * T;
    z.pegR = std::max(0.9, 1.16 / K * T);  // (the hips' axle, 2.32 across)
    z.armHoleR = std::max(1.0, 1.96 / K * T);
    z.pegL = 0.045 * T;
    // The post 4.9 mm across at the toys' size, as their neck stud (slice 177; was 5), or as set.
    z.postR = s.postDiameter > 0 ? s.postDiameter / 2 : std::max(1.0, 4.9 / 2 / K * T);
    z.postH = s.postHeight;
    // The head's collar: 6.52 mm across and 1.21 tall at the toys' size, as theirs (round the socket).
    z.collarH = 1.21 / K * T;
    z.studR = std::max(0.0, s.studHole / 2);
    z.collarR = 6.52 / 2 / K * T;
    return z;
}

// The torso's half width and half depth at height zz (narrowing to the shoulders).
double torsoHalfW(const Sizes& z, double zz)
{
    const double t = std::clamp((zz - z.hipTop) / (z.torsoTop - z.hipTop), 0.0, 1.0);
    return (z.torsoBottomW + (z.torsoTopW - z.torsoBottomW) * t) / 2;
}
double torsoHalfD(const Sizes& z, double zz)
{
    const double t = std::clamp((zz - z.hipTop) / (z.torsoTop - z.hipTop), 0.0, 1.0);
    return (z.torsoBottomD + (z.torsoTopD - z.torsoBottomD) * t) / 2;
}

// How far an arm's peg goes into the torso: 60% of the way to its middle at the shoulders.
double shoulderPegIn(const Sizes& z)
{
    return 0.6 * torsoHalfW(z, z.shoulderZ);
}

// The hips' centre web between the legs, half its width (1.35 across at the toys' size).
double webHalf(const Sizes& z)
{
    return 1.35 / 2 / kStandardHeight * z.T;
}

// x: +1 the figure's left (+X), -1 its right.
Field legField(const Sizes& z, double side, double fit, bool joints = true)
{
    return [=](const Vec3& p) {
        const double inner = z.gap / 2 + fit, outer = z.hipW / 2;
        const double cx = side * (inner + outer) / 2, hw = (outer - inner) / 2;
        const double axle = z.axleZ - fit;
        // A square leg up to the axle, its top round about it (so it turns under the hips),
        // the foot a little forward at the bottom.
        double d = box(p, {cx, 0, axle / 2}, {hw, z.legD / 2, axle / 2}, z.round);
        d = std::min(d, cylinderX(p, 0, axle, z.legTopR, side > 0 ? inner : -outer, side > 0 ? outer : -inner));
        d = std::min(d, box(p, {cx, -z.footForward / 2, z.footH / 2}, {hw, z.legD / 2 + z.footForward / 2, z.footH / 2},
                            z.round));
        // A step in at the back of the leg, above the heel (as the toys have); flat with stud
        // holes in it (slice 180: as the toys' legs with them).
        if (z.studR <= 0)
            d = std::max(d, -box(p, {cx, z.legD / 2, (z.footH + axle) / 2 - 0.02 * z.T},
                                  {hw + 1.0, 0.02 * z.T, (axle - z.footH) / 2 - 0.05 * z.T}, 0.0));
        if (z.studR > 0) {
            // Stud holes (slice 180): a stud's pitch apart (4 mm either side of the middle) if the
            // leg's wide enough round it, else in the middle of the leg; 1.9 mm deep (a stud's 1.7).
            const double wall = 0.4, deep = 1.9;
            const double x = side * std::clamp(4.0, inner + z.studR + wall, std::max(inner + z.studR + wall, outer - z.studR - wall));
            d = std::max(d, -cylinderZ(p, x, -z.footForward / 2, z.studR, -1.0, deep));
            // Two into the back, one over the other a stud's pitch apart, as the toys' legs: the
            // upper one just under the hips, the lower one 8 mm under it (slice 182; left out if the
            // legs are too short for it). 1.9 mm in from the back; the upper one less if need be, to keep a
            // wall round the axle's socket.
            const double backY = z.legD / 2;
            const double upper = z.hipBottom - z.studR - 0.15;
            for (const double backZ : {upper, upper - 8.0}) {
                if (backZ - z.studR < 0.3)
                    continue;
                double in = deep;
                if (std::abs(backZ - axle) < z.studR + z.pegR + fit + 0.4)
                    in = std::min(deep, backY - (z.pegR + fit + 0.4));
                if (in < 0.6)
                    continue;
                const double off = std::hypot(p[0] - x, p[2] - backZ) - z.studR;
                d = std::max(d, -std::max(off, std::max(backY - in - p[1], p[1] - z.legD)));
            }
        }
        if (!joints)
            return d;
        // Cut back on the inside at the top, round the hips' web (slice 182: wider than the gap).
        const double half = webHalf(z) + fit;
        d = std::max(d, -box(p, {0, 0, (axle - z.legTopR - 0.2 + z.hipBottom + 1.0) / 2}, {half, z.legD, (z.hipBottom + 1.0 - (axle - z.legTopR - 0.2)) / 2}, 0.0));
        // The hole for the axle's stub, from the inside only.
        const double reach = webHalf(z) + z.pegL + fit;
        return std::max(d, -cylinderX(p, 0, axle, z.pegR + fit, side > 0 ? -z.T : -reach, side > 0 ? reach : z.T));
    };
}

// Where an arm's parts are: the shoulder (on the peg), the elbow (out and down, along the
// torso's slanting side), the wrist (forward) and the hand's middle.
struct ArmLine {
    Vec3 shoulder, elbow, wrist, hand;
};
ArmLine armLine(const Sizes& z, double side, double fit)
{
    const double sx = torsoHalfW(z, z.shoulderZ) + fit + z.armR;
    ArmLine a;
    a.shoulder = {side * sx, 0, z.shoulderZ};
    const double up = z.torsoTop - 0.70 * z.T;  // (the arms as they were under a torso at 70%)
    a.elbow = {side * (sx + 0.035 * z.T), 0, 0.48 * z.T + up};
    a.wrist = {side * (sx + 0.04 * z.T), -0.07 * z.T, 0.43 * z.T + up};
    a.hand = {side * (sx + 0.045 * z.T), -0.07 * z.T - z.handR, 0.41 * z.T + up};
    return a;
}

Field armField(const Sizes& z, double side, double fit, double grip, bool joints = true)
{
    return [=](const Vec3& p) {
        const ArmLine a = armLine(z, side, fit);
        double d = capsule(p, a.shoulder, a.elbow, z.armR);
        d = smoothUnion(d, capsule(p, a.elbow, a.wrist, z.foreR), z.foreR * 0.4);
        // The hand: a C, its hole up and down through it, open at the front.
        const double ring = cylinderZ(p, a.hand[0], a.hand[1], z.handR, a.hand[2] - z.handH / 2, a.hand[2] + z.handH / 2);
        double hand = ring;
        if (grip > 0) {
            hand = std::max(hand, -cylinderZ(p, a.hand[0], a.hand[1], grip / 2 + fit, -z.T, z.T));
            const double slot = 0.75 * grip / 2;
            hand = std::max(hand, -box(p, {a.hand[0], a.hand[1] - z.handR, a.hand[2]}, {slot, z.handR, z.T}, 0.0));
        }
        d = std::min(d, std::max(capsule(p, a.wrist, a.hand, z.foreR * 0.7),
                                 -cylinderZ(p, a.hand[0], a.hand[1], grip > 0 ? grip / 2 + fit : 0.0, -z.T, z.T)));
        d = std::min(d, hand);
        if (joints) {
            // Its peg (slice 162: on the arm, not the torso), from the shoulder's middle into the
            // torso's side, 60% of the way to its middle (its tip short of the hole's end by the fit).
            const double hw = torsoHalfW(z, z.shoulderZ);
            const double tip = hw - shoulderPegIn(z) + fit;
            d = std::min(d, cylinderX(p, 0, z.shoulderZ, z.armHoleR - fit, side > 0 ? tip : a.shoulder[0], side > 0 ? a.shoulder[0] : -tip));
        }
        return d;
    };
}

// An 8-sided post (or its socket) on the hips: half `a` across its flats at its foot, narrowing by
// the taper to its top, its corners rounded; at (x, 0), from z0 up `h`.
double hipPost(const Sizes& z, const Vec3& p, double x, double z0, double h, double grow)
{
    const double t = std::clamp((p[2] - z0) / h, 0.0, 1.0);
    const double a = z.hipPostA - z.hipPostTaper * t + grow, rc = z.hipPostCorner;
    const double px = p[0] - x, py = p[1], c = 0.70710678;
    const double q = std::max({std::abs(px), std::abs(py), std::abs(c * (px + py)), std::abs(c * (px - py))});
    // (rounded: the octagon in by the corner's radius, then out by it, near enough)
    const double flat = q - (a - rc) - rc;
    return std::max(flat, std::max(z0 - p[2], p[2] - (z0 + h)));
}

// The torso (slice 182: the hips are their own part), from the waist up, the head's post on top.
// With `pegs`: the arms' holes in its sides and the hips' posts' sockets in its underside.
Field torsoField(const Sizes& z, bool pegs, double fit = 0.0)
{
    return [=](const Vec3& p) {
        // The torso: narrower and a little thinner at the shoulders than at the waist.
        const double hw = torsoHalfW(z, p[2]), hd = torsoHalfD(z, p[2]);
        const double r = 0.02 * z.T;
        const double qx = std::abs(p[0]) - hw + r, qy = std::abs(p[1]) - hd + r;
        const double qz = std::max(z.hipTop - p[2], p[2] - z.torsoTop) + r;
        double d = len3(std::max(qx, 0.0), std::max(qy, 0.0), std::max(qz, 0.0)) +
                   std::min(std::max({qx, qy, qz}), 0.0) - r;
        // The post the head sits on.
        d = std::min(d, cylinderZ(p, 0, 0, z.postR, z.torsoTop - z.round, z.torsoTop + z.postH));
        if (pegs) {
            // The holes for the arms' pegs, in from each side (slice 162: was a peg right through).
            const double bottom = torsoHalfW(z, z.shoulderZ) - shoulderPegIn(z);
            d = std::max(d, -cylinderX(p, 0, z.shoulderZ, z.armHoleR, bottom, z.T));
            d = std::max(d, -cylinderX(p, 0, z.shoulderZ, z.armHoleR, -z.T, -bottom));
            // The sockets for the hips' posts, up from underneath (the fit all round and above).
            for (const double x : {z.hipPostX, -z.hipPostX})
                d = std::max(d, -hipPost(z, p, x, z.hipTop - 1.0, z.hipPostH + 1.0 + fit, fit));
        }
        return d;
    };
}

// The hips (slice 182: their own part, as the toys'): a band under the torso, two posts on top
// into it, and under it the web between the legs, round about the axle as the legs' tops are,
// with the axle's stubs out to each side. One piece: just the band.
Field hipsField(const Sizes& z, bool pegs, double fit = 0.0)
{
    return [=](const Vec3& p) {
        double d = box(p, {0, 0, (z.hipBottom + z.hipTop) / 2}, {z.bandW / 2, z.bandD / 2, (z.hipTop - z.hipBottom) / 2}, z.round);
        if (!pegs)
            return d;
        for (const double x : {z.hipPostX, -z.hipPostX}) {
            double post = hipPost(z, p, x, z.hipTop - 0.2, z.hipPostH + 0.2, 0.0);
            post = std::max(post, -cylinderZ(p, x, 0, z.hipPostHole, z.hipTop, z.hipTop + z.hipPostH + 1.0));
            d = std::min(d, post);
        }
        const double half = webHalf(z), lugR = z.legTopR - fit;
        d = std::min(d, cylinderX(p, 0, z.axleZ, lugR, -half, half));
        d = std::min(d, box(p, {0, 0, (z.axleZ + z.hipBottom) / 2 + 0.1}, {half, lugR, (z.hipBottom - z.axleZ) / 2 + 0.1}, 0.0));
        d = std::min(d, cylinderX(p, 0, z.axleZ, z.pegR, -(half + z.pegL), half + z.pegL));
        return d;
    };
}

void moveBy(Mesh& m, const Vec3& by)
{
    for (std::size_t i = 0; i + 2 < m.positions.size(); i += 3)
        for (int k = 0; k < 3; ++k)
            m.positions[i + std::size_t(k)] += float(by[std::size_t(k)]);
}

}  // namespace

double headWidthFor(const Settings& s)
{
    return s.headWidth > 0 ? s.headWidth : 10.11 / kStandardHeight * s.height;
}

void check(const Settings& s)
{
    if (!(s.faceInset >= 0.0 && s.faceInset <= 2.0 && s.faceStandOut >= 0.0 && s.faceStandOut <= 3.0))
        throw std::invalid_argument("The face is set into the head 0 to 2 mm, and stands out of it 0 to 3 mm.");
    if (!(s.headWidth >= 0.0 && s.headWidth <= 0.6 * s.height))
        throw std::invalid_argument("The head's width between the points must be at most 60% of the height.");
    if (!(s.height >= kLeastHeight && s.height <= kMostHeight))
        throw std::invalid_argument("The brick figure must be from 20 to 400 mm tall.");
    if (!(s.headSize >= kLeastHeadSize && s.headSize <= kMostHeadSize))
        throw std::invalid_argument("The head's size must be from 60% to 160%.");
    if (!(std::abs(s.headForward) <= 0.2 * s.height))
        throw std::invalid_argument("The head can be moved at most a fifth of the height forward or back.");
    if (!(std::abs(s.headSide) <= 0.2 * s.height))
        throw std::invalid_argument("The head can be moved at most a fifth of the height to either side.");
    if (!(s.postHeight >= 0.5 && s.postHeight <= 0.2 * s.height))
        throw std::invalid_argument("The head's post must be from 0.5 mm to a fifth of the height tall.");
    if (!(s.fit >= 0.0 && s.fit <= 1.0))
        throw std::invalid_argument("The fit must be from 0 to 1 mm.");
    const Sizes z = sizesFor(s);
    if (!(s.postDiameter == 0.0 || (s.postDiameter >= 1.0 && s.postDiameter <= 0.95 * z.torsoTopD)))
        throw std::invalid_argument("The head's post must be at least 1 mm across, and fit on the torso's top: make it "
                                    "thinner, or the figure taller.");
    if (!(s.studHole == 0.0 || (s.studHole >= 1.0 && s.studHole + 0.8 <= z.legW && s.studHole + 0.8 <= z.legD)))
        throw std::invalid_argument("The stud holes are too big for the legs at this height: make them smaller (0: none), "
                                    "or the figure taller.");
    if (shoulderPegIn(z) < s.fit + 1.1 + 0.5 + 0.5)
        throw std::invalid_argument("The arms' clips don't fit in the torso at this height: make the figure taller.");
    if (!(s.grip >= 0.0 && s.grip / 2 + s.fit <= 0.7 * z.handR))
        throw std::invalid_argument("The grip hole is too big for the hands at this height: make it smaller, or the "
                                    "figure taller.");
}

Seat seatFor(const Settings& s)
{
    const Sizes z = sizesFor(s);
    return {z.torsoTop, z.postR, z.postH};
}

std::vector<Part> body(const Settings& s, double coarseness)
{
    check(s);
    const Sizes z = sizesFor(s);
    const double T = z.T;
    const double edge = std::clamp(T / 220.0 * coarseness, 0.1, 3.0);
    const double grip = s.grip;
    const double W = torsoHalfW(z, z.shoulderZ) + 0.12 * T + 2 * z.handR;
    const Vec3 lo{-W, -0.25 * T, -0.01 * T}, hi{W, 0.15 * T, z.torsoTop + z.postH + 0.01 * T};
    if (s.build == Build::OnePiece) {
        const Field torso = torsoField(z, false), hips = hipsField(z, false);
        const Field left = legField(z, 1, 0, false), right = legField(z, -1, 0, false);
        const Field la = armField(z, 1, 0, grip, false), ra = armField(z, -1, 0, grip, false);
        // The legs joined to the hips (the axle's room filled).
        const Field fill = [&](const Vec3& p) {
            return box(p, {0, 0, (z.axleZ + z.hipBottom) / 2}, {z.hipW / 2, z.legD / 2 - z.round, (z.hipBottom - z.axleZ) / 2 + 0.01 * T},
                       z.round);
        };
        const Field all = [&](const Vec3& p) {
            return std::min({torso(p), hips(p), left(p), right(p), la(p), ra(p), fill(p)});
        };
        return {{"Body", meshOf(all, lo, hi, edge)}};
    }
    std::vector<Part> out;
    out.push_back({"Torso", meshOf(torsoField(z, true, s.fit), {-W, -0.15 * T, z.hipTop - 0.02 * T}, hi, edge)});
    out.push_back({"Left arm", meshOf(armField(z, 1, s.fit, grip), {0, lo[1], 0.3 * T}, hi, edge)});
    out.push_back({"Right arm", meshOf(armField(z, -1, s.fit, grip), {-W, lo[1], 0.3 * T}, {0, hi[1], hi[2]}, edge)});
    out.push_back({"Left leg", meshOf(legField(z, 1, s.fit), {0, lo[1], lo[2]}, {W, hi[1], z.hipBottom + z.round}, edge)});
    out.push_back({"Right leg", meshOf(legField(z, -1, s.fit), {-W, lo[1], lo[2]}, {0, hi[1], z.hipBottom + z.round},
                                       edge)});
    // The hips, their own part (slice 182), last (so the others keep their places).
    out.push_back({"Hips", meshOf(hipsField(z, true, s.fit), {-z.bandW / 2 - z.pegL, -z.bandD / 2 - 0.1, z.axleZ - z.legTopR - 0.1},
                                  {z.bandW / 2 + z.pegL, z.bandD / 2 + 0.1, z.hipTop + z.hipPostH + 0.1}, edge)});
    for (const Part& p : out)
        if (p.mesh.empty())
            throw std::invalid_argument("The " + p.name + " came out empty: make the figure taller.");
    // The arms clip in (slice 180). Each peg's tip has a rim 0.1 mm bigger all round than the hole's
    // mouth (sloped up to over 0.3 mm, then 0.6 mm long) and a 0.2 mm slit standing upright along
    // it, out to the torso's side, so its halves squeeze together through the mouth; inside, the
    // hole's 0.2 mm bigger than the mouth, so the rim springs out behind it. Cut exactly, after:
    // finer than the body's own mesh.
    {
        const double hw = torsoHalfW(z, z.shoulderZ), bottom = hw - shoulderPegIn(z), tip = bottom + s.fit;
        const double mouth = z.armHoleR, peg = z.armHoleR - s.fit, rim = mouth + 0.1, inside = mouth + 0.2;
        const double rise = 0.3, rimL = 0.6, wide = tip + rise + rimL + 0.2;
        const auto solidOf = [](const Mesh& m) { return meshkernel::fromTriangles(m.positions, m.indices); };
        const auto meshFrom = [](const MeshSolid& m) {
            Mesh out2;
            meshkernel::triangles(m, out2.positions, out2.indices);
            return out2;
        };
        MeshSolid torso = solidOf(out[0].mesh);
        for (const int side : {1, 2}) {
            const double sg = side == 1 ? 1.0 : -1.0;
            const auto xs = [&](double a, double b) { return std::array<double, 2>{std::min(sg * a, sg * b), std::max(sg * a, sg * b)}; };
            // The mouth exactly (the body's mesh rounds it), and wider inside.
            const auto m = xs(bottom, hw + 1.0), w = xs(bottom, wide);
            torso = meshkernel::subtracted(torso, {latheX(0, z.shoulderZ, {{m[0], mouth}, {m[1], mouth}}),
                                                   latheX(0, z.shoulderZ, {{w[0], inside}, {w[1], inside}})});
            // The rim, and the slit.
            std::vector<std::array<double, 2>> rimProfile{{tip, peg}, {tip + rise, rim}, {tip + rise + rimL, rim}};
            for (auto& pt : rimProfile)
                pt[0] *= sg;
            if (sg < 0)
                std::reverse(rimProfile.begin(), rimProfile.end());  // (a lathe's profile rises in x)
            MeshSolid arm = meshkernel::merged({solidOf(out[std::size_t(side)].mesh), latheX(0, z.shoulderZ, rimProfile)});
            const auto sl = xs(tip - 0.05, hw + s.fit);
            arm = meshkernel::subtracted(arm, {boxSolid({sl[0], -0.1, z.shoulderZ - rim - 0.1}, {sl[1], 0.1, z.shoulderZ + rim + 0.1})});
            out[std::size_t(side)].mesh = meshFrom(arm);
        }
        out[0].mesh = meshFrom(torso);
    }
    return out;
}

namespace {

// What's on the `up` side of the plane through `point`, and of that only the pieces its cut goes
// through near `point` (the neck): a piece standing clear above it (a raised hand) isn't kept.
MeshSolid aboveCut(const MeshSolid& solid, const Vec3& point, const Vec3& up)
{
    const MeshSolid above = meshkernel::trimmed(solid, point, up);
    std::vector<MeshSolid> parts = meshkernel::pieces(above);
    if (parts.size() <= 1)
        return above;
    // Each piece's nearest point on the cut to `point`.
    const auto nearOnCut = [&](const MeshSolid& p) {
        Mesh m = meshkernel::displayMesh(p);
        double best = 1e300;
        for (std::size_t i = 0; i + 2 < m.positions.size(); i += 3) {
            const Vec3 q{m.positions[i], m.positions[i + 1], m.positions[i + 2]};
            const double along = (q[0] - point[0]) * up[0] + (q[1] - point[1]) * up[1] + (q[2] - point[2]) * up[2];
            if (std::abs(along) > 0.05)
                continue;
            best = std::min(best, len3(q[0] - point[0], q[1] - point[1], q[2] - point[2]));
        }
        return best;
    };
    std::size_t keep = 0;
    double nearest = 1e300;
    for (std::size_t i = 0; i < parts.size(); ++i)
        if (const double d = nearOnCut(parts[i]); d < nearest)
            nearest = d, keep = i;
    return parts[keep];
}

// The room for the torso (slice 176): its sides, front and back sloping in to its top as the torso
// does, the fit round them, from below the hips up to the torso's top; down to the plate under that.
MeshSolid torsoRoom(const Sizes& z, double fit)
{
    const double top = z.torsoTop, low = z.hipTop;
    const auto frustum = [](double z0, double w0, double d0, double z1, double w1, double d1) {
        Mesh m;
        for (const auto& [zz, w, d] : {std::tuple{z0, w0, d0}, std::tuple{z1, w1, d1}})
            for (const auto& [sx, sy] : {std::pair{-1.0, -1.0}, std::pair{1.0, -1.0}, std::pair{1.0, 1.0}, std::pair{-1.0, 1.0}})
                m.positions.insert(m.positions.end(), {float(sx * w), float(sy * d), float(zz)});
        const std::uint32_t quads[6][4] = {{0, 3, 2, 1}, {4, 5, 6, 7}, {0, 1, 5, 4}, {1, 2, 6, 5}, {2, 3, 7, 6}, {3, 0, 4, 7}};
        for (const auto& q : quads)
            m.indices.insert(m.indices.end(), {q[0], q[1], q[2], q[0], q[2], q[3]});
        return meshkernel::fromTriangles(m.positions, m.indices);
    };
    const double wl = torsoHalfW(z, low) + fit, dl = torsoHalfD(z, low) + fit;
    return meshkernel::merged({frustum(low, wl, dl, top, torsoHalfW(z, top) + fit, torsoHalfD(z, top) + fit),
                               frustum(-1.0, wl, dl, low + 0.01, wl, dl)});
}

// The head as it comes off the figure (plate coordinates): the solid, the middle of its
// cut, the way up into it, and the neck's thickness there.
struct Cut {
    MeshSolid head;
    Vec3 point{0, 0, 0};
    Vec3 up{0, 0, 1};
    double neck = 0.0;
};

Cut headOf(const Document& doc, ObjectId figure, const rig::Points& points, const Settings& s)
{
    const Transform toPlate = doc.worldTransform(figure);
    Cut out;
    if (!s.headMask.empty() && !s.longHair) {
        // What's masked, cut flat through the mask's edge (joined-up triangles, so the edge
        // can be followed round).
        std::vector<float> pos;
        std::vector<std::uint32_t> idx;
        meshkernel::triangles(doc.meshSolid(figure), pos, idx);
        for (std::size_t i = 0; i + 2 < pos.size(); i += 3) {
            const Vec3 p = toPlate.apply(Vec3{pos[i], pos[i + 1], pos[i + 2]});
            for (std::size_t k = 0; k < 3; ++k)
                pos[i + k] = float(p[k]);
        }
        const mask::Pieces pieces = mask::split(pos, idx, s.headMask, MaskCut::Flat);
        if (pieces.keySpots.empty())
            throw std::invalid_argument("The mask's edge must go round the neck once: paint the whole head.");
        const mask::KeySpot spot = *std::max_element(pieces.keySpots.begin(), pieces.keySpots.end(),
                                                     [](const auto& a, const auto& b) { return a.reach < b.reach; });
        out.head = meshkernel::fromTriangles(pieces.masked.positions, pieces.masked.indices);
        out.point = spot.point;
        out.neck = spot.room;
        Vec3 c{0, 0, 0};
        const std::size_t count = pieces.masked.positions.size() / 3;
        for (std::size_t i = 0; i < count; ++i)
            for (int k = 0; k < 3; ++k)
                c[std::size_t(k)] += pieces.masked.positions[3 * i + std::size_t(k)] / double(count);
        // The head is up top: a mask low on the shape isn't on it (by the shape's own height, not
        // its skeleton, so a bust or a head on its own is fine too: slice 176).
        const Bounds whole = doc.worldBounds(figure);
        if (c[2] < double(whole.min[2]) + 0.45 * double(whole.size()[2]))
            throw std::invalid_argument("The mask isn't over the head: paint the whole head, down to where it should "
                                        "come off the neck.");
        const double l = len3(spot.normal[0], spot.normal[1], spot.normal[2]);
        out.up = l > 1e-9 ? Vec3{spot.normal[0] / l, spot.normal[1] / l, spot.normal[2] / l} : Vec3{0, 0, 1};
        if ((c[0] - out.point[0]) * out.up[0] + (c[1] - out.point[1]) * out.up[1] + (c[2] - out.point[2]) * out.up[2] < 0)
            out.up = {-out.up[0], -out.up[1], -out.up[2]};
    } else {
        // Everything above the neck's cut (see figurestyle::neckCut) that the cut goes through by
        // the neck: all the head and hair, however big, on a full figure, a bust or a head alone
        // (slice 176; it was only what the skeleton's head reached, which a bust's doesn't fit).
        // Anything else above it (a hand raised over the head) isn't the head.
        Mesh surface = *doc.mesh(figure);
        for (std::size_t i = 0; i + 2 < surface.positions.size(); i += 3) {
            const Vec3 p = toPlate.apply(Vec3{surface.positions[i], surface.positions[i + 1], surface.positions[i + 2]});
            for (std::size_t k = 0; k < 3; ++k)
                surface.positions[i + k] = float(p[k]);
        }
        const figurestyle::NeckCut nc = figurestyle::neckCut(surface, points, s.raise, s.tilt);
        const MeshSolid placed = meshkernel::transformed(doc.meshSolid(figure), toPlate);
        out.head = aboveCut(placed, nc.point, nc.normal);
        out.point = nc.point;
        out.up = nc.normal;
        out.neck = nc.radius;
        if (s.longHair && !s.headMask.empty()) {
            // And the long hair painted below it, joined on: all the figure that's nearer the painted
            // surface than the rest, a neck's width in at most (slice 178: it was the painted skin
            // capped across its edge, paper thin where the hair hangs, or on a hollow scan).
            const mask::Field paint(s.headMask);
            const double depth = std::max(2.0 * nc.radius, 0.02 * double(meshkernel::bounds(placed).radius()));
            const MeshSolid near = solidify::nearestTo(surface, [&](const Vec3& p) { return paint.masked(p); }, depth,
                                                       std::max(0.05, nc.radius / 25));
            if (meshkernel::isEmpty(near))
                throw std::invalid_argument("Nothing's painted: paint the hair that hangs below the cut.");
            const MeshSolid hair = meshkernel::intersected({placed, near});
            if (!meshkernel::isEmpty(hair))
                out.head = meshkernel::merged({out.head, hair});
        }
    }
    if (meshkernel::isEmpty(out.head))
        throw std::invalid_argument("The head couldn't be found: check the figure stands up straight, facing the "
                                    "front, or paint a mask over the head.");
    return out;
}

// How the head is stood up (its cut's middle to the origin, the cut's way up to +Z) and its size
// (by its height over the cut, or the two points across its face).
std::pair<Transform, double> placing(const Cut& cut, const Settings& s, const MeshSolid& head)
{
    const Vec3 n = cut.up;
    // Rotation taking n to +Z (Rodrigues), then the scale, about the cut's middle.
    const Vec3 up{0, 0, 1};
    const Vec3 k{n[1] * up[2] - n[2] * up[1], n[2] * up[0] - n[0] * up[2], n[0] * up[1] - n[1] * up[0]};
    const double sinA = len3(k[0], k[1], k[2]), cosA = n[2];
    double R[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    if (sinA > 1e-9) {
        const Vec3 a{k[0] / sinA, k[1] / sinA, k[2] / sinA};
        const double K[3][3] = {{0, -a[2], a[1]}, {a[2], 0, -a[0]}, {-a[1], a[0], 0}};
        for (int r = 0; r < 3; ++r)
            for (int c = 0; c < 3; ++c) {
                double kk = 0;
                for (int q = 0; q < 3; ++q)
                    kk += K[r][q] * K[q][c];
                R[r][c] += sinA * K[r][c] + (1 - cosA) * kk;
            }
    }
    Transform turn;
    for (int r = 0; r < 3; ++r) {
        double o = 0;
        for (int c = 0; c < 3; ++c) {
            turn.m[std::size_t(r)][std::size_t(c)] = R[r][c];
            o += R[r][c] * cut.point[std::size_t(c)];
        }
        turn.m[std::size_t(r)][3] = -o;  // the cut's middle to the origin
    }
    const Bounds hb = meshkernel::bounds(head, turn);
    const double tall = std::max(1e-6, double(hb.max[2]));
    const Sizes z = sizesFor(s);
    double scale = (z.T - z.torsoTop - z.collarH) * s.headSize / tall;  // (the rest of the height over the collar)
    if (s.headWidthPoints) {
        // By the two points instead: their distance across (along the cut, ignoring height).
        const Vec3 a = turn.apply((*s.headWidthPoints)[0]), b = turn.apply((*s.headWidthPoints)[1]);
        const double across = std::hypot(a[0] - b[0], a[1] - b[1]);
        if (across < 1e-3)
            throw std::invalid_argument("The two points on the head are in the same place: click one each side of the face.");
        scale = headWidthFor(s) * s.headSize / across;
    }
    return {turn, scale};
}

}  // namespace

namespace {

// Slice 183: a face lifted off the figure as heights over the brick head's surface (mm; 0 outside
// it), across (u: along the head's surface from the middle of its front, +X its left) and up (v: from
// the bottom of the head's body).
struct FaceMap {
    double u0 = 0, v0 = 0, cell = 1;
    int nu = 0, nv = 0;
    std::vector<float> o;
    double at(double u, double v) const
    {
        if (nu < 2 || nv < 2)
            return 0.0;
        const double x = (u - u0) / cell - 0.5, y = (v - v0) / cell - 0.5;
        const int i = int(std::floor(x)), j = int(std::floor(y));
        if (i < -1 || j < -1 || i >= nu || j >= nv)
            return 0.0;
        const double fx = x - i, fy = y - j;
        const auto g = [&](int a, int b) { return a < 0 || b < 0 || a >= nu || b >= nv ? 0.0 : double(o[std::size_t(b) * std::size_t(nu) + std::size_t(a)]); };
        return (g(i, j) * (1 - fx) + g(i + 1, j) * fx) * (1 - fy) + (g(i, j + 1) * (1 - fx) + g(i + 1, j + 1) * fx) * fy;
    }
};

Vec3 sub3(const Vec3& a, const Vec3& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
double dot3(const Vec3& a, const Vec3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
Vec3 cross3(const Vec3& a, const Vec3& b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
Vec3 unit3(const Vec3& a)
{
    const double l = std::sqrt(dot3(a, a));
    return l > 1e-12 ? Vec3{a[0] / l, a[1] / l, a[2] / l} : Vec3{0, 0, 0};
}
Vec3 scaled3(const Vec3& a, double k) { return {a[0] * k, a[1] * k, a[2] * k}; }

// The face off the figure's surface (plate coordinates), for a head `width` mm across its face
// (round: along its front; flat: across the flat) and `height` tall.
FaceMap faceMap(const Mesh& surface, const Settings& s, double width, double height, double sc)
{
    // Its frame: out of the face (f), up it, and to the figure's left (l); where it's anchored on
    // the head; how big it's made.
    Vec3 origin{0, 0, 0}, f{0, -1, 0}, up{0, 0, 1};
    double k = 1.0, anchorV = 0.5 * height;
    const bool painted = !s.faceMask.empty();
    std::function<bool(const Vec3&)> inFace;
    mask::Field paint(s.faceMask);
    const auto normalNear = [&](const Vec3& c, double r, const std::function<bool(const Vec3&)>& keep) {
        Vec3 n{0, 0, 0}, centre{0, 0, 0};
        double area = 0;
        for (std::size_t t = 0; t + 2 < surface.indices.size(); t += 3) {
            const auto P = [&](int q) {
                const std::size_t i = surface.indices[t + std::size_t(q)];
                return Vec3{surface.positions[3 * i], surface.positions[3 * i + 1], surface.positions[3 * i + 2]};
            };
            const Vec3 a = P(0), b = P(1), cc = P(2);
            const Vec3 m{(a[0] + b[0] + cc[0]) / 3, (a[1] + b[1] + cc[1]) / 3, (a[2] + b[2] + cc[2]) / 3};
            if (r > 0 ? dot3(sub3(m, c), sub3(m, c)) > r * r : !keep(m))
                continue;
            const Vec3 nn = cross3(sub3(b, a), sub3(cc, a));
            const double ar = std::sqrt(dot3(nn, nn)) / 2;
            n = {n[0] + nn[0], n[1] + nn[1], n[2] + nn[2]};
            centre = {centre[0] + m[0] * ar, centre[1] + m[1] * ar, centre[2] + m[2] * ar};
            area += ar;
        }
        return std::pair<Vec3, Vec3>{unit3(n), area > 0 ? scaled3(centre, 1.0 / area) : c};
    };
    // Region in the frame's own (unscaled) coordinates: x to the left, y up.
    double ex = 0, ey0 = 0, ea = 1, eb = 1;
    if (painted) {
        const auto [n, c] = normalNear({0, 0, 0}, 0.0, [&](const Vec3& m) { return paint.masked(m); });
        if (dot3(n, n) < 0.5)
            throw std::invalid_argument("Nothing's painted on the face: paint over it (eyes, nose, mouth, chin).");
        f = n;
        origin = c;
        up = unit3(sub3({0, 0, 1}, scaled3(f, f[2])));
        if (dot3(up, up) < 0.5)
            throw std::invalid_argument("The painted face is looking straight up or down: paint it from the front.");
        inFace = [&](const Vec3& m) { return paint.masked(m); };
    } else if (s.facePoints) {
        const Vec3 e1 = (*s.facePoints)[0], e2 = (*s.facePoints)[1], chin = (*s.facePoints)[2];
        const Vec3 mid = scaled3({e1[0] + e2[0], e1[1] + e2[1], e1[2] + e2[2]}, 0.5);
        up = unit3(sub3(mid, chin));
        const double eyes = std::sqrt(dot3(sub3(e2, e1), sub3(e2, e1)));
        const double dChin = dot3(sub3(mid, chin), up);
        if (!(eyes > 1e-6) || !(dChin > 0.3 * eyes))
            throw std::invalid_argument("Click the two eyes, then the chin under them.");
        Vec3 l = unit3(sub3(sub3(e2, e1), scaled3(up, dot3(sub3(e2, e1), up))));
        f = cross3(l, up);
        const auto [n, c] = normalNear(mid, 0.8 * eyes, {});
        (void)c;
        if (dot3(f, n) < 0)
            f = scaled3(f, -1.0);
        origin = mid;
        // The oval: from over the brows to under the chin, as wide as the cheeks.
        const double top = 0.6 * dChin, bottom = -1.12 * dChin;
        ey0 = (top + bottom) / 2;
        eb = (top - bottom) / 2;
        ea = 1.05 * eyes;
        ex = 0;
        k = 0.36 * width / 0.78 / eyes;  // (the eyes the toys' apart: 36% of the head across)
        anchorV = 0.57 * height;
    } else {
        throw std::invalid_argument("Paint the face, or click its eyes and chin.");
    }
    const Vec3 l = cross3(up, f);
    const auto local = [&](const Vec3& p) {
        const Vec3 d = sub3(p, origin);
        return Vec3{dot3(d, l), dot3(d, up), dot3(d, f)};
    };
    if (!painted)
        inFace = [&](const Vec3& m) {
            const Vec3 q = local(m);
            const double a = (q[0] - ex) / ea, b = (q[1] - ey0) / eb;
            return a * a + b * b <= 1.0;
        };
    // The face's triangles that look out of it, in the frame.
    std::vector<std::array<Vec3, 3>> tris;
    double x0 = 1e300, x1 = -1e300, y0 = 1e300, y1 = -1e300;
    for (std::size_t t = 0; t + 2 < surface.indices.size(); t += 3) {
        std::array<Vec3, 3> q;
        Vec3 m{0, 0, 0};
        for (int c = 0; c < 3; ++c) {
            const std::size_t i = surface.indices[t + std::size_t(c)];
            const Vec3 p{surface.positions[3 * i], surface.positions[3 * i + 1], surface.positions[3 * i + 2]};
            m = {m[0] + p[0] / 3, m[1] + p[1] / 3, m[2] + p[2] / 3};
            q[std::size_t(c)] = local(p);
        }
        if (!inFace(m))
            continue;
        const Vec3 nn = cross3(sub3(q[1], q[0]), sub3(q[2], q[0]));
        if (nn[2] <= 0)
            continue;  // (facing away: the back of the face)
        tris.push_back(q);
        for (const Vec3& v : q) {
            x0 = std::min(x0, v[0]);
            x1 = std::max(x1, v[0]);
            y0 = std::min(y0, v[1]);
            y1 = std::max(y1, v[1]);
        }
    }
    if (tris.size() < 20)
        throw std::invalid_argument("Too little of the face was found: paint more of it, or click the eyes and chin again.");
    if (painted) {
        k = 0.95 * width / (x1 - x0);  // (the painted face as wide as the head's face)
        if (k * (y1 - y0) > 0.95 * height)
            k = 0.95 * height / (y1 - y0);
    }
    // Its heights on a grid (mm on the head), the frontmost where triangles overlap.
    FaceMap map;
    map.cell = 0.05 * sc;
    map.nu = std::max(2, int(std::ceil((x1 - x0) * k / map.cell)) + 1);
    map.nv = std::max(2, int(std::ceil((y1 - y0) * k / map.cell)) + 1);
    if (std::size_t(map.nu) * std::size_t(map.nv) > 4'000'000u)
        throw std::invalid_argument("The face is too big to work with.");
    const double ax = painted ? (x0 + x1) / 2 : 0.0, ay = painted ? (y0 + y1) / 2 : 0.0;
    map.u0 = (x0 - ax) * k;
    map.v0 = (y0 - ay) * k + anchorV;
    const std::size_t n = std::size_t(map.nu) * std::size_t(map.nv);
    std::vector<double> w(n, -1e300);
    for (const auto& q : tris) {
        double px[3], py[3], pw[3];
        for (int c = 0; c < 3; ++c) {
            px[c] = ((q[std::size_t(c)][0] - ax) * k - map.u0) / map.cell - 0.5;
            py[c] = ((q[std::size_t(c)][1] - ay) * k + anchorV - map.v0) / map.cell - 0.5;
            pw[c] = q[std::size_t(c)][2] * k;
        }
        const int i0 = std::max(0, int(std::floor(std::min({px[0], px[1], px[2]})))), i1 = std::min(map.nu - 1, int(std::ceil(std::max({px[0], px[1], px[2]}))));
        const int j0 = std::max(0, int(std::floor(std::min({py[0], py[1], py[2]})))), j1 = std::min(map.nv - 1, int(std::ceil(std::max({py[0], py[1], py[2]}))));
        const double den = (py[1] - py[2]) * (px[0] - px[2]) + (px[2] - px[1]) * (py[0] - py[2]);
        if (std::abs(den) < 1e-12)
            continue;
        for (int j = j0; j <= j1; ++j)
            for (int i = i0; i <= i1; ++i) {
                const double a = ((py[1] - py[2]) * (i - px[2]) + (px[2] - px[1]) * (j - py[2])) / den;
                const double b = ((py[2] - py[0]) * (i - px[2]) + (px[0] - px[2]) * (j - py[2])) / den;
                const double c = 1 - a - b;
                if (a < -1e-6 || b < -1e-6 || c < -1e-6)
                    continue;
                double& cellW = w[std::size_t(j) * std::size_t(map.nu) + std::size_t(i)];
                cellW = std::max(cellW, a * pw[0] + b * pw[1] + c * pw[2]);
            }
    }
    // Its level: the face itself smoothed broadly (normalised: only its own cells), so what's left
    // is its features (nose, brows, lips up; eye sockets, the mouth's corners down), not its curve
    // round the head, which the head's own roundness gives.
    const auto valid = [&](int i, int j) { return i >= 0 && j >= 0 && i < map.nu && j < map.nv && w[std::size_t(j) * std::size_t(map.nu) + std::size_t(i)] > -1e299; };
    std::vector<double> level(n, 0.0);
    {
        const double sigma = 0.15 * width / map.cell;
        const int reach = int(std::ceil(3 * sigma));
        std::vector<double> kern(std::size_t(2 * reach + 1));
        for (int t = -reach; t <= reach; ++t)
            kern[std::size_t(t + reach)] = std::exp(-0.5 * t * t / (sigma * sigma));
        // First its overall curve, a quadratic through it all (least squares)...
        double A[6][7] = {};
        for (int j = 0; j < map.nv; ++j)
            for (int i = 0; i < map.nu; ++i) {
                const std::size_t c = std::size_t(j) * std::size_t(map.nu) + std::size_t(i);
                if (!(w[c] > -1e299))
                    continue;
                const double x = double(i) / map.nu - 0.5, y = double(j) / map.nv - 0.5;
                const double r[6] = {1, x, y, x * x, x * y, y * y};
                for (int a2 = 0; a2 < 6; ++a2) {
                    for (int b2 = 0; b2 < 6; ++b2)
                        A[a2][b2] += r[a2] * r[b2];
                    A[a2][6] += r[a2] * w[c];
                }
            }
        double q[6] = {0, 0, 0, 0, 0, 0};
        {
            bool ok = true;
            for (int col = 0; col < 6 && ok; ++col) {  // (Gaussian elimination, partial pivoting)
                int best = col;
                for (int r2 = col + 1; r2 < 6; ++r2)
                    if (std::abs(A[r2][col]) > std::abs(A[best][col]))
                        best = r2;
                if (std::abs(A[best][col]) < 1e-12) {
                    ok = false;
                    break;
                }
                for (int c2 = 0; c2 < 7; ++c2)
                    std::swap(A[col][c2], A[best][c2]);
                for (int r2 = 0; r2 < 6; ++r2)
                    if (r2 != col) {
                        const double f2 = A[r2][col] / A[col][col];
                        for (int c2 = col; c2 < 7; ++c2)
                            A[r2][c2] -= f2 * A[col][c2];
                    }
            }
            if (ok)
                for (int r2 = 0; r2 < 6; ++r2)
                    q[r2] = A[r2][6] / A[r2][r2];
        }
        const auto curve = [&](int i, int j) {
            const double x = double(i) / map.nu - 0.5, y = double(j) / map.nv - 0.5;
            return q[0] + q[1] * x + q[2] * y + q[3] * x * x + q[4] * x * y + q[5] * y * y;
        };
        // ...then what's left of it smoothed broadly on top.
        std::vector<double> sw(n, 0.0), sv(n, 0.0), tw(n, 0.0), tv(n, 0.0);
        for (int j = 0; j < map.nv; ++j)
            for (int i = 0; i < map.nu; ++i) {
                const std::size_t c = std::size_t(j) * std::size_t(map.nu) + std::size_t(i);
                if (w[c] > -1e299) {
                    sw[c] = w[c] - curve(i, j);
                    sv[c] = 1.0;
                }
            }
        for (int j = 0; j < map.nv; ++j)  // along u
            for (int i = 0; i < map.nu; ++i) {
                double a = 0, b = 0;
                for (int t = std::max(-reach, -i); t <= std::min(reach, map.nu - 1 - i); ++t) {
                    const std::size_t q = std::size_t(j) * std::size_t(map.nu) + std::size_t(i + t);
                    a += kern[std::size_t(t + reach)] * sw[q];
                    b += kern[std::size_t(t + reach)] * sv[q];
                }
                tw[std::size_t(j) * std::size_t(map.nu) + std::size_t(i)] = a;
                tv[std::size_t(j) * std::size_t(map.nu) + std::size_t(i)] = b;
            }
        for (int j = 0; j < map.nv; ++j)  // then along v
            for (int i = 0; i < map.nu; ++i) {
                double a = 0, b = 0;
                for (int t = std::max(-reach, -j); t <= std::min(reach, map.nv - 1 - j); ++t) {
                    const std::size_t q = std::size_t(j + t) * std::size_t(map.nu) + std::size_t(i);
                    a += kern[std::size_t(t + reach)] * tw[q];
                    b += kern[std::size_t(t + reach)] * tv[q];
                }
                level[std::size_t(j) * std::size_t(map.nu) + std::size_t(i)] = curve(i, j) + (b > 1e-9 ? a / b : 0.0);
            }
    }
    // How far each cell is in from the face's edge (cells, roughly: in steps).
    std::vector<int> in(n, 0);
    std::deque<std::size_t> front;
    for (int j = 0; j < map.nv; ++j)
        for (int i = 0; i < map.nu; ++i)
            if (!valid(i, j)) {
                in[std::size_t(j) * std::size_t(map.nu) + std::size_t(i)] = 0;
                front.push_back(std::size_t(j) * std::size_t(map.nu) + std::size_t(i));
            } else {
                in[std::size_t(j) * std::size_t(map.nu) + std::size_t(i)] = -1;
                if (i == 0 || j == 0 || i == map.nu - 1 || j == map.nv - 1) {
                    in[std::size_t(j) * std::size_t(map.nu) + std::size_t(i)] = 1;
                    front.push_back(std::size_t(j) * std::size_t(map.nu) + std::size_t(i));
                }
            }
    while (!front.empty()) {
        const std::size_t c = front.front();
        front.pop_front();
        const int i = int(c % std::size_t(map.nu)), j = int(c / std::size_t(map.nu));
        for (int dj = -1; dj <= 1; ++dj)
            for (int di = -1; di <= 1; ++di) {
                const int a = i + di, b = j + dj;
                if (a < 0 || b < 0 || a >= map.nu || b >= map.nv)
                    continue;
                const std::size_t q = std::size_t(b) * std::size_t(map.nu) + std::size_t(a);
                if (in[q] == -1) {
                    in[q] = in[c] + 1;
                    front.push_back(q);
                }
            }
    }
    // Pressed into the depth allowed (the most pressed most): up out of the head to faceStandOut at
    // most, down into it to faceInset; eased in at the edge.
    const double feather = std::max(0.4 * sc, 0.1 * width);
    const auto press = [](double r, double most) { return most > 1e-6 ? most * std::tanh(r / most) : 0.0; };
    map.o.assign(n, 0.0f);
    for (int j = 0; j < map.nv; ++j)
        for (int i = 0; i < map.nu; ++i) {
            const std::size_t c = std::size_t(j) * std::size_t(map.nu) + std::size_t(i);
            if (!valid(i, j))
                continue;
            const double r = w[c] - level[c];
            const double pressed = r > 0 ? press(r, s.faceStandOut) : press(r, s.faceInset);
            const double t = std::clamp(in[c] * map.cell / feather, 0.0, 1.0);
            map.o[c] = float(t * t * (3 - 2 * t) * pressed);
        }
    return map;
}

}  // namespace

namespace {
MeshSolid brickHead(const Document& doc, ObjectId figure, const Settings& s, bool preview, bool socket)
{
    const Sizes z = sizesFor(s);
    const double sc = s.height / kStandardHeight;
    const double R = 10.11 / 2 * sc, H = 9.74 * sc, rr = 1.75 * sc;
    const double zb = z.collarH, zt = zb + H;
    const double studO = (3.08 / 2 + 0.90) * sc, studI = 3.08 / 2 * sc, studH = 2.0 * sc;
    const bool flat = s.headStyle == HeadStyle::BrickFlat;
    const double yFlat = 0.7 * R;  // (the flat front's in from the round)
    const double faceWidth = flat ? 2 * std::sqrt(R * R - yFlat * yFlat) : 0.78 * 2 * R;
    // The figure's surface, on the plate.
    const auto shown = doc.mesh(figure);
    if (!shown)
        throw std::invalid_argument("Choose a figure on the plate.");
    Mesh surface = *shown;
    const Transform toPlate = doc.worldTransform(figure);
    for (std::size_t i = 0; i + 2 < surface.positions.size(); i += 3) {
        const Vec3 p = toPlate.apply(Vec3{surface.positions[i], surface.positions[i + 1], surface.positions[i + 2]});
        for (std::size_t k = 0; k < 3; ++k)
            surface.positions[i + k] = float(p[k]);
    }
    const FaceMap face = faceMap(surface, s, faceWidth, H, sc);
    const double fit = s.fit;
    const Field field = [&](const Vec3& p) {
        const double v = p[2] - zb;
        // The body: round (its front pushed out or in by the face), or flat in front with the face on it.
        double radius = R;
        if (!flat && p[1] < 0.3 * R) {
            const double u = std::atan2(p[0], -p[1]) * R;
            radius += face.at(u, v);
        }
        const double rho = std::hypot(p[0], p[1]);
        const double dr = rho - (radius - rr), dz = std::abs(p[2] - (zb + zt) / 2) - (H / 2 - rr);
        double d = std::hypot(std::max(dr, 0.0), std::max(dz, 0.0)) + std::min(std::max(dr, dz), 0.0) - rr;
        if (flat)
            d = std::max(d, -p[1] - (yFlat + face.at(p[0], v)));
        // The collar under it, the hollow stud on top.
        d = std::min(d, cylinderZ(p, 0, 0, z.collarR, 0.0, zb + 0.2 * sc));
        d = std::min(d, std::max(cylinderZ(p, 0, 0, studO, zt - 0.3 * sc, zt + studH), -cylinderZ(p, 0, 0, studI, zt + 0.2 * sc, zt + studH + 1.0)));
        if (socket)  // the post's socket, the fit all round and above it
            d = std::max(d, -cylinderZ(p, 0, 0, z.postR + fit, -1.0, z.postH + fit));
        return d;
    };
    const double edge = (preview ? 0.12 : 0.05) * sc;
    const double m = R + s.faceStandOut + 0.3 * sc;
    const Mesh made = meshOf(field, {-m, -m, -0.1}, {m, m, zt + studH + 0.1}, edge);
    MeshSolid head = meshkernel::fromTriangles(made.positions, made.indices);
    // On the torso's top, centred on the post.
    Transform up;
    up.m[2][3] = z.torsoTop;
    return meshkernel::transformed(head, up);
}
}  // namespace

namespace {
MeshSolid ownHead(const Document& doc, ObjectId figure, const rig::Points& points, const Settings& s, const Sizes& z, bool preview);
std::vector<Part> assemble(const Document& doc, ObjectId figure, const Settings& s, const Sizes& z, MeshSolid head, bool preview);
}  // namespace

std::vector<Part> build(const Document& doc, ObjectId figure, const rig::Points& points, const Settings& s,
                        bool preview)
{
    check(s);
    if (!doc.find(figure) || !doc.isTopLevel(figure))
        throw std::invalid_argument("Choose a figure on the plate.");
    const Sizes z = sizesFor(s);
    MeshSolid head;
    if (s.headStyle != HeadStyle::Own) {
        // A standard brick head with the figure's face on it (slice 183), its collar and socket its own.
        head = brickHead(doc, figure, s, preview, s.build == Build::Parts && !preview);
    } else {
        head = ownHead(doc, figure, points, s, z, preview);
    }
    return assemble(doc, figure, s, z, std::move(head), preview);
}

namespace {

MeshSolid ownHead(const Document& doc, ObjectId figure, const rig::Points& points, const Settings& s, const Sizes& z, bool preview)
{
    Cut cut = headOf(doc, figure, points, s);
    MeshSolid head = cut.head;

    // Sized and set on the body: its cut face down on the torso's top, upright, facing the
    // front as it did.
    const auto [turn, scale] = placing(cut, s, head);
    head = meshkernel::transformed(head, turn);
    Transform grow;
    for (int r = 0; r < 3; ++r)
        grow.m[std::size_t(r)][std::size_t(r)] = scale;
    grow.m[0][3] = s.headSide;
    grow.m[1][3] = -s.headForward;  // the figure faces -Y
    grow.m[2][3] = z.torsoTop + z.collarH;  // (on its collar: slice 177)
    head = meshkernel::transformed(head, grow);
    // Nothing where the torso goes (slice 176: long hair hanging past the shoulders, squared off
    // round it, with the fit).
    head = meshkernel::subtracted(head, {torsoRoom(z, s.fit)});
    if (meshkernel::isEmpty(head))
        throw std::invalid_argument("Nothing's left of the head over the torso: move the neck's cut up.");
    // The collar the head stands on (slice 177), as the toys' heads: on the torso's top over the post,
    // up into the head, part of it (so the head goes on any brick body); round the socket, and the
    // socket's top, when the head's own neck is thinner than that.
    {
        const double r = z.postR + s.fit, wall = std::max(0.6, 0.015 * z.T);
        const double cr = std::max(z.collarR, r + wall);
        double ctop = z.torsoTop + z.collarH + 0.01 * z.T;  // (a little into the head)
        if (cut.neck * scale < r + wall)  // (one cylinder up round the socket too, its top closed)
            ctop = std::max(ctop, z.torsoTop + z.postH + s.fit + wall);
        const Field collar = [&](const Vec3& p) { return cylinderZ(p, 0, 0, cr, z.torsoTop, ctop); };
        const Mesh cm = meshOf(collar, {-cr, -cr, z.torsoTop}, {cr, cr, ctop}, std::max(0.04, cr / 24.0));
        std::vector<MeshSolid> on{head, meshkernel::fromTriangles(cm.positions, cm.indices)};
        head = meshkernel::merged(on);
    }
    // The socket for the post, the fit all round and above it (one piece: none, the post
    // goes in solid).
    if (s.build == Build::Parts && !preview) {
        const double r = z.postR + s.fit;
        const double top = z.torsoTop + z.postH + s.fit;
        const Field socket = [&](const Vec3& p) { return cylinderZ(p, 0, 0, r, z.torsoTop - 1.0, top); };
        const Mesh sm = meshOf(socket, {-r, -r, z.torsoTop - 1.0}, {r, r, top}, std::max(0.05, r / 12.0));
        head = meshkernel::subtracted(head, {meshkernel::fromTriangles(sm.positions, sm.indices)});
    }
    return head;
}

std::vector<Part> assemble(const Document& doc, ObjectId figure, const Settings& s, const Sizes& z, MeshSolid head, bool preview)
{
    Mesh headMesh;
    meshkernel::triangles(head, headMesh.positions, headMesh.indices);

    std::vector<Part> parts = body(s, preview ? 3.0 : 1.0);
    parts.insert(parts.begin(), Part{"Head", std::move(headMesh)});
    if (s.build == Build::OnePiece && !preview) {
        // The head on the body as one shape too.
        const MeshSolid joined = meshkernel::merged(
            {meshkernel::fromTriangles(parts[0].mesh.positions, parts[0].mesh.indices),
             meshkernel::fromTriangles(parts[1].mesh.positions, parts[1].mesh.indices)});
        Mesh m;
        meshkernel::triangles(joined, m.positions, m.indices);
        parts = {Part{"Brick figure", std::move(m)}};
    }
    // Beside the figure, to its right on the plate.
    const Bounds fb = doc.worldBounds(figure);
    const Vec3 at{double(fb.max[0]) + 0.3 * z.T + 5.0, double(fb.center()[1]), 0.0};
    for (Part& p : parts)
        moveBy(p.mesh, at);
    if (s.plate[0] > 0 && s.plate[1] > 0)
        findRoom(doc, parts, s.plate);
    return parts;
}

}  // namespace

double sideToCentre(const Document& doc, ObjectId figure, const rig::Points& points, const Settings& s, const Vec3& at)
{
    check(s);
    if (!doc.find(figure) || !doc.isTopLevel(figure))
        throw std::invalid_argument("Choose a figure on the plate.");
    const Cut cut = headOf(doc, figure, points, s);
    const auto [turn, scale] = placing(cut, s, cut.head);
    // Where the point goes, left to right, without the sideways move: the move that brings it to 0.
    return -turn.apply(at)[0] * scale;
}

bool findRoom(const Document& doc, std::vector<Part>& parts, const std::array<double, 3>& plate)
{
    std::vector<Bounds> boxes;
    Bounds all;
    for (const Part& p : parts) {
        boxes.push_back(p.mesh.bounds());
        all.expand(boxes.back().min[0], boxes.back().min[1], boxes.back().min[2]);
        all.expand(boxes.back().max[0], boxes.back().max[1], boxes.back().max[2]);
    }
    const Vec3 near{all.center()[0], all.center()[1], 0.0};
    // Together, as near beside the figure as there's room...
    auto at = roomOnPlate(doc, boxes, plate, near, 5.0, true);
    const bool together = !at.empty() && at[0].has_value();
    if (!together)
        at = roomOnPlate(doc, boxes, plate, near, 3.0);  // ...else apart, wherever each fits
    for (std::size_t i = 0; i < parts.size(); ++i) {
        parts[i].onPlate = at[i].has_value();
        if (at[i])
            moveBy(parts[i].mesh, *at[i]);
    }
    return together;
}

Mesh preview(const Document& doc, ObjectId figure, const rig::Points& points, const Settings& s)
{
    Mesh out;
    for (const Part& part : build(doc, figure, points, s, true)) {
        // Shaded (with its facings), as a shape is shown.
        const Mesh p = meshkernel::displayMesh(meshkernel::fromTriangles(part.mesh.positions, part.mesh.indices));
        const auto base = std::uint32_t(out.positions.size() / 3);
        out.positions.insert(out.positions.end(), p.positions.begin(), p.positions.end());
        out.normals.insert(out.normals.end(), p.normals.begin(), p.normals.end());
        for (std::uint32_t i : p.indices)
            out.indices.push_back(base + i);
    }
    return out;
}

Made make(CommandStack& stack, Document& doc, ObjectId figure, const rig::Points& points, const Settings& s)
{
    Settings beside = s;
    beside.plate = {0.0, 0.0, 0.0};
    std::vector<Part> parts = build(doc, figure, points, beside);
    Made made;
    if (s.plate[0] > 0 && s.plate[1] > 0) {
        made.together = findRoom(doc, parts, s.plate);
        for (const Part& p : parts)
            made.onPlate = made.onPlate && p.onPlate;
    }
    stack.beginMacro("Brick Figure");
    try {
        for (Part& p : parts) {
            const std::string name = parts.size() == 1 ? p.name : "Brick " + [&] {
                std::string lower = p.name;
                lower[0] = char(std::tolower(static_cast<unsigned char>(lower[0])));
                return lower;
            }();
            Body b = hinge::pieceBody(p.mesh, name);
            b.id = doc.allocateId();
            b.name = doc.uniqueName(name);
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

}  // namespace forge::brickfig
