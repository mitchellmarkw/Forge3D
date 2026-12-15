// SPDX-License-Identifier: GPL-3.0-or-later
#include "forge/core/LDraw.h"

#include <miniz.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <unordered_map>

namespace forge::ldraw {

namespace {

namespace fs = std::filesystem;

std::string lower(std::string s)
{
    for (char& c : s)
        c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// A name as LDraw writes it ("S\3001s01.DAT") as a key ("s/3001s01.dat").
std::string key(std::string s)
{
    std::replace(s.begin(), s.end(), '\\', '/');
    s = lower(s);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\r' || s.back() == '\t'))
        s.pop_back();
    while (!s.empty() && s.front() == ' ')
        s.erase(s.begin());
    return s;
}

std::string readFile(const fs::path& p)
{
    std::ifstream in(p, std::ios::binary);
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

// ---- The parts library: a folder or a zip, its files by key, and whether each is a part
// (in parts/) or a primitive (in p/).
class Library {
public:
    explicit Library(const fs::path& location)
    {
        if (location.empty())
            return;
        std::error_code ec;
        if (fs::is_directory(location, ec)) {
            m_folder = location;
            indexFolder();
        } else if (fs::is_regular_file(location, ec)) {
            m_zipBytes = readFile(location);
            m_zip = std::make_unique<mz_zip_archive>();
            *m_zip = {};
            if (!mz_zip_reader_init_mem(m_zip.get(), m_zipBytes.data(), m_zipBytes.size(), 0)) {
                m_zip.reset();
                return;
            }
            indexZip();
        }
    }
    ~Library()
    {
        if (m_zip)
            mz_zip_reader_end(m_zip.get());
    }
    Library(const Library&) = delete;
    Library& operator=(const Library&) = delete;

    bool any() const { return !m_files.empty(); }
    bool hasParts() const { return m_parts > 0 && m_primitives > 0; }

    struct Entry {
        std::string where;  // the file's path (folder) or the zip entry's name
        bool part = false;  // in parts/ (not p/: a primitive)
        bool unofficial = false;
    };
    const Entry* find(const std::string& k) const
    {
        const auto it = m_files.find(k);
        return it == m_files.end() ? nullptr : &it->second;
    }
    std::string text(const Entry& e) const
    {
        if (!m_zip)
            return readFile(e.where);
        std::size_t size = 0;
        void* data = mz_zip_reader_extract_file_to_heap(m_zip.get(), e.where.c_str(), &size, 0);
        if (!data)
            return {};
        std::string out(static_cast<const char*>(data), size);
        mz_free(data);
        return out;
    }

private:
    // A file under the library's root ("parts/s/3001s01.dat") by its key ("s/3001s01.dat"):
    // official parts and primitives first, the unofficial ones only where there's none.
    void add(std::string rel, const std::string& where)
    {
        rel = key(rel);
        if (rel.rfind("ldraw/", 0) == 0)
            rel.erase(0, 6);
        bool unofficial = false;
        if (rel.rfind("unofficial/", 0) == 0)
            rel.erase(0, 11), unofficial = true;
        bool part = false;
        if (rel.rfind("parts/", 0) == 0)
            rel.erase(0, 6), part = true, ++m_parts;
        else if (rel.rfind("p/", 0) == 0)
            rel.erase(0, 2), ++m_primitives;
        else if (rel.rfind("models/", 0) == 0)
            rel.erase(0, 7);
        else if (rel == "ldconfig.ldr")
            ;
        else
            return;
        // (a part's subparts, in parts/s/, are pieces of parts, not parts)
        if (part && rel.rfind("s/", 0) == 0)
            part = false;
        auto& slot = m_files[rel];
        if (slot.where.empty() || (slot.unofficial && !unofficial))
            slot = {where, part, unofficial};
    }
    void indexFolder()
    {
        std::error_code ec;
        for (fs::recursive_directory_iterator it(m_folder, fs::directory_options::skip_permission_denied, ec), end;
             it != end; it.increment(ec)) {
            if (ec)
                break;
            if (!it->is_regular_file(ec))
                continue;
            const std::string name = lower(it->path().extension().string());
            if (name != ".dat" && name != ".ldr" && name != ".mpd")
                continue;
            add(fs::relative(it->path(), m_folder, ec).generic_string(), it->path().string());
        }
    }
    void indexZip()
    {
        const mz_uint n = mz_zip_reader_get_num_files(m_zip.get());
        char name[1024];
        for (mz_uint i = 0; i < n; ++i) {
            if (mz_zip_reader_is_file_a_directory(m_zip.get(), i))
                continue;
            mz_zip_reader_get_filename(m_zip.get(), i, name, sizeof(name));
            add(name, name);
        }
    }

    fs::path m_folder;
    std::string m_zipBytes;
    std::unique_ptr<mz_zip_archive> m_zip;
    std::unordered_map<std::string, Entry> m_files;
    std::size_t m_parts = 0, m_primitives = 0;
};

// ---- An LDraw file, read.
struct Command {
    enum Kind { Sub, Tri, Quad, Cw, Ccw, InvertNext } kind;
    int colour = 16;
    std::array<double, 12> m{};  // Sub: x y z a b c d e f g h i; Tri/Quad: the points (9 or 12 numbers)
    std::string name;            // Sub: the file it uses
};

struct File {
    std::string title;           // its first line's comment ("Brick  2 x  4")
    bool part = false;           // (says it's a part, or is in the library's parts/)
    bool cw = false;             // its own winding (BFC CERTIFY CW)
    std::vector<Command> commands;
};

File parse(const std::string& text)
{
    File f;
    std::istringstream in(text);
    std::string line;
    bool first = true;
    while (std::getline(in, line)) {
        std::istringstream ls(line);
        int type = -1;
        if (!(ls >> type))
            continue;
        if (type == 0) {
            std::string rest;
            std::getline(ls, rest);
            const std::string t = key(rest);
            if (first && !rest.empty()) {
                f.title = rest;
                while (!f.title.empty() && (f.title.front() == ' ' || f.title.front() == '\t'))
                    f.title.erase(f.title.begin());
                while (!f.title.empty() && (f.title.back() == '\r' || f.title.back() == ' '))
                    f.title.pop_back();
                first = false;
            }
            if (t.rfind("!ldraw_org", 0) == 0 && (t.find("part") != std::string::npos || t.find("shortcut") != std::string::npos) &&
                t.find("subpart") == std::string::npos)
                f.part = true;
            if (t.rfind("bfc", 0) == 0) {
                const bool cw = t.find(" cw") != std::string::npos && t.find("ccw") == std::string::npos;
                const bool ccw = t.find("ccw") != std::string::npos;
                if (t.find("certify") != std::string::npos) {
                    f.cw = cw;
                } else if (t.find("invertnext") != std::string::npos) {
                    f.commands.push_back({Command::InvertNext});
                } else if (cw) {
                    f.commands.push_back({Command::Cw});
                } else if (ccw) {
                    f.commands.push_back({Command::Ccw});
                }
            }
            continue;
        }
        first = false;
        Command c{};
        if (!(ls >> c.colour))
            continue;
        if (type == 1) {
            c.kind = Command::Sub;
            bool ok = true;
            for (double& v : c.m)
                ok = ok && bool(ls >> v);
            std::string rest;
            std::getline(ls, rest);
            if (!ok || key(rest).empty())
                continue;
            c.name = key(rest);
            f.commands.push_back(c);
        } else if (type == 3 || type == 4) {
            c.kind = type == 3 ? Command::Tri : Command::Quad;
            bool ok = true;
            for (int i = 0; i < (type == 3 ? 9 : 12); ++i)
                ok = ok && bool(ls >> c.m[std::size_t(i)]);
            if (ok)
                f.commands.push_back(c);
        }
    }
    return f;
}

// An MPD's files ("0 FILE name" to the next), by key; the first is the main model.
std::vector<std::pair<std::string, std::string>> splitMpd(const std::string& text)
{
    std::vector<std::pair<std::string, std::string>> out;
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line)) {
        std::istringstream ls(line);
        int type = -1;
        std::string word;
        if ((ls >> type) && type == 0 && (ls >> word) && lower(word) == "file") {
            std::string name;
            std::getline(ls, name);
            out.push_back({key(name), {}});
            continue;
        }
        if (lower(line).rfind("0 nofile", 0) == 0)
            continue;
        if (!out.empty())
            out.back().second += line + "\n";
    }
    return out;
}

// ---- Colours: LDConfig.ldr's (0 !COLOUR name CODE n VALUE #RRGGBB ...), or the common ones.
std::map<int, std::uint32_t> coloursFrom(const std::string& ldconfig)
{
    std::map<int, std::uint32_t> c{{0, 0x1B2A34},  {1, 0x1E5AA8},  {2, 0x00852B},  {3, 0x069D9F},  {4, 0xB40000},
                                   {5, 0xD3359D},  {6, 0x543324},  {7, 0x8A928D},  {8, 0x545955},  {9, 0x97CBD9},
                                   {10, 0x58AB41}, {11, 0x00AAA4}, {12, 0xF06D61}, {13, 0xF6A9BB}, {14, 0xFAC80A},
                                   {15, 0xF4F4F4}, {19, 0xD7BA8C}, {25, 0xD67923}, {28, 0x907450}, {70, 0x5F3109},
                                   {71, 0x969696}, {72, 0x646464}, {272, 0x19325A}, {288, 0x00451A}, {320, 0x720012}};
    std::istringstream in(ldconfig);
    std::string line;
    while (std::getline(in, line)) {
        std::istringstream ls(line);
        std::string zero, tag, name, word;
        if (!(ls >> zero >> tag) || zero != "0" || lower(tag) != "!colour")
            continue;
        int code = -1;
        std::uint32_t value = 0;
        bool haveCode = false, haveValue = false;
        ls >> name;
        while (ls >> word) {
            const std::string w = lower(word);
            if (w == "code" && (ls >> code))
                haveCode = true;
            else if (w == "value" && (ls >> word) && word.size() == 7 && word[0] == '#') {
                value = std::uint32_t(std::stoul(word.substr(1), nullptr, 16));
                haveValue = true;
            }
        }
        if (haveCode && haveValue)
            c[code] = value;
    }
    return c;
}

// A 3 x 4 transform: (x y z a b c d e f g h i) as LDraw writes it: p' = (a b c; d e f; g h i) p + (x y z).
struct Xf {
    std::array<double, 12> m{0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1};
    std::array<double, 3> apply(double x, double y, double z) const
    {
        return {m[0] + m[3] * x + m[4] * y + m[5] * z, m[1] + m[6] * x + m[7] * y + m[8] * z,
                m[2] + m[9] * x + m[10] * y + m[11] * z};
    }
    Xf then(const std::array<double, 12>& c) const  // this * child
    {
        Xf r;
        const auto& a = m;
        for (int i = 0; i < 3; ++i) {
            const double t[3] = {c[0], c[1], c[2]};
            r.m[std::size_t(i)] = a[std::size_t(i)] + a[std::size_t(3 + 3 * i)] * t[0] + a[std::size_t(4 + 3 * i)] * t[1] +
                                  a[std::size_t(5 + 3 * i)] * t[2];
            for (int j = 0; j < 3; ++j)
                r.m[std::size_t(3 + 3 * i + j)] = a[std::size_t(3 + 3 * i)] * c[std::size_t(3 + j)] +
                                                  a[std::size_t(4 + 3 * i)] * c[std::size_t(6 + j)] +
                                                  a[std::size_t(5 + 3 * i)] * c[std::size_t(9 + j)];
        }
        return r;
    }
    static double det(const std::array<double, 12>& c)
    {
        return c[3] * (c[7] * c[11] - c[8] * c[10]) - c[4] * (c[6] * c[11] - c[8] * c[9]) + c[5] * (c[6] * c[10] - c[7] * c[9]);
    }
};

class Reader {
public:
    Reader(const std::string& text, const fs::path& file, const fs::path& library, const Options& options)
        : m_folder(file.parent_path()), m_lib(library), m_options(options)
    {
        if (const auto* cfg = m_lib.find("ldconfig.ldr"))
            m_colours = coloursFrom(m_lib.text(*cfg));
        else
            m_colours = coloursFrom({});
        // An MPD: its files, the first the model.
        std::string main = text;
        const auto parts = splitMpd(text);
        if (!parts.empty()) {
            for (const auto& [name, body] : parts)
                m_local[name] = body;
            main = parts.front().second;
        }
        m_mainName = lower(file.filename().string());
        m_main = parse(main);
    }

