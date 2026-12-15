// SPDX-License-Identifier: GPL-3.0-or-later
#include "forge/core/ColourPicture.h"

#include "forge/core/MeshKernel.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <numeric>
#include <sstream>
#include <stdexcept>
#include <unordered_map>

namespace forge::colourpicture {

namespace {

using Vec = std::array<double, 3>;

double toLinear(double s) { return s <= 0.04045 ? s / 12.92 : std::pow((s + 0.055) / 1.055, 2.4); }
double toSrgb(double l)
{
    l = std::clamp(l, 0.0, 1.0);
    return l <= 0.0031308 ? 12.92 * l : 1.055 * std::pow(l, 1.0 / 2.4) - 0.055;
}
double luminance(const Vec& c) { return 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2]; }

// CIE Lab (D65) of linear light.
Vec lab(const Vec& light)
{
    Vec c;
    for (int i = 0; i < 3; ++i)
        c[i] = std::clamp(light[i], 0.0, 1.0);
    const double x = (0.4124564 * c[0] + 0.3575761 * c[1] + 0.1804375 * c[2]) / 0.95047;
    const double y = luminance(c);
    const double z = (0.0193339 * c[0] + 0.1191920 * c[1] + 0.9503041 * c[2]) / 1.08883;
    const auto f = [](double t) { return t > 0.008856 ? std::cbrt(t) : 7.787 * t + 16.0 / 116.0; };
    return {116.0 * f(y) - 16.0, 500.0 * (f(x) - f(y)), 200.0 * (f(y) - f(z))};
}

struct Image {
    int w = 0, h = 0;
    std::vector<Vec> px;  // linear light
    const Vec& at(int x, int y) const { return px[std::size_t(y) * std::size_t(w) + std::size_t(x)]; }
};

// The picture at w x h: averaged where it's being shrunk, blended where it's being enlarged.
Image resampled(const Pixels& in, int w, int h)
{
    std::array<double, 256> linear;
    for (int i = 0; i < 256; ++i)
        linear[std::size_t(i)] = toLinear(i / 255.0);
    // For each output place along one side: which input places, and how much of each.
    const auto weights = [](int from, int to) {
        std::vector<std::vector<std::pair<int, double>>> out(static_cast<std::size_t>(to));
        const double step = double(from) / to;
        for (int i = 0; i < to; ++i) {
            auto& list = out[std::size_t(i)];
            if (step >= 1.0) {
                const double a = i * step, b = (i + 1) * step;
                for (int p = int(a); p < from && p < b; ++p)
                    if (const double share = std::min(b, p + 1.0) - std::max(a, double(p)); share > 1e-9)
                        list.emplace_back(p, share / step);
            } else {
                const double c = std::clamp((i + 0.5) * step - 0.5, 0.0, from - 1.0);
                const int p = std::min(int(c), from - 1), q = std::min(p + 1, from - 1);
                list.emplace_back(p, 1.0 - (c - p));
                list.emplace_back(q, c - p);
            }
        }
        return out;
    };
    const auto across = weights(in.width, w), down = weights(in.height, h);
    std::vector<Vec> rows(std::size_t(w) * std::size_t(in.height), Vec{0, 0, 0});
    for (int y = 0; y < in.height; ++y)
        for (int x = 0; x < w; ++x) {
            Vec& o = rows[std::size_t(y) * std::size_t(w) + std::size_t(x)];
            for (const auto& [p, s] : across[std::size_t(x)])
                for (std::size_t c = 0; c < 3; ++c)
                    o[c] += s * linear[in.rgb[(std::size_t(y) * std::size_t(in.width) + std::size_t(p)) * 3 + c]];
        }
    Image out{w, h, std::vector<Vec>(std::size_t(w) * std::size_t(h), Vec{0, 0, 0})};
    for (int y = 0; y < h; ++y)
        for (const auto& [p, s] : down[std::size_t(y)])
            for (int x = 0; x < w; ++x)
                for (std::size_t c = 0; c < 3; ++c)
                    out.px[std::size_t(y) * std::size_t(w) + std::size_t(x)][c] +=
                        s * rows[std::size_t(p) * std::size_t(w) + std::size_t(x)][c];
    return out;
}

void checkPixels(const Pixels& p)
{
    if (p.width < 1 || p.height < 1 || p.rgb.size() != std::size_t(p.width) * std::size_t(p.height) * 3)
        throw std::invalid_argument("There's no picture to work from.");
}

// Cells across and down for a picture, without the frame.
std::pair<int, int> cellsFor(const Pixels& picture, const Settings& s)
{
    const int w = std::max(2, int(std::lround(s.width / s.cell)));
    const int h = std::max(2, int(std::lround(double(w) * picture.height / picture.width)));
    if (double(w) * h > 1.2e6)
        throw std::invalid_argument("That's too much detail: make the picture smaller or the detail coarser.");
    return {w, h};
}

// The picture as it should look, brightness, contrast and colour adjusted.
Image wanted(const Pixels& picture, const Settings& s, int w, int h)
{
    Image out = resampled(picture, w, h);
    const double contrast = s.contrast >= 0 ? 1.0 + 2.0 * s.contrast : 1.0 + s.contrast;
    const double colour = s.saturation >= 0 ? 1.0 + 1.5 * s.saturation : 1.0 + s.saturation;
    if (s.brightness != 0 || s.contrast != 0 || s.saturation != 0)
        for (Vec& p : out.px) {
            for (double& c : p)
                c = std::clamp((toSrgb(c) - 0.5) * contrast + 0.5 + 0.5 * s.brightness, 0.0, 1.0);
            const double grey = luminance(p);
            for (double& c : p)
                c = toLinear(std::clamp(grey + (c - grey) * colour, 0.0, 1.0));
        }
    return out;
}

// Smoothed by about `radius` cells (three box blurs: close to a Gaussian).
void blur(std::vector<double>& v, int w, int h, double radius)
{
    const int r = int(std::lround(radius));
    if (r < 1)
        return;
    std::vector<double> t(v.size());
    const auto pass = [&](int n, int lines, int along, int between) {
        for (int l = 0; l < lines; ++l) {
            const auto at = [&](int i) {
                return std::size_t(l) * std::size_t(between) + std::size_t(std::clamp(i, 0, n - 1)) * std::size_t(along);
            };
            double sum = 0;
            for (int i = -r; i <= r; ++i)
                sum += v[at(i)];
            for (int i = 0; i < n; ++i) {
                t[at(i)] = sum / (2 * r + 1);
                sum += v[at(i + r + 1)] - v[at(i - r)];
            }
        }
        v.swap(t);
    };
    for (int i = 0; i < 3; ++i) {
        pass(w, h, 1, w);
        pass(h, w, w, 1);
    }
}

// The subject's shape, 0 (lowest) to 1 (highest), per cell.
std::vector<double> shapeHeights(const Image& picture, const Pixels& shape, const Settings& s)
{
    std::vector<double> v(picture.px.size());
    const bool own = s.shapeFrom == ShapeFrom::Picture;
    const Image from = own ? resampled(shape, picture.w, picture.h) : picture;
    for (std::size_t i = 0; i < v.size(); ++i)
        v[i] = toSrgb(luminance(from.px[i])) * (s.shapeFrom == ShapeFrom::Dark ? -1.0 : 1.0);
    blur(v, picture.w, picture.h, s.smoothing / s.cell);
    // Its 1st and 99th hundredths set the range, so one speck doesn't flatten the rest.
    std::vector<double> sorted = v;
    std::sort(sorted.begin(), sorted.end());
    const double lo = sorted[sorted.size() / 100], hi = sorted[sorted.size() - 1 - sorted.size() / 100];
    for (double& x : v)
        x = hi - lo > 1e-6 ? std::clamp((x - lo) / (hi - lo), 0.0, 1.0) : 0.0;
    return v;
}

// Finds the colour layers (and the white) that come closest to a colour.
class Matcher {
public:
    Matcher(const Filaments& f, const Settings& s) : m_n(s.colourLayers + 1), m_settings(s)
    {
        m_whites = std::max(1, int(std::lround((whiteTop(s) - s.thinnest) / s.layer)) + 1);
        for (int w = 0; w < m_whites; ++w)
            m_white.push_back(f.white.through(s.thinnest + w * s.layer));
        const Vec fill = f.white.through(s.layer);
        std::array<Vec, 3> per;  // a colour layer in place of the white that would be there
        for (std::size_t c = 0; c < 3; ++c) {
            per[c] = f.colours[c].through(s.layer);
            for (std::size_t i = 0; i < 3; ++i)
                per[c][i] /= fill[i];
        }
        for (int a = 0; a < m_n; ++a)
            for (int b = 0; b < m_n; ++b)
                for (int c = 0; c < m_n; ++c) {
                    Vec t;
                    for (std::size_t i = 0; i < 3; ++i)
                        t[i] = std::pow(per[0][i], a) * std::pow(per[1][i], b) * std::pow(per[2][i], c);
                    m_colours.push_back(t);
                }
        setLamp(1.0 / luminance(m_white[0]));
    }

