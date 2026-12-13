// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "forge/core/Body.h"
#include "forge/core/Mesh.h"
#include "forge/core/Rig.h"

#include <array>
#include <optional>
#include <string>
#include <vector>

// Brick figure (slice 107, its body reworked in 108): a figure's own head on a new toy body
// in the build of the generic brick-compatible figures: a torso narrower at the shoulders,
// hips with an axle the square legs hang from, arms angled out and bent forward with
// C-shaped hands (their hole takes the accessories' handles), and a post the head sits on.
// Made in one piece, or as parts that go together (the arms and legs turn on pegs, the
// head on its post).
namespace forge {

class CommandStack;
class Document;

namespace brickfig {

enum class Build { Parts, OnePiece };

// Slice 183: the head the brick figure gets. Its own (cut from the figure, as before), or a
// standard brick head (the toys': 10.11 across, 9.74 tall, its edges R1.75, a hollow stud on top, the
// collar under it) with the figure's face transplanted onto it: wrapped round its front, or on a
// flat front.
enum class HeadStyle { Own, BrickRound, BrickFlat };

struct Settings {
    double height = 41.83;   // mm, the whole figure printed, head included (the toys' own, to the top of their head's stud: slice 182)
    double headSize = 1.0;   // the head's size against the usual (the top 27% of the height, as the toys)
    Build build = Build::Parts;
    double fit = 0.15;       // mm: room round each peg in its hole
    double grip = 3.0;       // mm: the hands' grip holes (0: none); Accessories' handles are 3 mm
    // Where the head comes off (figurestyle::neckCut): moved up the neck, tipped forward.
    double raise = 0.0;
    double tilt = 0.0;
    double headForward = 0.0;  // mm the head sits forward of the post's middle (less: back)
    double headSide = 0.0;     // mm to the right as you face it, +X (less: left), slice 160
    // Slice 163: the head sized by two points clicked on the figure's head, straight on (its
    // temples, or its cheeks): they're made `headWidth` apart across the brick head (0: as the
    // toys' face, 10.11 mm at their 41.83 mm), so hair or a hat doesn't change its size. None: by its height.
    std::optional<std::array<Vec3, 2>> headWidthPoints;
    double headWidth = 0.0;
    double postHeight = 5.8;   // mm the head's post stands above the torso (slice 160; was 5% of the height)
    // Slice 177: the post's diameter (mm; 0: the toys' 4.9 mm at their 41.83 mm, in proportion at other
    // heights). The head stands on a collar (the toys' 6.52 mm across, 1.21 mm tall), centred
    // over the post on the torso's top and made with the head.
    double postDiameter = 0.0;
    // Slice 180: holes for the toys' studs (mm across; 0: none), as the toys' legs have: one up into
    // each foot from underneath, and one into the back of each leg, a stud's pitch (8 mm) apart
    // where the legs are wide enough, so the figure stands on bricks and against them.
    double studHole = 5.0;
    // Slice 183: a standard brick head with the face transplanted (HeadStyle). The face is what's
    // painted (`faceMask`), else the oval round the eyes and chin clicked (`facePoints`: an eye, the
    // other eye, the chin; plate coordinates). Slice 184: the face as it is, its depth in proportion
    // (`faceDepth` 1) and its edge on the head's surface; `faceInset` mm sets it all further in;
    // `faceStandOut` mm, if more than 0, is as far as anything may stand out (pressed in, not cut).
    HeadStyle headStyle = HeadStyle::Own;
    std::vector<MaskDab> faceMask;
    std::optional<std::array<Vec3, 3>> facePoints;
    double faceDepth = 1.0;
    double faceInset = 0.0;
    double faceStandOut = 0.0;
    // Slice 185: the hair (or a hat) painted (plate coordinates; empty: none), made a piece ("Hair") that
    // goes on the brick head as the toys' hair does: its shape as on the figure, scaled up from the
    // face's scale as far as covers the head (the same every way), at least 0.8 mm thick over it,
    // hollowed to the head with the fit all round, gripping its stud snugly. A brick head only.
    std::vector<MaskDab> hairMask;
    // Slice 186: and it hangs below the head as on the figure (past the shoulders), none where the
    // torso goes or round the arms' tops, with the fit. Otherwise it stops at the head.
    bool hairBelow = false;
    // Or the head is what's masked (slice 109; plate coordinates): cut flat through the
    // mask's edge. Empty: the neck's cut above.
    std::vector<MaskDab> headMask;
    // Slice 176: long hair. With a mask, it's what's kept besides everything above the neck's cut
    // (painted over the hair that hangs below it), the head seated by the neck's cut as without one.
    // Whatever's then where the torso goes is cut away (squared off round it).
    bool longHair = false;
    // The printer's plate (slice 159): what's made is put where there's room on plate 1, beside
    // the figure if it can be, else its parts apart wherever they fit. All 0: just beside it.
    std::array<double, 3> plate{0.0, 0.0, 0.0};
    bool operator==(const Settings&) const = default;
};
inline constexpr double kLeastHeight = 20.0, kMostHeight = 400.0;
// The toys' own height (slice 182, from their drawing): legs 13.96, hips 2.15, torso 12.77, the head's
// collar 1.21, the head 9.74 and its stud 2.0 (was 41: slice 162).
inline constexpr double kStandardHeight = 41.83;
inline constexpr double kLeastHeadSize = 0.6, kMostHeadSize = 1.6;

// Throws std::invalid_argument (in plain words) if it can't be made.
void check(const Settings& s);

// The body's parts, standing put together, the figure's feet on Z = 0 and centred on
// X = Y = 0, facing -Y (closed surfaces). One piece: just "Body". Parts: "Torso" (neck post,
// the arms' holes, the hips' sockets), "Left arm", "Right arm", "Left leg", "Right leg", "Hips"
// (slice 182: the band, its two posts up into the torso, the axle and web for the legs).
struct Part {
    std::string name;
    Mesh mesh;
    bool onPlate = true;  // (false: there was no room for it on plate 1; it's beside the figure)
};
// `coarseness`: how much bigger than usual the surfaces' steps are (a quick preview: 3).
std::vector<Part> body(const Settings& s, double coarseness = 1.0);
// Where the head sits on the body: the middle of the torso's top, and its post.
struct Seat {
    double z = 0.0;           // the torso's top
    double postRadius = 0.0;
    double postHeight = 0.0;
};
Seat seatFor(const Settings& s);
// How far apart the head-width points are put (Settings::headWidth, or the toys' face).
double headWidthFor(const Settings& s);
// Slice 176: the Head sideways by (Settings::headSide) that puts this point on the figure (plate
// coordinates: the nose, say) straight over the post's middle, left to right.
// Throws std::invalid_argument (in plain words) if the head can't be found.
double sideToCentre(const Document& doc, ObjectId figure, const rig::Points& points, const Settings& s, const Vec3& at);

// Every part as it will be made (the head first; one piece: one part; the hair piece, if any, last), where it will be on
// the plate: beside the figure, where there's room (Settings::plate). `preview`: quickly, coarser, the head without its socket.
// Throws std::invalid_argument (in plain words) if it can't be made.
std::vector<Part> build(const Document& doc, ObjectId figure, const rig::Points& points, const Settings& s,
                        bool preview = false);
// Moves the parts (as made, beside the figure) to where there's room on plate 1: together if
// they fit so (true), else each wherever it fits (false); one with no room stays (onPlate false).
bool findRoom(const Document& doc, std::vector<Part>& parts, const std::array<double, 3>& plate);
// The preview's parts as one surface (for showing).
Mesh preview(const Document& doc, ObjectId figure, const rig::Points& points, const Settings& s);

struct Made {
    std::vector<ObjectId> parts;  // the head first
    bool onPlate = true;          // every part found room on plate 1 (see Settings::plate)
    bool together = true;         // ...stood together, as the figure
};
// Takes the head off the figure (a shape on the plate; `points` its skeleton in plate
// coordinates) at the neck's cut, stands it up, sizes it for the body and sets the middle
// of its neck on the post (moved forward by headForward), a socket in it for the post,
// and adds it with the body beside the figure (which stays as it is), as one undo step.
// Throws (changing nothing) if it can't be made.
Made make(CommandStack& stack, Document& doc, ObjectId figure, const rig::Points& points, const Settings& s);

}  // namespace brickfig
}  // namespace forge
