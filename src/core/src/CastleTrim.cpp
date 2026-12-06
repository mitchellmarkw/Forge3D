// SPDX-License-Identifier: GPL-3.0-or-later
#include "forge/core/CastleTrim.h"

#include <algorithm>
#include <cmath>

namespace forge::castle {

namespace {

using P2 = std::array<double, 2>;

// A box in an edge's own frame: u along it (from a), w out of it (from its face), z up.
MeshSolid boxOn(const Edge& e, double u0, double u1, double w0, double w1, double z0, double z1)
{
    const double L = std::hypot(e.b[0] - e.a[0], e.b[1] - e.a[1]);
    const P2 d{(e.b[0] - e.a[0]) / L, (e.b[1] - e.a[1]) / L};
    const auto at = [&](double u, double w) { return P2{e.a[0] + d[0] * u + e.out[0] * w, e.a[1] + d[1] * u + e.out[1] * w}; };
    std::vector<P2> ring{at(u0, w0), at(u1, w0), at(u1, w1), at(u0, w1)};
    double area = 0;
    for (std::size_t i = 0; i < 4; ++i)
        area += ring[i][0] * ring[(i + 1) % 4][1] - ring[(i + 1) % 4][0] * ring[i][1];
    if (area < 0)
        std::reverse(ring.begin(), ring.end());
    return meshkernel::extruded({ring}, z0, z1);
}

// A profile across an edge (w out, z up), swept along it from u0 to u1.
MeshSolid sweptOn(const Edge& e, double u0, double u1, const std::vector<P2>& profile)
{
    // As a stack of thin wedges is clumsy, build it directly: the profile at each end, joined.
    const double L = std::hypot(e.b[0] - e.a[0], e.b[1] - e.a[1]);
    const P2 d{(e.b[0] - e.a[0]) / L, (e.b[1] - e.a[1]) / L};
    std::vector<float> pos;
    std::vector<std::uint32_t> idx;
    const std::size_t n = profile.size();
    for (double u : {u0, u1})
        for (const P2& p : profile) {
            pos.push_back(float(e.a[0] + d[0] * u + e.out[0] * p[0]));
            pos.push_back(float(e.a[1] + d[1] * u + e.out[1] * p[0]));
            pos.push_back(float(p[1]));
        }
    for (std::size_t i = 1; i + 1 < n; ++i) {
        idx.insert(idx.end(), {0u, std::uint32_t(i + 1), std::uint32_t(i)});
        idx.insert(idx.end(), {std::uint32_t(n), std::uint32_t(n + i), std::uint32_t(n + i + 1)});
    }
    for (std::size_t i = 0; i < n; ++i) {
        const auto a = std::uint32_t(i), b = std::uint32_t((i + 1) % n);
        idx.insert(idx.end(), {a, b, std::uint32_t(n + b), a, std::uint32_t(n + b), std::uint32_t(n + a)});
    }
    MeshSolid m = meshkernel::fromTriangles(pos, idx);
    if (meshkernel::volume(m) < 0) {  // turned inside out: the other way round
        for (std::size_t t = 0; t + 2 < idx.size(); t += 3)
            std::swap(idx[t + 1], idx[t + 2]);
        m = meshkernel::fromTriangles(pos, idx);
    }
    return m;
}

// A profile across a closed ring of edges (w out, z up), swept right round it with mitred
// corners, so the sides meet cleanly instead of crossing (slice 151).
MeshSolid ringSwept(const std::vector<Edge>& edges, const std::vector<P2>& profile)
{
    const std::size_t m = edges.size(), n = profile.size();
    std::vector<float> pos;
    std::vector<std::uint32_t> idx;
    for (std::size_t i = 0; i < m; ++i) {
        const Edge& prev = edges[(i + m - 1) % m];
        const Edge& e = edges[i];
        // Out at its corner, mitred: so each side stays w out from its own face.
        const double dot = prev.out[0] * e.out[0] + prev.out[1] * e.out[1];
        const double f = 1.0 / std::max(0.2, 1.0 + dot);
        const P2 mo{(prev.out[0] + e.out[0]) * f, (prev.out[1] + e.out[1]) * f};
        for (const P2& p : profile) {
            pos.push_back(float(e.a[0] + mo[0] * p[0]));
            pos.push_back(float(e.a[1] + mo[1] * p[0]));
            pos.push_back(float(p[1]));
        }
    }
    for (std::size_t i = 0; i < m; ++i) {
        const auto r0 = std::uint32_t(i * n), r1 = std::uint32_t(((i + 1) % m) * n);
        for (std::size_t j = 0; j < n; ++j) {
            const auto a = std::uint32_t(j), b = std::uint32_t((j + 1) % n);
            idx.insert(idx.end(), {r0 + a, r0 + b, r1 + b, r0 + a, r1 + b, r1 + a});
        }
    }
    MeshSolid s = meshkernel::fromTriangles(pos, idx);
    if (meshkernel::volume(s) < 0) {
        for (std::size_t t = 0; t + 2 < idx.size(); t += 3)
            std::swap(idx[t + 1], idx[t + 2]);
        s = meshkernel::fromTriangles(pos, idx);
    }
    return s;
}

// A box's profile (w0..w1 out, z0..z1 up).
std::vector<P2> rect(double w0, double w1, double z0, double z1)
{
    return {{w0, z0}, {w1, z0}, {w1, z1}, {w0, z1}};
}

// Where along the edges corbels (or beams) go: every `spacing` round them, from the first's start.
std::vector<std::vector<double>> spots(const std::vector<Edge>& edges, double spacing, bool closed)
{
    std::vector<std::vector<double>> out(edges.size());
    double carried = spacing / 2;  // (to the next)
    for (std::size_t i = 0; i < edges.size(); ++i) {
        const Edge& e = edges[i];
        const double L = std::hypot(e.b[0] - e.a[0], e.b[1] - e.a[1]);
        if (!closed)
            carried = std::fmod(L, spacing) / 2 + (L >= spacing ? 0.0 : L / 2);
        double u = carried;
        for (; u <= L; u += spacing)
            out[i].push_back(u);
        carried = u - L;
    }
    return out;
}

}  // namespace

std::vector<Edge> ringEdges(const std::vector<std::array<double, 2>>& ring)
{
    std::vector<Edge> out;
    for (std::size_t i = 0; i < ring.size(); ++i) {
        const P2 a = ring[i], b = ring[(i + 1) % ring.size()];
        const double L = std::hypot(b[0] - a[0], b[1] - a[1]);
        if (L > 1e-9)
            out.push_back({a, b, {(b[1] - a[1]) / L, -(b[0] - a[0]) / L}});
    }
    return out;
}

MeshSolid machicolations(const std::vector<Edge>& edges, const Sizes& z)
{
    if (edges.empty())
        return {};
    const double p = std::max(z.out, 3 * z.smallest), h = std::max(0.9 * p, 4 * z.smallest);
    const double cw = std::max(0.3 * z.spacing, 2.5 * z.smallest), step = std::max(0.45 * h, 2 * z.smallest);
    const bool closed = edges.size() > 2;
    const auto at = spots(edges, z.spacing, closed);
    std::vector<MeshSolid> solid, slots;
    // The ledge: right round a ring, mitred at its corners.
    if (closed)
        solid.push_back(ringSwept(edges, rect(-0.3, p, z.walk - h, z.walk)));
    for (std::size_t i = 0; i < edges.size(); ++i) {
        const Edge& e = edges[i];
        const double L = std::hypot(e.b[0] - e.a[0], e.b[1] - e.a[1]);
        if (!closed)
            solid.push_back(boxOn(e, 0, L, -0.3, p, z.walk - h, z.walk));
        // Corbels under it, stepped in as they go down.
        for (double u : at[i]) {
            solid.push_back(boxOn(e, u - cw / 2, u + cw / 2, -0.3, p, z.walk - h - step, z.walk - h + 0.01));
            solid.push_back(boxOn(e, u - cw / 2, u + cw / 2, -0.3, 0.62 * p, z.walk - h - 2 * step, z.walk - h - step + 0.01));
            solid.push_back(boxOn(e, u - cw / 2, u + cw / 2, -0.3, 0.3 * p, z.walk - h - 3 * step, z.walk - h - 2 * step + 0.01));
        }
        // Slots in its floor between them.
        std::vector<double> cuts{0.0};
        for (double u : at[i])
            cuts.push_back(u);
        cuts.push_back(L);
        const double gap = std::max(z.smallest * 2, 0.08 * z.spacing);
        for (std::size_t j = 0; j + 1 < cuts.size(); ++j) {
            const double s0 = cuts[j] + (j == 0 ? gap : cw / 2 + gap), s1 = cuts[j + 1] - (j + 2 == cuts.size() ? gap : cw / 2 + gap);
            if (s1 - s0 > 2 * z.smallest)
                slots.push_back(boxOn(e, s0, s1, 0.2 * p, 0.78 * p, z.walk - h - 1.0, z.walk - 0.4 * h));
        }
    }
    MeshSolid m = meshkernel::merged(solid);
    return slots.empty() ? m : meshkernel::subtracted(m, slots);
}

MeshSolid hoardings(const std::vector<Edge>& edges, const Sizes& z)
{
    if (edges.empty())
        return {};
    const double p = std::max(z.out, 4 * z.smallest), th = std::max(0.12 * p, 2 * z.smallest);
    const double floorZ = z.walk - 0.25 * z.parapet, top = z.walk + z.parapet + th;
    const double over = 0.15 * p, back = 0.5 * p, rise = 0.55 * (p + over + back);
    const bool closed = edges.size() > 2;
    const auto at = spots(edges, z.spacing, closed);
    const double plank = std::max(3 * z.smallest, 0.18 * p), groove = std::max(z.smallest, 0.2 * plank);
    std::vector<MeshSolid> solid, grooves;
    const std::vector<P2> roof{{p + over, top - th}, {p + over, top}, {-back, top + rise}, {-back, top + rise - th}};
    // Its floor, its planked front, its roof sloping up over the parapet: right round a ring,
    // mitred at the corners (a hipped roof on a tower).
    if (closed) {
        solid.push_back(ringSwept(edges, rect(-0.3, p, floorZ - th, floorZ)));
        solid.push_back(ringSwept(edges, rect(p - th, p, floorZ - th, top)));
        solid.push_back(ringSwept(edges, roof));
        solid.push_back(ringSwept(edges, rect(-back, -back + 2 * th, top + rise - 3 * th, top + rise - th + 0.01)));  // (its plate)
    }
    for (std::size_t i = 0; i < edges.size(); ++i) {
        const Edge& e = edges[i];
        const double L = std::hypot(e.b[0] - e.a[0], e.b[1] - e.a[1]);
        if (!closed) {
            // A run between towers: closed off at its ends, under its roof.
            solid.push_back(boxOn(e, 0, L, -0.3, p, floorZ - th, floorZ));
            solid.push_back(boxOn(e, 0, L, p - th, p, floorZ - th, top));
            solid.push_back(boxOn(e, 0, th, -0.3, p, floorZ - th, top));
            solid.push_back(boxOn(e, L - th, L, -0.3, p, floorZ - th, top));
            solid.push_back(sweptOn(e, -over, L + over, roof));
        }
        // Beams under its floor.
        for (double u : at[i])
            solid.push_back(boxOn(e, u - th, u + th, -0.3, p, floorZ - th - 1.2 * th, floorZ - th + 0.01));
        // Posts on the wall walk carrying its roof's high edge, so it doesn't hang in the air (slice 151).
        for (double u : at[i])
            solid.push_back(boxOn(e, u - th, u + th, -back, -back + 2 * th, z.walk - 0.01, top + rise - th + 0.01));
        if (!closed)
            solid.push_back(boxOn(e, 0, L, -back, -back + 2 * th, top + rise - 3 * th, top + rise - th + 0.01));
        for (double u = plank; u < L; u += plank)
            grooves.push_back(boxOn(e, u - groove / 2, u + groove / 2, p - 0.25 * th, p + 1.0, floorZ - th + 0.3 * th, top - th - 0.01));
    }
    MeshSolid m = meshkernel::merged(solid);
    return grooves.empty() ? m : meshkernel::subtracted(m, grooves);
}

}  // namespace forge::castle