    static double whiteTop(const Settings& s)
    {
        return s.shape > 0 ? std::max(s.thickest, s.thinnest + s.shapeHeight) : s.thickest;
    }

    // The light's brightness behind the (colourless) colour layers.
    void setLamp(double lamp)
    {
        m_lamp = lamp;
        m_known.clear();
        const std::size_t n = m_colours.size() * m_white.size();
        m_l.resize(n);
        m_a.resize(n);
        m_b.resize(n);
        for (std::size_t w = 0; w < m_white.size(); ++w)
            for (std::size_t c = 0; c < m_colours.size(); ++c) {
                const Vec v = lab(light(int(c), int(w)));
                const std::size_t i = w * m_colours.size() + c;
                m_l[i] = float(v[0]);
                m_a[i] = float(v[1]);
                m_b[i] = float(v[2]);
            }
    }
    double lamp() const { return m_lamp; }

    Vec light(int colours, int white) const
    {
        Vec v;
        for (std::size_t i = 0; i < 3; ++i)
            v[i] = m_colours[std::size_t(colours)][i] * m_white[std::size_t(white)][i] * m_lamp;
        return v;
    }
    const Vec& colour(int index) const { return m_colours[std::size_t(index)]; }
    int whiteIndex(double mm) const
    {
        return std::clamp(int(std::lround((mm - m_settings.thinnest) / m_settings.layer)), 0, m_whites - 1);
    }
    double whiteMm(int index) const { return m_settings.thinnest + index * m_settings.layer; }
    // How many layers of each colour an index stands for, and back.
    std::array<int, 3> counts(int index) const { return {index / (m_n * m_n), index / m_n % m_n, index % m_n}; }
    int index(const std::array<int, 3>& n) const { return (n[0] * m_n + n[1]) * m_n + n[2]; }

