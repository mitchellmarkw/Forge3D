// SPDX-License-Identifier: GPL-3.0-or-later
#include "forge/core/MaskSplit.h"
#include "forge/core/Reshape.h"
#include "forge/core/Hinge.h"
#include "forge/core/Hollow.h"
#include "forge/core/Stamp.h"
#include "forge/core/PanelLines.h"
#include "forge/core/LimbCut.h"
#include "forge/core/Mould.h"
#include "forge/core/Port.h"
#include "forge/core/Paint.h"
#include "forge/core/Rig.h"
#include "forge/core/Socket.h"
#include "forge/core/Thread.h"
#include "forge/core/History.h"
#include "forge/core/Pattern.h"

#include "forge/core/Document.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>
#include <stdexcept>
#include <type_traits>
#include <variant>

namespace forge::history {

namespace {

// 20, 12.5, 0.25: no trailing zeros.
std::string num(double v)
{
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.2f", v);
    std::string s = buf;
    while (!s.empty() && s.back() == '0')
        s.pop_back();
    if (!s.empty() && s.back() == '.')
        s.pop_back();
    return s == "-0" ? "0" : s;
}

std::string radius(double x, double y)
{
    return std::abs(x - y) < 1e-9 ? "R" + num(x) : "R" + num(x) + "/" + num(y);
}

const char* const kTimes = " \xC3\x97 ";  // " × "

std::string names(const Document& doc, const std::vector<ObjectId>& ids, std::size_t from)
{
    std::string out;
    for (std::size_t i = from; i < ids.size(); ++i) {
        const Body* b = doc.find(ids[i]);
        if (!b)
            continue;
        if (!out.empty())
            out += ", ";
        out += b->name;
    }
    return out;
}

std::string describeHoles(const HoleSpec& h, bool throughAll = false)
{
    const std::size_t n = sketch::loosePoints(h.sketch).size();
    std::string out = n == 1 ? "1 hole " : std::to_string(n) + " holes ";
    out += h.size.empty() ? "\xC3\x98" + num(h.diameter) : h.size + (h.tapped ? " tap drill" : "");
    if (h.kind == HoleKind::Counterbored)
        out += " counterbored";
    else if (h.kind == HoleKind::Countersunk)
        out += " countersunk";
    return out + (throughAll ? std::string(", through all") : ", " + num(h.depth) + " mm deep");
}

}  // namespace

std::vector<ObjectId> steps(const Document& doc, ObjectId top)
{
    std::vector<ObjectId> line;
    std::set<ObjectId> seen;
    for (ObjectId id = top; id != kInvalidId && seen.insert(id).second;) {
        const Body* b = doc.find(id);
        if (!b)
            break;
        line.push_back(id);
        id = b->isBoolean() && !b->boolean->operands.empty() ? b->boolean->operands.front() : kInvalidId;
    }
    std::reverse(line.begin(), line.end());
    return line;
}

ObjectId objectOf(const Document& doc, ObjectId id)
{
    std::set<ObjectId> seen;
    while (doc.parentOf(id) != kInvalidId && seen.insert(id).second)
        id = doc.parentOf(id);
    return id;
}

std::size_t barAt(const Document& doc, ObjectId top)
{
    const auto line = steps(doc, top);
    std::size_t shown = line.size();
    // The bar sits below the oldest rolled-back step.
    for (std::size_t i = 0; i < line.size(); ++i)
        if (doc.find(line[i])->rolledBack) {
            shown = i;
            break;
        }
    return std::max<std::size_t>(shown, 1);
}

std::vector<Body> rolledTo(const Document& doc, ObjectId top, std::size_t shown)
{
    const auto line = steps(doc, top);
    shown = std::clamp<std::size_t>(shown, 1, line.size());
    std::vector<Body> out;
    for (std::size_t i = 0; i < line.size(); ++i) {
        const Body& b = *doc.find(line[i]);
        const bool back = i >= shown && b.isBoolean();
        if (b.rolledBack != back) {
            Body next = b;
            next.rolledBack = back;
            out.push_back(std::move(next));
        }
    }
    return out;
}

ObjectId tip(const Document& doc, ObjectId top)
{
    const auto line = steps(doc, top);
    return line[barAt(doc, top) - 1];
}

std::string describe(const Document& doc, ObjectId id)
{
    const Body* body = doc.find(id);
    if (!body)
        return {};
    if (!body->isBoolean()) {
        return std::visit(
            [](const auto& p) -> std::string {
                using T = std::decay_t<decltype(p)>;
                if constexpr (std::is_same_v<T, BoxSpec> || std::is_same_v<T, WedgeSpec>)
                    return num(p.width) + kTimes + num(p.depth) + kTimes + num(p.height) + " mm";
                else if constexpr (std::is_same_v<T, CylinderSpec>)
                    return radius(p.radiusX, p.radiusY) + kTimes + num(p.height) + " mm";
                else if constexpr (std::is_same_v<T, SphereSpec>)
                    return std::abs(p.radiusX - p.radiusZ) < 1e-9 && std::abs(p.radiusX - p.radiusY) < 1e-9
                               ? "R" + num(p.radiusX)
                               : "R" + num(p.radiusX) + "/" + num(p.radiusY) + "/" + num(p.radiusZ);
                else if constexpr (std::is_same_v<T, ConeSpec>)
                    return radius(p.bottomRadiusX, p.bottomRadiusY) + " to " + radius(p.topRadiusX, p.topRadiusY) +
                           kTimes + num(p.height) + " mm";
                else if constexpr (std::is_same_v<T, TorusSpec>)
                    return "ring " + radius(p.ringRadiusX, p.ringRadiusY) + ", tube " +
                           radius(p.tubeRadius, p.tubeRadiusZ);
                else if constexpr (std::is_same_v<T, TubeSpec>)
                    return radius(p.outerRadiusX, p.outerRadiusY) + " outside, " +
                           radius(p.innerRadiusX, p.innerRadiusY) + " inside" + kTimes + num(p.height) + " mm";
                else if constexpr (std::is_same_v<T, PyramidSpec>)
                    return num(p.baseWidth) + kTimes + num(p.baseDepth) + " base" + kTimes + num(p.height) + " mm";
                else if constexpr (std::is_same_v<T, TextSpec>)
                    return "\"" + p.text + "\"";
                else if constexpr (std::is_same_v<T, PadSpec>)
                    return std::string("sketch, ") + num(p.length) + " mm" +
                           (p.reversed ? " down" : p.midplane ? " both ways" : "") +
                           (p.taper != 0.0 ? ", " + num(std::abs(p.taper)) + "\xC2\xB0 taper" + (p.taper < 0 ? " out" : "")
                                           : std::string());
                else if constexpr (std::is_same_v<T, RevolveSpec>)
                    return std::string("sketch, spun ") + num(p.angle) + "\xC2\xB0";
                else if constexpr (std::is_same_v<T, LoftSpec>)
                    return std::to_string(p.sections.size()) + " outlines, " +
                           num(p.sections.empty() ? 0.0 : p.sections.back().height) + " mm high";
                else if constexpr (std::is_same_v<T, SweepSpec>)
                    return p.spiral ? "spiral, " + num(p.turns) + " turns" + (p.leftHand ? ", left-hand" : "")
                                    : std::string("swept along a path");
                else if constexpr (std::is_same_v<T, HoleSpec>)
                    return describeHoles(p);
                else if constexpr (std::is_same_v<T, MeshSpec>)
                    return p.data ? std::to_string(p.data->indices.size() / 3) + " triangles" : std::string();
                else
                    return std::string();
            },
            body->spec);
    }
    const BooleanSpec& spec = *body->boolean;
    switch (spec.op) {
    case BooleanOp::Merge: return "with " + names(doc, spec.operands, 1);
    case BooleanOp::Subtract:
        if (spec.operands.size() == 2)
            if (const Body* tool = doc.find(spec.operands[1]); tool && !tool->isBoolean())
                if (const auto* hole = std::get_if<HoleSpec>(&tool->spec))
                    return describeHoles(*hole, spec.throughAll);
        return "minus " + names(doc, spec.operands, 1) + (spec.throughAll ? " (through all)" : "");
    case BooleanOp::Intersect: return "overlap with " + names(doc, spec.operands, 1);
    case BooleanOp::Split: return "cut in two";
    case BooleanOp::Mirror: return "mirrored";
    case BooleanOp::Group: return "group of " + std::to_string(spec.operands.size());
    case BooleanOp::Emboss:
        if (spec.picture)
            return std::string(spec.picture->relief ? "photo" : "picture") +
                   (spec.picture->name.empty() ? "" : " " + spec.picture->name) + " " +
                   (spec.picture->raised ? "raised" : "engraved");
        if (!spec.emboss)
            return {};
        return "\"" + spec.emboss->text + "\" " + (spec.emboss->raised ? "raised" : "engraved");
    case BooleanOp::Edges: {
        if (!spec.edges)
            return {};
        const auto& f = *spec.edges;
        const std::size_t n = f.edges.size();
        const std::string count = n == 1 ? "1 edge" : std::to_string(n) + " edges";
        switch (f.kind) {
        case EdgeFinishKind::Rounding: return count + " rounded R" + num(f.size);
        case EdgeFinishKind::Fillet: return count + " filleted R" + num(f.size);
        case EdgeFinishKind::Chamfer: return count + " chamfered " + num(f.size) + " mm";
        case EdgeFinishKind::Bevel: return count + " bevelled " + num(f.size) + " mm at " + num(f.angle) + "\xC2\xB0";
        }
        return count;
    }
    case BooleanOp::Thread: {
        if (!spec.thread)
            return {};
        const ThreadFinish& t = *spec.thread;
        std::string name = "\xC3\x98" + num(t.size) + " \xC3\x97 " + num(t.pitch);
        for (const auto& s : thread::metric())
            if (std::abs(s.diameter - t.size) < 1e-9 && std::abs(s.pitch - t.pitch) < 1e-9)
                name = s.name;
        return name + " thread" + (t.leftHand ? ", left-hand" : "");
    }
    case BooleanOp::Smooth: {
        if (!spec.smooth)
            return {};
        return "strength " + std::to_string(spec.smooth->strength);
    }
    case BooleanOp::ExtrudeDown: return "down to the plate";
    case BooleanOp::MakeSolid: {
        if (!spec.makeSolid)
            return {};
        std::string d = spec.makeSolid->gap > 0 ? "gaps up to " + std::to_string(int(std::lround(spec.makeSolid->gap * 10)) / 10) +
                                                      "." + std::to_string(int(std::lround(spec.makeSolid->gap * 10)) % 10) + " mm sealed"
                                                : "fine cracks sealed";
        return spec.makeSolid->underneath ? d + ", open underneath filled" : d;
    }
    case BooleanOp::Reshape: return spec.reshape ? reshape::describe(*spec.reshape) : std::string();
    case BooleanOp::Socket: return spec.socket ? socket::describe(*spec.socket) : std::string();
    case BooleanOp::Hinge: return spec.hinge ? hinge::describe(*spec.hinge) : std::string();
    case BooleanOp::MaskSplit: return spec.maskSplit ? mask::describe(*spec.maskSplit) : std::string();
    case BooleanOp::Hollow: return spec.hollow ? hollow::describe(*spec.hollow) : std::string();
    case BooleanOp::PanelLines: return spec.panelLines ? panel::describe(*spec.panelLines) : std::string();
    case BooleanOp::Posed: return spec.posed ? rig::describe(*spec.posed) : std::string();
    case BooleanOp::Paint: return spec.paint ? paint::describe(*spec.paint) : std::string();
    case BooleanOp::LimbCut: return spec.limbCut ? limbcut::describe(*spec.limbCut) : std::string();
    case BooleanOp::Mould: return spec.mould ? mould::describe(*spec.mould) : std::string();
    case BooleanOp::Port: return spec.port ? port::describe(*spec.port) : std::string();
    case BooleanOp::Linked: {
        if (!spec.link)
            return std::string();
        const Body* source = doc.find(spec.link->source);
        const std::string across = std::abs(spec.link->normal[1]) > std::abs(spec.link->normal[0]) ? "front / back"
                                                                                                   : "left / right";
        return "Mirror of '" + (source ? source->name : std::string("(gone)")) + "', " + across + ", kept up to date";
    }
    case BooleanOp::Stamp: {
        if (!spec.stamp)
            return {};
        const Body* custom = spec.operands.size() > 1 ? doc.find(spec.operands[1]) : nullptr;
        return stamp::describe(*spec.stamp, custom ? custom->name : std::string());
    }
    case BooleanOp::Simplify: {
        if (!spec.simplify)
            return {};
        return num(spec.simplify->keep * 100.0) + "% of the triangles";
    }
    case BooleanOp::Sculpt: {
        if (!spec.sculpt)
            return {};
        const std::size_t n = spec.sculpt->strokes.size();
        std::string text = std::to_string(n) + (n == 1 ? " stroke" : " strokes");
        if (std::abs(spec.sculpt->strength - 1.0) > 1e-9)
            text += ", at " + num(spec.sculpt->strength * 100.0) + "%";
        return text;
    }
    case BooleanOp::Pattern: {
        if (!spec.pattern)
            return {};
        const auto& p = *spec.pattern;
        std::string out = p.kind == PatternKind::Row    ? "row of " + std::to_string(p.count1) + ", " + num(p.spacing1) + " mm apart"
                          : p.kind == PatternKind::Grid ? "grid of " + std::to_string(p.count1) + " x " + std::to_string(p.count2)
                                                        : "circle of " + std::to_string(p.count) +
                                                              (p.angle < 360.0 ? " over " + num(p.angle) + "\xC2\xB0" : std::string());
        if (p.feature && !spec.operands.empty())
            if (const auto name = pattern::featureName(doc, spec.operands.front()))
                out += " (" + *name + ")";
        return out;
    }
    case BooleanOp::Follow: {
        if (!spec.follow)
            return {};
        static const char* shapes[] = {"round", "square", "V", "own"};
        const auto& f = *spec.follow;
        return std::string(shapes[int(f.profile)]) + (f.ridge ? " ridge" : " groove") +
               (f.profile == FollowProfile::Custom ? std::string() : ", " + num(f.width) + " x " + num(f.depth) + " mm");
    }
    case BooleanOp::Shell: {
        if (!spec.shell)
            return {};
        const std::size_t n = spec.shell->open.size();
        return "hollowed, walls " + num(spec.shell->thickness) + " mm" + (spec.shell->outward ? " outside" : "") +
               (n == 0 ? std::string(", closed") : n == 1 ? std::string(", 1 face open")
                                                         : ", " + std::to_string(n) + " faces open");
    }
    }
    return {};
}

}  // namespace forge::history
