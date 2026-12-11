// SPDX-License-Identifier: GPL-3.0-or-later
#include "forge/core/Transform.h"
#include "forge/core/Terrain.h"

#include "LatheMesh.h"

#include <functional>

#include "forge/core/CommandStack.h"
#include "forge/core/Commands.h"
#include "forge/core/Document.h"
#include "forge/core/Hinge.h"
#include "forge/core/MeshKernel.h"
#include "RockField.h"

#include <algorithm>
#include <cmath>
#include <random>
#include <stdexcept>

namespace forge::terrain {

namespace {

using namespace rockfield;

double smoothstep(double a, double b, double x)
{
    const double t = std::clamp((x - a) / (b - a), 0.0, 1.0);
    return t * t * (3 - 2 * t);
}

// Model mm: the outline's distance (negative inside), the base's half sizes a and b.
double outline(const TerrainSpec& s, double x, double y)
{
    const double k = 1.0 / s.scale;
    const double a = s.width * k / 2, b = s.depth * k / 2;
    if (s.base == TerrainBase::Round)
        return (std::sqrt((x / a) * (x / a) + (y / b) * (y / b)) - 1.0) * std::min(a, b);
    if (s.base == TerrainBase::Hexagon) {
        // Points at (+-a, 0); flat top and bottom at +-b. Its sides' distances, scaled to b.
        const double ax = std::abs(x), ay = std::abs(y);
        // The slanted side from (a, 0) to (a/2, b): its outward normal (b, a/2), normalised.
        const double l = std::hypot(b, a / 2);
        const double slant = (ax * b + ay * a / 2 - a * b) / l;
        return std::max(ay - b, slant);
    }
    return std::max(std::abs(x) - a, std::abs(y) - b);
}

// --- Ground textures (slice 145) --------------------------------------------------------------

std::uint32_t hash2(int i, int j, std::uint32_t seed)
{
    std::uint32_t h = seed ^ (std::uint32_t(i) * 0x8da6b343u) ^ (std::uint32_t(j) * 0xd8163841u);
    h ^= h >> 13;
    h *= 0x5bd1e995u;
    h ^= h >> 15;
    return h;
}
double unitOf(std::uint32_t h)
{
    return (h & 0xffffff) / double(0x1000000);
}

// The nearest and second-nearest jittered points (a cell's own point within it), in cells of
// size 1; and the nearest's hash.
struct Worley {
    double f1 = 1e9, f2 = 1e9;
    std::uint32_t id = 0;
};
Worley worley(double x, double y, std::uint32_t seed, double jitter = 0.85)
{
    const int ci = int(std::floor(x)), cj = int(std::floor(y));
    Worley w;
    for (int dj = -1; dj <= 1; ++dj)
        for (int di = -1; di <= 1; ++di) {
            const std::uint32_t h = hash2(ci + di, cj + dj, seed);
            const double px = ci + di + 0.5 + (unitOf(h) - 0.5) * jitter, py = cj + dj + 0.5 + (unitOf(h * 2654435761u) - 0.5) * jitter;
            const double d = std::hypot(x - px, y - py);
            if (d < w.f1) {
                w.f2 = w.f1;
                w.f1 = d;
                w.id = h;
            } else if (d < w.f2) {
                w.f2 = d;
            }
        }
    return w;
}

// A tech surface's seams' and bars' width (model mm): fine, but wide enough to print.
double techGroove(const TerrainSpec& s)
{
    return std::max(2.0 * s.smallest, 0.025 * s.textureSize / s.scale);
}

// A surface's height (model mm) at model (x, y), 0 to about a third of its piece's size: `tex`, its
// pieces `size` (real mm) across. (Slice 169: also a path's or road's own, along it.)
double textureOf(const TerrainSpec& s, GroundTexture tex, double size, const Noise& noise, double x, double y)
{
    if (tex == GroundTexture::None)
        return 0.0;
    const double k = 1.0 / s.scale;
    const double c = std::max(size * k, 1e-3);
    const double groove = std::max(2.0 * s.smallest, 0.025 * size * k);
    const std::uint32_t seed = s.seed * 747796405u + 1u;
    switch (tex) {
    case GroundTexture::None: return 0.0;
    case GroundTexture::Grass: {
        // Close-set tufts of two sizes, a little patchy.
        const Worley w1 = worley(x / c, y / c, seed, 1.0);
        const Worley w2 = worley(x / (0.6 * c) + 31.0, y / (0.6 * c), seed + 9u, 1.0);
        const double t1 = std::pow(std::max(0.0, 1.0 - w1.f1 / 0.7), 3.0) * (0.6 + 0.4 * unitOf(w1.id));
        const double t2 = 0.7 * std::pow(std::max(0.0, 1.0 - w2.f1 / 0.7), 3.0) * (0.6 + 0.4 * unitOf(w2.id));
        const double patch = 0.7 + 0.3 * noise.fbm(x / (8 * c), y / (8 * c), 0.5, 2);
        return 0.6 * c * std::max(t1, t2) * patch + 0.06 * c * noise.fbm(x / c, y / c + 7.0, 0.5, 2);
    }
    case GroundTexture::Gravel: {
        const Worley w = worley(x / c, y / c, seed);
        const double r = 0.45 + 0.15 * unitOf(w.id);  // each pebble its own size
        const double t = std::max(0.0, 1.0 - (w.f1 / r) * (w.f1 / r));
        return 0.35 * c * std::sqrt(t) * (0.6 + 0.4 * unitOf(w.id * 7u));
    }
    case GroundTexture::Cobbles: {
        const Worley w = worley(x / c, y / c, seed, 0.6);
        const double edge = (w.f2 - w.f1);  // 0 on the joint, larger inside
        const double dome = std::sqrt(std::clamp(edge / 0.35, 0.0, 1.0));
        return 0.22 * c * dome * (0.85 + 0.15 * unitOf(w.id));
    }
    case GroundTexture::Flagstones: {
        // Rows of slabs, each row's joints staggered, each slab a little tilted.
        const double rowH = c * 0.7, row = std::floor(y / rowH);
        const double shift = unitOf(hash2(int(row), 7, seed)) * c;
        const double u = (x + shift) / c, col = std::floor(u);
        const double fu = u - col, fv = y / rowH - row;
        const double joint = 0.05;  // a fraction of a slab
        const double gu = std::min(fu, 1 - fu) * c, gv = std::min(fv, 1 - fv) * rowH;
        const double g = std::min(gu, gv), jw = joint * c;
        const std::uint32_t id = hash2(int(col), int(row), seed);
        const double tilt = (unitOf(id) - 0.5) * 0.06 * (fu - 0.5) * c + (unitOf(id * 3u) - 0.5) * 0.06 * (fv - 0.5) * rowH;
        const double top = 0.12 * c + 0.03 * c * unitOf(id * 5u) + tilt;
        return g < jw ? top * smoothstep(0.0, jw, g) : top;
    }
    case GroundTexture::DeckPlates: {
        // Square plates, seams between, a rivet near each corner, every other plate a hair higher.
        const double u = x / c, v = y / c;
        const double fu = u - std::floor(u), fv = v - std::floor(v);
        const double gw = groove / c;
        const double seam = std::min({fu, 1 - fu, fv, 1 - fv});
        const std::uint32_t id = hash2(int(std::floor(u)), int(std::floor(v)), seed);
        double h = 0.5 + (unitOf(id) < 0.5 ? 0.2 : 0.0);  // (model mm: a plate's thickness, a lift)
        if (seam < gw)
            h -= 0.5 * smoothstep(gw, gw * 0.5, seam) + 0.0;
        const double rr = std::max(1.5 * s.smallest / c, 0.025), inset = 0.09;
        for (double cu : {inset, 1 - inset})
            for (double cv : {inset, 1 - inset}) {
                const double d = std::hypot(fu - cu, fv - cv) / rr;
                if (d < 1)
                    h += 0.6 * rr * c * std::sqrt(1 - d * d);
            }
        return h;
    }
    case GroundTexture::TreadPlate: {
        // Raised lozenges in pairs, each pair turned the other way from its neighbours.
        const double u = x / c, v = y / c;
        const int i = int(std::floor(u)), j = int(std::floor(v));
        const double lu = u - i - 0.5, lv = v - j - 0.5;
        const double a = ((i + j) & 1) ? 0.785 : -0.785;
        const double pu = lu * std::cos(a) + lv * std::sin(a), pv = -lu * std::sin(a) + lv * std::cos(a);
        const double e = (pu / 0.38) * (pu / 0.38) + (pv / 0.1) * (pv / 0.1);
        return 0.3 + (e < 1 ? 0.15 * c * std::sqrt(1 - e) : 0.0);
    }
    case GroundTexture::Grating: {
        // A grid of slots, each three times as long as wide, between bars.
        const double u = x / c, v = y / (c / 3);
        const double fu = u - std::floor(u), fv = v - std::floor(v);
        const double bar = std::max(groove / c, 0.18);
        const bool slot = fu > bar / 2 && fu < 1 - bar / 2 && fv > bar * 1.5 && fv < 1 - bar * 1.5;
        return slot ? 0.0 : std::min(1.2, 0.35 * c);
    }
    case GroundTexture::Mud: {
        // Lumpy, with wheel ruts along it and puddle hollows.
        const double n = noise.fbm(x / (2.5 * c) + 13.0, y / (2.5 * c), 0.5, 3);
        const double rut = std::exp(-std::pow(std::sin(y / (1.6 * c) + 0.8 * noise.fbm(x / (5 * c), 3.0, 0.5, 2)) * 3.0, 2.0));
        const double puddle = smoothstep(0.08, 0.2, noise.fbm(x / (4 * c) + 50.0, y / (4 * c), 0.5, 2));
        return 0.35 * c * (0.6 + n) + 0.3 * c * (1.0 - rut) - 0.2 * c * puddle;
    }
    }
    return 0.0;
}

// The piece's own surface's height (model mm) at model (x, y).
double textureAt(const TerrainSpec& s, const Noise& noise, double x, double y)
{
    return textureOf(s, s.texture, s.textureSize, noise, x, y);
}

// The point of a segment nearest p, and how far along it (0..1).
double nearestOnSegment(double px, double py, double ax, double ay, double bx, double by, double& cx, double& cy)
{
    const double dx = bx - ax, dy = by - ay;
    const double l2 = dx * dx + dy * dy;
    const double t = l2 > 1e-12 ? std::clamp(((px - ax) * dx + (py - ay) * dy) / l2, 0.0, 1.0) : 0.0;
    cx = ax + t * dx;
    cy = ay + t * dy;
    return t;
}

// The ground before paths (model mm, above the underside), at model (x, y).
double groundNoPaths(const TerrainSpec& s, const Noise& noise, double x, double y)
{
    const double k = 1.0 / s.scale;
    const double hh = s.hillHeight * k, size = std::max(s.hillSize * k, 1e-3);
    double h = 0.0;
    if (hh > 0) {
        // fbm's spread is about +-0.45: stretched to 0..1, then lowered (wide valleys, rarer tops).
        const double t = std::clamp((noise.fbm(x / size, y / size, 0.5, 4) / 0.45 + 1.0) / 2.0, 0.0, 1.0);
        h = hh * std::pow(t, 1.6);
    }
    h += s.roughness * (0.07 * hh + 60.0 * k) * noise.fbm(x * 9.0 / size + 40.0, y * 9.0 / size, 2.5, 3);
    if (s.levelEdges) {
        const double margin = std::min(0.25 * std::min(s.width, s.depth) * k, 0.5 * size);
        h *= smoothstep(0.0, std::max(margin, 1e-3), -outline(s, x, y));
    }
    for (const TerrainFeature& f : s.features) {
        if (f.kind != TerrainFeatureKind::Crater)
            continue;
        const double R = std::max(f.size * k / 2, 1e-3), D = f.depth * k;
        const double r = std::hypot(x - f.x * k, y - f.y * k);
        if (r > 2.2 * R)
            continue;
        if (r < R)
            h -= D * (1.0 - (r / R) * (r / R));
        h += 0.22 * D * std::exp(-((r - R) / (0.32 * R)) * ((r - R) / (0.32 * R)));
    }
    // Shell holes (slice 147): steep, a ragged rim thrown up round them.
    for (std::size_t i = 0; i < s.features.size(); ++i) {
        const TerrainFeature& f = s.features[i];
        if (f.kind != TerrainFeatureKind::ShellHole)
            continue;
        const double R = std::max(f.size * k / 2, 1e-3), D = f.depth * k;
        const double dx = x - f.x * k, dy = y - f.y * k, r = std::hypot(dx, dy);
        if (r > 2.0 * R)
            continue;
        const double ang = std::atan2(dy, dx);
        const double rag = noise.fbm(std::cos(ang) * 1.8 + 17.0 * double(i), std::sin(ang) * 1.8, 0.5, 3);  // about +-0.45
        if (r < R)
            h -= D * std::pow(1.0 - (r / R) * (r / R), 0.6);
        const double rimR = R * (1.0 + 0.15 * rag), w = 0.28 * R;
        h += 0.35 * D * (0.7 + 0.9 * rag) * std::exp(-((r - rimR) / w) * ((r - rimR) / w));
    }
    return h;
}

// Paths and roads (slice 169): model (x, y) in a line's own frame (model mm): along it from its
// start, and out to its left.
std::array<double, 2> alongLine(const TerrainFeature& f, double k, double x, double y)
{
    const double ax = f.x * k, ay = f.y * k, L = std::hypot(f.x2 - f.x, f.y2 - f.y) * k;
    const double ux = L > 1e-9 ? (f.x2 - f.x) * k / L : 1.0, uy = L > 1e-9 ? (f.y2 - f.y) * k / L : 0.0;
    return {(x - ax) * ux + (y - ay) * uy, -(x - ax) * uy + (y - ay) * ux};
}

// A path's or road's own surface's pieces (real mm): as a whole piece's, big enough to print.
double surfaceSize(const TerrainSpec& s, GroundTexture t)
{
    return std::max(textureSize(t), 3.5 * s.smallest * s.scale);
}

// A road's carriageway's half-width, and its kerbs' width (model mm).
double carriageway(const TerrainSpec& s, const TerrainFeature& f)
{
    const double w = f.size / s.scale;
    return f.edged ? 0.32 * w : 0.5 * w;
}
double kerbWidth(const TerrainSpec& s, const TerrainFeature& f)
{
    return std::min(std::max(150.0 / s.scale, 2.5 * s.smallest), 0.06 * f.size / s.scale);
}

// A pad's level above the base's top (model mm): the ground's mean at its middle and corners.
double padGround(const TerrainSpec& s, const Noise& noise, const TerrainFeature& f)
{
    const double k = 1.0 / s.scale, a = f.angle * kPi / 180.0, c = std::cos(a), sn = std::sin(a);
    double sum = 2 * groundNoPaths(s, noise, f.x * k, f.y * k);
    for (const double u : {-0.5, 0.5})
        for (const double v : {-0.5, 0.5}) {
            const double pu = u * f.size * k, pv = v * f.depth * k;
            sum += groundNoPaths(s, noise, f.x * k + pu * c - pv * sn, f.y * k + pu * sn + pv * c);
        }
    return sum / 6;
}

// A road's level at model (cx, cy) on its middle line: the ground there, eased along it.
double roadLevel(const TerrainSpec& s, const Noise& noise, const TerrainFeature& f, double cx, double cy)
{
    const double k = 1.0 / s.scale, L = std::hypot(f.x2 - f.x, f.y2 - f.y) * k;
    const double ux = L > 1e-9 ? (f.x2 - f.x) * k / L : 1.0, uy = L > 1e-9 ? (f.y2 - f.y) * k / L : 0.0;
    const double at = (cx - f.x * k) * ux + (cy - f.y * k) * uy, reach = std::max(f.size * k, 1e-3);
    double sum = 0, n = 0;
    for (const double o : {-1.0, -0.5, 0.0, 0.5, 1.0}) {
        const double a = std::clamp(at + o * reach, 0.0, L), wgt = 1.5 - std::abs(o);
        sum += wgt * groundNoPaths(s, noise, f.x * k + ux * a, f.y * k + uy * a);
        n += wgt;
    }
    return sum / n;
}

// A river's water's top (model mm): a little under the lowest of the ground at its ends and
// middle, so it's level along it (slice 147).
double waterTop(const TerrainSpec& s, const Noise& noise, const TerrainFeature& f)
{
    const double k = 1.0 / s.scale;
    double g = std::min({groundNoPaths(s, noise, f.x * k, f.y * k), groundNoPaths(s, noise, f.x2 * k, f.y2 * k),
                               groundNoPaths(s, noise, (f.x + f.x2) / 2 * k, (f.y + f.y2) / 2 * k)});
    if (f.kind == TerrainFeatureKind::Moat) {
        // A moat's (slice 168): most of the way up from its bed (never through the base) to the lowest
        // of its bank along it, on the piece.
        double low = g;
        for (int i = 0; i <= 16; ++i) {
            const double t = i / 16.0, x = (f.x + (f.x2 - f.x) * t) * k, y = (f.y + (f.y2 - f.y) * t) * k;
            if (outline(s, x, y) <= 0)
                low = std::min(low, groundNoPaths(s, noise, x, y));
        }
        g = low;
        const double floor = std::max(std::min(0.4 * s.baseThickness, 2.0), 2 * s.smallest) - s.baseThickness;
        const double bed = std::max(g - f.depth * k, floor);
        return bed + 0.65 * (g - bed);
    }
    return g - 0.4 * f.depth * k;
}

double ground(const TerrainSpec& s, const Noise& noise, double x, double y)
{
    const double k = 1.0 / s.scale;
    double h = groundNoPaths(s, noise, x, y);
    for (const TerrainFeature& f : s.features) {
        if (f.kind != TerrainFeatureKind::Path && f.kind != TerrainFeatureKind::Road)
            continue;
        const double w = std::max(f.size * k, 1e-3);
        double cx, cy;
        nearestOnSegment(x, y, f.x * k, f.y * k, f.x2 * k, f.y2 * k, cx, cy);
        const double d = std::hypot(x - cx, y - cy);
        if (f.kind == TerrainFeatureKind::Road) {
            // A road (slice 169): level across, cut into or built up on the ground, its level eased
            // along it; its banks sloping off.
            const double bank = std::max(0.35 * w, 1500.0 * k);
            if (d > w / 2 + bank)
                continue;
            const double t = 1.0 - smoothstep(w / 2, w / 2 + bank, d);
            h += (roadLevel(s, noise, f, cx, cy) - h) * t;
            continue;
        }
        if (d > 1.3 * w)
            continue;
        const double level = groundNoPaths(s, noise, cx, cy) - f.depth * k;
        const double t = 1.0 - smoothstep(w / 2, w / 2 + 0.8 * w, d);  // its banks sloping off
        h += (level - h) * t;
    }
    // Pads (slice 170): level platforms, their sides sloping off.
    for (const TerrainFeature& f : s.features) {
        if (f.kind != TerrainFeatureKind::Pad)
            continue;
        const double a = f.angle * kPi / 180.0, dx = x - f.x * k, dy = y - f.y * k;
        const double pu = dx * std::cos(a) + dy * std::sin(a), pv = -dx * std::sin(a) + dy * std::cos(a);
        const double e = std::max(std::abs(pu) - f.size * k / 2, 0.0), g = std::max(std::abs(pv) - f.depth * k / 2, 0.0);
        const double d = std::hypot(e, g), bank = std::max(0.3 * std::min(f.size, f.depth) * k, 1000.0 * k);
        if (d > bank)
            continue;
        const double t = 1.0 - smoothstep(0.0, bank, d);
        h += (padGround(s, noise, f) - h) * t;
    }
    // Rivers and trenches (slice 147).
    double parapet = 0.0;
    for (const TerrainFeature& f : s.features) {
        if (f.kind != TerrainFeatureKind::River && f.kind != TerrainFeatureKind::Trench && f.kind != TerrainFeatureKind::Moat)
            continue;
        const double w = std::max(f.size * k, 1e-3), D = f.depth * k;
        double cx, cy;
        nearestOnSegment(x, y, f.x * k, f.y * k, f.x2 * k, f.y2 * k, cx, cy);
        const double d = std::hypot(x - cx, y - cy);
        if (d > 1.6 * w)
            continue;
        const double bed = groundNoPaths(s, noise, cx, cy) - D;
        if (f.kind == TerrainFeatureKind::Moat) {
            // A moat (slice 168): a flat bed, sides near upright (lined with stone, made apart).
            const double t = 1.0 - smoothstep(0.5 * w, 0.52 * w, d);
            h += (std::min(bed, h) - h) * t;
        } else if (f.kind == TerrainFeatureKind::River) {
            // A rounded bed, banks sloping up.
            const double level = bed + 0.35 * D * std::min(1.0, (d / (0.5 * w)) * (d / (0.5 * w)));
            const double t = 1.0 - smoothstep(0.5 * w, 1.1 * w, d);
            h += (std::min(level, h) - h) * t;
        } else {
            // Steep sides; earth thrown up each side as a parapet.
            const double t = 1.0 - smoothstep(0.5 * w, 0.62 * w, d);
            h += (std::min(bed, h) - h) * t;
            const double u = (d - 0.95 * w) / (0.3 * w);
            parapet = std::max(parapet, 0.3 * D * std::exp(-u * u) * smoothstep(0.55 * w, 0.75 * w, d));
        }
    }
    h += parapet;
    {
        double t = textureAt(s, noise, x, y);
        // Paths and roads (slice 169): their own surfaces, laid along them; a road's pavements up
        // at its kerbs' height.
        for (const TerrainFeature& f : s.features) {
            if (f.kind != TerrainFeatureKind::Path && f.kind != TerrainFeatureKind::Road)
                continue;
            if (f.kind == TerrainFeatureKind::Path && f.surface == GroundTexture::None)
                continue;  // (as the ground)
            const double w = std::max(f.size * k, 1e-3), half = w / 2;
            double cx, cy;
            nearestOnSegment(x, y, f.x * k, f.y * k, f.x2 * k, f.y2 * k, cx, cy);
            const double d = std::hypot(x - cx, y - cy);
            if (d > half)
                continue;
            const double m = 1.0 - smoothstep(half - std::min(0.04 * w, 0.5), half, d);
            const auto [u, v] = alongLine(f, k, x, y);
            double own = textureOf(s, f.surface, surfaceSize(s, f.surface), noise, u, v);
            if (f.kind == TerrainFeatureKind::Road && f.edged) {
                const double c = carriageway(s, f), kw = kerbWidth(s, f);
                const double up = smoothstep(c + 0.3 * kw, c + 0.7 * kw, d);  // (the step hidden in the kerb)
                if (up > 0) {
                    // (the slabs' tops about level with the kerbs', their joints sunk a little)
                    const double fc = surfaceSize(s, GroundTexture::Flagstones) * k;
                    const double flags = textureOf(s, GroundTexture::Flagstones, fc / k, noise, u, v + 17.0);
                    own = own * (1 - up) + (f.depth * k + 0.3 * (flags - 0.15 * fc)) * up;
                }
            }
            t = t * (1 - m) + own * m;
        }
        if (s.join != TerrainJoin::None)  // joined tiles stay level right at their edges
            t *= smoothstep(0.0, 1.5, -outline(s, x, y));
        h += t;
    }
    // Rivers' water: a level surface with ripples; or for resin, a dam where the channel leaves
    // the piece so the resin stays in.
    for (const TerrainFeature& f : s.features) {
        if (f.kind != TerrainFeatureKind::River && f.kind != TerrainFeatureKind::Moat)
            continue;
        const double w = std::max(f.size * k, 1e-3);
        double cx, cy;
        nearestOnSegment(x, y, f.x * k, f.y * k, f.x2 * k, f.y2 * k, cx, cy);
        if (std::hypot(x - cx, y - cy) > (f.kind == TerrainFeatureKind::Moat ? 0.5 : 0.8) * w)  // its channel (and a river's banks' foot)
            continue;
        const double top = waterTop(s, noise, f);
        if (s.waterForResin) {
            if (-outline(s, x, y) < 1.2)
                h = std::max(h, top + 0.5);
        } else {
            const double ripple = 0.12 *
                                  (std::sin(x * 1.7 + 2.0 * noise.fbm(x * 0.3, y * 0.3, 0.5, 2)) *
                                   std::sin(y * 1.3 + 1.5 * noise.fbm(y * 0.3 + 9.0, x * 0.3, 0.5, 2)));
            h = std::max(h, top + ripple);
        }
    }
    // (Never through the base: at least 1.2 to 2 mm of it left under a hole or a trench.)
    return std::max(s.baseThickness + h, std::max(std::min(0.4 * s.baseThickness, 2.0), 2 * s.smallest));
}

double tallest(const TerrainSpec& s)
{
    const double k = 1.0 / s.scale;
    double top = s.baseThickness + s.hillHeight * k * 1.05 + s.roughness * (0.07 * s.hillHeight * k + 60 * k) + 1.0;
    if (s.texture != GroundTexture::None)
        top += 0.5 * s.textureSize * k;
    double extra = 0;
    for (const TerrainFeature& f : s.features)
        extra = std::max(extra, f.kind == TerrainFeatureKind::Crag        ? f.depth * k * 1.3
                                : f.kind == TerrainFeatureKind::Crater    ? 0.25 * f.depth * k
                                : f.kind == TerrainFeatureKind::ShellHole ? 0.6 * f.depth * k
                                : f.kind == TerrainFeatureKind::Trench    ? 0.35 * f.depth * k
                                : f.kind == TerrainFeatureKind::River     ? 0.6
                                : f.kind == TerrainFeatureKind::Moat      ? std::max(0.6, 200.0 * k)  // (its coping)
                                : f.kind == TerrainFeatureKind::Road      ? f.depth * k + 300.0 * k + 1.0  // (kerbs, flags)
                                : f.kind == TerrainFeatureKind::Path      ? (f.edged ? 150.0 * k + 1.0 : 0.0) + 0.4 * surfaceSize(s, f.surface) * k
                                : f.kind == TerrainFeatureKind::Well      ? f.depth * k + std::max(1600.0 * k, 0.7 * f.size * k) + 0.4 * f.size * k + 300.0 * k + 1.0  // (its roof)
                                : isPart(f.kind)                          ? f.depth * k + f.size * k + 1.0
                                                                          : 0.0);
    return top + extra;
}

// A closed solid between two convex outlines (counter-clockwise, as many points each): the
// lower at z0, the upper at z1.
Mesh loft(const std::vector<std::array<double, 2>>& lower, const std::vector<std::array<double, 2>>& upper, double z0,
          double z1)
{
    Mesh m;
    const std::size_t n = lower.size();
    for (const auto& [ring, z] : {std::pair{&lower, z0}, std::pair{&upper, z1}})
        for (const auto& p : *ring) {
            m.positions.push_back(float(p[0]));
            m.positions.push_back(float(p[1]));
            m.positions.push_back(float(z));
        }
    const auto tri = [&](std::size_t a, std::size_t b, std::size_t c) {
        m.indices.push_back(std::uint32_t(a));
        m.indices.push_back(std::uint32_t(b));
        m.indices.push_back(std::uint32_t(c));
    };
    for (std::size_t i = 1; i + 1 < n; ++i) {
        tri(0, i + 1, i);          // bottom, facing down
        tri(n, n + i, n + i + 1);  // top, facing up
    }
    for (std::size_t i = 0; i < n; ++i) {
        const std::size_t j = (i + 1) % n;
        tri(i, j, n + j);
        tri(i, n + j, n + i);
    }
    return m;
}

Mesh prism(const std::vector<std::array<double, 2>>& outlineCCW, double z0, double z1)
{
    return loft(outlineCCW, outlineCCW, z0, z1);
}

// The base's outline (model mm), `inset` in from its edge.
std::vector<std::array<double, 2>> outlinePoints(const TerrainSpec& s, double inset)
{
    const double k = 1.0 / s.scale;
    const double a = s.width * k / 2 - inset, b = s.depth * k / 2 - inset;
    if (s.base == TerrainBase::Rectangle)
        return {{-a, -b}, {a, -b}, {a, b}, {-a, b}};
    if (s.base == TerrainBase::Hexagon) {
        // As `outline`'s, inset: the full size's corners pulled in so each side moves `inset`.
        const double A = s.width * k / 2, B = s.depth * k / 2;
        const double l = std::hypot(B, A / 2);
        const double ax = A - inset * l / B;  // the point, moved in along X so the slants move `inset`
        const double by = B - inset;
        // The top's ends: where y = by meets the slant moved in.
        const double tx = (A * B - inset * l - by * A / 2) / B;
        return {{-ax, 0}, {-tx, -by}, {tx, -by}, {ax, 0}, {tx, by}, {-tx, by}};
    }
    std::vector<std::array<double, 2>> ring;
    const int n = 160;
    for (int i = 0; i < n; ++i)
        ring.push_back({a * std::cos(i * 2 * kPi / n), b * std::sin(i * 2 * kPi / n)});
    return ring;
}

}  // namespace

TerrainSpec defaults()
{
    return TerrainSpec{};
}

TerrainSpec baseFor(double scale, TerrainBase shape, double across, double deep)
{
    TerrainSpec s;
    s.scale = scale;
    s.base = shape;
    s.width = across * scale;
    s.depth = deep * scale;
    s.baseThickness = 3.5;
    s.edge = TerrainEdge::Bevelled;
    s.bevel = std::clamp(across * 0.04, 0.6, 2.0);
    s.hillHeight = 0.0;
    s.hillSize = std::max(100.0, s.width * 0.6);
    s.roughness = 0.15;
    s.levelEdges = false;
    s.texture = GroundTexture::Grass;
    s.textureSize = std::max(textureSize(GroundTexture::Grass), 3.5 * s.smallest * scale);  // big enough to print
    return s;
}

const char* title(GroundTexture t)
{
    switch (t) {
    case GroundTexture::None: return "Plain ground";
    case GroundTexture::Grass: return "Grass";
    case GroundTexture::Gravel: return "Gravel";
    case GroundTexture::Cobbles: return "Cobbles";
    case GroundTexture::Flagstones: return "Flagstones";
    case GroundTexture::Mud: return "Mud";
    case GroundTexture::DeckPlates: return "Deck plates";
    case GroundTexture::TreadPlate: return "Tread plate";
    case GroundTexture::Grating: return "Grating";
    }
    return "";
}

double textureSize(GroundTexture t)
{
    switch (t) {
    case GroundTexture::None: return 150.0;
    case GroundTexture::Grass: return 60.0;
    case GroundTexture::Gravel: return 50.0;
    case GroundTexture::Cobbles: return 150.0;
    case GroundTexture::Flagstones: return 600.0;
    case GroundTexture::Mud: return 150.0;
    case GroundTexture::DeckPlates: return 1500.0;
    case GroundTexture::TreadPlate: return 60.0;
    case GroundTexture::Grating: return 300.0;
    }
    return 150.0;
}

const char* title(TerrainFeatureKind k)
{
    switch (k) {
    case TerrainFeatureKind::Crater: return "Crater";
    case TerrainFeatureKind::Crag: return "Crag";
    case TerrainFeatureKind::Path: return "Path";
    case TerrainFeatureKind::River: return "River";
    case TerrainFeatureKind::Trench: return "Trench";
    case TerrainFeatureKind::ShellHole: return "Shell hole";
    case TerrainFeatureKind::Crate: return "Crate";
    case TerrainFeatureKind::Vent: return "Vent";
    case TerrainFeatureKind::Hatch: return "Hatch";
    case TerrainFeatureKind::Console: return "Console";
    case TerrainFeatureKind::Pylon: return "Pylon";
    case TerrainFeatureKind::Pipe: return "Pipe";
    case TerrainFeatureKind::Moat: return "Moat";
    case TerrainFeatureKind::Well: return "Well";
    case TerrainFeatureKind::Road: return "Road";
    case TerrainFeatureKind::Pad: return "Level pad";
    }
    return "";
}

TerrainFeature feature(const TerrainSpec& s, TerrainFeatureKind k, double x, double y, double x2, double y2)
{
    TerrainFeature f;
    f.kind = k;
    f.x = x;
    f.y = y;
    f.x2 = x2;
    f.y2 = y2;
    const double most = 0.35 * std::min(s.width, s.depth);
    switch (k) {
    case TerrainFeatureKind::Crater: f.size = std::min(2400.0, most), f.depth = std::min(600.0, f.size * 0.3); break;
    case TerrainFeatureKind::Crag: f.size = std::min(1800.0, most), f.depth = 0.45 * f.size; break;
    case TerrainFeatureKind::Path: f.size = std::min(1500.0, most), f.depth = 80.0; break;
    case TerrainFeatureKind::River: f.size = std::min(3000.0, most), f.depth = 600.0; break;
    case TerrainFeatureKind::Trench: f.size = std::min(1200.0, most), f.depth = 1100.0; break;
    case TerrainFeatureKind::ShellHole: f.size = std::min(1600.0, most), f.depth = std::min(700.0, f.size * 0.45); break;
    case TerrainFeatureKind::Crate: f.size = std::min(1000.0, most), f.depth = f.size; break;
    case TerrainFeatureKind::Vent: f.size = std::min(1200.0, most), f.depth = 300.0; break;
    case TerrainFeatureKind::Hatch: f.size = std::min(1000.0, most), f.depth = 80.0; break;
    case TerrainFeatureKind::Console: f.size = std::min(1200.0, most), f.depth = 1100.0; break;
    case TerrainFeatureKind::Pylon: f.size = std::min(600.0, most), f.depth = 2000.0; break;
    case TerrainFeatureKind::Pipe: f.size = std::min(400.0, most), f.depth = 150.0; break;
    case TerrainFeatureKind::Moat: f.size = std::min(4000.0, most), f.depth = 1500.0; break;
    case TerrainFeatureKind::Well: f.size = std::min(1500.0, most), f.depth = 800.0; break;
    case TerrainFeatureKind::Road:
        // (slice 175: a road's width as wide as a road can be on the piece, two-thirds of its shorter side,
        // up to 7 m, rather than the third other features get)
        f.size = std::min(7000.0, 0.65 * std::min(s.width, s.depth)), f.depth = 125.0, f.edged = true;
        break;
    case TerrainFeatureKind::Pad: f.size = std::min(4000.0, most), f.depth = std::min(3000.0, most); break;
    }
    return f;
}

void check(const TerrainSpec& s)
{
    if (!(s.scale >= 1.0 && s.scale <= 1000.0))
        throw std::invalid_argument("The scale must be from 1:1 to 1:1000.");
    if (!(s.width >= 100 && s.depth >= 100 && s.width <= 1000000 && s.depth <= 1000000))
        throw std::invalid_argument("The terrain must be from 100 mm to 1 km each way.");
    const double k = 1.0 / s.scale;
    if (s.width * k > 1000 || s.depth * k > 1000)
        throw std::invalid_argument("The terrain is over a metre across at this scale: make it smaller.");
    if (std::min(s.width, s.depth) * k < 10)
        throw std::invalid_argument("The terrain is under 10 mm across at this scale: make it bigger.");
    if (!(s.baseThickness >= 0.5 && s.baseThickness <= 50))
        throw std::invalid_argument("The base must be from 0.5 to 50 mm thick.");
    if (s.edge == TerrainEdge::Bevelled &&
        !(s.bevel >= 0 && s.bevel < std::min(s.width, s.depth) * k / 4))
        throw std::invalid_argument("The bevel is too wide for the terrain.");
    if (!(s.hillHeight >= 0 && s.hillHeight <= 1000000 && s.hillSize >= 100))
        throw std::invalid_argument("Hills must be at least 100 mm across, and not below the ground.");
    if (!(s.roughness >= 0 && s.roughness <= 1))
        throw std::invalid_argument("Roughness must be from 0 to 100%.");
    if (!(s.smallest >= 0.02 && s.smallest <= 2))
        throw std::invalid_argument("The smallest detail must be from 0.02 to 2 mm.");
    if (s.join != TerrainJoin::None) {
        if (s.base == TerrainBase::Round || s.edge != TerrainEdge::Plain)
            throw std::invalid_argument("Pieces that join need straight, plain sides: a rectangle or a hexagon, not bevelled.");
        if (!s.levelEdges)
            throw std::invalid_argument("Tiles that join need level edges, so the ground meets from one to the next.");
        if (!(s.joinSpacing >= 20 && s.joinSpacing <= 500))
            throw std::invalid_argument("The joins must be from 20 to 500 mm apart.");
        // Room for the slots or holes: a side long enough, and opposite sides' far enough apart.
        const double reach = s.join == TerrainJoin::Clips ? kClipReach + kClipEnd : s.magnetDiameter + 1.7;
        const double wide = s.join == TerrainJoin::Clips ? 2 * kClipEnd + 2.0 : s.magnetDiameter + 2.0;
        const double side = s.base == TerrainBase::Hexagon ? std::min(s.width * k / 2, std::hypot(s.width * k / 4, s.depth * k / 2))
                                                          : std::min(s.width, s.depth) * k;
        if (std::min(s.width, s.depth) * k < 2 * reach + 1.0 || side < wide)
            throw std::invalid_argument(s.join == TerrainJoin::Clips ? "It's too small for the clips' slots (16 mm across at least)."
                                                                     : "It's too small for the magnets' holes.");
        if (s.join == TerrainJoin::Clips && s.baseThickness < kClipDepth + 1.0)
            throw std::invalid_argument("The base must be at least 3 mm thick for the clips' slots.");
        if (s.join == TerrainJoin::Magnets) {
            if (!(s.magnetDiameter >= 2 && s.magnetDiameter <= 20 && s.magnetDepth >= 0.5 && s.magnetDepth <= 10))
                throw std::invalid_argument("Magnets must be 2 to 20 mm across and 0.5 to 10 mm thick.");
            if (s.baseThickness < s.magnetDepth + 1.0)
                throw std::invalid_argument("The base must be at least 1 mm thicker than the magnets.");
        }
    }
    if (s.texture != GroundTexture::None && !(s.textureSize >= 5 && s.textureSize <= 10000))
        throw std::invalid_argument("The surface's stones or tufts must be from 5 mm to 10 m (real-world).");
    if (s.texture != GroundTexture::None && s.textureSize * k < 3 * s.smallest)
        throw std::invalid_argument(std::string("The ") + title(s.texture) +
                                    " is too fine to print at this scale: make its size bigger, or the smallest detail smaller.");
    if (s.magnetUnder) {
        if (!(s.magnetDiameter >= 2 && s.magnetDiameter <= 20 && s.magnetDepth >= 0.5 && s.magnetDepth <= 10))
            throw std::invalid_argument("Magnets must be 2 to 20 mm across and 0.5 to 10 mm thick.");
        if (s.baseThickness < s.magnetDepth + 0.8)
            throw std::invalid_argument("The base must be at least 0.8 mm thicker than the magnet.");
        if (s.magnetDiameter + 2 > std::min(s.width, s.depth) * k)
            throw std::invalid_argument("The magnet is too big for the base.");
    }
    if (s.features.size() > 200)
        throw std::invalid_argument("A terrain piece can have at most 200 craters, crags and paths.");
    for (const TerrainFeature& f : s.features)
        if (!(f.size > 0 && f.depth >= 0 && f.size * k >= 2 * s.smallest))
            throw std::invalid_argument(std::string("A ") + title(f.kind) +
                                        " is too small to print at this scale: make it bigger.");
}

bool inside(const TerrainSpec& s, double x, double y)
{
    return outline(s, x / s.scale, y / s.scale) <= 0;
}

double heightAt(const TerrainSpec& s, double x, double y)
{
    const Noise noise{s.seed * 2654435761u + 7u};
    return ground(s, noise, x / s.scale, y / s.scale);
}

std::optional<std::array<double, 2>> hitAt(const TerrainSpec& s, const std::array<double, 3>& o,
                                           const std::array<double, 3>& d)
{
    const Noise noise{s.seed * 2654435761u + 7u};
    const double k = 1.0 / s.scale;
    const double a = s.width * k / 2, b = s.depth * k / 2, top = tallest(s);
    // The ray's stretch inside the terrain's box.
    double t0 = 0, t1 = 1e9;
    const double lo[3] = {-a, -b, 0}, hi[3] = {a, b, top};
    for (int i = 0; i < 3; ++i) {
        if (std::abs(d[i]) < 1e-12) {
            if (o[i] < lo[i] || o[i] > hi[i])
                return std::nullopt;
            continue;
        }
        double ta = (lo[i] - o[i]) / d[i], tb = (hi[i] - o[i]) / d[i];
        if (ta > tb)
            std::swap(ta, tb);
        t0 = std::max(t0, ta);
        t1 = std::min(t1, tb);
    }
    if (t0 > t1)
        return std::nullopt;
    const double len = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    const double step = std::max(std::min(a, b) / 300.0, 0.05) / len;
    const auto below = [&](double t) {
        const double x = o[0] + d[0] * t, y = o[1] + d[1] * t, z = o[2] + d[2] * t;
        return outline(s, x, y) <= 0 && z <= ground(s, noise, x, y);
    };
    double prev = t0;
    for (double t = t0; t <= t1 + step; t += step) {
        if (below(t)) {
            double lo2 = prev, hi2 = t;
            for (int i = 0; i < 30; ++i) {
                const double m = (lo2 + hi2) / 2;
                (below(m) ? hi2 : lo2) = m;
            }
            return std::array<double, 2>{(o[0] + d[0] * hi2) / k, (o[1] + d[1] * hi2) / k};
        }
        prev = t;
    }
    return std::nullopt;
}

std::optional<std::size_t> pickedFeature(const TerrainSpec& s, double x, double y)
{
    std::optional<std::size_t> best;
    double bestScore = 1e300;
    for (std::size_t i = 0; i < s.features.size(); ++i) {
        const TerrainFeature& f = s.features[i];
        double d;
        if (isLine(f.kind)) {
            double cx, cy;
            nearestOnSegment(x, y, f.x, f.y, f.x2, f.y2, cx, cy);
            d = std::hypot(x - cx, y - cy);
        } else {
            d = std::hypot(x - f.x, y - f.y);
        }
        const double score = d / (f.size / 2);
        if (score <= 1.0 && score < bestScore) {
            bestScore = score;
            best = i;
        }
    }
    return best;
}

void scatter(TerrainSpec& s, int craters, int crags, int paths, std::uint32_t seed, int shellHoles, int techParts)
{
    std::erase_if(s.features, [](const TerrainFeature& f) { return f.scattered; });
    std::mt19937 rng(seed);
    std::uniform_real_distribution<double> uni(0.0, 1.0);
    const double a = s.width / 2, b = s.depth / 2;
    const auto spot = [&](double margin) {
        for (int tries = 0; tries < 200; ++tries) {
            const double x = (uni(rng) * 2 - 1) * a, y = (uni(rng) * 2 - 1) * b;
            const double inX = a - std::abs(x), inY = b - std::abs(y);
            const bool ok = s.base == TerrainBase::Round
                                ? (x / a) * (x / a) + (y / b) * (y / b) <= std::pow(1.0 - margin / std::min(a, b), 2)
                                : std::min(inX, inY) >= margin;
            if (ok)
                return std::array<double, 2>{x, y};
        }
        return std::array<double, 2>{0.0, 0.0};
    };
    const auto add = [&](TerrainFeatureKind k) {
        TerrainFeature f = feature(s, k, 0, 0);
        const double vary = 0.6 + 0.8 * uni(rng);
        f.size *= vary;
        f.depth *= 0.7 + 0.6 * uni(rng);
        if (isLine(k)) {
            // Across the piece, off its edges.
            const double t = uni(rng) * 2 * kPi, turn = kPi + (uni(rng) * 2 - 1) * 0.7;
            f.size = feature(s, k, 0, 0).size * (0.8 + 0.4 * uni(rng));
            f.x = std::cos(t) * a * 1.1, f.y = std::sin(t) * b * 1.1;
            f.x2 = std::cos(t + turn) * a * 1.1, f.y2 = std::sin(t + turn) * b * 1.1;
        } else {
            const auto p = spot(f.size / 2);
            f.x = p[0], f.y = p[1];
        }
        f.scattered = true;
        s.features.push_back(f);
    };
    for (int i = 0; i < craters; ++i)
        add(TerrainFeatureKind::Crater);
    for (int i = 0; i < crags; ++i)
        add(TerrainFeatureKind::Crag);
    for (int i = 0; i < paths; ++i)
        add(TerrainFeatureKind::Path);
    for (int i = 0; i < shellHoles; ++i)
        add(TerrainFeatureKind::ShellHole);
    // Tech parts: crates, vents, hatches, consoles and pylons, turned square or a quarter.
    static const TerrainFeatureKind kinds[] = {TerrainFeatureKind::Crate, TerrainFeatureKind::Crate, TerrainFeatureKind::Vent,
                                               TerrainFeatureKind::Hatch, TerrainFeatureKind::Console, TerrainFeatureKind::Pylon};
    for (int i = 0; i < techParts; ++i) {
        add(kinds[std::size_t(uni(rng) * 6) % 6]);
        s.features.back().angle = 90.0 * int(uni(rng) * 4);
    }
}

std::vector<JoinSpot> joinSpots(const TerrainSpec& s)
{
    std::vector<JoinSpot> out;
    if (s.join == TerrainJoin::None || s.base == TerrainBase::Round)
        return out;
    const double step = s.joinSpacing;
    // Each side (the outline's corners, anticlockwise): as many joins as whole stretches fit,
    // `step` apart about its middle (so two sides the same length line up either way round, and
    // on sides that are whole numbers of stretches, each in a stretch's middle). One at least, in
    // the middle (a small base's).
    const auto corners = outlinePoints(s, 0.0);
    for (std::size_t i = 0; i < corners.size(); ++i) {
        const auto p = corners[i], q = corners[(i + 1) % corners.size()];
        const double length = std::hypot(q[0] - p[0], q[1] - p[1]);
        if (length <= 0)
            continue;
        const double ux = (q[0] - p[0]) / length, uy = (q[1] - p[1]) / length;
        const int n = std::max(1, int(std::floor(length / step + 1e-6)));
        for (int k = 0; k < n; ++k) {
            const double t = length / 2 + (k - (n - 1) / 2.0) * step;
            out.push_back({p[0] + ux * t, p[1] + uy * t, uy, -ux});
        }
    }
    return out;
}

namespace {
std::vector<std::array<double, 2>> circle(double cx, double cy, double r, int n = 32)
{
    std::vector<std::array<double, 2>> ring;
    for (int i = 0; i < n; ++i)
        ring.push_back({cx + r * std::cos(i * 2 * kPi / n), cy + r * std::sin(i * 2 * kPi / n)});
    return ring;
}
std::vector<std::array<double, 2>> rect(double x0, double y0, double x1, double y1)
{
    return {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}};
}
// A dog-bone, its middle at 0, 0, along X: whole (a clip), grown by `grow`.
MeshSolid dogBone(double grow, double z0, double z1)
{
    const double r = kClipEnd + grow, w = kClipNeck / 2 + grow;
    return meshkernel::merged({meshkernel::extruded({circle(-kClipReach, 0, r)}, z0, z1),
                               meshkernel::extruded({circle(kClipReach, 0, r)}, z0, z1),
                               meshkernel::extruded({rect(-kClipReach, -w, kClipReach, w)}, z0, z1)});
}
}  // namespace