    struct Best {
        int colours = 0, white = 0;
    };
    // The closest there is; white < 0: any thickness of white, else just that one. Nearly
    // the same colours give the same answer (and are only worked out once).
    Best nearest(const Vec& light, int white = -1)
    {
        std::uint32_t key = 0;
        Vec middle;
        for (std::size_t i = 0; i < 3; ++i) {
            const int q = int(std::lround(toSrgb(light[i]) * 63.0));
            key = key * 64 + std::uint32_t(q);
            middle[i] = toLinear(q / 63.0);
        }
        const std::uint64_t id = std::uint64_t(key) | (std::uint64_t(white + 1) << 32);
        if (const auto it = m_known.find(id); it != m_known.end())
            return it->second;
        const Vec t = lab(middle);
        const std::size_t many = m_colours.size();
        const std::size_t from = white < 0 ? 0 : std::size_t(white) * many;
        const std::size_t to = white < 0 ? m_l.size() : from + many;
        const float L = float(t[0]), A = float(t[1]), B = float(t[2]);
        float best = std::numeric_limits<float>::max();
        std::size_t at = from;
        for (std::size_t i = from; i < to; ++i) {
            const float l = m_l[i] - L, a = m_a[i] - A, b = m_b[i] - B;
            const float d = l * l + a * a + b * b;
            if (d < best) {
                best = d;
                at = i;
            }
        }
        const Best out{int(at % many), int(at / many)};
        m_known.emplace(id, out);
        return out;
    }

private:
    int m_n, m_whites = 1;
    Settings m_settings;
    double m_lamp = 1.0;
    std::vector<Vec> m_white, m_colours;
    std::vector<float> m_l, m_a, m_b;
    std::unordered_map<std::uint64_t, Best> m_known;
};

// Single odd cells taken out (too small to print): the middle value of each 3 x 3.
void despeckle(std::vector<std::uint8_t>& v, int w, int h)
{
    const std::vector<std::uint8_t> in = v;
    std::array<std::uint8_t, 9> near{};
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            std::size_t n = 0;
            for (int j = -1; j <= 1; ++j)
                for (int i = -1; i <= 1; ++i)
                    near[n++] = in[std::size_t(std::clamp(y + j, 0, h - 1)) * std::size_t(w) +
                                   std::size_t(std::clamp(x + i, 0, w - 1))];
            std::nth_element(near.begin(), near.begin() + 4, near.end());
            v[std::size_t(y) * std::size_t(w) + std::size_t(x)] = near[4];
        }
}

// The light coming through one cell of a plan.
Vec lightAt(const Plan& p, const Filaments& f, std::size_t cell)
{
    const double layer = p.settings.layer;
    Vec v{p.lamp, p.lamp, p.lamp};
    const Vec white = f.white.through(p.white[cell]), fill = f.white.through(layer);
    for (std::size_t i = 0; i < 3; ++i)
        v[i] *= white[i];
    for (std::size_t c = 0; c < 3; ++c) {
        const Vec per = f.colours[c].through(layer);
        for (std::size_t i = 0; i < 3; ++i)
            v[i] *= std::pow(per[i] / fill[i], p.layers[c][cell]);
    }
    return v;
}

// The height of the top at each corner of the cells: the average of the cells round it.
std::vector<float> cornerHeights(const Plan& p)
{
    const int nx = p.columns, ny = p.rows;
    std::vector<float> out(std::size_t(nx + 1) * std::size_t(ny + 1));
    for (int y = 0; y <= ny; ++y)
        for (int x = 0; x <= nx; ++x) {
            double sum = 0;
            int n = 0;
            for (int j = y - 1; j <= y; ++j)
                for (int i = x - 1; i <= x; ++i)
                    if (i >= 0 && j >= 0 && i < nx && j < ny) {
                        sum += p.white[std::size_t(j) * std::size_t(nx) + std::size_t(i)];
                        ++n;
                    }
            out[std::size_t(y) * std::size_t(nx + 1) + std::size_t(x)] = float(p.coloursTo() + sum / n);
        }
    return out;
}