    Result run()
    {
        Result r;
        if (!m_options.shapePerPart) {
            m_sinks.push_back({lower(fs::path(m_mainName).stem().string()), 16});
            m_current = 0;
        }
        walkModel(m_main, Xf{}, 16, false, 0);
        for (Sink& s : m_sinks) {
            if (s.mesh.indices.empty())
                continue;
            // Outward-facing (LDraw's windings, read as they say, may come out all inside out).
            double v = 0;
            const auto& p = s.mesh.positions;
            for (std::size_t t = 0; t + 2 < s.mesh.indices.size(); t += 3) {
                const float* a = &p[3 * s.mesh.indices[t]];
                const float* b = &p[3 * s.mesh.indices[t + 1]];
                const float* c = &p[3 * s.mesh.indices[t + 2]];
                v += double(a[0]) * (double(b[1]) * c[2] - double(b[2]) * c[1]) - double(a[1]) * (double(b[0]) * c[2] - double(b[2]) * c[0]) +
                     double(a[2]) * (double(b[0]) * c[1] - double(b[1]) * c[0]);
            }
            if (v < 0)
                for (std::size_t t = 0; t + 2 < s.mesh.indices.size(); t += 3)
                    std::swap(s.mesh.indices[t + 1], s.mesh.indices[t + 2]);
            s.mesh.name = s.name;
            if (const auto c = colourOf(s.colour))
                s.mesh.colour = c;
            r.meshes.push_back(std::move(s.mesh));
        }
        r.missing.assign(m_missing.begin(), m_missing.end());
        r.parts = m_partCount;
        return r;
    }

private:
    struct Sink {
        std::string name;
        int colour = 16;
        RawMesh mesh;
    };

