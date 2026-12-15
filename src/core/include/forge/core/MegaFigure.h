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
    // The joints (mm). They stay these sizes at any height, so the pieces fit Mega's.
    double ball = 3.8;         // the neck's and hips' balls
    double socket = 4.0;       // their sockets (in the head and the thighs)
    double socketMouth = 3.3;  // the sockets' openings: smaller than the ball, so it snaps in
    double waistPeg = 2.8;     // the T connector's peg up into the torso...
    double waistRib = 3.0;     // ...the rib round it that holds it...
    double waistHole = 3.0;    // ...and the hole it goes in
    double pin = 1.8;          // the connectors' and hands' pegs (and the knees')...
    double pinRib = 2.0;
    double pinHole = 2.0;
    double grip = 3.18;        // the hands' grip and the back's accessory hole (a brick bar)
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