// One part's closed surface, from which boxes of the grid it fills. `planes` are the
// grid's heights; the top plane's heights vary (`top`, per corner).
template <class Solid>
void blocks(const Plan& p, const std::vector<double>& planes, const std::vector<float>& top, const Solid& solid,
            std::vector<float>& positions, std::vector<std::uint32_t>& indices)
{
    const int nx = p.columns, ny = p.rows, nz = int(planes.size()) - 1;
    const double cell = p.settings.cell, x0 = -p.width() / 2, y0 = p.height() / 2;
    const auto filled = [&](int x, int y, int z) {
        return x >= 0 && y >= 0 && z >= 0 && x < nx && y < ny && z < nz && solid(x, y, z);
    };
    // Where boxes only touch along an edge or at a corner, each side gets a point of its
    // own there, so the surface stays a clean one: a point is shared only by boxes joined
    // face to face round it. shared[mask][box] is which of them a box belongs to.
    static const auto shared = [] {
        std::array<std::array<std::uint8_t, 8>, 256> t{};
        for (unsigned mask = 0; mask < 256; ++mask) {
            std::array<std::uint8_t, 8> g{};
            for (std::uint8_t i = 0; i < 8; ++i)
                g[i] = i;
            for (int pass = 0; pass < 8; ++pass)
                for (unsigned i = 0; i < 8; ++i)
                    for (unsigned bit = 1; bit < 8; bit <<= 1)
                        if ((mask >> i & 1) && (mask >> (i ^ bit) & 1))
                            g[i] = g[i ^ bit] = std::min(g[i], g[i ^ bit]);
            t[mask] = g;
        }
        return t;
    }();
    std::unordered_map<std::uint64_t, std::uint32_t> known;
    // The point at grid corner (x, y, z), for the box (bx, by, bz) next to it.
    const auto point = [&](int x, int y, int z, int bx, int by, int bz) {
        unsigned mask = 0;
        for (unsigned i = 0; i < 8; ++i)
            if (filled(x - 1 + int(i & 1), y - 1 + int(i >> 1 & 1), z - 1 + int(i >> 2 & 1)))
                mask |= 1u << i;
        const unsigned box = unsigned(bx - x + 1) | unsigned(by - y + 1) << 1 | unsigned(bz - z + 1) << 2;
        const std::uint64_t corner = (std::uint64_t(z) * std::uint64_t(ny + 1) + std::uint64_t(y)) *
                                         std::uint64_t(nx + 1) + std::uint64_t(x);
        const auto [it, isNew] =
            known.try_emplace(corner * 8 + shared[mask][box], std::uint32_t(positions.size() / 3));
        if (isNew) {
            positions.push_back(float(x0 + x * cell));
            positions.push_back(float(y0 - y * cell));
            positions.push_back(z == nz ? top[std::size_t(y) * std::size_t(nx + 1) + std::size_t(x)]
                                        : float(planes[std::size_t(z)]));
        }
        return it->second;
    };
    for (int z = 0; z < nz; ++z)
        for (int y = 0; y < ny; ++y)
            for (int x = 0; x < nx; ++x) {
                if (!filled(x, y, z))
                    continue;
                // Corners anticlockwise seen from outside (the grid's y runs down the page).
                const auto face = [&](const std::array<std::array<int, 3>, 4>& c) {
                    std::array<std::uint32_t, 4> v;
                    for (std::size_t i = 0; i < 4; ++i)
                        v[i] = point(x + c[i][0], y + c[i][1], z + c[i][2], x, y, z);
                    indices.insert(indices.end(), {v[0], v[1], v[2], v[0], v[2], v[3]});
                };
                if (!filled(x, y, z + 1))
                    face({{{0, 1, 1}, {1, 1, 1}, {1, 0, 1}, {0, 0, 1}}});
                if (!filled(x, y, z - 1))
                    face({{{0, 1, 0}, {0, 0, 0}, {1, 0, 0}, {1, 1, 0}}});
                if (!filled(x - 1, y, z))
                    face({{{0, 0, 0}, {0, 1, 0}, {0, 1, 1}, {0, 0, 1}}});
                if (!filled(x + 1, y, z))
                    face({{{1, 1, 0}, {1, 0, 0}, {1, 0, 1}, {1, 1, 1}}});
                if (!filled(x, y - 1, z))
                    face({{{1, 0, 0}, {0, 0, 0}, {0, 0, 1}, {1, 0, 1}}});
                if (!filled(x, y + 1, z))
                    face({{{0, 1, 0}, {1, 1, 0}, {1, 1, 1}, {0, 1, 1}}});
            }
}

std::string xml(const std::string& text)
{
    std::string out;
    for (char c : text) {
        switch (c) {
        case '&': out += "&amp;"; break;
        case '<': out += "&lt;"; break;
        case '>': out += "&gt;"; break;
        case '"': out += "&quot;"; break;
        default: out += static_cast<unsigned char>(c) < 0x20 ? ' ' : c;
        }
    }
    return out;
}

std::string number(double v, const char* format = "%.5g")
{
    char text[40];
    std::snprintf(text, sizeof text, format, v);
    for (char* c = text; *c; ++c)
        if (*c == ',')
            *c = '.';  // whatever the PC's decimal sign is
    return text;
}

}  // namespace

