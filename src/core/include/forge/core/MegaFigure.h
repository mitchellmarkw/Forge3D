// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "forge/core/Body.h"
#include "forge/core/Mesh.h"

#include <array>
#include <string>
#include <vector>

namespace forge {
class CommandStack;
class Document;
}  // namespace forge

// Mega-Style Figure (slice 189): a blank (a buck) to sculpt a figure on, made of separate
// pieces in the build of Mega Construx's 50 mm figures and taking their joints, so its parts
// and theirs mix: a head on a ball on the torso; a torso with holes for the shoulders, a hole
// in the back for accessories and a flat bottom with a hole for the T connector's peg; the
// T connector, its peg up into the torso and balls hanging for the hips; a waist that sits
// over its bar and turns free; thighs that snap on the balls, each pegged to its lower leg
// at the knee (a hinge); a hole under each foot for a brick stud; arms of five pieces each:
// an upper arm, a lower arm, a hand that holds brick weapons, and two connectors (shoulder
// and elbow) like Mega's, a domed button with a peg on its face and one from its edge.
namespace forge::megafig {

enum class Build {
    Heroic,     // muscular, like the Masters of the Universe line
    Realistic,  // like the Halo and Call of Duty figures
};

struct Settings {
    Build build = Build::Heroic;
    double height = 50.0;  // mm, the soles to the top of the head (Mega's figures: 50)
    // The joints (mm), measured off Mega's figures. They stay these sizes at any height, so the
    // pieces fit Mega's. A peg's collar (a rib round it, 0.6 long) clicks into a groove in its hole.
    double neckBall = 4.0, neckSocket = 4.2, neckMouth = 3.5;  // the head on the torso (the mouth less than the ball: it snaps on)
    double hipBall = 4.18, hipSocket = 4.4, hipMouth = 3.6;    // the thighs on the T connector
    double hipSpan = 11.16;    // the T connector's balls across their outsides
    double hipAxle = 2.65;     // the bar between them
    double tLength = 14.3;     // the T connector, the balls' feet to its peg's tip
    double waistPeg = 3.1, waistCollar = 3.5, waistCollarFromTip = 2.6;  // its peg up into the torso
    double waistHole = 3.2;    // the torso's hole for it
    double pin = 2.1, pinHole = 2.2;  // the connectors', hands' and knees' pegs, and their holes
    double torsoPegLength = 4.5, torsoPegCollar = 2.5, torsoPegCollarFromTip = 2.8;  // a connector's edge peg (into the torso, or the upper arm at the elbow)
    double armPegLength = 3.2, armPegCollar = 2.6, armPegCollarFromTip = 0.0;        // its face peg (and the hands' and knees' pegs)
    double grip = 3.18;        // the hands' grip and the back's accessory hole (a brick bar or peg)
    double studHole = 5.0;     // under each foot, for a brick stud (0: none)
    double fit = 0.0;          // more room in every hole and socket, for the printer
    std::array<double, 3> plate{0.0, 0.0, 0.0};  // put on it where there's room (0: at the middle)
};

constexpr double kLeastHeight = 45.0, kMostHeight = 75.0;

// Throws std::invalid_argument (in plain words) if it can't be made.
void check(const Settings& s);

struct Part {
    std::string name;
    Mesh mesh;
};
// Every piece, put together standing on the plate's middle facing -Y (the head first).
std::vector<Part> build(const Settings& s);

struct Made {
    std::vector<ObjectId> parts;
    bool onPlate = true;  // (false: no room on the plate; it's at the middle)
};
// Adds the pieces as shapes, put together where there's room on the plate, as one undo step.
Made make(CommandStack& stack, Document& doc, const Settings& s);

}  // namespace forge::megafig
