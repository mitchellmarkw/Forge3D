// SPDX-License-Identifier: GPL-3.0-or-later
#include "forge/core/Solidify.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <deque>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace forge::solidify {
namespace {

Vec3 sub(const Vec3& a, const Vec3& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
double dot(const Vec3& a, const Vec3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

// A box of cubes `h` across from `o`.
struct Grid {
    Vec3 o{0, 0, 0};
    double h = 1.0;
    int n[3]{1, 1, 1};
    std::size_t size() const { return std::size_t(n[0]) * std::size_t(n[1]) * std::size_t(n[2]); }
    std::size_t at(int i, int j, int k) const
    {
        return (std::size_t(k) * std::size_t(n[1]) + std::size_t(j)) * std::size_t(n[0]) + std::size_t(i);
    }
    bool cell(const Vec3& p, int& i, int& j, int& k) const
    {
        i = int(std::floor((p[0] - o[0]) / h));
        j = int(std::floor((p[1] - o[1]) / h));
        k = int(std::floor((p[2] - o[2]) / h));
        return i >= 0 && j >= 0 && k >= 0 && i < n[0] && j < n[1] && k < n[2];
    }
    Vec3 centre(int i, int j, int k) const { return {o[0] + (i + 0.5) * h, o[1] + (j + 0.5) * h, o[2] + (k + 0.5) * h}; }
    Bounds box() const
    {
        Bounds b;
        b.expand(float(o[0]), float(o[1]), float(o[2]));
        b.expand(float(o[0] + n[0] * h), float(o[1] + n[1] * h), float(o[2] + n[2] * h));
        return b;
    }
};

Grid gridRound(const Bounds& b, double h, int pad)
{
    Grid g;
    g.h = h;
    for (int a = 0; a < 3; ++a) {
        g.o[std::size_t(a)] = b.min[std::size_t(a)] - pad * h;
        g.n[a] = int(std::ceil((b.max[std::size_t(a)] - b.min[std::size_t(a)]) / h)) + 2 * pad + 1;
    }
    return g;
}

// Every point of each triangle no more than h/2 from one looked at.
template <typename Visit>
void sampleTriangles(const std::vector<Vec3>& pts, const std::vector<std::uint32_t>& tris, double step, Visit&& visit)
{
    for (std::size_t t = 0; t + 2 < tris.size(); t += 3) {
        const Vec3 &a = pts[tris[t]], &b = pts[tris[t + 1]], &c = pts[tris[t + 2]];
        const double l = std::max({std::sqrt(dot(sub(b, a), sub(b, a))), std::sqrt(dot(sub(c, a), sub(c, a))),
                                   std::sqrt(dot(sub(c, b), sub(c, b)))});
        const int m = std::clamp(int(std::ceil(l / step)), 1, 4000);
        for (int u = 0; u <= m; ++u)
            for (int v = 0; u + v <= m; ++v) {
                const double fu = double(u) / m, fv = double(v) / m;
                visit(Vec3{a[0] + (b[0] - a[0]) * fu + (c[0] - a[0]) * fv, a[1] + (b[1] - a[1]) * fu + (c[1] - a[1]) * fv,
                           a[2] + (b[2] - a[2]) * fu + (c[2] - a[2]) * fv});
            }
    }
}

const int kSix[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};

// Each step, every cell of `from` next to one already in `grow` (6-way) and allowed joins it.
// Returns the cells as they were reached (none of `grow`'s first).
template <typename Allowed>
void spread(const Grid& g, std::vector<std::uint8_t>& grow, std::deque<std::size_t> front, int steps, Allowed&& allowed,
            std::vector<std::uint16_t>* reached = nullptr)
{
    for (int s = 0; (steps < 0 || s < steps) && !front.empty(); ++s) {
        std::deque<std::size_t> next;
        for (std::size_t c : front) {
            const int i = int(c % std::size_t(g.n[0])), j = int((c / std::size_t(g.n[0])) % std::size_t(g.n[1])),
                      k = int(c / (std::size_t(g.n[0]) * std::size_t(g.n[1])));
            for (const auto& d : kSix) {
                const int a = i + d[0], b = j + d[1], e = k + d[2];
                if (a < 0 || b < 0 || e < 0 || a >= g.n[0] || b >= g.n[1] || e >= g.n[2])
                    continue;
                const std::size_t q = g.at(a, b, e);
                if (grow[q] || !allowed(q))
                    continue;
                grow[q] = 1;
                if (reached)
                    (*reached)[q] = std::uint16_t(std::min(s + 1, 65535));
                next.push_back(q);
            }
        }
        front.swap(next);
    }
}

// Corners joined where they're in the same place, the open edges' loops each capped with a fan.
void weldAndCap(const Mesh& surface, std::vector<Vec3>& pts, std::vector<std::uint32_t>& tris)
{
    const Bounds b = surface.bounds();
    const double q = std::max(1e-6, 1e-6 * double(b.radius()));
    std::unordered_map<std::uint64_t, std::uint32_t> ids;
    std::vector<std::uint32_t> remap(surface.vertexCount());
    for (std::size_t v = 0; v < surface.vertexCount(); ++v) {
        const auto key = [&](int a) {
            return std::uint64_t(std::int64_t(std::llround((surface.positions[3 * v + std::size_t(a)] - b.min[std::size_t(a)]) / q)) &
                                 0x1FFFFF);
        };
        const std::uint64_t k = key(0) | key(1) << 21 | key(2) << 42;
        const auto [it, fresh] = ids.emplace(k, std::uint32_t(pts.size()));
        if (fresh)
            pts.push_back({surface.positions[3 * v], surface.positions[3 * v + 1], surface.positions[3 * v + 2]});
        remap[v] = it->second;
    }
    std::unordered_map<std::uint64_t, int> uses;  // undirected
    for (std::size_t t = 0; t + 2 < surface.indices.size(); t += 3) {
        const std::uint32_t v[3] = {remap[surface.indices[t]], remap[surface.indices[t + 1]], remap[surface.indices[t + 2]]};
        if (v[0] == v[1] || v[1] == v[2] || v[0] == v[2])
            continue;
        tris.insert(tris.end(), {v[0], v[1], v[2]});
        for (int e = 0; e < 3; ++e) {
            const std::uint32_t a = std::min(v[e], v[(e + 1) % 3]), c = std::max(v[e], v[(e + 1) % 3]);
            ++uses[std::uint64_t(a) << 32 | c];
        }
    }
    // The open edges, each way the triangle runs it.
    std::unordered_map<std::uint32_t, std::vector<std::uint32_t>> next;
    const std::size_t closedTris = tris.size();
    for (std::size_t t = 0; t + 2 < closedTris; t += 3)
        for (int e = 0; e < 3; ++e) {
            const std::uint32_t u = tris[t + std::size_t(e)], w = tris[t + std::size_t((e + 1) % 3)];
            if (uses[std::uint64_t(std::min(u, w)) << 32 | std::max(u, w)] == 1)
                next[u].push_back(w);
        }
    std::unordered_set<std::uint64_t> used;
    for (auto& [start, outs] : next)
        for (std::uint32_t first : outs) {
            if (used.count(std::uint64_t(start) << 32 | first))
                continue;
            std::vector<std::uint32_t> loop{start};
            std::uint32_t at = start, to = first;
            bool closed = false;
            for (std::size_t guard = 0; guard < next.size() + 2; ++guard) {
                used.insert(std::uint64_t(at) << 32 | to);
                if (to == start) {
                    closed = true;
                    break;
                }
                loop.push_back(to);
                at = to;
                const auto f = next.find(at);
                if (f == next.end())
                    break;
                to = f->second.front();
                for (std::uint32_t o : f->second)
                    if (!used.count(std::uint64_t(at) << 32 | o)) {
                        to = o;
                        break;
                    }
                if (used.count(std::uint64_t(at) << 32 | to))
                    break;
            }
            if (!closed || loop.size() < 3)
                continue;
            Vec3 c{0, 0, 0};
            for (std::uint32_t v : loop)
                for (int a = 0; a < 3; ++a)
                    c[std::size_t(a)] += pts[v][std::size_t(a)] / double(loop.size());
            const auto mid = std::uint32_t(pts.size());
            pts.push_back(c);
            for (std::size_t i = 0; i < loop.size(); ++i)
                tris.insert(tris.end(), {loop[(i + 1) % loop.size()], loop[i], mid});
        }
}

double toTriangle(const Vec3& p, const Vec3& a, const Vec3& b, const Vec3& c, Vec3* at)
{
    // (Ericson, Real-Time Collision Detection 5.1.5.)
    const Vec3 ab = sub(b, a), ac = sub(c, a), ap = sub(p, a);
    const double d1 = dot(ab, ap), d2 = dot(ac, ap);
    const auto len = [&](const Vec3& q) {
        *at = q;
        return std::sqrt(dot(sub(p, q), sub(p, q)));
    };
    if (d1 <= 0 && d2 <= 0)
        return len(a);
    const Vec3 bp = sub(p, b);
    const double d3 = dot(ab, bp), d4 = dot(ac, bp);
    if (d3 >= 0 && d4 <= d3)
        return len(b);
    const double vc = d1 * d4 - d3 * d2;
    if (vc <= 0 && d1 >= 0 && d3 <= 0) {
        const double v = d1 / (d1 - d3);
        return len({a[0] + v * ab[0], a[1] + v * ab[1], a[2] + v * ab[2]});
    }
    const Vec3 cp = sub(p, c);
    const double d5 = dot(ab, cp), d6 = dot(ac, cp);
    if (d6 >= 0 && d5 <= d6)
        return len(c);
    const double vb = d5 * d2 - d1 * d6;
    if (vb <= 0 && d2 >= 0 && d6 <= 0) {
        const double w = d2 / (d2 - d6);
        return len({a[0] + w * ac[0], a[1] + w * ac[1], a[2] + w * ac[2]});
    }
    const double va = d3 * d6 - d5 * d4;
    if (va <= 0 && (d4 - d3) >= 0 && (d5 - d6) >= 0) {
        const double w = (d4 - d3) / ((d4 - d3) + (d5 - d6));
        return len({b[0] + w * (c[0] - b[0]), b[1] + w * (c[1] - b[1]), b[2] + w * (c[2] - b[2])});
    }
    const double denom = 1.0 / (va + vb + vc);
    const double v = vb * denom, w = vc * denom;
    return len({a[0] + ab[0] * v + ac[0] * w, a[1] + ab[1] * v + ac[1] * w, a[2] + ab[2] * v + ac[2] * w});
}

// 0/1 cells as a smooth-ish solid (their middles' values blended), more than half in.
MeshSolid blob(const Grid& g, const std::vector<std::uint8_t>& in)
{
    const auto value = [&](int i, int j, int k) {
        if (i < 0 || j < 0 || k < 0 || i >= g.n[0] || j >= g.n[1] || k >= g.n[2])
            return 0.0;
        return in[g.at(i, j, k)] ? 1.0 : 0.0;
    };
    const auto field = [&](const Vec3& p) {
        const double x = (p[0] - g.o[0]) / g.h - 0.5, y = (p[1] - g.o[1]) / g.h - 0.5, z = (p[2] - g.o[2]) / g.h - 0.5;
        const int i = int(std::floor(x)), j = int(std::floor(y)), k = int(std::floor(z));
        const double fx = x - i, fy = y - j, fz = z - k;
        double s = 0.0;
        for (int c = 0; c < 8; ++c) {
            const int a = c & 1, b = (c >> 1) & 1, e = (c >> 2) & 1;
            s += value(i + a, j + b, k + e) * (a ? fx : 1 - fx) * (b ? fy : 1 - fy) * (e ? fz : 1 - fz);
        }
        return s - 0.5;
    };
    return meshkernel::levelSet(field, g.box(), g.h, 0.0);
}

}  // namespace

MeshSolid solidified(const Mesh& surface, double gap, const std::optional<MeshSolid>& closed, bool underneath)
{
    if (surface.triangleCount() == 0)
        throw std::invalid_argument("There's no surface to make solid.");
    std::vector<Vec3> pts;
    std::vector<std::uint32_t> tris;
    weldAndCap(surface, pts, tris);
    Bounds b;
    for (const Vec3& p : pts)
        b.expand(float(p[0]), float(p[1]), float(p[2]));
    const auto sz = b.size();
    const double longest = std::max({double(sz[0]), double(sz[1]), double(sz[2])});
    if (!(longest > 1e-6))
        throw std::invalid_argument("The shape is too small to make solid.");
    const double h = longest / kCells;
    // (Automatic: only cracks finer than the grid, which it closes anyway.)
    const int r = gap > 0 ? std::clamp(int(std::ceil(gap / 2 / h)), 1, kCells / 8) : 0;
    const Grid g = gridRound(b, h, r + 2);
    // The surface's cells, then grown by r to seal gaps up to 2r across.
    std::vector<std::uint8_t> skin(g.size(), 0), band(g.size(), 0);
    std::deque<std::size_t> front;
    sampleTriangles(pts, tris, h / 2, [&](const Vec3& p) {
        int i, j, k;
        if (g.cell(p, i, j, k) && !skin[g.at(i, j, k)]) {
            skin[g.at(i, j, k)] = band[g.at(i, j, k)] = 1;
            front.push_back(g.at(i, j, k));
        }
    });
    spread(g, band, front, r, [](std::size_t) { return true; });
    // Outside: all that's reached from the box's sides round the sealed surface, then back in over
    // the seal to the surface itself (so nothing outside is filled but the gaps).
    std::vector<std::uint8_t> out(g.size(), 0);
    front.clear();
    for (int k = 0; k < g.n[2]; ++k)
        for (int j = 0; j < g.n[1]; ++j)
            for (int i = 0; i < g.n[0]; ++i)
                if ((i == 0 || j == 0 || k == 0 || i == g.n[0] - 1 || j == g.n[1] - 1 || k == g.n[2] - 1) &&
                    !band[g.at(i, j, k)]) {
                    out[g.at(i, j, k)] = 1;
                    front.push_back(g.at(i, j, k));
                }
    spread(g, out, front, -1, [&](std::size_t q) { return !band[q]; });
    front.clear();
    for (std::size_t c = 0; c < g.size(); ++c)
        if (out[c])
            front.push_back(c);
    spread(g, out, front, r, [&](std::size_t q) { return band[q] && !skin[q]; });
    if (underneath) {
        // Open underneath: what of the outside meets the surface (sealed; not the outside's own side
        // of the seal) looking every way level and every way up (17 ways, the cells' sides and corners) is filled.
        std::vector<std::uint8_t> all(g.size(), 1), hit(g.size(), 0);
        for (int dz = 0; dz <= 1; ++dz)
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx) {
                    if (dz == 0 && dx == 0 && dy == 0)
                        continue;
                    // hit: the band here, or further along that way (each cell after the one beyond it).
                    for (int kk = 0; kk < g.n[2]; ++kk) {
                        const int k = dz > 0 ? g.n[2] - 1 - kk : kk;
                        for (int jj = 0; jj < g.n[1]; ++jj) {
                            const int j = dy > 0 ? g.n[1] - 1 - jj : jj;
                            for (int ii = 0; ii < g.n[0]; ++ii) {
                                const int i = dx > 0 ? g.n[0] - 1 - ii : ii;
                                const std::size_t c = g.at(i, j, k);
                                const int a = i + dx, b2 = j + dy, e = k + dz;
                                const bool beyond = a >= 0 && b2 >= 0 && e >= 0 && a < g.n[0] && b2 < g.n[1] && e < g.n[2] &&
                                                    hit[g.at(a, b2, e)];
                                hit[c] = !out[c] || beyond ? 1 : 0;  // (the surface, the seals and inside)
                                all[c] &= beyond ? 1 : 0;  // (from the next cell on: not itself)
                            }
                        }
                    }
                }
        for (std::size_t c = 0; c < g.size(); ++c)
            if (out[c] && all[c])
                out[c] = 0;
    }
    std::size_t inside = 0;
    for (std::size_t c = 0; c < g.size(); ++c)
        inside += out[c] ? 0 : 1;
    if (inside == 0)
        throw std::invalid_argument("There's nothing inside the surface to fill.");

    // The filling shaped by the distance to the surface's triangles (in the cells they cross),
    // inside where it's filled. A solid keeps its own surface, the filling just inside it, only
    // its outside counted (triangles facing the outside: so it's right up against any inner walls,
    // no gap left). An open surface is made again from it.
    const bool keep = closed && !meshkernel::isEmpty(*closed);
    std::vector<char> counted(tris.size() / 3, 1);
    std::vector<Vec3> normals;  // a solid's, facing out (unit)
    if (keep)
        normals.resize(counted.size(), Vec3{0, 0, 0});
    if (keep)
        for (std::size_t t = 0; t < counted.size(); ++t) {
            const Vec3 &a = pts[tris[3 * t]], &b2 = pts[tris[3 * t + 1]], &c = pts[tris[3 * t + 2]];
            const Vec3 u = sub(b2, a), v = sub(c, a);
            Vec3 n{u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]};
            const double l = std::sqrt(dot(n, n));
            if (!(l > 0)) {
                counted[t] = 0;
                continue;
            }
            normals[t] = {n[0] / l, n[1] / l, n[2] / l};
            // Facing the outside: the first cell clear of the surface that way is outside.
            counted[t] = 0;
            for (int step = 1; step <= 6; ++step) {
                const Vec3 probe{(a[0] + b2[0] + c[0]) / 3 + n[0] / l * h * step, (a[1] + b2[1] + c[1]) / 3 + n[1] / l * h * step,
                                 (a[2] + b2[2] + c[2]) / 3 + n[2] / l * h * step};
                int pi, pj, pk;
                if (!g.cell(probe, pi, pj, pk)) {
                    counted[t] = 1;
                    break;
                }
                if (skin[g.at(pi, pj, pk)])
                    continue;
                counted[t] = out[g.at(pi, pj, pk)] ? 1 : 0;
                break;
            }
        }
    std::vector<std::uint32_t> start(g.size() + 1, 0);
    std::vector<std::array<int, 6>> spans(tris.size() / 3);
    for (std::size_t t = 0; t < spans.size(); ++t) {
        int lo[3] = {g.n[0], g.n[1], g.n[2]}, hi[3] = {-1, -1, -1};
        if (!counted[t]) {
            spans[t] = {0, 0, 0, -1, -1, -1};
            continue;
        }
        for (int v = 0; v < 3; ++v)
            for (int a = 0; a < 3; ++a) {
                const int c = int(std::floor((pts[tris[3 * t + std::size_t(v)]][std::size_t(a)] - g.o[std::size_t(a)]) / h));
                lo[a] = std::min(lo[a], std::max(0, c));
                hi[a] = std::max(hi[a], std::min(g.n[a] - 1, c));
            }
        spans[t] = {lo[0], lo[1], lo[2], hi[0], hi[1], hi[2]};
        for (int k = lo[2]; k <= hi[2]; ++k)
            for (int j = lo[1]; j <= hi[1]; ++j)
                for (int i = lo[0]; i <= hi[0]; ++i)
                    ++start[g.at(i, j, k) + 1];
    }
    for (std::size_t c = 0; c < g.size(); ++c)
        start[c + 1] += start[c];
    std::vector<std::uint32_t> list(start.back());
    std::vector<std::uint32_t> fillAt(start.begin(), start.end() - 1);
    for (std::size_t t = 0; t < spans.size(); ++t) {
        const auto& s = spans[t];
        for (int k = s[2]; k <= s[5]; ++k)
            for (int j = s[1]; j <= s[4]; ++j)
                for (int i = s[0]; i <= s[3]; ++i)
                    list[fillAt[g.at(i, j, k)]++] = std::uint32_t(t);
    }
    const double far = 1.5 * h;
    const auto field = [&](const Vec3& p) {
        int i, j, k;
        if (!g.cell(p, i, j, k))
            return -far;
        double sign = out[g.at(i, j, k)] ? -1.0 : 1.0;
        double d = far;
        Vec3 nearest = p, facing{0, 0, 0};
        for (int c = k - 1; c <= k + 1; ++c)
            for (int bj = j - 1; bj <= j + 1; ++bj)
                for (int a = i - 1; a <= i + 1; ++a) {
                    if (a < 0 || bj < 0 || c < 0 || a >= g.n[0] || bj >= g.n[1] || c >= g.n[2])
                        continue;
                    const std::size_t q = g.at(a, bj, c);
                    for (std::uint32_t x = start[q]; x < start[q + 1]; ++x) {
                        const std::uint32_t t = list[x];
                        Vec3 q;
                        const double e = toTriangle(p, pts[tris[3 * t]], pts[tris[3 * t + 1]], pts[tris[3 * t + 2]], &q);
                        if (e < d - 1e-9) {
                            d = e;
                            nearest = q;
                            facing = normals.empty() ? Vec3{0, 0, 0} : normals[t];
                        } else if (e <= d + 1e-9 && !normals.empty()) {
                            // (At a corner or edge, all the triangles there: their way out together.)
                            for (int c2 = 0; c2 < 3; ++c2)
                                facing[std::size_t(c2)] += normals[t][std::size_t(c2)];
                        }
                    }
                }
        // In a cell the surface goes through, which side of it: as the cell a cell on from the
        // nearest point, away from it, is.
        if (!normals.empty() && d < far) {
            // A solid's: by which way its triangles face.
            const double side = dot(sub(p, nearest), facing);
            if (std::abs(side) > 1e-12)
                sign = side > 0 ? -1.0 : 1.0;
        } else if (skin[g.at(i, j, k)] && d > 1e-9 && d < far) {
            const Vec3 away{p[0] + (p[0] - nearest[0]) / d * h, p[1] + (p[1] - nearest[1]) / d * h,
                            p[2] + (p[2] - nearest[2]) / d * h};
            int a, b2, e;
            if (g.cell(away, a, b2, e) && !skin[g.at(a, b2, e)])
                sign = out[g.at(a, b2, e)] ? -1.0 : 1.0;
        }
        return sign * d;
    };
    if (keep) {
        // (A little in from its surface, so the filling doesn't show through it anywhere.)
        const MeshSolid filler = meshkernel::levelSet(field, g.box(), h, 0.3 * h);
        if (meshkernel::isEmpty(filler))
            return *closed;
        // Crumbs of filling on their own (in a crease, outside the shape) aren't kept: only what's
        // joined to the shape itself.
        const MeshSolid joined = meshkernel::merged({*closed, filler});
        const std::vector<MeshSolid> bits = meshkernel::pieces(joined);
        if (bits.size() <= meshkernel::pieces(*closed).size())
            return joined;
        std::vector<MeshSolid> kept;
        const double whole = meshkernel::volume(joined);
        for (const MeshSolid& b2 : bits)
            if (meshkernel::volume(b2) > 0.05 * whole || meshkernel::volume(meshkernel::intersected({b2, *closed})) > 1e-9)
                kept.push_back(b2);
        return kept.size() == bits.size() ? joined : meshkernel::together(kept);
    }
    const MeshSolid made = meshkernel::levelSet(field, g.box(), h, 0.0);
    if (meshkernel::isEmpty(made))
        throw std::invalid_argument("There's nothing inside the surface to fill.");
    return made;
}