Pixels fromRgba(int width, int height, const std::vector<std::uint8_t>& rgba)
{
    const std::size_t n = width > 0 && height > 0 ? std::size_t(width) * std::size_t(height) : 0;
    if (n == 0 || rgba.size() != n * 4)
        throw std::invalid_argument("There's no picture to work from.");
    Pixels out{width, height, std::vector<std::uint8_t>(n * 3)};
    for (std::size_t i = 0; i < n; ++i) {
        const int a = rgba[i * 4 + 3];
        for (std::size_t c = 0; c < 3; ++c)
            out.rgb[i * 3 + c] = std::uint8_t((rgba[i * 4 + c] * a + 255 * (255 - a) + 127) / 255);
    }
    return out;
}

std::array<double, 3> Filament::through(double mm) const
{
    std::array<double, 3> out;
    for (std::size_t i = 0; i < 3; ++i)
        out[i] = std::pow(std::clamp(passes[i], 1e-4, 1.0), strength * mm / kSample);
    return out;
}

Filaments cmyWhite()
{
    Filaments f;
    f.white = {"White", 0xFFFFFF, {0.62, 0.62, 0.62}, 1.0};
    f.colours[0] = {"Cyan", 0x00A3D9, {0.08, 0.75, 0.88}, 1.0};
    f.colours[1] = {"Magenta", 0xD9127D, {0.88, 0.10, 0.60}, 1.0};
    f.colours[2] = {"Yellow", 0xFFDE00, {0.96, 0.86, 0.08}, 1.0};
    return f;
}

void check(const Settings& s)
{
    const auto need = [](bool ok, const char* why) {
        if (!ok)
            throw std::invalid_argument(why);
    };
    need(s.width >= 10 && s.width <= 1000, "The picture's width needs to be 10 to 1000 mm.");
    need(s.cell >= 0.1 && s.cell <= 5, "The detail needs to be 0.1 to 5 mm.");
    need(s.layer >= 0.03 && s.layer <= 0.4, "The layer height needs to be 0.03 to 0.4 mm.");
    need(s.firstLayer >= 0.03 && s.firstLayer <= 0.6, "The first layer needs to be 0.03 to 0.6 mm.");
    need(s.colourLayers >= 1 && s.colourLayers <= 12, "Each colour needs 1 to 12 layers.");
    need(s.thinnest >= s.layer - 1e-9, "The thinnest white needs to be at least one layer.");
    need(s.thickest >= s.thinnest + s.layer && s.thickest <= 10,
         "The thickest white needs to be at least a layer more than the thinnest, and 10 mm at most.");
    need(s.shape >= 0 && s.shape <= 1, "The relief's setting needs to be 0 to 1.");
    need(s.shapeHeight >= 0 && s.shapeHeight <= 10, "The shape's height needs to be 0 to 10 mm.");
    need(s.smoothing >= 0 && s.smoothing <= 50, "The smoothing needs to be 0 to 50 mm.");
    need(s.frame >= 0 && s.frame <= 50, "The frame needs to be 0 to 50 mm wide.");
}

double Plan::thickness() const
{
    return coloursTo() + (white.empty() ? 0.0 : double(*std::max_element(white.begin(), white.end())));
}

Plan plan(const Pixels& picture, const Pixels& shape, const Filaments& filaments, const Settings& s)
{
    check(s);
    checkPixels(picture);
    if (s.shape > 0 && s.shapeFrom == ShapeFrom::Picture)
        checkPixels(shape);
    const auto [w, h] = cellsFor(picture, s);
    const Image want = wanted(picture, s, w, h);
    const std::size_t n = want.px.size();

    Matcher match(filaments, s);
    std::array<std::vector<std::uint8_t>, 3> layers;
    for (auto& l : layers)
        l.resize(n);
    std::vector<double> white(n);

    // By brightness: the colours and the white chosen together, then the white set to get
    // each cell's brightness exactly right.
    const double perMm = std::log(luminance(filaments.white.through(1.0)));
    for (std::size_t i = 0; i < n; ++i) {
        const auto c = match.counts(match.nearest(want.px[i], -1).colours);
        for (std::size_t k = 0; k < 3; ++k)
            layers[k][i] = std::uint8_t(c[k]);
    }
    for (auto& l : layers)
        despeckle(l, w, h);
    for (std::size_t i = 0; i < n; ++i) {
        const Vec& c = match.colour(match.index({layers[0][i], layers[1][i], layers[2][i]}));
        const double bright = std::max(luminance(want.px[i]), 1e-5) / (luminance(c) * match.lamp());
        white[i] = std::clamp(std::log(bright) / perMm, s.thinnest, s.thickest);
    }

    if (s.shape > 0) {
        // Some or all of the relief follows the subject instead: the white is settled
        // first, and the colours make up for it being too thick or thin as best they can.
        const std::vector<double> high = shapeHeights(want, shape, s);
        for (std::size_t i = 0; i < n; ++i)
            white[i] = (1 - s.shape) * white[i] + s.shape * (s.thinnest + high[i] * s.shapeHeight);
        // Raised places are darker, so the light has to be brighter than behind a plain
        // lithophane; how much is found by trying.
        const double lo = *std::min_element(white.begin(), white.end());
        const double hi = *std::max_element(white.begin(), white.end());
        const std::size_t step = std::max<std::size_t>(1, n / 4000);
        double bestLamp = match.lamp(), bestOff = std::numeric_limits<double>::max();
        for (int t = 0; t <= 6; ++t) {
            match.setLamp(1.0 / luminance(filaments.white.through(lo + (hi - lo) * t / 6.0)));
            double off = 0;
            for (std::size_t i = 0; i < n; i += step) {
                const int at = match.whiteIndex(white[i]);
                const Vec a = lab(match.light(match.nearest(want.px[i], at).colours, at)), b = lab(want.px[i]);
                off += std::sqrt((a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]) +
                                 (a[2] - b[2]) * (a[2] - b[2]));
            }
            if (off < bestOff) {
                bestOff = off;
                bestLamp = match.lamp();
            }
        }
        match.setLamp(bestLamp);
        for (std::size_t i = 0; i < n; ++i) {
            const auto c = match.counts(match.nearest(want.px[i], match.whiteIndex(white[i])).colours);
            for (std::size_t k = 0; k < 3; ++k)
                layers[k][i] = std::uint8_t(c[k]);
        }
        for (auto& l : layers)
            despeckle(l, w, h);
    }

    // Round it goes the frame: white all through, as thick as the relief's thickest.
    Plan out;
    out.settings = s;
    out.lamp = match.lamp();
    out.frameCells = s.frame > 0 ? std::max(1, int(std::lround(s.frame / s.cell))) : 0;
    const int f = out.frameCells;
    out.columns = w + 2 * f;
    out.rows = h + 2 * f;
    const std::size_t all = std::size_t(out.columns) * std::size_t(out.rows);
    out.white.assign(all, float(std::max(*std::max_element(white.begin(), white.end()), s.thinnest + 0.8)));
    for (std::size_t k = 0; k < 3; ++k)
        out.layers[k].assign(all, 0);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const std::size_t from = std::size_t(y) * std::size_t(w) + std::size_t(x);
            const std::size_t to = std::size_t(y + f) * std::size_t(out.columns) + std::size_t(x + f);
            out.white[to] = float(white[from]);
            for (std::size_t k = 0; k < 3; ++k)
                out.layers[k][to] = layers[k][from];
        }
    return out;
}