Mesh clips(int count)
{
    count = std::clamp(count, 1, 100);
    const double len = 2 * (kClipReach + kClipEnd) - 2 * kClipGap, wide = 2 * (kClipEnd - kClipGap);
    const MeshSolid one = dogBone(-kClipGap, 0.0, kClipDepth - 0.25);
    std::vector<MeshSolid> all;
    const int perRow = std::max(1, int(std::ceil(std::sqrt(double(count)))));
    for (int i = 0; i < count; ++i) {
        const double x = (i % perRow) * (len + 3.0), y = (i / perRow) * (wide + 3.0);
        all.push_back(meshkernel::transformed(one, Transform::translation({x, y, 0})));
    }
    Mesh m;
    meshkernel::triangles(meshkernel::together(all), m.positions, m.indices);
    return m;
}

namespace {
MeshSolid box(double x0, double y0, double z0, double x1, double y1, double z1)
{
    return meshkernel::extruded({{{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}}, z0, z1);
}
MeshSolid disc(double r, double z0, double z1, int n = 40)
{
    return meshkernel::extruded({circle(0, 0, r, n)}, z0, z1);
}
}  // namespace

// A tech part (slice 148), made about its foot's middle, turned, and stood on the ground there
// (sunk a little into it).
static MeshSolid techPart(const TerrainSpec& s, const TerrainFeature& f, const std::function<double(double, double)>& groundAt)
{
    const double k = 1.0 / s.scale;
    const double S = std::max(f.size * k, 4 * s.smallest), H = std::max(f.depth * k, 2 * s.smallest);
    const double gap = std::max(1.5 * s.smallest, 0.06 * S);  // a recess's or slot's size
    MeshSolid m;
    double turn = f.angle, cx = f.x * k, cy = f.y * k;
    switch (f.kind) {
    case TerrainFeatureKind::Crate: {
        // A box with its panels set in on the top and sides, a frame round them.
        const double h = S * (f.depth / std::max(f.size, 1.0)), d = std::min(0.4, 0.05 * S);
        std::vector<MeshSolid> cuts{box(-S / 2 + gap, -S / 2 + gap, h - d, S / 2 - gap, S / 2 - gap, h + 1)};
        for (int side = 0; side < 4; ++side) {
            MeshSolid c = box(-S / 2 + gap, -S / 2 - 1, gap, S / 2 - gap, -S / 2 + d, h - gap);
            cuts.push_back(meshkernel::transformed(c, Transform::rotationXYZ(0, 0, 90.0 * side)));
        }
        m = meshkernel::subtracted(box(-S / 2, -S / 2, 0, S / 2, S / 2, h), cuts);
        break;
    }
    case TerrainFeatureKind::Vent: {
        // A low box, slots across its top.
        const double w = S, dpt = 0.7 * S;
        std::vector<MeshSolid> slots;
        const int n = std::max(2, int((w - 2 * gap) / (2 * gap)));
        const double pitch = (w - 2 * gap) / n;
        for (int i = 0; i < n; ++i) {
            const double x0 = -w / 2 + gap + i * pitch + pitch * 0.25;
            slots.push_back(box(x0, -dpt / 2 + gap, H * 0.35, x0 + pitch * 0.5, dpt / 2 - gap, H + 1));
        }
        m = meshkernel::subtracted(box(-w / 2, -dpt / 2, 0, w / 2, dpt / 2, H), slots);
        break;
    }
    case TerrainFeatureKind::Hatch: {
        // A round hatch: a disc, a groove round its lid, a wheel's spokes on top.
        const double r = S / 2, t = std::max(H, 0.6);
        m = meshkernel::subtracted(disc(r, 0, t), {meshkernel::subtracted(disc(0.82 * r, t - 0.35, t + 1), {disc(0.82 * r - gap, t - 1, t + 2)})});
        const double bar = std::max(gap, 0.06 * S);
        m = meshkernel::merged({m, box(-0.45 * r, -bar / 2, t - 0.1, 0.45 * r, bar / 2, t + 0.5),
                                box(-bar / 2, -0.45 * r, t - 0.1, bar / 2, 0.45 * r, t + 0.5)});
        break;
    }
    case TerrainFeatureKind::Console: {
        // A desk: its front low, its top sloping up from there to the back (its front toward -Y).
        const double dpt = 0.6 * S;
        const double slope = std::atan2(0.4 * H, 0.6 * dpt) * 180.0 / kPi;
        const MeshSolid cutter = meshkernel::transformed(box(-S, -10 * S, 0, S, 10 * S, 10 * S),
                                                         Transform::translation({0, -dpt / 2, 0.6 * H}) *
                                                             Transform::rotationXYZ(slope, 0, 0));
        m = meshkernel::subtracted(box(-S / 2, -dpt / 2, 0, S / 2, dpt / 2, H), {cutter});
        break;
    }
    case TerrainFeatureKind::Pylon: {
        // A column with bands and a cap.
        const double r = S / 2;
        m = meshkernel::merged({disc(r, 0, H, 8), disc(1.2 * r, 0, 0.08 * H, 8), disc(1.15 * r, 0.82 * H, 0.88 * H, 8),
                                meshkernel::extruded({circle(0, 0, 0.6 * r, 8)}, H, H + 0.12 * H)});
        turn += 22.5;
        break;
    }
    case TerrainFeatureKind::Well: {
        // A well (slice 168): a stone ring (its courses grooved, a coping on top, the shaft dark
        // inside), two posts carrying a little gable roof, a winch drum between them with a crank,
        // a rope down to a bucket.
        const double R = S / 2, wt = std::max(0.16 * S, 2 * s.smallest), ch = std::max(250.0 * k, 3 * s.smallest);
        const double groove = std::max(0.6 * s.smallest, 0.02 * S);
        std::vector<MeshSolid> cuts{disc(R - wt, 0.2 * H, H + 1)};
        for (double z = ch; z < H - 0.5 * ch; z += ch)
            cuts.push_back(meshkernel::subtracted(disc(R + 1, z - groove / 2, z + groove / 2), {disc(R - groove, z - 1, z + 1)}));
        std::vector<MeshSolid> all{meshkernel::subtracted(disc(R, 0, H), cuts)};
        const double lip = std::max(0.08 * R, s.smallest), cop = std::max(100.0 * k, 2 * s.smallest);
        all.push_back(meshkernel::subtracted(disc(R + lip, H, H + cop), {disc(R - wt - lip / 2, H - 1, H + cop + 1)}));
        const double pw = std::max(120.0 * k, 2.5 * s.smallest), top = H + std::max(1600.0 * k, 1.4 * R);
        const double px = R + lip - pw / 2;
        for (const double x : {-px, px})
            all.push_back(box(x - pw / 2, -pw / 2, 0.3 * H, x + pw / 2, pw / 2, top));
        // The roof: a ridge along X over the posts, its slopes to the front and back.
        const double half = 0.8 * R + pw, rise = 0.6 * half, e = std::max(100.0 * k, 2 * s.smallest), ov = std::max(0.15 * R, pw);
        all.push_back(meshkernel::transformed(meshkernel::extruded({{{-half, 0}, {half, 0}, {half, e}, {0, e + rise}, {-half, e}}}, -px - pw / 2 - ov,
                                                                   px + pw / 2 + ov),
                                              Transform::translation({0, 0, top}) * Transform::rotationXYZ(90, 0, 90)));
        // The winch: a drum across between the posts, a crank out past one, a rope, a bucket.
        const double dz = H + 0.55 * (top - H), dr = std::max(0.12 * R, 1.5 * s.smallest);
        const auto acrossX = [&](double rr, double x0, double x1, double zz) {
            return meshkernel::transformed(disc(rr, x0, x1, 20), Transform::translation({0, 0, zz}) * Transform::rotationXYZ(0, 90, 0));
        };
        all.push_back(acrossX(dr, -px, px, dz));
        all.push_back(acrossX(0.5 * dr, px, px + pw / 2 + 2.5 * dr, dz));
        const double arm = std::max(0.25 * R, 3 * dr), hx = px + pw / 2 + 1.5 * dr, hw = std::max(0.6 * dr, s.smallest);
        all.push_back(box(hx, -hw / 2, dz - arm, hx + hw, hw / 2, dz));
        all.push_back(acrossX(0.45 * dr, hx, hx + 2.5 * dr, dz - arm));
        const double rope = std::max(s.smallest * 0.8, 15.0 * k), bucketTop = H + 0.18 * (top - H), bh = std::max(0.22 * R, 3 * s.smallest);
        all.push_back(box(-rope / 2, -dr - rope / 2, bucketTop - 0.5 * bh, rope / 2, -dr + rope / 2, dz));  // (into the bucket, into the drum)
        const Mesh bucket = lathe::turned(4, 16, [&](int i, double) {
            static const double rr[] = {0.0, 0.75, 1.0, 0.0}, zz[] = {0.0, 0.0, 1.0, 1.0};
            return std::array<double, 2>{std::max(1e-3, rr[i] * 0.3 * R), bucketTop - bh + zz[i] * bh};
        }, 0.0, -dr);
        all.push_back(meshkernel::fromTriangles(bucket.positions, bucket.indices));
        m = meshkernel::merged(all);
        break;
    }
    case TerrainFeatureKind::Pipe: {
        // Along its line, raised on supports, a flange at each end.
        const double ax = f.x * k, ay = f.y * k, bx = f.x2 * k, by = f.y2 * k;
        const double L = std::max(std::hypot(bx - ax, by - ay), S), r = S / 2, lift = std::max(f.depth * k, 0.0);
        const double z = lift + r;
        // A cylinder along X: a disc along Z turned onto its side.
        const auto along = [&](double rr, double x0, double x1) {
            return meshkernel::transformed(disc(rr, x0, x1, 24), Transform::translation({0, 0, z}) * Transform::rotationXYZ(0, 90, 0));
        };
        std::vector<MeshSolid> all{along(r, 0, L), along(1.3 * r, 0, 0.12 * S + 0.4), along(1.3 * r, L - 0.12 * S - 0.4, L)};
        const int supports = std::max(2, int(L / (5 * S)) + 1);
        for (int i = 0; i < supports; ++i) {
            const double at = (L - S) * i / (supports - 1) + S / 2;
            all.push_back(box(at - 0.3 * S, -0.55 * S, -0.3, at + 0.3 * S, 0.55 * S, z));
        }
        m = meshkernel::merged(all);
        turn = std::atan2(by - ay, bx - ax) * 180.0 / kPi;
        cx = ax, cy = ay;
        break;
    }
    default: return MeshSolid{};
    }
    const double g = groundAt(f.x * k, f.y * k) - 0.3;  // sunk a little into the ground
    return meshkernel::transformed(m, Transform::translation({cx, cy, g}) * Transform::rotationXYZ(0, 0, turn));
}

// A moat's sides (slice 168): stones laid in courses up each side from its bed, a gap between them,
// on a backing into the bank; a coping of slabs along the top, standing a little over the water.
static MeshSolid moatLining(const TerrainSpec& s, const TerrainFeature& f, const std::function<double(double, double)>& groundAt,
                            bool quick)
{
    const double k = 1.0 / s.scale, sm = s.smallest;
    const double ax = f.x * k, ay = f.y * k, bx = f.x2 * k, by = f.y2 * k;
    const double L = std::hypot(bx - ax, by - ay), w = std::max(f.size * k, 1e-3), D = f.depth * k;
    if (L < 1e-6)
        return MeshSolid{};
    const double ux = (bx - ax) / L, uy = (by - ay) / L;
    const double tt = std::max(250.0 * k, 2 * sm), ch = std::max(300.0 * k, 3 * sm), sl = 2 * ch;
    const double jw = std::max(0.6 * sm, 20.0 * k), cop = std::max(150.0 * k, 2 * sm), over = std::max(60.0 * k, sm);
    std::vector<MeshSolid> all;
    for (const double side : {-1.0, 1.0}) {
        // In the side's own frame: u along (from its own end: a's for one side, b's for the other),
        // v out from the channel's middle line to its left (this side), z up.
        const double ox = side > 0 ? ax : bx, oy = side > 0 ? ay : by, dx = side * ux, dy = side * uy;
        const double inner = 0.5 * w - 0.6 * tt;  // the stones' face, standing a little into the channel
        for (double u0 = 0; u0 < L - 1e-6; u0 += sl) {
            const double u1 = std::min(L, u0 + sl), um = (u0 + u1) / 2;
            const double px = ox + dx * um, py = oy + dy * um;
            const double rim = groundAt(px - dy * (0.5 * w + 2 * tt), py + dx * (0.5 * w + 2 * tt));
            // (its bed as the ground's: never through the base)
            const double bed = std::max(rim - D, std::max(std::min(0.4 * s.baseThickness, 2.0), 2 * sm));
            if (rim - bed < 2 * sm)
                continue;
            // The backing, then the stones in courses (every other one half a stone along).
            std::vector<MeshSolid> run{meshkernel::extruded({{{u0, inner + 0.3 * tt}, {u1, inner + 0.3 * tt}, {u1, inner + 2 * tt}, {u0, inner + 2 * tt}}},
                                                            bed - 0.5, rim)};
            int course = 0;
            for (double z = bed; z < rim - 0.4 * ch; z += ch, ++course) {
                const double shift = course % 2 ? sl / 2 : 0.0;
                for (double a = u0 - shift; a < u1 - 1e-6; a += sl) {
                    const double s0 = std::max(u0, a) + (a > u0 ? jw / 2 : 0.0), s1 = std::min(u1, a + sl) - (a + sl < u1 ? jw / 2 : 0.0);
                    if (s1 - s0 < 2 * sm)
                        continue;
                    run.push_back(meshkernel::extruded({{{s0, inner}, {s1, inner}, {s1, inner + 0.4 * tt}, {s0, inner + 0.4 * tt}}}, z + jw / 2,
                                                       std::min(rim, z + ch - jw / 2)));
                }
                if (quick)
                    break;  // (quick: one course shows it)
            }
            // The coping: a slab along the top, over the water's edge.
            run.push_back(meshkernel::extruded({{{u0 + jw / 2, inner - over}, {u1 - jw / 2, inner - over}, {u1 - jw / 2, inner + 2.5 * tt},
                                                 {u0 + jw / 2, inner + 2.5 * tt}}},
                                               rim - 0.2, rim + cop));
            // Into place: u along the line, v out to this side.
            const double ang = std::atan2(dy, dx) * 180.0 / kPi;
            const Transform tr = Transform::translation({ox, oy, 0}) * Transform::rotationXYZ(0, 0, ang);
            MeshSolid piece = meshkernel::merged(run);
            all.push_back(meshkernel::transformed(piece, tr));
        }
    }
    // Kept within the base (a moat may run off its edge, on to the next piece).
    const Mesh edge = prism(outlinePoints(s, 0.0), -1.0, 1e4);
    return meshkernel::intersected({meshkernel::merged(all), meshkernel::fromTriangles(edge.positions, edge.indices)});
}

// A road's kerbs and the dashes of its centre line, or a path's edging stones (slice 169): solids laid
// along the line, set on the ground (cut to the base).
static MeshSolid lineStones(const TerrainSpec& s, const TerrainFeature& f, const std::function<double(double, double)>& groundAt)
{
    const double k = 1.0 / s.scale, sm = s.smallest;
    const double ax = f.x * k, ay = f.y * k, L = std::hypot(f.x2 - f.x, f.y2 - f.y) * k;
    if (L < 1e-6)
        return MeshSolid{};
    const double ux = (f.x2 - f.x) * k / L, uy = (f.y2 - f.y) * k / L;
    const auto at = [&](double u, double v) { return std::array<double, 2>{ax + ux * u - uy * v, ay + uy * u + ux * v}; };
    std::vector<MeshSolid> all;
    // A block whose top and bottom slope along it (slice 175): b0/t0 at u0, b1/t1 at u1, so kerbs and
    // edging follow a road or path up a slope instead of stepping.
    const auto sloped = [&](double u0, double u1, double v0, double v1, double b0, double t0, double b1, double t1) {
        Mesh m;
        const auto put = [&](double u, double v, double z) {
            const auto p = at(u, v);
            m.positions.insert(m.positions.end(), {float(p[0]), float(p[1]), float(z)});
        };
        // 0..3 at u0, 4..7 at u1: (v0, low), (v1, low), (v1, high), (v0, high).
        for (const auto& [u, b, t] : {std::tuple{u0, b0, t0}, std::tuple{u1, b1, t1}}) {
            put(u, v0, b);
            put(u, v1, b);
            put(u, v1, t);
            put(u, v0, t);
        }
        const std::uint32_t quads[6][4] = {{0, 1, 5, 4}, {3, 7, 6, 2}, {0, 4, 7, 3}, {1, 2, 6, 5}, {0, 3, 2, 1}, {4, 5, 6, 7}};
        for (const auto& q : quads)
            m.indices.insert(m.indices.end(), {q[0], q[1], q[2], q[0], q[2], q[3]});
        all.push_back(meshkernel::fromTriangles(m.positions, m.indices));
    };
    const auto levelAt = [&](double u) {
        const auto p = at(std::clamp(u, 0.0, L), 0);
        return groundAt(p[0], p[1]);
    };
    const double jw = std::max(0.6 * sm, 15.0 * k);
    if (f.kind == TerrainFeatureKind::Road) {
        if (f.edged) {
            // Kerbs: long stones each side, their tops flush with the pavement.
            const double c = carriageway(s, f), kw = kerbWidth(s, f), kh = f.depth * k, len = std::max(900.0 * k, 4 * kw);
            for (double u0 = 0; u0 < L - 1e-6; u0 += len) {
                const double u1 = std::min(L, u0 + len);
                const double a0 = u0 + (u0 > 0 ? jw / 2 : 0.0), a1 = u1 - (u1 < L ? jw / 2 : 0.0);
                if (a1 - a0 < 2 * sm)
                    continue;
                const double r0 = levelAt(a0), r1 = levelAt(a1);
                for (const auto& [v0, v1] : {std::pair{c, c + kw}, std::pair{-c - kw, -c}})
                    sloped(a0, a1, v0, v1, r0 - 0.5 * kh - 0.3, r0 + kh, r1 - 0.5 * kh - 0.3, r1 + kh);
            }
        }
        if (f.surface == GroundTexture::None) {
            // Tarmac's centre line: dashes, a little raised, to paint.
            const double lw = std::max(100.0 * k, 1.5 * sm), dash = std::max(3000.0 * k, 6 * lw), lh = std::max(0.25, 0.5 * sm);
            for (double u0 = 0.5 * dash; u0 < L - 0.5 * dash; u0 += 2 * dash) {
                const double u1 = std::min(L - 0.5 * dash, u0 + dash);
                if (u1 - u0 < 2 * lw)
                    continue;
                const double r0 = levelAt(u0), r1 = levelAt(u1);
                sloped(u0, u1, -lw / 2, lw / 2, r0 - 0.5, r0 + lh, r1 - 0.5, r1 + lh);
            }
        }
    } else {
        // A path's edging: small stones set on edge along each side, standing a little up.
        const double ew = std::max(100.0 * k, 2 * sm), eh = std::max(80.0 * k, 1.5 * sm), len = std::max(250.0 * k, 2.5 * ew);
        const double half = f.size * k / 2;
        for (double u0 = 0; u0 < L - 1e-6; u0 += len) {
            const double u1 = std::min(L, u0 + len), um = (u0 + u1) / 2;
            const double a0 = u0 + (u0 > 0 ? jw / 2 : 0.0), a1 = u1 - (u1 < L ? jw / 2 : 0.0);
            if (a1 - a0 < 2 * sm)
                continue;
            for (const double side : {-1.0, 1.0}) {
                const double v0 = side > 0 ? half - ew : -half, v1 = side > 0 ? half : -half + ew;
                // (on the path's level, not the bank's: on a bank, buried in it; sloping with it)
                const auto in = at(um, (v0 + v1) / 2);
                const double z0 = levelAt(a0), z1 = levelAt(a1), low = std::min({groundAt(in[0], in[1]), z0, z1});
                sloped(a0, a1, v0, v1, std::min(low, z0) - eh, z0 + eh, std::min(low, z1) - eh, z1 + eh);
            }
        }
    }
    if (all.empty())
        return MeshSolid{};
    // Kept within the base.
    const Mesh edge = prism(outlinePoints(s, 0.0), -1.0, 1e4);
    MeshSolid made = meshkernel::intersected({meshkernel::merged(all), meshkernel::fromTriangles(edge.positions, edge.indices)});
    // (Never under the base.)
    const Mesh above = prism(outlinePoints(s, 0.0), 0.0, 1e4);
    return meshkernel::intersected({made, meshkernel::fromTriangles(above.positions, above.indices)});
}

double padLevel(const TerrainSpec& s, const TerrainFeature& pad)
{
    const Noise noise{s.seed * 2654435761u + 7u};
    return std::max(s.baseThickness + padGround(s, noise, pad), std::max(std::min(0.4 * s.baseThickness, 2.0), 2 * s.smallest));
}

Seat seat(const TerrainSpec& s, const std::vector<std::array<double, 2>>& points, double angle, bool pad)
{
    Seat out{s, 0.0};
    if (points.empty())
        return out;
    const double a = angle * kPi / 180.0, c = std::cos(a), sn = std::sin(a);
    if (!pad) {
        // On the lowest of the ground under it (a few of its points, and its middle).
        double lo = 1e300;
        const std::size_t step = std::max<std::size_t>(1, points.size() / 400);
        for (std::size_t i = 0; i < points.size(); i += step) {
            lo = std::min(lo, heightAt(s, points[i][0] * s.scale, points[i][1] * s.scale));
        }
        out.z = lo;
        return out;
    }
    // Its footprint, square to its turn, a little more all round.
    double u0 = 1e300, u1 = -1e300, v0 = 1e300, v1 = -1e300;
    for (const auto& p : points) {
        const double u = p[0] * c + p[1] * sn, v = -p[0] * sn + p[1] * c;
        u0 = std::min(u0, u), u1 = std::max(u1, u), v0 = std::min(v0, v), v1 = std::max(v1, v);
    }
    const double margin = 300.0 / s.scale;
    u0 -= margin, u1 += margin, v0 -= margin, v1 += margin;
    const double um = (u0 + u1) / 2, vm = (v0 + v1) / 2;
    TerrainFeature f;
    f.kind = TerrainFeatureKind::Pad;
    f.x = (um * c - vm * sn) * s.scale;
    f.y = (um * sn + vm * c) * s.scale;
    f.size = (u1 - u0) * s.scale;
    f.depth = (v1 - v0) * s.scale;
    f.angle = angle;
    // Pads already under it go (it's moved, or set again).
    std::erase_if(out.spec.features, [&](const TerrainFeature& g) {
        if (g.kind != TerrainFeatureKind::Pad)
            return false;
        const double gx = g.x / s.scale, gy = g.y / s.scale;
        const double u = gx * c + gy * sn, v = -gx * sn + gy * c;
        return u > u0 && u < u1 && v > v0 && v < v1;
    });
    out.spec.features.push_back(f);
    out.z = padLevel(out.spec, f);
    return out;
}

TerrainSpec techTile(double scale)
{
    TerrainSpec s;
    s.scale = scale;
    s.width = s.depth = 152.4 * scale;
    s.baseThickness = 4.0;
    s.hillHeight = 0.0;
    s.hillSize = s.width;
    s.roughness = 0.0;
    s.levelEdges = true;
    s.texture = GroundTexture::DeckPlates;
    s.textureSize = 152.4 / 4 * scale;  // four plates across
    return s;
}

Mesh make(const TerrainSpec& s, bool quick)
{
    check(s);
    const double k = 1.0 / s.scale;
    const Noise noise{s.seed * 2654435761u + 7u};
    const double a = s.width * k / 2, b = s.depth * k / 2;
    const double top = tallest(s);
    double edge = std::max({s.smallest * 0.75, std::max(a, b) / 90.0});
    // A surface's stones or tufts: finer, to show them (within reason).
    if (s.texture != GroundTexture::None)
        edge = std::max({s.smallest * 0.6, std::min(edge, s.textureSize * k / 5.0), std::max(a, b) / 320.0});
    if (isTech(s.texture))  // seams and slots as fine as they are
        edge = std::max({s.smallest * 0.5, std::min(edge, techGroove(s) * 0.8), std::max(a, b) / 400.0});
    // Paths' and roads' own surfaces too (slice 169).
    bool surfaced = false;
    for (const TerrainFeature& f : s.features)
        if ((f.kind == TerrainFeatureKind::Path && f.surface != GroundTexture::None) ||
            (f.kind == TerrainFeatureKind::Road && (f.surface != GroundTexture::None || f.edged))) {
            const GroundTexture t = f.surface != GroundTexture::None ? f.surface : GroundTexture::Flagstones;
            edge = std::max({s.smallest * 0.6, std::min(edge, surfaceSize(s, t) * k / 5.0), std::max(a, b) / 320.0});
            surfaced = true;
        }
    if (quick)
        edge *= s.texture != GroundTexture::None || surfaced ? 1.5 : 2.5;
    // The ground's height on a grid (half the mesh's step), looked up between.
    const double cell = edge / 2;
    const int nx = int(std::ceil(2 * a / cell)) + 3, ny = int(std::ceil(2 * b / cell)) + 3;
    const double x0 = -a - cell, y0 = -b - cell;
    std::vector<float> grid(std::size_t(nx) * std::size_t(ny));
    for (int j = 0; j < ny; ++j)
        for (int i = 0; i < nx; ++i)
            grid[std::size_t(j) * std::size_t(nx) + std::size_t(i)] = float(ground(s, noise, x0 + i * cell, y0 + j * cell));
    const auto groundAt = [&](double x, double y) {
        const double fx = std::clamp((x - x0) / cell, 0.0, double(nx - 1.001)),
                     fy = std::clamp((y - y0) / cell, 0.0, double(ny - 1.001));
        const int i = int(fx), j = int(fy);
        const double u = fx - i, v = fy - j;
        const auto g = [&](int ii, int jj) { return double(grid[std::size_t(jj) * std::size_t(nx) + std::size_t(ii)]); };
        return (g(i, j) * (1 - u) + g(i + 1, j) * u) * (1 - v) + (g(i, j + 1) * (1 - u) + g(i + 1, j + 1) * u) * v;
    };
    // Crags: rocks pushed up through the ground.
    struct Crag {
        Field f;
        Vec3 c;
        double reach, ratio, blend;
    };
    std::vector<Crag> crags;
    for (std::size_t i = 0; i < s.features.size(); ++i) {
        const TerrainFeature& f = s.features[i];
        if (f.kind != TerrainFeatureKind::Crag)
            continue;
        const double R = f.size * k / 2, H = f.depth * k;
        const double g = groundAt(f.x * k, f.y * k);
        // Its top about H above the ground (the planes cut it at 0.72-0.92 of its reach).
        const Vec3 c{f.x * k, f.y * k, g - 0.5 * H};
        const Vec3 r{R, R * 0.85, std::max(1.7 * H, 0.2 * R)};
        crags.push_back({oneRock(c, r, true, std::max(0.35, s.roughness), s.seed * 131u + std::uint32_t(i) * 7919u, 0), c,
                         std::max({r[0], r[1], r[2]}) * 1.2,
                         0.5 * std::min({r[0], r[1], r[2]}) / std::max({r[0], r[1], r[2]}), 0.12 * R});
    }
    const double bevel = s.edge == TerrainEdge::Bevelled ? s.bevel : 0.0;
    // The base's rim is made exactly (a clean edge, bevelled or not); the ground is tucked
    // inside it below the base's top, and meets its top edge above.
    const double rim = std::max(3 * edge, 2.0);
    const auto shape = [&](const Vec3& p) {
        double d = p[2] - groundAt(p[0], p[1]);
        for (const Crag& c : crags) {
            const double far = (std::sqrt((p[0] - c.c[0]) * (p[0] - c.c[0]) + (p[1] - c.c[1]) * (p[1] - c.c[1]) +
                                          (p[2] - c.c[2]) * (p[2] - c.c[2])) -
                                c.reach) *
                               c.ratio;
            if (far > d + c.blend)
                continue;
            d = smoothMin(d, c.f(p), c.blend);
        }
        const double side =
            outline(s, p[0], p[1]) + bevel + 0.5 * rim * std::clamp((s.baseThickness - p[2]) / edge, 0.0, 1.0);
        return std::max({d, -p[2], side});
    };
    Bounds bb;
    bb.expand(float(-a - edge), float(-b - edge), float(-0.01));
    bb.expand(float(a + edge), float(b + edge), float(top + edge));
    const MeshSolid ground = meshkernel::levelSet([&](const Vec3& p) { return -shape(p); }, bb, edge, 0.0);
    const Mesh outer = loft(outlinePoints(s, 0.0), outlinePoints(s, bevel), 0.0, s.baseThickness);
    const Mesh inner = prism(outlinePoints(s, bevel + rim), -1.0, s.baseThickness + 1.0);
    const MeshSolid ring = meshkernel::subtracted(meshkernel::fromTriangles(outer.positions, outer.indices),
                                                  {meshkernel::fromTriangles(inner.positions, inner.indices)});
    MeshSolid made = meshkernel::merged({ring, ground});
    // Tech parts (slice 148): solids standing on the ground.
    {
        std::vector<MeshSolid> parts{made};
        for (const TerrainFeature& f : s.features)
            if (isPart(f.kind))
                parts.push_back(techPart(s, f, groundAt));
            else if (f.kind == TerrainFeatureKind::Moat)
                parts.push_back(moatLining(s, f, groundAt, quick));
            else if ((f.kind == TerrainFeatureKind::Road && (f.edged || f.surface == GroundTexture::None)) ||
                     (f.kind == TerrainFeatureKind::Path && f.edged))
                parts.push_back(lineStones(s, f, groundAt));
        if (parts.size() > 1)
            made = meshkernel::merged(parts);
    }
    // (A surface's tips can come out as specks apart from it: dropped.)
    if (s.texture != GroundTexture::None) {
        std::vector<MeshSolid> parts = meshkernel::pieces(made);
        if (parts.size() > 1) {
            double most = 0;
            for (const MeshSolid& p : parts)
                most = std::max(most, meshkernel::volume(p));
            std::vector<MeshSolid> kept;
            for (const MeshSolid& p : parts)
                if (meshkernel::volume(p) > 0.01 * most)
                    kept.push_back(p);
            made = kept.size() == 1 ? kept[0] : meshkernel::together(kept);
        }
    }
    // A figure's magnet (slice 145), under the middle.
    if (s.magnetUnder)
        made = meshkernel::subtracted(made, {meshkernel::extruded({circle(0, 0, s.magnetDiameter / 2 + 0.1)}, -1.0, s.magnetDepth + 0.2)});
    // Tiles' joins (slice 144): slots for the clips, holes for the magnets, from underneath.
    if (const auto spots = joinSpots(s); !spots.empty()) {
        std::vector<MeshSolid> cuts;
        for (const JoinSpot& p : spots) {
            MeshSolid c;
            double inward = 0.0;
            if (s.join == TerrainJoin::Clips) {
                c = dogBone(0.0, -1.0, kClipDepth);  // its middle on the edge: half in this tile
            } else {
                const double r = s.magnetDiameter / 2 + 0.1;
                c = meshkernel::extruded({circle(0, 0, r)}, -1.0, s.magnetDepth + 0.2);
                inward = r + 1.5;
            }
            // Along X → out of the edge.
            const double ang = std::atan2(p.outY, p.outX) * 180.0 / kPi;
            cuts.push_back(meshkernel::transformed(
                c, Transform::translation({p.x - p.outX * inward, p.y - p.outY * inward, 0}) * Transform::rotationXYZ(0, 0, ang)));
        }
        made = meshkernel::subtracted(made, cuts);
    }
    Mesh m;
    meshkernel::triangles(made, m.positions, m.indices);
    if (m.indices.empty())
        throw std::invalid_argument("The terrain came out empty.");
    return m;
}

Mesh marker(const TerrainSpec& s, const TerrainFeature& f)
{
    const double k = 1.0 / s.scale;
    const double z1 = tallest(s) + 1.0;
    std::vector<std::array<double, 2>> ring;
    if (isLine(f.kind)) {
        const double ax = f.x * k, ay = f.y * k, bx = f.x2 * k, by = f.y2 * k;
        const double l = std::max(std::hypot(bx - ax, by - ay), 1e-6), w = f.size * k / 2;
        const double nx = -(by - ay) / l * w, ny = (bx - ax) / l * w;
        ring = {{ax - nx, ay - ny}, {bx - nx, by - ny}, {bx + nx, by + ny}, {ax + nx, ay + ny}};
    } else {
        const double R = f.size * k / 2;
        for (int i = 0; i < 32; ++i)
            ring.push_back({f.x * k + R * std::cos(i * 2 * kPi / 32), f.y * k + R * std::sin(i * 2 * kPi / 32)});
    }
    return prism(ring, -0.2, z1);
}

Body body(const TerrainSpec& spec, const Mesh& made, const std::string& name, double x, double y)
{
    TerrainSpec s = spec;
    Body b = hinge::pieceBody(made, name);
    s.offset = {b.placement.x, b.placement.y, b.placement.z};
    b.terrain = s;
    b.colour = isTech(s.texture) ? 0x8A9099 : 0x7D6B4F;  // tech tiles grey (slice 148)
    b.placement.x += x;
    b.placement.y += y;
    return b;
}

ObjectId add(CommandStack& stack, Document& doc, TerrainSpec s, const std::string& name, double x, double y)
{
    Body b = body(s, make(s), doc.uniqueName(name), x, y);
    b.id = doc.allocateId();
    const ObjectId id = b.id;
    stack.execute(std::make_unique<AddBodyCommand>(std::move(b)));
    return id;
}

void update(CommandStack& stack, Document& doc, ObjectId id, TerrainSpec s)
{
    const Body* old = doc.find(id);
    if (!old || !old->terrain)
        throw std::invalid_argument("That shape isn't terrain.");
    const Transform frame = designFrame(*old, old->terrain->offset);  // where it is, as turned (slice 161)
    const double bx = 0.0, by = 0.0;
    const Body before = *old;
    Body after = body(s, make(s), before.name, bx, by);
    after.id = id;
    after.colour = before.colour;
    placeIn(after, frame);
    stack.execute(std::make_unique<EditBodyCommand>(before, after, "Change Terrain"));
}

}  // namespace forge::terrain