    std::optional<std::uint32_t> colourOf(int code) const
    {
        if (code >= 0x2000000 && code <= 0x2FFFFFF)  // (a direct colour, 0x2RRGGBB)
            return std::uint32_t(code & 0xFFFFFF);
        const auto it = m_colours.find(code);
        if (it == m_colours.end())
            return std::nullopt;
        return it->second;
    }

    // A file by name: the MPD's own, the model's folder, then the library.
    const File* load(const std::string& name)
    {
        if (const auto it = m_cache.find(name); it != m_cache.end())
            return it->second ? &*it->second : nullptr;
        std::optional<File> f;
        if (const auto it = m_local.find(name); it != m_local.end()) {
            f = parse(it->second);
        } else if (const auto* e = m_lib.find(name)) {
            f = parse(m_lib.text(*e));
            f->part = f->part || e->part;
        } else {
            std::error_code ec;
            const fs::path local = m_folder / fs::path(name).make_preferred();
            if (!m_folder.empty() && fs::is_regular_file(local, ec))
                f = parse(readFile(local));
        }
        auto& slot = m_cache[name];
        slot = std::move(f);
        if (!slot)
            m_missing.insert(name);
        return slot ? &*slot : nullptr;
    }

    // The model (and its submodels): each part found starts a shape of its own (or all go in one).
    void walkModel(const File& f, const Xf& xf, int colour, bool invert, int depth)
    {
        if (depth > 32)
            return;
        bool invertNext = false;
        for (const Command& c : f.commands) {
            if (c.kind == Command::InvertNext) {
                invertNext = true;
                continue;
            }
            if (c.kind != Command::Sub) {
                if (c.kind == Command::Tri || c.kind == Command::Quad) {  // (shapes drawn in the model itself)
                    if (m_options.shapePerPart && m_looseSink < 0) {
                        m_looseSink = int(m_sinks.size());
                        m_sinks.push_back({fs::path(m_mainName).stem().string(), colour});
                    }
                    const int keep = m_current;
                    m_current = m_options.shapePerPart ? m_looseSink : 0;
                    emitFaces(c, xf, f.cw != invert);
                    m_current = keep;
                }
                continue;
            }
            const int col = c.colour == 16 ? colour : c.colour;
            const File* child = load(c.name);
            if (!child) {
                invertNext = false;
                continue;
            }
            const Xf next = xf.then(c.m);
            const bool inv = invert != (Xf::det(c.m) < 0) != invertNext;
            invertNext = false;
            if (child->part) {
                ++m_partCount;
                if (m_options.shapePerPart) {
                    std::string title = child->title.empty() ? fs::path(c.name).stem().string() : child->title;
                    // ("Brick  2 x  4" → "Brick 2 x 4")
                    std::string tidy;
                    for (const char ch : title)
                        if (!(ch == ' ' && !tidy.empty() && tidy.back() == ' '))
                            tidy += ch;
                    m_sinks.push_back({tidy, col});
                    m_current = int(m_sinks.size()) - 1;
                }
                walkPart(*child, next, col, inv, depth + 1);
            } else {
                walkModel(*child, next, col, inv, depth + 1);
            }
        }
    }