Pixels lit(const Plan& p, const Filaments& filaments)
{
    Pixels out{p.columns, p.rows, std::vector<std::uint8_t>(p.white.size() * 3)};
    for (std::size_t i = 0; i < p.white.size(); ++i) {
        const Vec v = lightAt(p, filaments, i);
        for (std::size_t c = 0; c < 3; ++c)
            out.rgb[i * 3 + c] = std::uint8_t(std::lround(toSrgb(v[c]) * 255.0));
    }
    return out;
}

double difference(const Plan& p, const Pixels& picture, const Filaments& filaments)
{
    const int f = p.frameCells, w = p.columns - 2 * f, h = p.rows - 2 * f;
    const Image want = wanted(picture, p.settings, w, h);
    double sum = 0;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const Vec a = lab(want.at(x, y));
            const Vec b = lab(lightAt(p, filaments,
                                      std::size_t(y + f) * std::size_t(p.columns) + std::size_t(x + f)));
            sum += std::sqrt((a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]) +
                             (a[2] - b[2]) * (a[2] - b[2]));
        }
    return sum / (double(w) * h);
}

std::vector<Part> parts(const Plan& p, const Filaments& filaments)
{
    const int n = p.settings.colourLayers;
    std::vector<double> planes{0.0};
    for (int k = 0; k <= 3 * n; ++k)
        planes.push_back(p.coloursFrom() + k * p.settings.layer);
    planes.push_back(p.thickness());
    const std::vector<float> top = cornerHeights(p);
    // Which colour fills a box of the grid: 0 white, else 1 + the colour.
    const auto filling = [&p, n](int x, int y, int z) {
        if (z < 1 || z > 3 * n)
            return 0;
        const std::size_t c = std::size_t((z - 1) / n);
        return (z - 1) % n < p.layers[c][std::size_t(y) * std::size_t(p.columns) + std::size_t(x)] ? int(c) + 1 : 0;
    };
    std::vector<Part> out;
    for (int part = 0; part < 4; ++part) {
        std::vector<float> positions;
        std::vector<std::uint32_t> indices;
        blocks(p, planes, top, [&](int x, int y, int z) { return filling(x, y, z) == part; }, positions, indices);
        if (indices.empty())
            continue;
        const Filament& f = part == 0 ? filaments.white : filaments.colours[std::size_t(part - 1)];
        ExportMesh m;
        m.name = f.name;
        m.colour = f.colour;
        // Flat areas in as few triangles as they need.
        const MeshSolid solid =
            meshkernel::simplified(meshkernel::fromTriangles(positions, indices), p.settings.layer / 16);
        meshkernel::triangles(solid, m.positions, m.indices);
        m.openEdges = countOpenEdges(m.indices);
        out.push_back({std::move(m), part + 1});
    }
    return out;
}

