// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "forge/core/Body.h"
#include "forge/core/Pose.h"
#include "forge/core/Mannequin.h"
#include "forge/core/Reference.h"
#include "forge/core/Variables.h"

#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace forge {
class Document;
}

// The .f3d file: a zip archive holding document.json (and, later, sketches,
// sculpt layers and a preview model). A zip is easy to inspect and lets us add
// parts without breaking older files.
namespace forge::file {

// Version history (readers must keep accepting every older version):
//   1  slice 3a: box and cylinder, placement x/y/z + rotationZ
//   2  rotationX and rotationY added (rotation about all three axes)
//   3  cylinders store radiusX and radiusY (elliptical cylinders)
//   4  combine results (type "combine": operation, operands, pivot)
//   5  sphere, cone, torus, tube, wedge
//   6  oval sphere / cone / torus / tube (X / Y radii), pyramid
//   7  split results (operation "split", planePoint, planeNormal)
//   8  mirror results (operation "mirror", plane) and groups (operation "group")
//   9  imported meshes (type "mesh", width / depth / height, "data": zip entry name)
//  10  text (type "text": text, font, bold, italic) and emboss results (operation
//      "emboss", planePoint / planeNormal, "emboss": the words)
//  11  edge finishes (operation "edges"; "edges": kind, size, angle, picks)
//  12  steps switched off: "suppressed" / "rolledBack" on results (missing = false)
//  13  sketch pads (type "pad": length, reversed, midplane, "sketch": points, radii,
//      geos, rules)
//  14  revolves (type "revolve": axis, angle, sketch), holes (type "hole": kind, size,
//      diameters, sketch) and shells (operation "shell"; "shell": thickness, outward,
//      open faces)
//  15  follow steps (operation "follow": path sketch, where it starts, cross-section)
//  16  pattern steps (operation "pattern": kind, what, directions, counts, spacing, circle)
//  17  emboss pictures ("picture": logo or relief, settings, and the image's grey pixels,
//      deflated, in base64)
//  18  sculpt steps (operation "sculpt": detail and strokes: brush, size, strength,
//      mirrors, detail, dab points, Grab offset)
//  19  sculpt brushes Crease, Snake hook and the mask (paint, clear, invert)
//  20  simplify steps (operation "simplify": the share of triangles kept); Remesh in
//      sculpting (a stroke with the triangle size as its radius)
//  21  the Pattern sculpt brush: a step's patterns (built-in by name, or a picture) and
//      each stroke's pattern and repeat size
//  22  thread steps (operation "thread": the round face picked, size, pitch, fit, hand)
//  23  lofts (outlines stacked at heights) and sweeps (an outline along a drawn path
//      or a spiral)
//  24  the sketch rule "gap" (an offset copy's distance from its original); a pad's
//      "taper" (degrees its sides lean in); a sketch's "texts" (words whose letters
//      are outlines)
//  25  Smooth and Extrude Down steps
//  26  Quick Socket steps (operation "socket": a ball or peg socket at a spot)
//  27  Split by Mask steps (operation "maskSplit": the dabs painted, which piece)
//  28  reference images ("references": one per direction, its size, place, opacity,
//      shown and active; the picture file kept as it was in "references/<view>.<kind>")
//  29  Quick Hinge steps (operation "hinge": kind, which half, sizes, pin, fit, swing,
//      turn, and the number both halves of one hinge share)
//  30  saved poses ("poses": a name, the part held still, and each joint's angles by
//      the step that makes the joint)
//  31  clicks on Quick Hinge steps ("clicks", "clickDepth") and ridges in ball
//      sockets ("ridges", "ridgeHeight")
//  32  magnet pockets (a socket's kind "magnet", and "cover": the skin over it)
//      (0.65 adds "hardware": true on joint parts; older versions ignore it)
//  33  the figure guide ("mannequin": height, heads, place, turn, shown, and each
//      joint's angles by name)
//  34  Hollow steps (operation "hollow": wall thickness, drain hole size and spots)
//  35  Stamp steps (operation "stamp": kind, size, height, sunk, spin, spacing, spots)
//  36  Panel Lines steps (operation "panelLines": profile, width, depth, and lines of
//      points, each [x, y, z, normal x, y, z])
//  37  alignment keys on Split by Mask's cuts ("keyFit" in "mask")
//  38  Pose Figure steps (operation "posed": the skeleton's points and each joint's
//      angles by name, blend, feetFlat, onGround)
//  39  Paint steps (operation "paint": "colours" as "#RRGGBB", and dabs, each [x, y, z,
//      radius, colour number], -1 rubbing out)
//  40  Cut into Parts steps (operation "limbCut": the joint, the cut's point and normal,
//      the limb's reach as rods [ax, ay, az, bx, by, bz, radius], gap, and which piece)
//  41  Mould steps (operation "mould": top, parting, wall, keys, keySize, keyFit,
//      spoutSize, spout, ventSize, vents [x, y, z])
//  42  a mould's cut directions and second cut ("axis", "second", "axis2", "parting2",
//      "secondIn", "side2" in "mould")
//  43  Port steps (operation "port": kind peg / grip, shape, size, length, fit, end
//      flat / chamfer / ball, ball, turn, point, direction, hasExit, exit)
//  44  Pattern strokes turned ("turn") and pressed once as stamps ("once"); more built-in
//      patterns (chainmail, twill, knit, leather, cracks, wood, pores)
//  45  Linked mirrors (operation "linked", no parts; "link": source, point, normal)
//  46  Design variables ("variables": name, formula, note) and the fields that follow them
//      (a body's "formulas": field key -> formula)
//  47  Hinge pieces (a body's "jointPiece": step, index, withTab, pinSpan, madeAt, label)
//  48  Mask split cut styles (a mask split's "cut": flat / dome, and the socket's "fit")
//  49  Joints that follow their cut (a split's "cutJoint"; a body's "jointFor")
//  50  Sculpt strength (a sculpt step's "strength", 0..1.5, left out at 1)
//  51  Lassos: a mask lasso ({"loop", "along", "erase"} among a mask's dabs); the sculpt
//      Mask Lasso stroke (brush 14: its dabs the outline, "grab" the way it was seen)
//  52  Proportions (a posed step's "proportions": head, shoulders, torso, arms, hands, legs,
//      feet; left out as made)
//  53  Reshape steps (operation "reshape": the box, its handle counts and moves)
//  54  Figure styles: a posed step's "proportions" gain "limbs" and "body" (0.113.0 also
//      wrote "blocky", no longer used)
//  55  Forge3D Scenery's buildings: a shape's "building" (its description) and a roof's
//      "roofOf" (its building's id)
//  56  Forge3D Scenery's rocks: a shape's "rock" (its description)
//  57  Forge3D Scenery's terrain: a shape's "terrain" (its description, craters, crags, paths)
//  58  Forge3D Scenery's trees: a shape's "tree" (its description)
//  59  A building's "shape" (rectangle, L, T, U, courtyard) and "wings"; its doors and
//      windows may be on walls past the fourth
//  60  A building's "material" may be "rough" (rough-hewn stone) or "fieldstone"
//  61  A building's "battlements", "parapet" (height, merlon, crenel) and "towers"
//  62  A tower's own "material" (null: the building's)
//  63  Forge3D Scenery's walls and fences: a shape's "boundary" (its line and description)
//  64  More tree kinds (willow, birch, cypress, fruit, bush, alien), a tree's "alien" style and
//      "fruit"; a "hedge" boundary
//  65  A building's openings: "arrowSlit" and "crossSlit" kinds, an "arch" (flat, round,
//      pointed, segmental) and "voussoirs"
//  66  A building's openings on its towers: "tower" (its index) in place of "wall"
//  67  A building's "gateway" openings: "passage" (through), "portcullis" (raised, lowered,
//      separate); its separate pieces ("<name> portcullis") linked by "roofOf" like its roof
//  68  A gateway's "drawbridge" (down, up, separate), its "hinge" (filament, pin, pegs) and
//      "chains" (none, holes, modelled); its separate "drawbridge" and "pin" pieces
//  69  A wall's "gates" (each a gateway's fields with its "segment", "at" and "leftSide"),
//      their separate pieces linked to it by "roofOf"
//  70  A building's towers: "hollow", "floors" (open, dropIn), "stairs" (spiral, ladders,
//      hatches), "storey"; their floors and lift-off roofs as separate pieces
//  71  A building's "playset" and "storey" (its back open, floors on ledges); a tower's
//      "playset" (its back half cut away)
//  72  A window's "fit" (frameOnly, opening; frameAndBars when it's not there)
//  73  A building's "floor" (its material: planks, stone, rough, fieldstone, brick, smooth)
//  74  A fairy house ("fairy": kind, sizes, roof, openings); a building's "roofCovering"
//      ("thatch"); its pieces linked by "roofOf"
//  75  A fairy "cottage" (its plan, walls, depth, overhang, posts, chimney, turret, steps,
//      shutters) and its roofs "swoop", "wavy", "moss"
//  76  A fairy house's "moss" (its cover, %); a "moss" roof read as swooping shingles with moss
//  77  A fairy house's roof "flat" (a stump's lid, its rings), "open" (a stump open at the top;
//      a stump's "none" before was its flat top); lids have lips under them
//  78  Fairy kinds "teapot", "boot", "pumpkin", "acorn"; roofs "leaves", "potlid", "pumpkintop",
//      "acorncap"; a fairy house's "chimney" (its style, any kind) and "ivy" (its cover, %)
//  79  A building's shape "drawn" and its "outline" ([x, y, bulge] corners, real mm)
//  80  A cottage's plan "drawn" and its "outline" ([x, y, bulge] corners, real mm)
//  81  A fairy house door's "proud" (flat doors, set in or standing proud)
//  82  Terrain's "join" ("none", "clips", "magnets"), "joinSpacing", "magnet" [diameter, depth]
//  83  Terrain's base "hexagon", "magnetUnder", "texture" (none, grass, gravel, cobbles,
//      flagstones, mud) and "textureSize"
//  84  Terrain features "river", "trench", "shellHole"; terrain's "waterForResin"
//  85  Tech tiles: terrain features "crate", "vent", "hatch", "console", "pylon", "pipe" and a
//      feature's "angle"; textures "deckPlates", "treadPlate", "grating"
//  86  Curtain walls: a boundary's "outsideLeft", "towers", "tower" {shape, size, rise, top},
//      "stairs", "buttresses", "buttressSpacing"
//  87  A building's and a boundary's "gallery" ("none", "machicolations", "hoardings")
//  88  A building's material "timbered", its "timber" {pattern (square, close, braced, crossed),
//      spacing, jetty, jettySides (front, frontBack, allRound)} and "storey"
//  89  An opening's kind "dormer" (its "bottom": how far back from the wall it stands); a door's
//      "porch" ("hood", "gabled")
//  90  A building's "roofCovering" may be "tiles", "slates" or "metal"
//  91  A building's "roof" may be "leanTo", "sawtooth" or "dome"
//  92  A building's "ruin" {broken, missing (%), shellHoles, rubble}
//  93  A boundary's "ruin" {broken, missing (%), shellHoles, rubble}
//  94  A tree's kind "bamboo", "cactus" or "pine", its alien "crystal" or "coral"; its "twoShapes"
//  95  A wall's or fence's kind "palisade", "ranch", "railings" or "hurdles"; a gate's "style" ("gap", "gate")
//  96  A wall's or fence's "curved"
//  97  A building's material "rendered" (its "quoins") or "concrete"; an opening's kind "shopFront" or "loadingDoor"
//  98  A tower's shape "hexagonal" or "octagonal" (a building's, a wall's); a building's "bellCote"
//  99  A terrain feature's kind "moat" or "well"
//  100 A terrain feature's kind "road"; a path's or road's "surface" and "edged"
//  101 A terrain feature's kind "pad"
//  102 A tree's "palm" ("coconut", "date" or "fan"); its alien "eyestalks"
//  103 A tree's "foot" ("peg" or "base"), "footSize", "footHeight"
inline constexpr int kFormatVersion = 103;
// The highest sculpt::Brush number a file may hold (Pattern).
inline constexpr int kLastSculptBrush = 14;
inline constexpr const char* kExtension = ".f3d";
inline constexpr const char* kDocumentEntry = "document.json";

// Thrown for anything the user should be told about; what() is a plain-language
// message that can be shown in a dialog as it is.
class FileError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// Writes the document. The old file is replaced only once the new one is
// complete, so a failed save never destroys the previous version.
void save(const Document& doc, const std::filesystem::path& path, const std::string& createdBy);

// Reads a document's bodies. Use Document::replaceAll() to show them.
std::vector<Body> load(const std::filesystem::path& path);

// The poses saved in a file (none if it has none); a broken one is left out.
std::vector<SavedPose> loadPoses(const std::filesystem::path& path);
std::vector<SavedPose> posesFromJson(const std::string& json);

// The design variables kept in a file (none if it has none); a broken one is left out.
std::vector<Variable> loadVariables(const std::filesystem::path& path);
std::vector<Variable> variablesFromJson(const std::string& json);

// The figure guide kept in a file, if any (a broken one is left out).
std::optional<Mannequin> loadMannequin(const std::filesystem::path& path);
std::optional<Mannequin> mannequinFromJson(const std::string& json);

// The reference images kept in a file (none if it has none). A picture that can't be
// read is left out, never a reason to refuse the file. Use Document::setReferences().
std::vector<ReferenceImage> loadReferences(const std::filesystem::path& path);
// The same from the JSON part; `readEntry` returns a zip entry's bytes.
std::vector<ReferenceImage> referencesFromJson(const std::string& json,
                                               const std::function<std::string(const std::string&)>& readEntry);

// Saved results. Steps worked out by the mesh engine (Smooth, Extrude Down, Sculpt,
// merges of imported meshes...) can take a long while on big meshes, so save() also
// keeps each shape's finished triangles ("results/<id>.bin"), labelled with a
// fingerprint of everything that went into them. After opening a file, this hands the
// ones that still match (all of them, unless the file was edited by hand or saved by a
// Forge3D that works them out differently) to the document. Returns how many were used;
// a damaged or missing result is simply worked out again.
std::size_t useSavedResults(const Document& doc, const std::filesystem::path& path);
// The fingerprint of a shape and everything it's made from.
std::string resultKey(const Document& doc, ObjectId id);

// The JSON part on its own (for tests and tools).
std::string toJson(const Document& doc, const std::string& createdBy);
// Imported meshes keep their triangles in separate zip entries ("meshes/7.bin");
// `readEntry` returns an entry's bytes. Without it, a file with meshes is refused.
std::vector<Body> fromJson(const std::string& json,
                           const std::function<std::string(const std::string&)>& readEntry = {});

// The binary form of an imported mesh's triangles (the "meshes/<id>.bin" entries).
std::string meshToBytes(const MeshData& mesh);
std::shared_ptr<const MeshData> meshFromBytes(const std::string& bytes);

}  // namespace forge::file