    // A part's (or primitive's) faces into the current shape.
    void walkPart(const File& f, const Xf& xf, int colour, bool invert, int depth)
    {
        if (depth > 64)
            return;
        bool cw = f.cw;
        bool invertNext = false;
        for (const Command& c : f.commands) {
            switch (c.kind) {
            case Command::Cw:
                cw = true;
                break;
            case Command::Ccw:
                cw = false;
                break;
            case Command::InvertNext:
                invertNext = true;
                break;
            case Command::Tri:
            case Command::Quad:
                emitFaces(c, xf, cw != invert);
                break;
            case Command::Sub: {
                const File* child = load(c.name);
                if (child)
                    walkPart(*child, xf.then(c.m), c.colour == 16 ? colour : c.colour, invert != (Xf::det(c.m) < 0) != invertNext,
                             depth + 1);
                invertNext = false;
                break;
            }
            }
        }
    }

    void emitFaces(const Command& c, const Xf& xf, bool reversed)
    {
        if (m_current < 0 || m_current >= int(m_sinks.size()))
            return;
        RawMesh& mesh = m_sinks[std::size_t(m_current)].mesh;
        const int n = c.kind == Command::Tri ? 3 : 4;
        std::uint32_t idx[4];
        for (int i = 0; i < n; ++i) {
            const auto q = xf.apply(c.m[std::size_t(3 * i)], c.m[std::size_t(3 * i + 1)], c.m[std::size_t(3 * i + 2)]);
            idx[i] = std::uint32_t(mesh.positions.size() / 3);
            // LDU to mm; LDraw's -Y up to +Z, its -Z front to -Y.
            mesh.positions.insert(mesh.positions.end(),
                                  {float(q[0] * kMmPerLdu), float(q[2] * kMmPerLdu), float(-q[1] * kMmPerLdu)});
        }
        const auto tri = [&](std::uint32_t a, std::uint32_t b, std::uint32_t cc) {
            if (reversed)
                mesh.indices.insert(mesh.indices.end(), {a, cc, b});
            else
                mesh.indices.insert(mesh.indices.end(), {a, b, cc});
        };
        tri(idx[0], idx[1], idx[2]);
        if (n == 4)
            tri(idx[0], idx[2], idx[3]);
    }