Mesh displayMesh(const Plan& p, const Filaments& filaments, bool light)
{
    const int nx = p.columns, ny = p.rows;
    const std::vector<float> top = cornerHeights(p);
    const double cell = p.settings.cell, x0 = -p.width() / 2, y0 = p.height() / 2;
    const auto high = [&](int x, int y) { return top[std::size_t(y) * std::size_t(nx + 1) + std::size_t(x)]; };
    const Pixels glow = light ? lit(p, filaments) : Pixels{};
    Mesh m;
    const auto add = [&](double x, double y, double z, const std::array<double, 3>& normal, const std::uint8_t* rgb) {
        m.positions.insert(m.positions.end(), {float(x), float(y), float(z)});
        m.normals.insert(m.normals.end(), {float(normal[0]), float(normal[1]), float(normal[2])});
        if (light)
            m.paint.insert(m.paint.end(), {rgb[0] / 255.0f, rgb[1] / 255.0f, rgb[2] / 255.0f, 1.0f});
        return std::uint32_t(m.positions.size() / 3 - 1);
    };
    const auto quad = [&m](const std::array<std::uint32_t, 4>& v) {
        m.indices.insert(m.indices.end(), {v[0], v[1], v[2], v[0], v[2], v[3]});
    };
    const std::uint8_t pale[3] = {235, 235, 230};
    for (int y = 0; y < ny; ++y)
        for (int x = 0; x < nx; ++x) {
            const std::uint8_t* rgb =
                light ? &glow.rgb[(std::size_t(y) * std::size_t(nx) + std::size_t(x)) * 3] : pale;
            std::array<std::uint32_t, 4> v;
            const std::array<std::array<int, 2>, 4> at{{{0, 1}, {1, 1}, {1, 0}, {0, 0}}};
            for (std::size_t i = 0; i < 4; ++i) {
                const int cx = x + at[i][0], cy = y + at[i][1];
                const double dx = (high(std::min(cx + 1, nx), cy) - high(std::max(cx - 1, 0), cy)) / (2 * cell);
                const double dy = (high(cx, std::max(cy - 1, 0)) - high(cx, std::min(cy + 1, ny))) / (2 * cell);
                const double l = std::sqrt(dx * dx + dy * dy + 1);
                v[i] = add(x0 + cx * cell, y0 - cy * cell, high(cx, cy), {-dx / l, -dy / l, 1 / l}, rgb);
            }
            quad(v);
        }
    const double x1 = -x0, y1 = -y0;
    const auto side = [&](int ax, int ay, int bx, int by, const std::array<double, 3>& normal) {
        const double pax = x0 + ax * cell, pay = y0 - ay * cell, pbx = x0 + bx * cell, pby = y0 - by * cell;
        quad({add(pax, pay, 0, normal, pale), add(pbx, pby, 0, normal, pale),
              add(pbx, pby, high(bx, by), normal, pale), add(pax, pay, high(ax, ay), normal, pale)});
    };
    for (int x = 0; x < nx; ++x) {
        side(x, ny, x + 1, ny, {0, -1, 0});
        side(x + 1, 0, x, 0, {0, 1, 0});
    }
    for (int y = 0; y < ny; ++y) {
        side(0, y, 0, y + 1, {-1, 0, 0});
        side(nx, y + 1, nx, y, {1, 0, 0});
    }
    quad({add(x0, y1, 0, {0, 0, -1}, pale), add(x0, y0, 0, {0, 0, -1}, pale), add(x1, y0, 0, {0, 0, -1}, pale),
          add(x1, y1, 0, {0, 0, -1}, pale)});
    return m;
}