MeshSolid nearestTo(const Mesh& surface, const std::function<bool(const Vec3&)>& chosen, double depth, double edge)
{
    std::vector<Vec3> pts(surface.vertexCount());
    for (std::size_t v = 0; v < pts.size(); ++v)
        pts[v] = {surface.positions[3 * v], surface.positions[3 * v + 1], surface.positions[3 * v + 2]};
    // Where the chosen part is, and round it.
    Bounds around;
    std::vector<std::pair<Vec3, bool>> samples;
    sampleTriangles(pts, surface.indices, edge / 2, [&](const Vec3& p) {
        const bool c = chosen(p);
        samples.push_back({p, c});
        if (c)
            around.expand(float(p[0]), float(p[1]), float(p[2]));
    });
    if (!around.valid)
        return meshkernel::fromTriangles({}, {});
    const double h = std::max(edge, double(around.radius()) * 2 / 250);
    const int pad = int(std::ceil(depth / h)) + 2;
    const Grid g = gridRound(around, h, pad);
    if (g.size() > 40'000'000u)
        throw std::invalid_argument("The painted part is too big to work with: paint less, or make it coarser.");
    // Each cell takes the side of the surface nearest it (the chosen part, or the rest), out to depth.
    std::vector<std::int32_t> votes(g.size(), 0);  // + chosen, - the rest
    std::vector<std::uint8_t> seen(g.size(), 0);
    for (const auto& [p, c] : samples) {
        int i, j, k;
        if (g.cell(p, i, j, k))
            votes[g.at(i, j, k)] += c ? 1 : -1;
    }
    std::vector<std::uint8_t> side(g.size(), 0);  // 1 chosen, 2 the rest
    std::deque<std::size_t> front;
    for (std::size_t c = 0; c < g.size(); ++c)
        if (votes[c] != 0) {
            side[c] = votes[c] > 0 ? 1 : 2;
            seen[c] = 1;
            front.push_back(c);
        }
    const int steps = int(std::ceil(depth / h));
    for (int s = 0; s < steps && !front.empty(); ++s) {
        std::deque<std::size_t> next;
        for (std::size_t c : front) {
            const int i = int(c % std::size_t(g.n[0])), j = int((c / std::size_t(g.n[0])) % std::size_t(g.n[1])),
                      k = int(c / (std::size_t(g.n[0]) * std::size_t(g.n[1])));
            for (const auto& d : kSix) {
                const int a = i + d[0], b = j + d[1], e = k + d[2];
                if (a < 0 || b < 0 || e < 0 || a >= g.n[0] || b >= g.n[1] || e >= g.n[2])
                    continue;
                const std::size_t q = g.at(a, b, e);
                if (seen[q])
                    continue;
                seen[q] = 1;
                side[q] = side[c];
                next.push_back(q);
            }
        }
        front.swap(next);
    }
    std::vector<std::uint8_t> in(g.size(), 0);
    for (std::size_t c = 0; c < g.size(); ++c)
        in[c] = side[c] == 1 ? 1 : 0;
    return blob(g, in);
}

}  // namespace forge::solidify