    fs::path m_folder;
    Library m_lib;
    Options m_options;
    std::map<int, std::uint32_t> m_colours;
    std::unordered_map<std::string, std::string> m_local;
    std::unordered_map<std::string, std::optional<File>> m_cache;
    std::string m_mainName;
    File m_main;
    std::vector<Sink> m_sinks;
    int m_current = -1, m_looseSink = -1;
    std::set<std::string> m_missing;
    std::size_t m_partCount = 0;
};

}  // namespace

bool isLibrary(const fs::path& location)
{
    std::error_code ec;
    if (location.empty() || !fs::exists(location, ec))
        return false;
    if (fs::is_directory(location, ec)) {
        // (quick: parts/ and p/ there, in any case)
        bool parts = false, prims = false;
        for (const auto& e : fs::directory_iterator(location, ec)) {
            const std::string n = lower(e.path().filename().string());
            parts = parts || (n == "parts" && e.is_directory(ec));
            prims = prims || (n == "p" && e.is_directory(ec));
        }
        return parts && prims;
    }
    const Library lib(location);
    return lib.hasParts();
}

std::optional<fs::path> findLibrary()
{
    std::vector<fs::path> tries;
    if (const char* env = std::getenv("LDRAWDIR"))
        tries.emplace_back(env);
    const auto home = [](const char* var) -> fs::path {
        const char* v = std::getenv(var);
        return v ? fs::path(v) : fs::path();
    };
#ifdef _WIN32
    for (const char* root : {"C:\\LDraw", "C:\\Users\\Public\\Documents\\LDraw", "C:\\Program Files\\LDraw",
                             "C:\\Program Files (x86)\\LDraw", "C:\\Program Files\\Studio 2.0\\ldraw",
                             "C:\\Program Files\\LeoCAD\\library.bin", "C:\\Program Files (x86)\\LeoCAD\\library.bin"})
        tries.emplace_back(root);
    for (const char* var : {"USERPROFILE", "PUBLIC"}) {
        const fs::path h = home(var);
        if (!h.empty())
            for (const char* sub : {"LDraw", "Documents\\LDraw", "Documents\\ldraw", "Downloads\\ldraw", "Downloads\\complete.zip"})
                tries.push_back(h / sub);
    }
    if (const fs::path local = home("LOCALAPPDATA"); !local.empty()) {
        tries.push_back(local / "LeoCAD Software" / "LeoCAD" / "library.bin");
        tries.push_back(local / "Stud.io" / "ldraw");
    }
#else
    const fs::path h = home("HOME");
    if (!h.empty())
        for (const char* sub : {"ldraw", "LDraw", ".ldraw", "Documents/ldraw", "Downloads/ldraw", "Downloads/complete.zip"})
            tries.push_back(h / sub);
    for (const char* root : {"/usr/share/ldraw", "/usr/local/share/ldraw", "/opt/ldraw", "/usr/share/leocad/library.bin",
                             "/Applications/LeoCAD.app/Contents/Resources/library.bin", "/Library/ldraw"})
        tries.emplace_back(root);
#endif
    for (const fs::path& t : tries)
        if (isLibrary(t))
            return t;
    return std::nullopt;
}

Result read(const std::string& text, const fs::path& file, const fs::path& library, const Options& options)
{
    Reader reader(text, file, library, options);
    Result r = reader.run();
    if (r.meshes.empty()) {
        if (r.parts == 0 && !r.missing.empty())
            throw ImportError("None of the model's parts were found" +
                              std::string(library.empty() ? ": choose the LDraw parts library (a folder, ldraw.org's "
                                                            "complete.zip, or LeoCAD's library.bin)."
                                                          : " in the parts library. Is it the LDraw library (with parts and p "
                                                            "folders in it)?"));
        throw ImportError("There's nothing in this file to make a shape from.");
    }
    return r;
}

void fromLeoCadObj(std::vector<RawMesh>& meshes, double scale, bool yUp)
{
    for (RawMesh& m : meshes) {
        for (std::size_t i = 0; i + 2 < m.positions.size(); i += 3) {
            const float x = m.positions[i], y = m.positions[i + 1], z = m.positions[i + 2];
            if (yUp) {  // (x, y, z) with +Y up and +Z towards you → Forge3D's (x, -z, y)
                m.positions[i] = float(x * scale);
                m.positions[i + 1] = float(-z * scale);
                m.positions[i + 2] = float(y * scale);
            } else {
                m.positions[i] = float(x * scale);
                m.positions[i + 1] = float(y * scale);
                m.positions[i + 2] = float(z * scale);
            }
        }
    }
}

}  // namespace forge::ldraw