void write3mf(const std::vector<Part>& parts, const Plan& p, const std::string& name, SlicerFamily slicer,
              const std::filesystem::path& path)
{
    if (parts.empty())
        throw ExportError("There's nothing to export.");
    // Orca and its relatives: an object for each part, and one made of them all. Prusa's
    // would take those for separate objects: all the triangles in one object instead, and
    // which of them are which part beside it.
    const bool prusa = slicer == SlicerFamily::Prusa;
    const std::string whole = std::to_string(prusa ? 1 : parts.size() + 1);
    const std::string materials = std::to_string(parts.size() + 2);
    std::string model = R"(<?xml version="1.0" encoding="UTF-8"?>)"
                        "\n<model unit=\"millimeter\" xml:lang=\"en-US\" "
                        "xmlns=\"http://schemas.microsoft.com/3dmanufacturing/core/2015/02\"";
    if (prusa)
        model += " xmlns:slic3rpe=\"http://schemas.slic3r.org/3mf/2017/06\"";
    model += ">\n <metadata name=\"Application\">Forge3D Lumen</metadata>\n";
    if (prusa)
        model += " <metadata name=\"slic3rpe:Version3mf\">1</metadata>\n";
    model += " <resources>\n";
    const auto vertices = [&model](const ExportMesh& m) {
        for (std::size_t v = 0; v + 2 < m.positions.size(); v += 3)
            model += "     <vertex x=\"" + number(m.positions[v], "%.4f") + "\" y=\"" +
                     number(m.positions[v + 1], "%.4f") + "\" z=\"" + number(m.positions[v + 2], "%.4f") + "\"/>\n";
    };
    const auto triangles = [&model](const ExportMesh& m, std::size_t from, const std::string& extra) {
        for (std::size_t t = 0; t + 2 < m.indices.size(); t += 3)
            model += "     <triangle v1=\"" + std::to_string(from + m.indices[t]) + "\" v2=\"" +
                     std::to_string(from + m.indices[t + 1]) + "\" v3=\"" + std::to_string(from + m.indices[t + 2]) +
                     "\"" + extra + "/>\n";
    };
    const std::string meshStart = "   <mesh>\n    <vertices>\n", meshMiddle = "    </vertices>\n    <triangles>\n",
                      meshEnd = "    </triangles>\n   </mesh>\n  </object>\n";
    if (prusa) {
        model += "  <object id=\"1\" type=\"model\" name=\"" + xml(name) + "\" pid=\"" + materials +
                 "\" pindex=\"0\">\n" + meshStart;
        for (const Part& part : parts)
            vertices(part.mesh);
        model += meshMiddle;
        std::size_t from = 0;
        for (std::size_t i = 0; i < parts.size(); ++i) {
            triangles(parts[i].mesh, from, " pid=\"" + materials + "\" p1=\"" + std::to_string(i) + "\"");
            from += parts[i].mesh.positions.size() / 3;
        }
        model += meshEnd;
    } else {
        for (std::size_t i = 0; i < parts.size(); ++i) {
            model += "  <object id=\"" + std::to_string(i + 1) + "\" type=\"model\" name=\"" +
                     xml(parts[i].mesh.name) + "\" pid=\"" + materials + "\" pindex=\"" + std::to_string(i) +
                     "\">\n" + meshStart;
            vertices(parts[i].mesh);
            model += meshMiddle;
            triangles(parts[i].mesh, 0, {});
            model += meshEnd;
        }
        model += "  <object id=\"" + whole + "\" type=\"model\" name=\"" + xml(name) + "\">\n   <components>\n";
        for (std::size_t i = 0; i < parts.size(); ++i)
            model += "    <component objectid=\"" + std::to_string(i + 1) + "\"/>\n";
        model += "   </components>\n  </object>\n";
    }
    model += "  <basematerials id=\"" + materials + "\">\n";
    for (const Part& part : parts) {
        char hex[10];
        std::snprintf(hex, sizeof hex, "#%06X", unsigned(part.mesh.colour & 0xFFFFFFu));
        model += "   <base name=\"" + xml(part.mesh.name) + "\" displaycolor=\"" + hex + "FF\"/>\n";
    }
    model += "  </basematerials>\n </resources>\n <build>\n  <item objectid=\"" + whole + "\"/>\n </build>\n</model>\n";

    // Which filament each part is printed in, and the settings it can't do without.
    const std::string layer = number(p.settings.layer);
    const std::string kind = prusa ? "type=\"object\" key=" : "key=", partKind = prusa ? "type=\"volume\" key=" : "key=";
    std::string config = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<config>\n <object id=\"" + whole + "\"" +
                         (prusa ? " instances_count=\"1\"" : "") + ">\n" +
                         "  <metadata " + kind + "\"name\" value=\"" + xml(name) + "\"/>\n" +
                         "  <metadata " + kind + "\"extruder\" value=\"1\"/>\n" +
                         "  <metadata " + kind + "\"layer_height\" value=\"" + layer + "\"/>\n" +
                         "  <metadata " + kind + (prusa ? "\"fill_density\"" : "\"sparse_infill_density\"") +
                         " value=\"100%\"/>\n";
    std::size_t first = 0;
    for (std::size_t i = 0; i < parts.size(); ++i) {
        const std::size_t count = parts[i].mesh.triangleCount();
        config += prusa ? "  <volume firstid=\"" + std::to_string(first) + "\" lastid=\"" +
                              std::to_string(first + count - 1) + "\">\n"
                        : "  <part id=\"" + std::to_string(i + 1) + "\" subtype=\"normal_part\">\n";
        config += "   <metadata " + partKind + "\"name\" value=\"" + xml(parts[i].mesh.name) + "\"/>\n";
        if (prusa)
            config += "   <metadata " + partKind + "\"volume_type\" value=\"ModelPart\"/>\n";
        config += "   <metadata " + partKind + "\"extruder\" value=\"" + std::to_string(parts[i].filament) + "\"/>\n";
        config += prusa ? "  </volume>\n" : "  </part>\n";
        first += count;
    }
    config += " </object>\n</config>\n";

    writeZipSafely(path,
                   {{"[Content_Types].xml",
                     R"(<?xml version="1.0" encoding="UTF-8"?>)"
                     R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">)"
                     R"(<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>)"
                     R"(<Default Extension="model" ContentType="application/vnd.ms-package.3dmanufacturing-3dmodel+xml"/>)"
                     R"(<Default Extension="config" ContentType="application/xml"/></Types>)"},
                    {"_rels/.rels",
                     R"(<?xml version="1.0" encoding="UTF-8"?>)"
                     R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">)"
                     R"(<Relationship Target="/3D/3dmodel.model" Id="rel0" Type="http://schemas.microsoft.com/3dmanufacturing/2013/01/3dmodel"/>)"
                     R"(</Relationships>)"},
                    {"3D/3dmodel.model", std::move(model)},
                    {prusa ? "Metadata/Slic3r_PE_model.config" : "Metadata/model_settings.config", std::move(config)}});
}

}  // namespace forge::colourpicture
